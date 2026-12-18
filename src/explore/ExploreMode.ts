import * as THREE from 'three';
import type { AudioSys } from '../audio/Audio';
import type { Cast } from '../characters/Cast';
import { LANDMARKS, landmark, type Landmark } from '../story/landmarks';
import { MISSIONS } from '../story/missions';
import { damp } from '../util';
import { DICLE_POINTS, ICKALE_POLY, OUTER_WALL, P, ROADS } from '../world/layout';
import { heightAt, WATER_Y } from '../world/Nature';
import type { World } from '../world/World';

const $ = (id: string) => document.getElementById(id)!;

/**
 * Üçüncü şahıs gezme modu: Kawa'yı yönet, Sur İçi'ni dolaş, görevleri tamamla.
 */
export class ExploreMode {
  active = false;
  readonly keys = { w: false, a: false, s: false, d: false, shift: false };
  private readonly pos = new THREE.Vector3();
  private vy = 0;
  private yaw = 0;
  private rollT = 0;
  private readonly rollDir = new THREE.Vector3();
  private readonly cam = { az: 0, el: 0.32, dist: 7.5 };
  private readonly camPos = new THREE.Vector3();
  readonly focus = new THREE.Vector3();
  private missionIdx = 0;
  private manual: string | null = null;
  private lastPlace: string | null = null;
  private mapOpen = false;
  private toastTimer = 0;
  private readonly beacon = new THREE.Group();
  private readonly ticks: { el: HTMLDivElement; deg: number }[] = [];
  private t = 0;
  onMissionDone: (index: number) => void = () => {};

  constructor(
    private readonly world: World,
    private readonly cast: Cast,
    private readonly camera: THREE.PerspectiveCamera,
    private readonly audio: AudioSys,
  ) {
    // Hedef işareti: altın ışık sütunu + yerde halka
    const pillar = new THREE.Mesh(
      new THREE.CylinderGeometry(0.5, 1, 26, 20, 1, true),
      new THREE.MeshBasicMaterial({ color: 0xffd06b, transparent: true, opacity: 0.22, side: THREE.DoubleSide, depthWrite: false, blending: THREE.AdditiveBlending }),
    );
    pillar.position.y = 13;
    const ring = new THREE.Mesh(
      new THREE.RingGeometry(1.2, 1.7, 40).rotateX(-Math.PI / 2),
      new THREE.MeshBasicMaterial({ color: 0xffd87c, transparent: true, opacity: 0.8, side: THREE.DoubleSide, depthWrite: false }),
    );
    ring.position.y = 0.15;
    this.beacon.add(pillar, ring);
    this.beacon.visible = false;
    world.root.add(this.beacon);

    for (const [deg, label] of [[0, 'K'], [45, 'KD'], [90, 'D'], [135, 'GD'], [180, 'G'], [225, 'GB'], [270, 'B'], [315, 'KB']] as const) {
      const el = document.createElement('div');
      el.className = 'tick';
      el.textContent = label;
      $('compass-track').appendChild(el);
      this.ticks.push({ el, deg });
    }
    $('minimap-canvas').addEventListener('click', () => this.setMap(!this.mapOpen));
    $('btn-map-close').addEventListener('click', () => this.setMap(false));
    document.querySelectorAll<HTMLButtonElement>('#dpad button').forEach((b) => {
      const k = b.dataset.k as 'w' | 'a' | 's' | 'd';
      b.addEventListener('pointerdown', (e) => {
        e.preventDefault();
        this.keys[k] = true;
      });
      for (const ev of ['pointerup', 'pointerleave', 'pointercancel']) b.addEventListener(ev, () => (this.keys[k] = false));
    });
  }

  get target(): Landmark {
    if (this.manual) return landmark(this.manual);
    return landmark(MISSIONS[Math.min(this.missionIdx, MISSIONS.length - 1)].landmarkId);
  }

