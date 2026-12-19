import * as THREE from 'three';
import { GLTFLoader } from 'three/addons/loaders/GLTFLoader.js';
import { MeshoptDecoder } from 'three/addons/libs/meshopt_decoder.module.js';
import { clone as cloneSkinned } from 'three/addons/utils/SkeletonUtils.js';
import { posu, posuMaterial, type PosuKind } from './models';

/** Rigged CC0 character kits (see public/models/SOURCES.md). */
export type Kit = 'man_peasant' | 'man_ranger' | 'woman_peasant';

/** Meshes a look can switch on; every other mesh in the kit is always shown. */
const OPTIONAL = ['Hair_SimpleParted', 'Hair_Buzzed', 'Hair_Beard', 'Hair_Long', 'Hair_Buns', 'Hood'];

export interface Look {
  kit: Kit;
  /** Peasant colourway: 1 is the kit's own atlas, 2 and 3 are swapped in. */
  cloth?: 1 | 2 | 3;
  wear: string[];
  height: number;
  /** The kit's hair texture is grey and meant to be tinted. */
  hair: number;
  posu?: PosuKind;
}

export interface KitAssets {
  scene: THREE.Object3D;
  clips: Map<string, THREE.AnimationClip>;
  cloth: Map<number, THREE.Texture>;
}

const STRIKES = ['Sword_Attack', 'Punch_Cross'];
const UPPER = /spine|neck|Head|clavicle|upperarm|lowerarm|hand|thumb|index|middle|ring|pinky/;

/** Strike clips only drive the upper body, so a character can swing while walking. */
function upperBody(clip: THREE.AnimationClip): THREE.AnimationClip {
  return new THREE.AnimationClip(`${clip.name}_upper`, clip.duration, clip.tracks.filter((t) => UPPER.test(t.name.split('.')[0])));
}

export async function loadKits(base = import.meta.env.BASE_URL): Promise<KitAssets> {
  const loader = new GLTFLoader().setMeshoptDecoder(MeshoptDecoder);
  const texLoader = new THREE.TextureLoader();
  const tex = (n: number) =>
    texLoader.loadAsync(`${base}models/peasant_${n}.webp`).then((t) => {
      // glTF textures are not flipped; the swapped atlas must match them.
      t.flipY = false;
      t.colorSpace = THREE.SRGBColorSpace;
      return [n, t] as const;
    });
  const [chars, anims, ...cloth] = await Promise.all([loader.loadAsync(`${base}models/characters.glb`), loader.loadAsync(`${base}models/animations.glb`), tex(2), tex(3)]);
  const clips = new Map(anims.animations.map((c) => [c.name, c]));
  for (const name of STRIKES) clips.set(`${name}_upper`, upperBody(clips.get(name)!));
  return { scene: chars.scene, clips, cloth: new Map(cloth) };
}

type Base = 'Idle_Loop' | 'Walk_Loop' | 'Jog_Fwd_Loop' | 'Sprint_Loop' | 'Idle_Torch_Loop' | 'Dance_Loop' | 'Jump_Loop' | 'Roll' | 'Death01';

/** Ground speed of each locomotion clip (m/s, from the library's root-motion edition), so feet do not slide when scaled. */
const GAIT: [Base, number][] = [
  ['Walk_Loop', 0.98],
  ['Jog_Fwd_Loop', 5.4],
  ['Sprint_Loop', 8.2],
];

export interface BodyState {
  speed: number;
  torch: boolean;
  cheer: number;
  raise: number;
  roll: number;
  airborne: boolean;
}

const _q = new THREE.Quaternion();
const _q2 = new THREE.Quaternion();
const _a = new THREE.Vector3();
const _b = new THREE.Vector3();

/**
 * A skinned character driven by the shared animation library. Exposes hand
 * sockets oriented like the procedural rig's hands in the idle pose, so the
 * existing hammer, torch and banner attach without new offsets.
 */
export class SkinnedBody {
  readonly root = new THREE.Group();
  readonly handR: THREE.Group;
  readonly handL: THREE.Group;
  readonly head: THREE.Group;
  readonly materials: THREE.MeshStandardMaterial[] = [];
  private readonly mixer: THREE.AnimationMixer;
  private readonly actions = new Map<string, THREE.AnimationAction>();
  private readonly bones: Record<string, THREE.Bone> = {};
  private base: THREE.AnimationAction | null = null;
  private strike: THREE.AnimationAction | null = null;
  private dead = false;

