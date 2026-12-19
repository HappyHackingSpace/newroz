import * as THREE from 'three';
import type { ModelKind } from '../story/characters';
import * as T from '../world/textures';

/**
 * Karakterlerin prosedürel 3D modelleri. Eklemli iskelet (kalça, diz, omuz, dirsek)
 * sayesinde yürür, koşar, çekiç vurur. Gerçek modeller geldiğinde (.glb) Kawa'nın
 * yerine yüklenebilir (sağ üstteki ".GLB Test" düğmesi).
 */
export interface Rig {
  root: THREE.Group;
  /** Kalça pivotu; tüm üst gövde buna bağlı. */
  hips: THREE.Group;
  torso: THREE.Group;
  head: THREE.Group;
  legL: THREE.Group;
  legR: THREE.Group;
  shinL: THREE.Group;
  shinR: THREE.Group;
  armL: THREE.Group;
  armR: THREE.Group;
  foreL: THREE.Group;
  foreR: THREE.Group;
  /** Sağ el; silah buraya takılır. */
  handR: THREE.Group;
  handL: THREE.Group;
  height: number;
  materials: THREE.MeshStandardMaterial[];
  extras: Record<string, THREE.Object3D>;
  snakes: THREE.Mesh[][];
  tail: THREE.Mesh | null;
}

interface Outfit {
  skin: number;
  shirt: THREE.MeshStandardMaterial;
  pants: THREE.MeshStandardMaterial;
  vest?: THREE.MeshStandardMaterial;
  sash?: THREE.MeshStandardMaterial;
  boots: number;
  hair: number;
  beard?: 'sakal' | 'biyik' | 'yok';
  headwear?: 'posu' | 'tac' | 'yok' | 'basortusu';
  headMat?: THREE.MeshStandardMaterial;
  dress?: THREE.MeshStandardMaterial;
  height?: number;
  build?: number;
}

const texCache: Record<string, THREE.Texture> = {};
const tex = (key: string, make: () => THREE.Texture) => (texCache[key] ??= make());

function mat(rig: { materials: THREE.MeshStandardMaterial[] }, p: THREE.MeshStandardMaterialParameters): THREE.MeshStandardMaterial {
  const m = new THREE.MeshStandardMaterial({ roughness: 0.85, ...p });
  rig.materials.push(m);
  return m;
}

function mesh(geo: THREE.BufferGeometry, m: THREE.Material, parent: THREE.Object3D, pos?: [number, number, number], scale?: [number, number, number]): THREE.Mesh {
  const o = new THREE.Mesh(geo, m);
  o.castShadow = true;
  o.receiveShadow = true;
  if (pos) o.position.set(...pos);
  if (scale) o.scale.set(...scale);
  parent.add(o);
  return o;
}

/** Bir dönüş yüzeyi (gövde, şalvar paçası) profilinden geometri. */
function lathe(profile: [number, number][], segments = 20): THREE.LatheGeometry {
  return new THREE.LatheGeometry(profile.map(([r, y]) => new THREE.Vector2(r, y)), segments);
}

function group(parent: THREE.Object3D, x = 0, y = 0, z = 0): THREE.Group {
  const g = new THREE.Group();
  g.position.set(x, y, z);
  parent.add(g);
  return g;
}