  enter(): void {
    this.active = true;
    this.releaseAll();
    document.body.classList.add('explore');
    const k = this.cast.kawa;
    k.reset(new THREE.Vector3(P.demirhane.x, 0, P.demirhane.z + 9), Math.PI);
    k.drive = 0;
    this.pos.copy(k.position);
    this.yaw = Math.PI;
    this.cam.az = 0;
    this.camPos.copy(this.pos).add(new THREE.Vector3(0, 3, 8));
    this.beacon.visible = true;
    this.updateMissionText();
    this.audio.chime(392, 0.06);
  }

  exit(): void {
    this.active = false;
    this.releaseAll();
    document.body.classList.remove('explore');
    this.cast.kawa.drive = null;
    this.cast.kawa.roll = 0;
    this.cast.kawa.airborne = false;
    this.beacon.visible = false;
    this.setMap(false);
    $('toast').classList.remove('show');
  }

  drag(dx: number, dy: number): void {
    this.cam.az -= dx * 0.006;
    this.cam.el = THREE.MathUtils.clamp(this.cam.el + dy * 0.004, -0.15, 1.3);
  }

  zoom(d: number): void {
    this.cam.dist = THREE.MathUtils.clamp(this.cam.dist * (1 + d * 0.001), 2.5, 40);
  }

  /** Basılı tüm tuşları bırakır (odak kaybı, mod/harita değişimi). */
  releaseAll(): void {
    this.keys.w = this.keys.a = this.keys.s = this.keys.d = this.keys.shift = false;
  }

  /**
   * Tuşlar fiziksel konumlarıyla (e.code) okunur: klavye düzeni (Türkçe Q/F),
   * Caps Lock ya da Shift harfi değiştirse bile bırakma doğru eşleşir.
   * Bırakma olayı her durumda işlenir; böylece tuş takılı kalmaz.
   */
  key(e: KeyboardEvent, down: boolean): void {
    const c = e.code;
    if (c === 'KeyW' || c === 'ArrowUp') this.keys.w = down;
    if (c === 'KeyS' || c === 'ArrowDown') this.keys.s = down;
    if (c === 'KeyA' || c === 'ArrowLeft') this.keys.a = down;
    if (c === 'KeyD' || c === 'ArrowRight') this.keys.d = down;
    if (c === 'ShiftLeft' || c === 'ShiftRight') this.keys.shift = down;
    if (!down || e.repeat) return;
    if (c === 'KeyM') return this.setMap(!this.mapOpen);
    if (this.mapOpen) return;
    if (e.code === 'Space') {
      e.preventDefault();
      if (!this.cast.kawa.airborne) {
        this.vy = 6.8;
        this.cast.kawa.airborne = true;
      }
    }
    if (c === 'KeyQ' && this.rollT <= 0 && !this.cast.kawa.airborne) {
      this.rollT = 0.6;
      this.rollDir.set(Math.sin(this.yaw), 0, Math.cos(this.yaw));
    }
    if (c === 'KeyE') this.interact();
  }

