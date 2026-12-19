import * as THREE from 'three';
import type { CharacterDef } from '../story/characters';
import { lerpAngle } from '../util';
import { Fire } from '../world/Fire';
import { buildBanner, buildModel, type Rig } from './models';
import type { SkinnedBody } from './SkinnedBody';

/** A strike lasts 1 / ATTACK_RATE seconds and lands at STRIKE_AT of it (sparks, damage, the clip's impact). */
const ATTACK_RATE = 1.9;
const STRIKE_AT = 0.68;

/** Savaşta hangi tarafta olduğu. 'notr' savaşa katılmaz. */
export type Team = 'halk' | 'zulum' | 'notr';

/**
 * Sahnedeki bir karakter: eklemli model + davranış (yürüme, yol takibi,
 * saldırı, can, ölüm, sevinç). Hikâye bölümleri ve savaş simülasyonu bunu kullanır.
 */
export class Actor {
  readonly root = new THREE.Group();
  readonly rig: Rig;
  readonly maxHp: number;
  hp: number;
  alive = true;
  cooldown = 0;
  speedMul = 1;
  desiredYaw = 0;
  /** 0..1 sevinç/zıplama (Newroz). */
  cheer = 0;
  /** Elini/bayrağını havaya kaldırma (0..1). */
  raise = 0;
  /** Çekici örse vurma ritmi açık mı. */
  hammering = false;

  private path: THREE.Vector3[] = [];
  private onArrive: (() => void) | null = null;
  private banner: THREE.Group | null = null;
  private readonly hpCanvas = document.createElement('canvas');
  private readonly hpTex: THREE.CanvasTexture;
  private readonly hpSprite: THREE.Sprite;
  private readonly flashMats: THREE.MeshStandardMaterial[];
  private attackT = 0;
  private phase = Math.random() * 10;
  private moveAmt = 0;
  private deathT = 0;
  private time = Math.random() * 10;
  private hit = 0;
  private hammerT = 0;
  private readonly prev = new THREE.Vector3();
  private mixer: THREE.AnimationMixer | null = null;
  private torch: { g: THREE.Group; fire: Fire } | null = null;
  /** Oyuncu kontrolündeyken hız (yol takibi yerine). */
  drive: number | null = null;
  /** Yuvarlanma (0..1) ve havada olma. */
  roll = 0;
  airborne = false;
  /** Arazi yüksekliği (sur dışında yamaçlar). */
  ground: ((x: number, z: number) => number) | null = null;
  private sink = 0;
  /** Bir çekiç darbesi örse değdiğinde çağrılır. */
  onStrike: (() => void) | null = null;
  /** Ayak yere bastığında çağrılır; speed: o anki hız (m/sn). */
  onStep: ((speed: number) => void) | null = null;
  private stepSign = 0;

  constructor(readonly def: CharacterDef, public team: Team, variant = 0) {
    this.maxHp = this.hp = def.stats.hp;
    this.rig = buildModel(def.model, variant);
    this.root.add(this.rig.root);
    this.flashMats = this.rig.materials.filter((m) => m.emissive.getHex() === 0);

    this.hpCanvas.width = 128;
    this.hpCanvas.height = 14;
    this.hpTex = new THREE.CanvasTexture(this.hpCanvas);
    this.hpSprite = new THREE.Sprite(new THREE.SpriteMaterial({ map: this.hpTex, depthWrite: false, depthTest: false }));
    this.hpSprite.scale.set(1.1, 0.12, 1);
    this.hpSprite.position.y = this.rig.height + 0.45;
    this.hpSprite.visible = false;
    this.hpSprite.renderOrder = 10;
    this.root.add(this.hpSprite);
    this.drawHp();
  }

  get position(): THREE.Vector3 {
    return this.root.position;
  }

  get radius(): number {
    return 0.28 * (this.rig.height / 1.8) + 0.1;
  }

  get labelAnchor(): THREE.Vector3 {
    return this.root.position.clone().setY(this.root.position.y + this.rig.height + 0.35);
  }

  get isMoving(): boolean {
    return this.path.length > 0;
  }

  // --- Komutlar ---

  /** Her şeyi sıfırlar (bölüme atlarken). */
  reset(at: THREE.Vector3, yaw = 0): void {
    this.stop();
    this.alive = true;
    this.hp = this.maxHp;
    this.deathT = 0;
    this.cheer = this.raise = 0;
    this.hammering = false;
    this.speedMul = 1;
    this.attackT = 0;
    this.root.visible = true;
    this.root.position.copy(at);
    this.root.rotation.set(0, yaw, 0);
    this.desiredYaw = yaw;
    this.rig.root.rotation.set(0, 0, 0);
    this.rig.root.position.set(0, 0, 0);
    this.setHpVisible(false);
    this.drawHp();
    this.setBanner(false);
    this.setTorch(false);
    this.sink = 0;
    this.body?.reset();
  }