/** Ortak insan iskeleti ve kıyafeti. Boy ~1.8 birim; height ile ölçeklenir. */
export function buildHuman(o: Outfit): Rig {
  const H = o.height ?? 1.8;
  const B = o.build ?? 1;
  const root = new THREE.Group();
  const rig = { materials: [] as THREE.MeshStandardMaterial[] };
  const skin = mat(rig, { color: o.skin, roughness: 0.62 });
  const boot = mat(rig, { color: o.boots, roughness: 0.7 });
  const hair = mat(rig, { color: o.hair, roughness: 0.9 });
  rig.materials.push(o.shirt, o.pants);
  if (o.vest) rig.materials.push(o.vest);
  if (o.sash) rig.materials.push(o.sash);

  const s = H / 1.8;
  const body = group(root);
  body.scale.setScalar(s);
  const hips = group(body, 0, 0.98, 0);

  // Bacaklar: bol şalvar + dolak/çizme
  const legs: THREE.Group[] = [];
  const shins: THREE.Group[] = [];
  for (const side of [-1, 1]) {
    const leg = group(hips, side * 0.11 * B, -0.02, 0);
    mesh(lathe([[0.02, -0.48], [0.11, -0.46], [0.15 * B, -0.3], [0.16 * B, -0.12], [0.14 * B, 0.02], [0.02, 0.06]], 16), o.pants, leg);
    const shin = group(leg, 0, -0.46, 0);
    mesh(lathe([[0.02, -0.42], [0.075, -0.4], [0.085, -0.2], [0.1, -0.05], [0.09, 0.02], [0.02, 0.04]], 14), o.pants, shin);
    mesh(new THREE.BoxGeometry(0.13, 0.1, 0.27), boot, shin, [0, -0.47, 0.05]);
    mesh(new THREE.CylinderGeometry(0.075, 0.07, 0.16, 12), boot, shin, [0, -0.36, 0]);
    legs.push(leg);
    shins.push(shin);
  }
  // Uzun elbise (kadınlar) ya da şalvar ağı
  if (o.dress) {
    mesh(lathe([[0.02, -0.82], [0.36, -0.8], [0.3, -0.45], [0.22, -0.1], [0.19, 0.08], [0.02, 0.1]], 22), o.dress, hips);
  } else {
    mesh(lathe([[0.02, -0.2], [0.19 * B, -0.16], [0.21 * B, 0], [0.19 * B, 0.1], [0.02, 0.12]], 18), o.pants, hips);
  }

  // Gövde
  const torso = group(hips, 0, 0.06, 0);
  mesh(
    lathe([[0.02, -0.02], [0.17 * B, 0], [0.18 * B, 0.12], [0.2 * B, 0.3], [0.22 * B, 0.42], [0.2 * B, 0.5], [0.12, 0.55], [0.05, 0.57]], 22),
    o.shirt,
    torso,
    undefined,
    [1, 1, 0.78],
  );
  if (o.vest) {
    // Önü açık yelek
    const v = new THREE.LatheGeometry(
      [[0.185 * B, 0.04], [0.2 * B, 0.2], [0.225 * B, 0.36], [0.215 * B, 0.48], [0.14, 0.54]].map(([r, y]) => new THREE.Vector2(r, y)),
      22,
      Math.PI * 0.62,
      Math.PI * 1.76,
    );
    mesh(v, o.vest, torso, undefined, [1.03, 1, 0.82]);
  }
  if (o.sash) mesh(new THREE.CylinderGeometry(0.195 * B, 0.2 * B, 0.15, 22), o.sash, torso, [0, 0.06, 0], [1, 1, 0.82]);

  // Baş
  const head = group(torso, 0, 0.6, 0);
  mesh(new THREE.CylinderGeometry(0.055, 0.065, 0.1, 12), skin, head, [0, 0.02, 0]);
  mesh(new THREE.SphereGeometry(0.105, 24, 18), skin, head, [0, 0.16, 0.005], [0.92, 1.12, 1]);
  mesh(new THREE.ConeGeometry(0.018, 0.05, 8).rotateX(Math.PI / 2), skin, head, [0, 0.15, 0.105]);
  for (const sx of [-1, 1]) {
    mesh(new THREE.SphereGeometry(0.012, 8, 6), mat(rig, { color: 0x1a120c, roughness: 0.3 }), head, [sx * 0.035, 0.185, 0.092]);
    mesh(new THREE.BoxGeometry(0.04, 0.008, 0.012), hair, head, [sx * 0.035, 0.21, 0.094]);
    mesh(new THREE.SphereGeometry(0.022, 8, 6), skin, head, [sx * 0.098, 0.16, 0], [0.5, 1, 0.8]);
  }
  if (o.beard === 'sakal') mesh(new THREE.SphereGeometry(0.08, 16, 12, 0, Math.PI * 2, Math.PI * 0.45, Math.PI * 0.55), hair, head, [0, 0.145, 0.02], [1.05, 1.1, 1.05]);
  if (o.beard === 'sakal' || o.beard === 'biyik') mesh(new THREE.CapsuleGeometry(0.012, 0.06, 4, 8).rotateZ(Math.PI / 2), hair, head, [0, 0.122, 0.098]);

  const extras: Record<string, THREE.Object3D> = {};
  if (o.headwear === 'posu' && o.headMat) {
    rig.materials.push(o.headMat);
    extras.posuTail = posu(o.headMat, head);
  } else if (o.headwear === 'basortusu' && o.headMat) {
    rig.materials.push(o.headMat);
    mesh(new THREE.SphereGeometry(0.125, 18, 14, 0, Math.PI * 2, 0, Math.PI * 0.62), o.headMat, head, [0, 0.17, -0.01], [0.95, 1.12, 1.05]);
    mesh(lathe([[0.02, -0.25], [0.16, -0.22], [0.13, 0], [0.1, 0.05]], 16), o.headMat, head, [0, 0.12, -0.02], [1, 1, 0.9]);
  } else {
    mesh(new THREE.SphereGeometry(0.108, 16, 10, 0, Math.PI * 2, 0, Math.PI * 0.45), hair, head, [0, 0.168, -0.005], [0.95, 1.1, 1.02]);
  }

  // Kollar
  const arms: THREE.Group[] = [];
  const fores: THREE.Group[] = [];
  const hands: THREE.Group[] = [];
  for (const side of [-1, 1]) {
    const arm = group(torso, side * 0.25 * B, 0.48, 0);
    mesh(new THREE.SphereGeometry(0.07 * B, 12, 10), o.vest ?? o.shirt, arm);
    mesh(lathe([[0.02, -0.3], [0.06, -0.29], [0.068 * B, -0.15], [0.066 * B, -0.02], [0.02, 0.02]], 12), o.shirt, arm);
    const fore = group(arm, 0, -0.3, 0);
    mesh(lathe([[0.02, -0.26], [0.042, -0.25], [0.052, -0.12], [0.056, -0.02], [0.02, 0.02]], 12), o.dress ? o.shirt : skin, fore);
    mesh(new THREE.CylinderGeometry(0.06, 0.058, 0.05, 12), o.shirt, fore, [0, -0.02, 0]);
    const hand = group(fore, 0, -0.29, 0.01);
    mesh(new THREE.BoxGeometry(0.06, 0.09, 0.035), skin, hand, [0, -0.02, 0]);
    mesh(new THREE.BoxGeometry(0.02, 0.05, 0.03), skin, hand, [side * -0.035, 0, 0.02]);
    arm.rotation.z = side * 0.08;
    arms.push(arm);
    fores.push(fore);
    hands.push(hand);
  }

  return {
    root,
    hips,
    torso,
    head,
    legL: legs[0],
    legR: legs[1],
    shinL: shins[0],
    shinR: shins[1],
    armL: arms[0],
    armR: arms[1],
    foreL: fores[0],
    foreR: fores[1],
    handL: hands[0],
    handR: hands[1],
    height: H,
    materials: rig.materials,
    extras,
    snakes: [],
    tail: null,
  };
}