  update(dt: number): void {
    if (!this.active) return;
    this.t += dt;
    const k = this.cast.kawa;
    let speed = 0;
    const prev = this.pos.clone();
    if (!this.mapOpen) {
      if (this.rollT > 0) {
        this.rollT = Math.max(0, this.rollT - dt);
        this.pos.addScaledVector(this.rollDir, 9 * dt);
        speed = 4;
      } else {
        const ix = (this.keys.d ? 1 : 0) - (this.keys.a ? 1 : 0);
        const iz = (this.keys.s ? 1 : 0) - (this.keys.w ? 1 : 0);
        if (ix || iz) {
          const fwd = new THREE.Vector3(-Math.sin(this.cam.az), 0, -Math.cos(this.cam.az));
          const right = new THREE.Vector3(Math.cos(this.cam.az), 0, -Math.sin(this.cam.az));
          const dir = fwd.multiplyScalar(-iz).addScaledVector(right, ix).normalize();
          speed = this.keys.shift ? 8.5 : 4.2;
          this.pos.addScaledVector(dir, speed * dt);
          this.yaw = Math.atan2(dir.x, dir.z);
        }
      }
    }
    // Çarpışma, sınır, nehir
    this.world.colliders.resolve(this.pos, 0.4);
    if (heightAt(this.pos.x, this.pos.z) < WATER_Y - 0.4) this.pos.copy(prev);
    this.pos.x = THREE.MathUtils.clamp(this.pos.x, -2400, 2400);
    this.pos.z = THREE.MathUtils.clamp(this.pos.z, -2400, 2400);
    // Yerçekimi
    const ground = heightAt(this.pos.x, this.pos.z);
    if (k.airborne) {
      this.pos.y += this.vy * dt;
      this.vy -= 18 * dt;
      if (this.pos.y <= ground) {
        this.pos.y = ground;
        k.airborne = false;
      }
    } else this.pos.y = THREE.MathUtils.lerp(this.pos.y, ground, damp(20, dt));

    k.position.copy(this.pos);
    k.desiredYaw = this.yaw;
    k.drive = speed;
    k.roll = this.rollT > 0 ? 1 - this.rollT / 0.6 : 0;

    // Kamera
    this.focus.copy(this.pos).add(new THREE.Vector3(0, 1.6, 0));
    const off = new THREE.Vector3(Math.sin(this.cam.az) * Math.cos(this.cam.el), Math.sin(this.cam.el), Math.cos(this.cam.az) * Math.cos(this.cam.el)).multiplyScalar(this.cam.dist);
    // Kamera duvara/binaya girmesin: karakterden geriye doğru ilk engelde dur
    const dir = off.clone().normalize();
    let dist = this.cam.dist;
    for (let k = 1; k <= this.cam.dist; k += 0.5) {
      const q = this.focus.clone().addScaledVector(dir, k);
      if (q.y < 14 && this.world.colliders.blocked(q.x, q.z, 0.3)) {
        dist = Math.max(1.2, k - 0.6);
        break;
      }
    }
    const goal = this.focus.clone().addScaledVector(dir, dist);
    goal.y = Math.max(goal.y, heightAt(goal.x, goal.z) + 0.6);
    this.camPos.lerp(goal, damp(12, dt));
    this.camera.position.copy(this.camPos);
    this.camera.lookAt(this.focus);

    // Hedef işareti
    const tgt = this.target;
    this.beacon.position.set(tgt.pos.x, heightAt(tgt.pos.x, tgt.pos.z), tgt.pos.z);
    this.beacon.children[1].scale.setScalar(1 + Math.sin(this.t * 4) * 0.15);
    // Yaklaştıkça ışık sütunu solar (kamerayı kaplamasın)
    const bd = Math.hypot(tgt.pos.x - this.pos.x, tgt.pos.z - this.pos.z);
    ((this.beacon.children[0] as THREE.Mesh).material as THREE.MeshBasicMaterial).opacity = 0.22 * THREE.MathUtils.clamp((bd - 8) / 30, 0, 1);

    // Bulunulan yer
    const near = LANDMARKS.find((l) => Math.hypot(this.pos.x - l.pos.x, this.pos.z - l.pos.z) < l.r);
    if (near && near.id !== this.lastPlace) this.toast(`📍 ${near.name}`, near.desc);
    this.lastPlace = near?.id ?? null;
    $('minimap-place').textContent = near ? near.name.split('·')[0].trim() : `Amed (${Math.round(this.pos.x)}, ${Math.round(this.pos.z)})`;

    this.toastTimer -= dt;
    if (this.toastTimer <= 0) $('toast').classList.remove('show');
    this.updateHud();
  }

  // --- Görevler ---