  followPath(points: THREE.Vector3[], onArrive?: () => void): void {
    this.path = points.map((p) => p.clone());
    this.onArrive = onArrive ?? null;
  }

  moveTo(point: THREE.Vector3, onArrive?: () => void): void {
    this.followPath([point], onArrive);
  }

  stop(): void {
    this.path = [];
    this.onArrive = null;
  }

  faceTowards(p: THREE.Vector3): void {
    this.desiredYaw = Math.atan2(p.x - this.position.x, p.z - this.position.z);
  }

  attack(): void {
    this.attackT = 1;
    this.body?.attack(this.armed, 1 / ATTACK_RATE, STRIKE_AT);
  }

  private get armed(): boolean {
    return this.def.model === 'kawa' || this.def.model === 'deriUstasi';
  }

  takeDamage(amount: number): void {
    if (!this.alive) return;
    this.hp = Math.max(0, this.hp - amount);
    this.hit = 1;
    this.drawHp();
    if (this.hp <= 0) this.die();
  }

  die(): void {
    this.alive = false;
    this.stop();
    this.hpSprite.visible = false;
  }

  setHpVisible(v: boolean): void {
    this.hpSprite.visible = v && this.alive;
  }

  setBanner(on: boolean): void {
    if (on && !this.banner) this.banner = buildBanner(this.rig);
    if (this.banner) this.banner.visible = on;
  }

  /** Sol elde meşale. */
  setTorch(on: boolean): void {
    if (on && !this.torch) {
      const g = new THREE.Group();
      g.position.set(0, -0.03, 0.03);
      const stick = new THREE.Mesh(new THREE.CylinderGeometry(0.02, 0.025, 0.7, 6), new THREE.MeshStandardMaterial({ color: 0x3a2414, roughness: 0.9 }));
      stick.position.y = 0.2;
      stick.castShadow = true;
      g.add(stick);
      const fire = new Fire(0.22, false, false);
      fire.group.position.y = 0.55;
      g.add(fire.group);
      this.rig.handL.add(g);
      this.torch = { g, fire };
    }
    if (this.torch) {
      this.torch.g.visible = on;
      this.torch.fire.setLit(on, true);
    }
  }

  /** Kendi .glb modelini yükle (Blender'dan). */
  /** .glb ile değiştirildi mi (yer tutucu model gizli kalır). */
  customModel = false;
  /** Rigged model that replaces the procedural one once the kits have loaded. */
  body: SkinnedBody | null = null;

  useSkinned(body: SkinnedBody): void {
    this.body = body;
    this.root.add(body.root);
    this.rig.root.visible = false;
    // The hammer, knife, torch and banner live in the procedural hand groups; carry them over, minus the box hands.
    for (const [hand, socket] of [
      [this.rig.handR, body.handR],
      [this.rig.handL, body.handL],
    ] as const) {
      hand.children.forEach((c) => {
        if ((c as THREE.Mesh).isMesh) c.visible = false;
      });
      hand.position.set(0, 0, 0);
      hand.rotation.set(0, 0, 0);
      socket.add(hand);
    }
    this.flashMats.push(...body.materials);
    body.reset();
  }

  useGLTF(model: THREE.Object3D, clips: THREE.AnimationClip[]): void {
    this.customModel = true;
    this.rig.root.visible = false;
    this.body?.root.removeFromParent();
    this.body = null;
    const box = new THREE.Box3().setFromObject(model);
    const size = box.getSize(new THREE.Vector3());
    model.scale.setScalar(size.y > 0 ? this.rig.height / size.y : 1);
    const b2 = new THREE.Box3().setFromObject(model);
    model.position.y -= b2.min.y;
    model.traverse((o) => {
      if ((o as THREE.Mesh).isMesh) o.castShadow = o.receiveShadow = true;
    });
    this.root.add(model);
    if (clips.length) {
      this.mixer = new THREE.AnimationMixer(model);
      this.mixer.clipAction(clips[0]).play();
    }
  }

  // --- Güncelleme ---

