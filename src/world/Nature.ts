import * as THREE from 'three';
import { Water } from 'three/addons/objects/Water.js';
import { closestOnSegment, fbm2, pointInPolygon, seededRandom, sstep } from '../util';
import { archWallGeometry, StaticBatch } from './batch';
import { kosk, Place } from './buildings';
import type { Colliders } from './Colliders';
import { BRIDGE_Z, DICLE, DICLE_POINTS, HOYUK, OUTER_WALL, P, ROAD_GAZI } from './layout';
import type { Materials } from './materials';
import { suNormali } from './textures';

export const WATER_Y = -15.5;
const rand = seededRandom(7);

/** Dicle'ye uzaklık (nehir noktaları z'ye göre sıralı olduğundan sadece yakın parçalara bakar). */
export function riverDist(x: number, z: number): number {
  const pts = DICLE_POINTS;
  let lo = 0;
  let hi = pts.length - 1;
  while (hi - lo > 1) {
    const mid = (lo + hi) >> 1;
    if (pts[mid].z < z) lo = mid;
    else hi = mid;
  }
  let best = Infinity;
  for (let i = Math.max(0, lo - 10); i < Math.min(pts.length - 1, lo + 10); i++) {
    best = Math.min(best, closestOnSegment(x, z, pts[i].x, pts[i].z, pts[i + 1].x, pts[i + 1].z).d);
  }
  return best;
}

const bump = (x: number, z: number, cx: number, cz: number, r: number, h: number, flat = 0) => {
  const d = Math.hypot(x - cx, z - cz);
  if (d >= r) return 0;
  const t = Math.max(0, (d - flat) / (r - flat));
  return h * (1 - t * t * (3 - 2 * t));
};

/**
 * Arazinin yüksekliği: surların içi düz bazalt plato; doğuda yamaçtan inilen Hevsel
 * vadisi ve Dicle yatağı; İçkale'de Amida Höyük; kuzeyde uzak Toroslar, güneybatıda Karacadağ.
 */
export function heightAt(x: number, z: number): number {
  const dR = riverDist(x, z);
  const r = Math.hypot(x, z);
  // Plato ve dışarıda dalgalı ova
  const outside = sstep(240, 480, r);
  let h = (fbm2(x * 0.003, z * 0.003) - 0.45) * 30 * outside;
  // Kuzeyde Toros sırtları, güneybatıda Karacadağ'ın geniş kalkan volkanı
  if (z < -800) h += Math.pow((-800 - z) / 700, 1.25) * 260 * (0.55 + fbm2(x * 0.002 + 3, z * 0.002) * 0.9);
  h += bump(x, z, -2300, 1500, 1700, 170);
  // Kırklar Dağı (köprünün batısında)
  h += bump(x, z, P.kirklar.x, P.kirklar.z, 60, 26, 8);
  // Dicle vadisi (Hevsel) ve nehir yatağı
  const valley = sstep(160, 110, dR);
  h = THREE.MathUtils.lerp(h, -14 + fbm2(x * 0.03, z * 0.03) * 1.2, valley);
  const channel = sstep(30, 20, dR);
  h = THREE.MathUtils.lerp(h, -19, channel);
  // Sur içi her zaman düz, İçkale'de höyük
  if (r < 170 || pointInPolygon(x, z, OUTER_WALL)) h = THREE.MathUtils.lerp(h, 0, 1 - valley);
  h += bump(x, z, HOYUK.x, HOYUK.z, HOYUK.r, HOYUK.h, 12);
  return h;
}

export interface NatureResult {
  water: Water;
  peaks: THREE.Vector3[];
  bridgeTop: THREE.Vector3;
  birds: THREE.Group[];
  dust: THREE.Points;
}