  private interact(): void {
    const hit = LANDMARKS.find((l) => Math.hypot(this.pos.x - l.pos.x, this.pos.z - l.pos.z) < l.r + 3);
    if (!hit) return;
    const m = MISSIONS[this.missionIdx];
    if (m && hit.id === m.landmarkId) {
      this.toast('✓ Görev tamamlandı', m.doneMsg);
      this.onMissionDone(this.missionIdx);
      this.missionIdx++;
      this.manual = null;
      this.updateMissionText();
      this.audio.chime(523, 0.1);
    } else {
      this.toast(`📍 ${hit.name}`, hit.desc);
      this.audio.chime(392, 0.05);
    }
  }

  private updateMissionText(): void {
    $('mission-text').textContent = this.manual
      ? `Hedef: ${landmark(this.manual).name}`
      : this.missionIdx < MISSIONS.length
        ? MISSIONS[this.missionIdx].title
        : 'Serbest keşif · Bütün görevler tamamlandı!';
  }

  private toast(title: string, desc: string): void {
    $('toast-title').textContent = title;
    $('toast-desc').textContent = desc;
    $('toast').classList.add('show');
    this.toastTimer = 4.5;
  }

  // --- Harita ve pusula ---

  setMap(open: boolean): void {
    this.mapOpen = open && this.active;
    this.releaseAll();
    $('map-modal').classList.toggle('active', this.mapOpen);
    if (!this.mapOpen) return;
    const list = $('map-list');
    list.innerHTML = '';
    for (const l of LANDMARKS) {
      const b = document.createElement('button');
      b.className = `lm${l.id === this.target.id ? ' target' : ''}`;
      b.type = 'button';
      b.innerHTML = `<span>${l.name}</span><span>Işınlan →</span>`;
      b.addEventListener('click', () => {
        this.manual = l.id;
        const a = Math.atan2(-l.pos.z, -l.pos.x);
        const d = Math.min(l.r * 0.7, 12);
        this.pos.set(l.pos.x + Math.cos(a) * d, heightAt(l.pos.x, l.pos.z), l.pos.z + Math.sin(a) * d);
        this.world.colliders.resolve(this.pos, 0.6);
        this.updateMissionText();
        this.toast(`📍 ${l.name}`, l.desc);
        this.setMap(false);
      });
      list.appendChild(b);
    }
    this.drawMap($('map-canvas') as HTMLCanvasElement, 360);
  }

  private updateHud(): void {
    const fwdDeg = (((-this.cam.az * 180) / Math.PI) % 360 + 360) % 360;
    const diff = (a: number, b: number) => ((a - b + 540) % 360) - 180;
    for (const { el, deg } of this.ticks) {
      const d = diff(deg, fwdDeg);
      el.style.opacity = Math.abs(d) > 85 ? '0' : String(1 - Math.abs(d) / 95);
      el.style.left = `${50 + (d / 85) * 48}%`;
    }
    const tgt = this.target;
    const dx = tgt.pos.x - this.pos.x;
    const dz = tgt.pos.z - this.pos.z;
    const dist = Math.hypot(dx, dz);
    const wp = diff((((Math.atan2(dx, -dz) * 180) / Math.PI) % 360 + 360) % 360, fwdDeg);
    $('compass-wp').style.left = `${THREE.MathUtils.clamp(50 + (wp / 85) * 48, 4, 96)}%`;
    const dirLabel = Math.abs(wp) < 25 ? 'Düz ileride' : wp > 0 ? 'Sağda' : 'Solda';
    $('minimap-dist').textContent = dist < tgt.r ? 'Hedefe vardın · [E] etkileşim' : `${dirLabel} · ${Math.round(dist)} m`;
    this.drawMap($('minimap-canvas') as HTMLCanvasElement, 120, true);
  }