  constructor(kits: KitAssets, look: Look) {
    const model = cloneSkinned(kits.scene.getObjectByName(look.kit)!);
    const animated = new Set([...kits.clips.values()].flatMap((c) => c.tracks.map((t) => t.name.split('.')[0])));
    model.traverse((o) => {
      const b = o as THREE.Bone;
      if (b.isBone) {
        // The kits share one file, so GLTFLoader suffixes repeated node names ("hand_r_1", "Skin_1").
        const plain = b.name.replace(/_\d+$/, '');
        if (!animated.has(b.name) && animated.has(plain)) b.name = plain;
        this.bones[b.name] = b;
      }
      const m = o as THREE.SkinnedMesh;
      if (!m.isSkinnedMesh) return;
      const plain = m.name.replace(/_\d+$/, '');
      if (plain === 'Skin' || OPTIONAL.includes(plain)) m.name = plain;
      if (OPTIONAL.includes(m.name)) m.visible = look.wear.includes(m.name);
      m.castShadow = m.receiveShadow = true;
      // Skinned bounds follow the bind pose, not the animation; culling would clip limbs at screen edges.
      m.frustumCulled = false;
      const mat = (m.material as THREE.MeshStandardMaterial).clone();
      if (look.cloth && look.cloth > 1 && mat.name === 'MI_Peasant') mat.map = kits.cloth.get(look.cloth)!;
      if (mat.name.startsWith('MI_Hair')) mat.color.setHex(look.hair);
      m.material = mat;
      this.materials.push(mat);
    });
    this.root.add(model);
    this.mixer = new THREE.AnimationMixer(model);
    for (const [name, clip] of kits.clips) this.actions.set(name, this.mixer.clipAction(clip));
    for (const name of STRIKES) this.actions.get(`${name}_upper`)!.setLoop(THREE.LoopOnce, 1);
    for (const name of ['Death01', 'Roll']) {
      const a = this.actions.get(name)!;
      a.setLoop(THREE.LoopOnce, 1);
      a.clampWhenFinished = true;
    }

    // Measure in the idle pose: the bind pose is a T-pose, which would orient the sockets sideways.
    this.setBase('Idle_Loop', 0);
    this.mixer.update(0);
    this.root.updateMatrixWorld(true);
    // Scale by the crown, not the bounding box: hidden hairstyles and the hood would count towards it.
    model.scale.setScalar((look.height - HAIR) / this.crown().y);
    this.root.updateMatrixWorld(true);
    this.handR = this.socket('hand_r', this.palm('r'));
    this.handL = this.socket('hand_l', this.palm('l'));
    this.head = this.socket('Head', this.bones.Head.getWorldPosition(new THREE.Vector3()));
    if (look.posu) {
      const m = posuMaterial(look.posu);
      this.materials.push(m);
      const g = new THREE.Group();
      // The procedural puşi is laid out from a head origin 0.278 m below the crown.
      g.position.copy(this.head.worldToLocal(this.crown())).add(_a.set(0, -0.278, -0.005));
      this.head.add(g);
      posu(m, g);
    }
  }

  /** Top of the skull, posed and in world space. */
  private crown(): THREE.Vector3 {
    const skin = this.root.getObjectByName('Skin') as THREE.SkinnedMesh;
    const pos = skin.geometry.getAttribute('position');
    let top = 0;
    for (let i = 1; i < pos.count; i++) if (pos.getY(i) > pos.getY(top)) top = i;
    skin.updateMatrixWorld(true);
    return skin.localToWorld(skin.applyBoneTransform(top, new THREE.Vector3().fromBufferAttribute(pos, top)));
  }

  private palm(side: 'l' | 'r'): THREE.Vector3 {
    return this.bones[`hand_${side}`].getWorldPosition(_a).lerp(this.bones[`middle_01_${side}`].getWorldPosition(_b), 0.6).clone();
  }

  private socket(bone: string, at: THREE.Vector3): THREE.Group {
    const b = this.bones[bone];
    const s = new THREE.Group();
    b.add(s);
    s.position.copy(at).applyMatrix4(b.matrixWorld.clone().invert());
    s.quaternion.copy(b.getWorldQuaternion(_q).invert()).multiply(this.root.getWorldQuaternion(_q2));
    const bs = b.getWorldScale(_a);
    const rs = this.root.getWorldScale(_b);
    s.scale.set(rs.x / bs.x, rs.y / bs.y, rs.z / bs.z);
    return s;
  }