/** Puşi wound round the head; returns its loose end, which sways. */
export function posu(m: THREE.MeshStandardMaterial, head: THREE.Object3D): THREE.Mesh {
  mesh(new THREE.TorusGeometry(0.1, 0.045, 12, 24).rotateX(Math.PI / 2 - 0.1), m, head, [0, 0.235, 0]);
  mesh(new THREE.SphereGeometry(0.105, 16, 10, 0, Math.PI * 2, 0, Math.PI / 2), m, head, [0, 0.235, 0], [1, 0.55, 1]);
  const tailEnd = mesh(new THREE.PlaneGeometry(0.12, 0.26), m, head, [0.07, 0.1, -0.09]);
  (tailEnd.material as THREE.MeshStandardMaterial).side = THREE.DoubleSide;
  tailEnd.rotation.set(0.25, 0.5, 0.1);
  return tailEnd;
}

export type PosuKind = 'siyahBeyaz' | 'bordo';

export const posuMaterial = (kind: PosuKind) =>
  new THREE.MeshStandardMaterial({
    map: kind === 'siyahBeyaz' ? tex('posuSB', T.posuSiyahBeyaz) : tex('posuB', T.posuBordo),
    roughness: 0.9,
    side: THREE.DoubleSide,
  });

const cloth = (rig: { materials: THREE.MeshStandardMaterial[] } | null, color: string, extra: THREE.MeshStandardMaterialParameters = {}) => {
  const m = new THREE.MeshStandardMaterial({ map: tex(`k${color}`, () => T.kumas(color)), roughness: 0.9, ...extra });
  rig?.materials.push(m);
  return m;
};