  private drawMap(c: HTMLCanvasElement, zoom: number, follow = false): void {
    const ctx = c.getContext('2d')!;
    const w = c.width;
    const cx = follow ? this.pos.x : 80;
    const cz = follow ? this.pos.z : 60;
    const s = w / 2 / zoom;
    const X = (x: number) => w / 2 + (x - cx) * s;
    const Y = (z: number) => w / 2 + (z - cz) * s;
    ctx.fillStyle = '#2a2a1c';
    ctx.fillRect(0, 0, w, w);
    // Hevsel ve Dicle
    ctx.strokeStyle = 'rgba(70,110,50,0.8)';
    ctx.lineWidth = 220 * s;
    ctx.beginPath();
    DICLE_POINTS.forEach((p, i) => (i ? ctx.lineTo(X(p.x - 60), Y(p.z)) : ctx.moveTo(X(p.x - 60), Y(p.z))));
    ctx.stroke();
    ctx.strokeStyle = '#2f6f9a';
    ctx.lineWidth = Math.max(3, 44 * s);
    ctx.beginPath();
    DICLE_POINTS.forEach((p, i) => (i ? ctx.lineTo(X(p.x), Y(p.z)) : ctx.moveTo(X(p.x), Y(p.z))));
    ctx.stroke();
    // Sur İçi
    ctx.fillStyle = '#3d342b';
    ctx.strokeStyle = '#111';
    ctx.lineWidth = Math.max(2, 3 * s);
    ctx.beginPath();
    OUTER_WALL.forEach(([x, z], i) => (i ? ctx.lineTo(X(x), Y(z)) : ctx.moveTo(X(x), Y(z))));
    ctx.closePath();
    ctx.fill();
    ctx.stroke();
    ctx.fillStyle = '#4a4a32';
    ctx.beginPath();
    ICKALE_POLY.forEach(([x, z], i) => (i ? ctx.lineTo(X(x), Y(z)) : ctx.moveTo(X(x), Y(z))));
    ctx.closePath();
    ctx.fill();
    ctx.strokeStyle = '#9c8a6c';
    for (const r of ROADS) {
      ctx.lineWidth = Math.max(1.5, r.width * s);
      ctx.beginPath();
      ctx.moveTo(X(r.from.x), Y(r.from.z));
      ctx.lineTo(X(r.to.x), Y(r.to.z));
      ctx.stroke();
    }
    // Yerler
    const tgt = this.target;
    for (const l of LANDMARKS) {
      const isT = l.id === tgt.id;
      ctx.fillStyle = isT ? '#ffd06b' : '#c8b08a';
      ctx.beginPath();
      ctx.arc(X(l.pos.x), Y(l.pos.z), isT ? 5 : 3, 0, Math.PI * 2);
      ctx.fill();
      if (isT) {
        ctx.strokeStyle = 'rgba(255,208,107,0.6)';
        ctx.lineWidth = 2;
        ctx.beginPath();
        ctx.arc(X(l.pos.x), Y(l.pos.z), 9 + Math.sin(this.t * 6) * 2, 0, Math.PI * 2);
        ctx.stroke();
      }
      if (!follow) {
        ctx.fillStyle = isT ? '#ffe8b3' : 'rgba(240,228,210,0.85)';
        ctx.font = 'bold 11px sans-serif';
        ctx.fillText(l.name.split('·')[0].trim(), X(l.pos.x) + 7, Y(l.pos.z) + 4);
      }
    }
    // Oyuncu oku
    ctx.save();
    ctx.translate(X(this.pos.x), Y(this.pos.z));
    ctx.rotate(-this.yaw + Math.PI);
    ctx.fillStyle = '#fff5df';
    ctx.strokeStyle = '#e86b25';
    ctx.lineWidth = 1.6;
    ctx.beginPath();
    ctx.moveTo(0, -8);
    ctx.lineTo(5, 6);
    ctx.lineTo(0, 3);
    ctx.lineTo(-5, 6);
    ctx.closePath();
    ctx.fill();
    ctx.stroke();
    ctx.restore();
  }
}