  update(dt: number): void {
    this.time += dt;
    const r = this.rig;
    if (this.hit > 0) {
      this.hit = Math.max(0, this.hit - dt * 4);
      for (const m of this.flashMats) m.emissive.setRGB(this.hit * 0.8, this.hit * 0.05, 0);
    }
    this.mixer?.update(dt);
    if (this.torch?.g.visible) this.torch.fire.update(dt);
    if (this.ground && this.drive === null) this.root.position.y = this.ground(this.position.x, this.position.z) - this.sink;

    if (!this.alive) {
      // Düşer, bekler, sonra toprağa gömülür
      this.deathT += dt;
      if (this.body) {
        this.body.die();
        this.body.update(dt, { speed: 0, torch: false, cheer: 0, raise: 0, roll: 0, airborne: false });
      } else {
        const f = Math.min(1, this.deathT * 1.6);
        const e = 1 - (1 - f) * (1 - f);
        r.root.rotation.x = -e * Math.PI * 0.5;
        r.root.position.y = e * 0.25;
      }
      if (this.deathT > 4) {
        this.sink += dt * 0.6;
        if (!this.ground) this.root.position.y = -this.sink;
        if (this.sink > 3) this.root.visible = false;
      }
      return;
    }

    if (this.drive !== null) {
      this.animate(dt, this.drive);
      return;
    }
    // Yol takibi
    this.prev.copy(this.position);
    if (this.path.length) {
      const target = this.path[0];
      const dx = target.x - this.position.x;
      const dz = target.z - this.position.z;
      const d = Math.hypot(dx, dz);
      if (d < 0.2) {
        this.path.shift();
        if (!this.path.length) {
          const cb = this.onArrive;
          this.onArrive = null;
          cb?.();
        }
      } else {
        const step = Math.min(d, this.def.stats.speed * this.speedMul * dt);
        this.position.x += (dx / d) * step;
        this.position.z += (dz / d) * step;
        this.desiredYaw = Math.atan2(dx, dz);
      }
    }
    const moved = this.prev.distanceTo(this.position) / Math.max(dt, 1e-4);
    this.animate(dt, moved);
  }

  /** Hareket hızına göre iskeleti canlandırır (gezme modu da doğrudan çağırır). */
  animate(dt: number, speed: number): void {
    const r = this.rig;
    this.root.rotation.y = lerpAngle(this.root.rotation.y, this.desiredYaw, 1 - Math.exp(-10 * dt));
    const target = Math.min(1.6, speed / 3);
    this.moveAmt += (target - this.moveAmt) * Math.min(1, dt * 8);
    const A = this.moveAmt;
    this.phase += dt * (4 + speed * 1.6) * (A > 0.05 ? 1 : 0);
    const s = Math.sin(this.phase);
    const c = Math.cos(this.phase);
    // Bacak fazı işaret değiştirdiğinde bir ayak yere basar (adımda iki kez)
    const sign = s >= 0 ? 1 : -1;
    if (sign !== this.stepSign) {
      if (this.stepSign !== 0 && A > 0.3 && !this.airborne && this.roll <= 0) this.onStep?.(speed);
      this.stepSign = sign;
    }
    const strike = this.advanceAttack(dt);
    if (this.body) {
      this.body.update(dt, { speed, torch: !!this.torch?.g.visible && !this.banner?.visible, cheer: this.cheer, raise: this.banner?.visible ? Math.max(0.6, this.raise) : this.raise, roll: this.roll, airborne: this.airborne });
      if (this.banner?.visible) this.body.upright(this.banner);
      this.waveBanner();
      return;
    }

    // Bacaklar
    r.legL.rotation.x = -s * 0.55 * A;
    r.legR.rotation.x = s * 0.55 * A;
    r.shinL.rotation.x = Math.max(0, s) * 1.0 * A + 0.02;
    r.shinR.rotation.x = Math.max(0, -s) * 1.0 * A + 0.02;
    r.hips.position.y = 0.98 + Math.abs(c) * 0.035 * A - 0.03 * Math.min(1, A);
    r.torso.rotation.x = 0.08 * Math.min(1.5, A);
    r.torso.rotation.y = s * 0.06 * A;

    // Nefes
    const breath = Math.sin(this.time * 1.8) * 0.012 * (1 - Math.min(1, A));
    r.torso.scale.set(1, 1 + breath, 1 + breath);

    // Kollar (yürürken sallanır)
    r.armL.rotation.x = s * 0.45 * A;
    r.armR.rotation.x = -s * 0.45 * A;
    r.foreL.rotation.x = -0.25 - Math.max(0, s) * 0.3 * A;
    r.foreR.rotation.x = -0.25 - Math.max(0, -s) * 0.3 * A;

    // Saldırı: çekici kaldır, indir
    if (strike >= 0) {
      const p = strike;
      let a: number;
      if (p < 0.5) a = THREE.MathUtils.lerp(-0.3, -2.7, (p / 0.5) ** 0.7);
      else if (p < 0.68) a = THREE.MathUtils.lerp(-2.7, -0.15, ((p - 0.5) / 0.18) ** 2);
      else a = THREE.MathUtils.lerp(-0.15, -0.3, (p - 0.68) / 0.32);
      r.armR.rotation.x = a;
      r.foreR.rotation.x = p < 0.5 ? -0.6 : -0.1;
      r.torso.rotation.x += p < 0.5 ? -0.08 : 0.12;
    }

    if (this.torch?.g.visible && !this.banner?.visible) {
      r.armL.rotation.x = -1.1 + Math.sin(this.time * 2) * 0.05;
      r.foreL.rotation.x = -0.5;
    }
    // Bayrak / el kaldırma
    if (this.raise > 0 || this.banner?.visible) {
      const k = this.banner?.visible ? Math.max(0.6, this.raise) : this.raise;
      r.armL.rotation.x = THREE.MathUtils.lerp(r.armL.rotation.x, -2.6 - Math.sin(this.time * 3) * 0.08, k);
      r.armL.rotation.z = THREE.MathUtils.lerp(-0.08, -0.25, k);
      r.foreL.rotation.x = THREE.MathUtils.lerp(r.foreL.rotation.x, -0.1, k);
    }
    // Sevinç (zıplama)
    if (this.cheer > 0) {
      r.root.position.y = Math.abs(Math.sin(this.time * 6 + this.phase)) * 0.22 * this.cheer;
      r.armR.rotation.x = THREE.MathUtils.lerp(r.armR.rotation.x, -2.8, this.cheer);
    } else r.root.position.y = 0;
    // Yuvarlanma ve zıplama
    r.root.rotation.x = this.alive ? this.roll * Math.PI * 2 : r.root.rotation.x;
    if (this.roll > 0) r.root.position.y = 0.45 * Math.sin(this.roll * Math.PI);
    if (this.airborne) {
      r.legL.rotation.x = -0.7;
      r.legR.rotation.x = 0.2;
      r.shinL.rotation.x = 1.1;
      r.shinR.rotation.x = 0.6;
    }

    // Sancak direği kol nasıl dönerse dönsün dik dursun
    if (this.banner?.visible) this.banner.rotation.x = -(r.armL.rotation.x + r.foreL.rotation.x) - r.torso.rotation.x;

    // Dehak'ın yılanları
    r.snakes.forEach((segs, si) => {
      const side = si === 0 ? -1 : 1;
      segs.forEach((m, i) => {
        const k = i / segs.length;
        m.position.set(
          side * (0.03 + i * 0.045) + Math.sin(this.time * 2.4 + i * 0.5 + si) * 0.03 * i * k,
          i * 0.055 - i * i * 0.0025 + Math.sin(this.time * 3 + i * 0.4) * 0.02 * k,
          Math.sin(this.time * 2.8 + i * 0.6 + si * 2) * 0.035 * i * k + i * 0.012,
        );
      });
    });
    if (r.tail) r.tail.rotation.y = Math.sin(this.time * 0.7) * 0.12;
    if (r.extras.posuTail) r.extras.posuTail.rotation.x = 0.25 + Math.sin(this.time * 2 + this.phase) * 0.08 + A * 0.3;

    this.waveBanner();
  }