function hammer(rig: Rig): THREE.Group {
  const g = group(rig.handR, 0, -0.03, 0.02);
  const wood = new THREE.MeshStandardMaterial({ map: tex('ahsap', () => T.ahsap('#5a3a20')), roughness: 0.8 });
  mesh(new THREE.CylinderGeometry(0.018, 0.022, 0.75, 10), wood, g, [0, 0, 0.3]).rotation.x = Math.PI / 2;
  mesh(new THREE.BoxGeometry(0.1, 0.1, 0.22), new THREE.MeshStandardMaterial({ color: 0x4a4f56, metalness: 0.9, roughness: 0.35 }), g, [0, 0, 0.66]).rotation.y = Math.PI / 2;
  return g;
}

function snake(rig: Rig, side: number, count: number, r0: number, color: THREE.MeshStandardMaterial): THREE.Mesh[] {
  const segs: THREE.Mesh[] = [];
  const base = group(rig.torso, side * 0.2, 0.5, -0.02);
  for (let i = 0; i < count; i++) {
    const r = r0 * (1 - (i / count) * 0.55);
    segs.push(mesh(new THREE.SphereGeometry(r, 12, 10), color, base));
  }
  // Baş + kırmızı gözler (ışık saçar)
  const headM = mesh(new THREE.SphereGeometry(r0 * 0.9, 14, 10), color, segs[count - 1], [0, 0, r0 * 0.6], [0.85, 0.65, 1.4]);
  const eye = new THREE.MeshStandardMaterial({ color: 0xff2a10, emissive: 0xff2a10, emissiveIntensity: 6 });
  for (const s of [-1, 1]) mesh(new THREE.SphereGeometry(r0 * 0.18, 6, 6), eye, headM, [s * r0 * 0.45, r0 * 0.3, r0 * 0.4]);
  return segs;
}