export function buildNature(root: THREE.Object3D, M: Materials, sunDir: THREE.Vector3, colliders: Colliders): NatureResult {
  // --- Arazi ---
  // Ortası sık, kenarları seyrek ağ: şehir yakınında ~4 m, ufukta ~40 m çözünürlük
  const HALF = 2700;
  const SEG = 420;
  const geo = new THREE.PlaneGeometry(2, 2, SEG, SEG).rotateX(-Math.PI / 2);
  const pos = geo.getAttribute('position');
  const remap = (u: number) => Math.sign(u) * (0.3 * Math.abs(u) + 0.7 * Math.abs(u) ** 3) * HALF;
  for (let i = 0; i < pos.count; i++) pos.setXYZ(i, remap(pos.getX(i)), 0, remap(pos.getZ(i)));
  const colors = new Float32Array(pos.count * 3);
  const c = new THREE.Color();
  const dry = new THREE.Color(0x9c8a68);
  const field = new THREE.Color(0x6c7a38);
  const plowed = new THREE.Color(0x7a5e44);
  const grass = new THREE.Color(0x4f6a2c);
  const mud = new THREE.Color(0x5a4a38);
  const rock = new THREE.Color(0x8a8078);
  const snow = new THREE.Color(0xf4f2ee);
  for (let i = 0; i < pos.count; i++) {
    const x = pos.getX(i);
    const z = pos.getZ(i);
    const h = heightAt(x, z);
    pos.setY(i, h);
    const dR = riverDist(x, z);
    const n = fbm2(x * 0.02, z * 0.02);
    // Mart ayı: ovada yeşeren buğday tarlaları ve sürülmüş toprak parselleri
    const cell = Math.floor(x / 70 + Math.floor(z / 48) * 0.5) * 7 + Math.floor(z / 48) * 13;
    const ph = Math.abs(Math.sin(cell * 12.9898) * 43758.5453) % 1;
    c.copy(dry).lerp(ph < 0.55 ? field : ph < 0.8 ? plowed : dry, 0.75 * sstep(200, 280, Math.hypot(x, z)));
    c.offsetHSL(0, 0, (n - 0.5) * 0.08);
    const green = sstep(150, 60, dR);
    c.lerp(grass.clone().offsetHSL(0, 0, (n - 0.5) * 0.12), green);
    c.lerp(mud, sstep(32, 22, dR));
    // Höyük ve İçkale çimen
    if (Math.hypot(x - HOYUK.x, z - HOYUK.z) < HOYUK.r + 4) c.lerp(new THREE.Color(0x6a8a40), 0.8);
    if (h > 30) c.lerp(rock, sstep(30, 110, h));
    if (h > 190) c.lerp(snow, sstep(190, 230, h));
    // Kervan yolları
    if (Math.abs(x - ROAD_GAZI.to.x) < 5 && z > 170 && z < 900) c.lerp(new THREE.Color(0xd9c3a0), 0.6);
    if (Math.abs(x - ROAD_GAZI.from.x) < 5 && z < -150 && z > -800) c.lerp(new THREE.Color(0xd9c3a0), 0.6);
    colors.set([c.r, c.g, c.b], i * 3);
  }
  geo.setAttribute('color', new THREE.BufferAttribute(colors, 3));
  geo.computeVertexNormals();
  // Dünya ölçeğinde UV
  const uv = geo.getAttribute('uv');
  for (let i = 0; i < pos.count; i++) uv.setXY(i, pos.getX(i) / 7, pos.getZ(i) / 7);
  const terrain = new THREE.Mesh(geo, M.toprak);
  terrain.receiveShadow = true;
  root.add(terrain);

  // --- Dicle (yansımalı su) ---
  const normals = suNormali();
  const water = new Water(new THREE.PlaneGeometry(6000, 6000), {
    textureWidth: 512,
    textureHeight: 512,
    waterNormals: normals,
    sunDirection: sunDir.clone(),
    sunColor: 0xfff2d8,
    waterColor: 0x1c4450,
    distortionScale: 2.2,
    fog: true,
  });
  water.rotation.x = -Math.PI / 2;
  water.position.y = WATER_Y;
  root.add(water);

  // --- Hevsel bahçeleri ve kavaklar (instanced) ---
  const trees: { x: number; z: number; s: number; kind: number }[] = [];
  for (let i = 0; i < 12000 && trees.length < 2600; i++) {
    const t = rand();
    const p = DICLE.getPointAt(Math.min(0.999, 0.3 + t * 0.4));
    const side = rand() < 0.78 ? -1 : 1;
    const off = 32 + rand() * 120;
    const x = p.x + side * off;
    const z = p.z + (rand() - 0.5) * 20;
    if (pointInPolygon(x, z, OUTER_WALL)) continue;
    const dR = riverDist(x, z);
    if (dR < 30 || dR > 150) continue;
    if (Math.abs(z - BRIDGE_Z) < 14) continue; // köprü yolu
    if (Math.hypot(x - P.gaziKosku.x, z - P.gaziKosku.z) < 26) continue;
    trees.push({ x, z, s: 0.8 + rand() * 0.7, kind: rand() < 0.45 ? 0 : 1 });
  }
  const poplarG = new THREE.IcosahedronGeometry(1, 2);
  const mulberryG = new THREE.IcosahedronGeometry(1, 2);
  for (const g of [poplarG, mulberryG]) {
    const p = g.getAttribute('position');
    for (let i = 0; i < p.count; i++) {
      const v = new THREE.Vector3().fromBufferAttribute(p, i);
      const n = 0.82 + fbm2(v.x * 2 + 5, v.y * 2 + v.z * 2) * 0.4;
      p.setXYZ(i, v.x * n, v.y * n, v.z * n);
    }
    g.computeVertexNormals();
  }
  const trunkG = new THREE.CylinderGeometry(0.16, 0.3, 1, 7).translate(0, 0.5, 0);
  const crowns = [
    new THREE.InstancedMesh(poplarG, M.yaprak, trees.length),
    new THREE.InstancedMesh(mulberryG, M.yaprak, trees.length),
  ];
  const trunks = new THREE.InstancedMesh(trunkG, M.kutuk, trees.length);
  const counts = [0, 0];
  const m4 = new THREE.Matrix4();
  const q = new THREE.Quaternion();
  trees.forEach((t, i) => {
    const y = heightAt(t.x, t.z);
    const yaw = rand() * Math.PI * 2;
    q.setFromAxisAngle(new THREE.Vector3(0, 1, 0), yaw);
    const th = t.kind === 0 ? 3 * t.s : 2.2 * t.s;
    trunks.setMatrixAt(i, m4.compose(new THREE.Vector3(t.x, y, t.z), q, new THREE.Vector3(t.s, th, t.s)));
    const crown = crowns[t.kind];
    const k = counts[t.kind]++;
    const sc = t.kind === 0 ? new THREE.Vector3(1.2 * t.s, 5.2 * t.s, 1.2 * t.s) : new THREE.Vector3(2.6 * t.s, 2 * t.s, 2.6 * t.s);
    crown.setMatrixAt(k, m4.compose(new THREE.Vector3(t.x, y + th + sc.y * 0.75, t.z), q, sc));
    crown.setColorAt(k, new THREE.Color().setHSL(0.2 + rand() * 0.07, 0.3 + rand() * 0.15, 0.13 + rand() * 0.07));
  });
  crowns.forEach((cm, i) => {
    cm.count = counts[i];
    cm.castShadow = true;
    cm.receiveShadow = true;
    root.add(cm);
  });
  trunks.castShadow = true;
  root.add(trunks);

  // --- On Gözlü Köprü (10 gözlü bazalt köprü, Dicle üzerinde, güneyde) ---
  const b = new StaticBatch();
  const bz = BRIDGE_Z;
  const bx = DICLE.getPoints(800).reduce((best, p) => (Math.abs(p.z - bz) < Math.abs(best.z - bz) ? p : best)).x;
  const span = 110;
  b.add(archWallGeometry(span, 13, 8, 7.4, 9.5, 10, true), M.bazalt, { pos: [bx, -19.5, bz], uv: 6 });
  b.add(new THREE.BoxGeometry(span, 1.2, 8.8), M.kirectasi, { pos: [bx, -6.1, bz], uv: 2 });
  for (const s of [-1, 1]) b.add(new THREE.BoxGeometry(span, 1.2, 0.6), M.bazalt, { pos: [bx, -4.9, bz + s * 4.1], uv: 6 });
  for (let i = 0; i <= 10; i++) {
    const x = bx - span / 2 + (span / 10) * i;
    b.add(new THREE.BoxGeometry(2.6, 13, 9.6), M.bazaltKoyu, { pos: [x, -13, bz], uv: 6 });
    b.add(new THREE.ConeGeometry(3.4, 3, 3).rotateY(Math.PI / 6), M.bazaltKoyu, { pos: [x, -14.5, bz - 5.6], uv: 4 });
  }

  // --- Sur dışındaki köyler ---
  for (let v = 0; v < 46; v++) {
    const a = rand() * Math.PI * 2;
    const r = 330 + rand() * 650;
    const x = Math.cos(a) * r;
    const z = Math.sin(a) * r;
    if (riverDist(x, z) < 170 || z < -700) continue;
    for (let h = 0; h < 7; h++) {
      const hx = x + (rand() - 0.5) * 40;
      const hz = z + (rand() - 0.5) * 40;
      const hy = heightAt(hx, hz);
      const w = 5 + rand() * 3;
      const hh = 3.5 + rand() * 2;
      b.add(new THREE.BoxGeometry(w, hh, w * 0.9), M.bazalt, { pos: [hx, hy + hh / 2 - 0.3, hz], rotY: rand() * Math.PI, uv: 4 });
    }
  }
  // Gazi Köşkü (Hevsel'de)
  kosk(new Place(b, M, colliders, P.gaziKosku.x, P.gaziKosku.z, -Math.PI / 2, heightAt(P.gaziKosku.x, P.gaziKosku.z)));
  b.build(root);

  // Dağ tepeleri (Newroz ateşleri için en yüksek noktalar)
  const peaks: THREE.Vector3[] = [];
  peaks.push(new THREE.Vector3(P.kirklar.x, heightAt(P.kirklar.x, P.kirklar.z), P.kirklar.z));
  for (let i = 0; i < 9; i++) {
    let best = new THREE.Vector3(0, -1e9, 0);
    const cx = -900 + i * 220;
    for (let k = 0; k < 60; k++) {
      const x = cx + (rand() - 0.5) * 180;
      const z = -1100 - rand() * 400;
      const y = heightAt(x, z);
      if (y > best.y) best = new THREE.Vector3(x, y, z);
    }
    peaks.push(best);
  }

  // Kuşlar
  const birds: THREE.Group[] = [];
  const bm = new THREE.MeshBasicMaterial({ color: 0x1d1612, side: THREE.DoubleSide });
  for (let i = 0; i < 14; i++) {
    const g = new THREE.Group();
    const wing = new THREE.PlaneGeometry(0.9, 0.3).translate(0.45, 0, 0);
    const l = new THREE.Mesh(wing, bm);
    const r = new THREE.Mesh(wing, bm);
    r.rotation.y = Math.PI;
    g.add(l, r);
    g.userData = { l, r, a: (i / 14) * Math.PI * 2, rad: 60 + (i % 4) * 40, h: 40 + (i % 5) * 8, sp: 0.08 + (i % 3) * 0.03 };
    root.add(g);
    birds.push(g);
  }

  // Güneşte uçuşan toz
  const dn = 600;
  const dp = new Float32Array(dn * 3);
  for (let i = 0; i < dn; i++) dp.set([(rand() - 0.5) * 420, 0.5 + rand() * 20, (rand() - 0.5) * 340], i * 3);
  const dg = new THREE.BufferGeometry();
  dg.setAttribute('position', new THREE.BufferAttribute(dp, 3));
  const dust = new THREE.Points(dg, new THREE.PointsMaterial({ color: 0xffe8c0, size: 0.12, transparent: true, opacity: 0.35, depthWrite: false }));
  root.add(dust);

  return { water, peaks, bridgeTop: new THREE.Vector3(bx, -1, bz), birds, dust };
}