  private setBase(name: Base, fade = 0.25, timeScale = 1): void {
    const next = this.actions.get(name)!;
    next.timeScale = timeScale;
    if (this.base === next) return;
    next.reset().play();
    if (this.base && fade > 0) this.base.crossFadeTo(next, fade, false);
    else this.base?.stop();
    this.base = next;
  }

  /** Plays one strike; duration is how long the actor's attack lasts, impact the fraction where it lands. */
  attack(armed: boolean, duration: number, impact: number): void {
    if (this.dead) return;
    const a = this.actions.get(armed ? 'Sword_Attack_upper' : 'Punch_Cross_upper')!;
    const clipImpact = armed ? SWORD_IMPACT : PUNCH_IMPACT;
    a.timeScale = (clipImpact * a.getClip().duration) / (impact * duration);
    a.reset().fadeIn(0.06).play();
    this.strike = a;
  }

  die(): void {
    if (this.dead) return;
    this.dead = true;
    this.strike?.fadeOut(0.1);
    this.setBase('Death01', 0.15);
  }

  reset(): void {
    this.dead = false;
    this.mixer.stopAllAction();
    this.base = this.strike = null;
    this.setBase('Idle_Loop', 0);
  }

  update(dt: number, s: BodyState): void {
    if (!this.root.visible) return;
    if (!this.dead) this.pickBase(s);
    if (this.strike && !this.strike.isRunning()) {
      this.strike.fadeOut(0.15);
      this.strike = null;
    }
    this.mixer.update(dt);
    if (this.dead) return;
    // Layered over the clips: an arm held up for the banner or a raised fist, the torch held forward.
    const up = Math.max(s.raise, 0);
    if (up > 0) {
      this.aim('upperarm_l', 'lowerarm_l', _a.set(-0.25, 1, 0.15), up);
      this.aim('lowerarm_l', 'hand_l', _a.set(-0.1, 1, 0.1), up);
    } else if (s.torch && s.speed > 0.25) {
      this.aim('upperarm_l', 'lowerarm_l', _a.set(-0.1, -0.45, 0.9), 1);
      this.aim('lowerarm_l', 'hand_l', _a.set(0, 0.2, 1), 1);
    }
  }

  private pickBase(s: BodyState): void {
    if (s.roll > 0) {
      const r = this.actions.get('Roll')!;
      if (this.base !== r) this.setBase('Roll', 0.08);
      r.time = s.roll * r.getClip().duration;
      r.timeScale = 0;
      return;
    }
    if (s.airborne) return this.setBase('Jump_Loop', 0.12);
    if (s.cheer > 0.3) return this.setBase('Dance_Loop', 0.3);
    if (s.speed < 0.25) return this.setBase(s.torch ? 'Idle_Torch_Loop' : 'Idle_Loop', 0.3);
    // Switch gaits at the geometric midpoint, where both clips need the same relative speed-up.
    const [name, natural] = GAIT.find(([, v], i) => i === GAIT.length - 1 || s.speed < Math.sqrt(v * GAIT[i + 1][1]))!;
    this.setBase(name, 0.25, THREE.MathUtils.clamp(s.speed / natural, 0.6, 1.5));
  }

  /** Turns a bone so it points from itself toward its child along dir (actor space), blended by k. */
  private aim(bone: string, child: string, dir: THREE.Vector3, k: number): void {
    const b = this.bones[bone];
    const from = this.bones[child].getWorldPosition(new THREE.Vector3()).sub(b.getWorldPosition(new THREE.Vector3())).normalize();
    const to = dir.clone().applyQuaternion(this.root.getWorldQuaternion(_q)).normalize();
    const delta = new THREE.Quaternion().setFromUnitVectors(from, to);
    const parent = b.parent!.getWorldQuaternion(new THREE.Quaternion());
    const world = b.getWorldQuaternion(new THREE.Quaternion()).premultiply(delta);
    const local = parent.invert().multiply(world);
    b.quaternion.slerp(local, k);
    b.updateMatrixWorld(true);
  }

  /** Holds an attachment upright in actor space whatever the hand does (banner pole). */
  upright(o: THREE.Object3D): void {
    o.quaternion.copy(o.parent!.getWorldQuaternion(_q).invert()).multiply(this.root.getWorldQuaternion(_q2));
  }
}

/** Hair and headwear above the crown that a character's stated height includes. */
const HAIR = 0.03;

/** Fraction of each strike clip where the blow lands: the swing's lowest point, the punch's full reach. */
const SWORD_IMPACT = 0.32;
const PUNCH_IMPACT = 0.28;