/** Karakter türüne göre model üretir. */
export function buildModel(kind: ModelKind, variant = 0): Rig {
  switch (kind) {
    case 'kawa': {
      const r = buildHuman({
        skin: 0xb98258,
        shirt: cloth(null, '#d8d0c0'),
        vest: cloth(null, '#3a2618'),
        pants: cloth(null, '#3b2a20'),
        sash: new THREE.MeshStandardMaterial({ map: tex('kusak', T.kusak), roughness: 0.85 }),
        boots: 0x2c2019,
        hair: 0x4a4542,
        beard: 'sakal',
        headwear: 'posu',
        headMat: posuMaterial('siyahBeyaz'),
        height: 1.86,
        build: 1.12,
      });
      // Deri önlük
      const apron = mesh(new THREE.PlaneGeometry(0.32, 0.5), new THREE.MeshStandardMaterial({ map: tex('deri', T.deri), roughness: 0.75, side: THREE.DoubleSide }), r.torso, [0, -0.1, 0.17]);
      apron.rotation.x = -0.08;
      r.extras.hammer = hammer(r);
      return r;
    }
    case 'deriUstasi': {
      const r = buildHuman({
        skin: 0xa8744c,
        shirt: cloth(null, '#d6c9b2'),
        vest: new THREE.MeshStandardMaterial({ map: tex('zeytin', T.zeytinYelek), roughness: 0.85 }),
        pants: cloth(null, '#382821'),
        sash: new THREE.MeshStandardMaterial({ map: tex('kusak', T.kusak), roughness: 0.85 }),
        boots: 0x452b18,
        hair: 0x1c1816,
        beard: 'biyik',
        headwear: 'posu',
        headMat: posuMaterial('bordo'),
        height: 1.76,
      });
      const leather = new THREE.MeshStandardMaterial({ map: tex('deri', T.deri), roughness: 0.75, side: THREE.DoubleSide });
      mesh(new THREE.PlaneGeometry(0.34, 0.55), leather, r.torso, [0, -0.12, 0.17]).rotation.x = -0.1;
      mesh(new THREE.BoxGeometry(0.12, 0.14, 0.06), leather, r.torso, [-0.19, 0.0, 0.1]);
      const knife = group(r.handR, 0, -0.04, 0.02);
      mesh(new THREE.BoxGeometry(0.02, 0.05, 0.2), new THREE.MeshStandardMaterial({ color: 0xaab4bd, metalness: 1, roughness: 0.2 }), knife, [0, 0, 0.12]);
      mesh(new THREE.PlaneGeometry(0.22, 0.32), leather, r.handL, [0, -0.16, 0.05]);
      return r;
    }
    case 'dehak': {
      const robe = new THREE.MeshStandardMaterial({ color: 0x2c1640, roughness: 0.55, metalness: 0.1, map: tex('k#3a205c', () => T.kumas('#3a205c')) });
      const r = buildHuman({
        skin: 0x9c7a62,
        shirt: robe,
        pants: robe,
        dress: robe,
        sash: new THREE.MeshStandardMaterial({ color: 0xc89a3a, metalness: 1, roughness: 0.3 }),
        boots: 0x1a1010,
        hair: 0x120e0c,
        beard: 'sakal',
        headwear: 'yok',
        height: 2.35,
        build: 1.1,
      });
      // Pelerin ve taç
      const cape = mesh(
        new THREE.CylinderGeometry(0.28, 0.6, 1.5, 18, 1, true, Math.PI * 0.6, Math.PI * 0.8),
        new THREE.MeshStandardMaterial({ color: 0x6e1018, roughness: 0.6, side: THREE.DoubleSide }),
        r.torso,
        [0, -0.25, -0.03],
      );
      r.materials.push(cape.material as THREE.MeshStandardMaterial);
      const gold = new THREE.MeshStandardMaterial({ color: 0xd9a646, metalness: 1, roughness: 0.25 });
      r.materials.push(gold);
      mesh(new THREE.CylinderGeometry(0.11, 0.1, 0.12, 12, 1, true), gold, r.head, [0, 0.27, 0]);
      for (let i = 0; i < 8; i++) {
        const a = (i / 8) * Math.PI * 2;
        mesh(new THREE.ConeGeometry(0.02, 0.08, 6), gold, r.head, [Math.sin(a) * 0.105, 0.36, Math.cos(a) * 0.105]);
      }
      const snakeMat = new THREE.MeshStandardMaterial({ map: tex('pul', () => T.yilanPulu('#4a8a3a', '#13240f')), roughness: 0.35, metalness: 0.15 });
      r.materials.push(snakeMat);
      r.snakes = [snake(r, -1, 14, 0.06, snakeMat), snake(r, 1, 14, 0.06, snakeMat)];
      return r;
    }
    case 'dew': {
      const armor = new THREE.MeshStandardMaterial({ color: 0x3a342e, metalness: 0.75, roughness: 0.4 });
      const r = buildHuman({
        skin: 0x55606c,
        shirt: armor,
        pants: cloth(null, '#1d1c22'),
        sash: new THREE.MeshStandardMaterial({ color: 0x5a2a1a, roughness: 0.8 }),
        boots: 0x15120f,
        hair: 0x0c0c0e,
        beard: 'yok',
        headwear: 'yok',
        height: 2.9,
        build: 1.3,
      });
      const horn = new THREE.MeshStandardMaterial({ color: 0xe0d3bc, roughness: 0.45 });
      r.materials.push(horn);
      for (const s of [-1, 1]) {
        const h = mesh(new THREE.ConeGeometry(0.03, 0.22, 10), horn, r.head, [s * 0.07, 0.29, 0]);
        h.rotation.z = -s * 0.5;
      }
      const eye = new THREE.MeshStandardMaterial({ color: 0xff3020, emissive: 0xff3020, emissiveIntensity: 8 });
      for (const s of [-1, 1]) mesh(new THREE.SphereGeometry(0.016, 8, 6), eye, r.head, [s * 0.035, 0.185, 0.1]);
      for (const s of [-1, 1]) mesh(new THREE.SphereGeometry(0.1, 12, 8), armor, r.armL.parent!, [s * 0.25 * 1.3, 0.5, 0], [1.2, 0.8, 1.1]);
      // Mızrak
      const spear = group(r.handR, 0, -0.03, 0.02);
      const wood = new THREE.MeshStandardMaterial({ map: tex('ahsap', () => T.ahsap('#5a3a20')), roughness: 0.8 });
      mesh(new THREE.CylinderGeometry(0.02, 0.02, 2.2, 8), wood, spear, [0, 0.4, 0]);
      mesh(new THREE.ConeGeometry(0.05, 0.25, 6), new THREE.MeshStandardMaterial({ color: 0x9aa4ad, metalness: 1, roughness: 0.25 }), spear, [0, 1.6, 0]);
      r.extras.hammer = spear;
      return r;
    }
    case 'sahmaran': {
      const dress = new THREE.MeshStandardMaterial({ color: 0x1a7357, roughness: 0.5, metalness: 0.2 });
      const r = buildHuman({
        skin: 0xd2a27c,
        shirt: dress,
        pants: dress,
        boots: 0x1a7357,
        hair: 0x0e0b0a,
        beard: 'yok',
        headwear: 'yok',
        height: 1.8,
      });
      // Bacakları yılan gövdesiyle değiştir
      r.legL.visible = r.legR.visible = false;
      const scales = new THREE.MeshStandardMaterial({
        map: tex('pulS', () => T.yilanPulu('#e2c45a', '#2f6a3a')),
        roughness: 0.3,
        metalness: 0.25,
        emissive: 0x0c3a28,
        emissiveIntensity: 0.4,
      });
      r.materials.push(scales);
      const pts: THREE.Vector3[] = [];
      for (let i = 0; i <= 60; i++) {
        const t = i / 60;
        const a = t * Math.PI * 4.2;
        const rad = 0.25 + t * 0.6;
        pts.push(new THREE.Vector3(Math.sin(a) * rad, 0.98 - Math.min(1, t * 1.6) * 0.86, Math.cos(a) * rad - 0.1));
      }
      const tube = new THREE.TubeGeometry(new THREE.CatmullRomCurve3(pts), 160, 0.13, 14);
      // Kuyruk sona doğru incelsin
      const p = tube.getAttribute('position');
      const segs = 161;
      const ring = 15;
      for (let i = 0; i < segs; i++) {
        const center = new THREE.Vector3();
        for (let k = 0; k < ring; k++) center.add(new THREE.Vector3().fromBufferAttribute(p, i * ring + k));
        center.divideScalar(ring);
        const taper = 1.25 - (i / segs) * 1.05;
        for (let k = 0; k < ring; k++) {
          const v = new THREE.Vector3().fromBufferAttribute(p, i * ring + k).sub(center).multiplyScalar(taper).add(center);
          p.setXYZ(i * ring + k, v.x, v.y, v.z);
        }
      }
      tube.computeVertexNormals();
      r.tail = mesh(tube, scales, r.root);
      // Uzun saç ve taç
      const hair = new THREE.MeshStandardMaterial({ color: 0x0e0b0a, roughness: 0.6 });
      r.materials.push(hair);
      mesh(new THREE.CapsuleGeometry(0.11, 0.45, 6, 12), hair, r.head, [0, -0.05, -0.08], [1, 1, 0.5]);
      const gold = new THREE.MeshStandardMaterial({ color: 0xe4b85a, metalness: 1, roughness: 0.2, emissive: 0x3a2a00 });
      r.materials.push(gold);
      for (let i = 0; i < 7; i++) {
        const a = (i / 7) * Math.PI - Math.PI / 2;
        mesh(new THREE.ConeGeometry(0.018, 0.12 - Math.abs(i - 3) * 0.015, 6), gold, r.head, [Math.sin(a) * 0.1, 0.3, Math.cos(a) * 0.06]);
      }
      return r;
    }
    default: {
      // Amed halkı ve gençler: çeşitli renkler, erkek/kadın
      const palettes = ['#8c4e32', '#6b4228', '#3a526e', '#7c613c', '#993e2e', '#526b46', '#5a3a5c', '#2f4a5a'];
      const shirtC = palettes[variant % palettes.length];
      const woman = variant % 3 === 1;
      const young = variant >= 100;
      if (woman) {
        const dress = cloth(null, ['#7a1e2a', '#2c4a6e', '#5b2a6a', '#8a5a1a'][variant % 4]);
        return buildHuman({
          skin: [0xc69472, 0xb07c58, 0xd2a27c][variant % 3],
          shirt: dress,
          pants: dress,
          dress,
          boots: 0x2a1c14,
          hair: 0x1a1210,
          headwear: 'basortusu',
          headMat: new THREE.MeshStandardMaterial({ map: tex('posuB', T.posuBordo), color: ['#ffffff', '#ffe0c0', '#c0d8ff'][variant % 3], roughness: 0.9 }),
          height: 1.62 + (variant % 4) * 0.03,
        });
      }
      return buildHuman({
        skin: [0xb98258, 0xa8744c, 0xc69472][variant % 3],
        shirt: cloth(null, young ? '#cbbfa6' : shirtC),
        vest: variant % 2 ? cloth(null, '#2a2420') : undefined,
        pants: cloth(null, ['#382820', '#2a2a30', '#4a3a28'][variant % 3]),
        sash: new THREE.MeshStandardMaterial({ map: tex('kusak', T.kusak), roughness: 0.85 }),
        boots: 0x2a1c14,
        hair: 0x1f1a16,
        beard: young ? 'yok' : variant % 2 ? 'biyik' : 'sakal',
        headwear: young ? 'yok' : 'posu',
        headMat: posuMaterial(variant % 2 ? 'siyahBeyaz' : 'bordo'),
        height: young ? 1.66 : 1.72 + (variant % 5) * 0.03,
      });
    }
  }
}

/** Kawa'nın deri önlükten yaptığı bayrak (Ayaklanma bölümünde görünür). */
export function buildBanner(rig: Rig): THREE.Group {
  const g = group(rig.handL, 0, -0.02, 0.02);
  const wood = new THREE.MeshStandardMaterial({ map: tex('ahsap', () => T.ahsap('#5a3a20')), roughness: 0.8 });
  mesh(new THREE.CylinderGeometry(0.025, 0.025, 3.4, 8), wood, g, [0, 1.1, 0]);
  mesh(new THREE.ConeGeometry(0.05, 0.22, 6), new THREE.MeshStandardMaterial({ color: 0x9aa4ad, metalness: 1, roughness: 0.25 }), g, [0, 2.9, 0]);
  const clothGeo = new THREE.PlaneGeometry(1.0, 0.75, 12, 6).translate(0.5, 0, 0);
  const flag = mesh(clothGeo, new THREE.MeshStandardMaterial({ map: tex('deri', T.deri), roughness: 0.75, side: THREE.DoubleSide }), g, [0.02, 2.4, 0]);
  g.userData.flag = flag;
  g.userData.base = clothGeo.getAttribute('position').clone();
  return g;
}