  /** Advances the hammer rhythm and the current strike; returns its progress 0..1, or -1 when not striking. */
  private advanceAttack(dt: number): number {
    // Örse ritmik vuruş
    if (this.hammering && this.attackT <= 0) {
      this.hammerT += dt;
      if (this.hammerT > 1.05) {
        this.hammerT = 0;
        this.attack();
      }
    }
    if (this.attackT <= 0) return -1;
    const prevT = this.attackT;
    this.attackT = Math.max(0, this.attackT - dt * ATTACK_RATE);
    const p = 1 - this.attackT;
    if (1 - prevT < STRIKE_AT && p >= STRIKE_AT) this.onStrike?.();
    return p;
  }

  private waveBanner(): void {
    // Bayrağın dalgalanması
    if (this.banner?.visible) {
      const flag = this.banner.userData.flag as THREE.Mesh;
      const base = this.banner.userData.base as THREE.BufferAttribute;
      const p = flag.geometry.getAttribute('position') as THREE.BufferAttribute;
      for (let i = 0; i < p.count; i++) {
        const x = base.getX(i);
        p.setZ(i, Math.sin(x * 5 - this.time * 6) * 0.08 * x + Math.sin(x * 9 - this.time * 9) * 0.02 * x);
      }
      p.needsUpdate = true;
      flag.geometry.computeVertexNormals();
    }
  }

  private drawHp(): void {
    const ctx = this.hpCanvas.getContext('2d')!;
    ctx.clearRect(0, 0, 128, 14);
    ctx.fillStyle = 'rgba(0,0,0,0.65)';
    ctx.fillRect(0, 0, 128, 14);
    ctx.fillStyle = this.team === 'zulum' ? '#e5483b' : '#5cc36a';
    ctx.fillRect(2, 2, 124 * (this.hp / this.maxHp), 10);
    this.hpTex.needsUpdate = true;
  }
}
