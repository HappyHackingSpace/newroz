import * as THREE from 'three';
import { archWallGeometry, type StaticBatch } from './batch';
import type { Colliders } from './Colliders';
import type { Materials } from './materials';

/**
 * Yapı kütüphanesi: Sur İçi'ndeki gerçek yapı tiplerini parçalardan kurar.
 * Her fonksiyon yerel koordinatla çalışır (ön yüz +z yönünde); Place onu dünyaya taşır.
 * Yeni bir yapı eklemek için mevcut parçaları (minare, kubbe, revak...) birleştirmek yeterli.
 */
export class Place {
  private readonly q: THREE.Quaternion;
  constructor(
    readonly b: StaticBatch,
    readonly M: Materials,
    readonly col: Colliders,
    readonly x: number,
    readonly z: number,
    readonly rot = 0,
    readonly y = 0,
  ) {
    this.q = new THREE.Quaternion().setFromAxisAngle(new THREE.Vector3(0, 1, 0), rot);
  }

  at(lx: number, ly: number, lz: number): THREE.Vector3 {
    return new THREE.Vector3(lx, ly, lz).applyQuaternion(this.q).add(new THREE.Vector3(this.x, this.y, this.z));
  }

  add(geo: THREE.BufferGeometry, mat: THREE.Material, lx: number, ly: number, lz: number, o: { rot?: THREE.Euler; scale?: [number, number, number]; uv?: number | null; cast?: boolean } = {}): void {
    const q = this.q.clone().multiply(new THREE.Quaternion().setFromEuler(o.rot ?? new THREE.Euler()));
    const m = new THREE.Matrix4().compose(this.at(lx, ly, lz), q, new THREE.Vector3(...(o.scale ?? [1, 1, 1])));
    this.b.add(geo, mat, { matrix: m, uv: o.uv === undefined ? 5 : o.uv, cast: o.cast });
  }

  /** Kutu ekler (taban y=ly) ve istenirse çarpışma kutusu da koyar. */
  box(w: number, h: number, d: number, mat: THREE.Material, lx: number, ly: number, lz: number, o: { ry?: number; collide?: boolean; uv?: number | null } = {}): void {
    this.add(new THREE.BoxGeometry(w, h, d), mat, lx, ly + h / 2, lz, { rot: new THREE.Euler(0, o.ry ?? 0, 0), uv: o.uv });
    if (o.collide !== false && ly < 1.5) {
      const c = this.at(lx, 0, lz);
      this.col.addBox(c.x, c.z, w, d, this.rot + (o.ry ?? 0));
    }
  }

  cyl(r: number, h: number, mat: THREE.Material, lx: number, ly: number, lz: number, seg = 16, collide = true): void {
    this.add(new THREE.CylinderGeometry(r, r, h, seg), mat, lx, ly + h / 2, lz, { uv: 3 });
    if (collide && ly < 1.5) {
      const c = this.at(lx, 0, lz);
      this.col.addCircle(c.x, c.z, r);
    }
  }

  /** Kemerli duvar (revak, kapı, eyvan). ry: yerel dönüş. */
  arches(width: number, height: number, depth: number, archW: number, archH: number, count: number, mat: THREE.Material, lx: number, ly: number, lz: number, ry = 0, pointed = true): void {
    this.add(archWallGeometry(width, height, depth, archW, archH, count, pointed), mat, lx, ly, lz, { rot: new THREE.Euler(0, ry, 0), uv: 5 });
  }
}

// --- Parçalar ---

/** Artuklu tarzı kare taş minare (Ulu Cami, Hz. Süleyman, Nebi). */
export function minareKare(p: Place, lx: number, lz: number, w: number, h: number, mat = p.M.bazalt): void {
  p.box(w, h, w, mat, lx, 0, lz);
  for (const f of [0.3, 0.55, 0.78]) p.box(w + 0.3, 0.5, w + 0.3, p.M.kirectasi, lx, h * f, lz, { collide: false, uv: 2 });
  // Şerefe ve köşk
  p.box(w + 1.2, 0.5, w + 1.2, p.M.kirectasi, lx, h, lz, { collide: false, uv: 2 });
  p.box(w * 0.75, 3.2, w * 0.75, mat, lx, h + 0.5, lz, { collide: false });
  for (const [sx, sz] of [[1, 0], [-1, 0], [0, 1], [0, -1]]) p.arches(w * 0.75 + 0.02, 2.6, 0.3, w * 0.35, 2.1, 1, p.M.kirectasi, lx + sx * w * 0.375, h + 0.5, lz + sz * w * 0.375, sx ? Math.PI / 2 : 0);
  p.add(new THREE.ConeGeometry(w * 0.62, 2.8, 4), p.M.bazaltKoyu, lx, h + 5.1, lz, { rot: new THREE.Euler(0, Math.PI / 4, 0), uv: 3 });
}

/** Osmanlı tarzı yuvarlak, şerefeli, kurşun külahlı minare. */
export function minareYuvarlak(p: Place, lx: number, lz: number, r: number, h: number, mat = p.M.ablak): void {
  p.box(r * 2.6, 4, r * 2.6, p.M.bazalt, lx, 0, lz);
  p.add(new THREE.CylinderGeometry(r * 1.25, r * 1.3, 1.6, 8), p.M.bazalt, lx, 4.8, lz, { uv: 3 });
  p.add(new THREE.CylinderGeometry(r, r * 1.05, h - 6, 16), mat, lx, 5.6 + (h - 6) / 2, lz, { uv: 4 });
  const sy = 5.6 + (h - 6) * 0.82;
  p.add(new THREE.CylinderGeometry(r * 1.55, r * 1.1, 0.8, 16), p.M.kirectasi, lx, sy, lz, { uv: 2 });
  p.add(new THREE.TorusGeometry(r * 1.5, 0.08, 6, 20).rotateX(Math.PI / 2), p.M.demir, lx, sy + 0.9, lz, { uv: null });
  p.add(new THREE.ConeGeometry(r * 1.12, r * 4.2, 16), p.M.kursun, lx, 5.6 + (h - 6) + r * 2.1, lz, { uv: null });
  p.add(new THREE.CylinderGeometry(0.06, 0.06, 1.4, 6), p.M.altin, lx, 5.6 + (h - 6) + r * 4.2 + 0.6, lz, { uv: null });
}

/** Sekizgen kasnak üstünde kurşun kaplı kubbe. */
export function kubbe(p: Place, lx: number, ly: number, lz: number, r: number, drumH = 1.6): void {
  p.add(new THREE.CylinderGeometry(r * 1.04, r * 1.06, drumH, 8), p.M.bazalt, lx, ly + drumH / 2, lz, { uv: 4 });
  p.add(new THREE.SphereGeometry(r, 28, 14, 0, Math.PI * 2, 0, Math.PI / 2), p.M.kursun, lx, ly + drumH, lz, { uv: null });
  p.add(new THREE.CylinderGeometry(0.05, 0.08, r * 0.35, 6), p.M.altin, lx, ly + drumH + r + r * 0.17, lz, { uv: null });
}

// --- Yapılar ---

/** Osmanlı dönemi kubbeli cami (Behram Paşa, Fatih Paşa, Melek Ahmet Paşa, İskender Paşa...). */
export function osmanliCami(p: Place, o: { w: number; h: number; domeR: number; minH: number; mat?: THREE.Material }): void {
  const { w, h } = o;
  const mat = o.mat ?? p.M.ablak;
  p.box(w, h, w, mat, 0, 0, 0);
  p.box(w + 0.4, 0.5, w + 0.4, p.M.kirectasi, 0, h, 0, { collide: false, uv: 2 });
  kubbe(p, 0, h + 0.5, 0, o.domeR, 2.2);
  for (const [sx, sz] of [[1, 1], [-1, 1], [1, -1], [-1, -1]]) {
    p.add(new THREE.CylinderGeometry(0.5, 0.7, 2.4, 8), p.M.bazalt, (sx * w) / 2 - sx * 0.6, h + 1.4, (sz * w) / 2 - sz * 0.6, { uv: 2 });
    p.add(new THREE.ConeGeometry(0.6, 1, 8), p.M.kursun, (sx * w) / 2 - sx * 0.6, h + 3.1, (sz * w) / 2 - sz * 0.6, { uv: null });
  }
  // Pencere sıraları
  for (const side of [-1, 1]) p.arches(w * 0.9, 3, 0.2, 1.1, 2.6, 5, p.M.pencereCam, 0, h * 0.45, side * (w / 2 + 0.05));
  // Son cemaat yeri: 5 kemerli revak + küçük kubbeler
  const pd = 6;
  p.arches(w, 6.5, 0.9, w / 7, 5.2, 5, p.M.kirectasi, 0, 0, w / 2 + pd, 0, true);
  p.box(w, 0.6, pd + 0.9, p.M.bazalt, 0, 6.5, w / 2 + pd / 2, { collide: false });
  for (let i = 0; i < 5; i++) kubbe(p, -w / 2 + (w / 5) * (i + 0.5), 7.1, w / 2 + pd / 2, Math.min(w / 11, 2.4), 0.5);
  p.box(2.6, 4.2, 0.4, p.M.ahsap, 0, 0, w / 2 + 0.25, { collide: false });
  minareYuvarlak(p, w / 2 + 2.6, -w / 2 + 2.2, 1.4, o.minH);
}

/** Diyarbakır Ulu Camii: güneyde kırma çatılı harim, iki katlı revaklı avlu, kare minare, iki şadırvan. */
export function uluCami(p: Place): void {
  const M = p.M;
  const W = 60;
  // Harim (güneyde)
  p.box(W, 13, 16, M.bazalt, 0, 0, 22);
  const gable = new THREE.Shape([new THREE.Vector2(-8.6, 0), new THREE.Vector2(8.6, 0), new THREE.Vector2(0, 5.4)]);
  p.add(new THREE.ExtrudeGeometry(gable, { depth: W + 0.6, bevelEnabled: false }).rotateY(Math.PI / 2).translate(-(W + 0.6) / 2, 0, 0), M.bazaltKoyu, 0, 13, 22, { uv: 4 });
  // Harim cephesi: ablak kemerler ve ortada yüksek transept
  p.arches(W, 12, 1, 3.6, 8.2, 9, M.ablak, 0, 0, 13.6);
  p.box(14, 17, 2.5, M.ablak, 0, 0, 13.4, { collide: false });
  p.arches(10, 14, 0.6, 6, 11, 1, M.kirectasi, 0, 0, 12);
  // Avlu: doğu ve batı iki katlı revaklı cepheler
  for (const sx of [-1, 1]) {
    const x = sx * (W / 2 - 1);
    p.arches(34, 6.5, 1.4, 3.2, 5.2, 7, M.ablak, x, 0, -6, Math.PI / 2);
    p.arches(34, 6, 1.4, 2.6, 4.4, 9, M.ablak, x, 6.5, -6, Math.PI / 2);
    p.box(5, 12.5, 34, M.bazalt, x + sx * 3.2, 0, -6);
    p.box(1.4, 0.6, 34, M.kirectasi, x, 12.5, -6, { collide: false, uv: 2 });
    p.box(0.6, 6.5, 34, M.bazalt, x - sx * 0.2, 0, -6);
  }
  // Kuzey duvarı ve ana kapı
  p.arches(W, 9, 1.6, 5, 7.4, 1, M.bazalt, 0, 0, -24);
  p.box(8, 3, 2, M.kirectasi, 0, 8.5, -24, { collide: false, uv: 2 });
  const w1 = p.at(-W / 2, 0, -24);
  const w2 = p.at(-3, 0, -24);
  const w3 = p.at(3, 0, -24);
  const w4 = p.at(W / 2, 0, -24);
  p.col.addSeg(w1.x, w1.z, w2.x, w2.z, 1);
  p.col.addSeg(w3.x, w3.z, w4.x, w4.z, 1);
  // Kare minare (harimin doğu ucunda)
  minareKare(p, W / 2 + 3, 20, 5, 30);
  // İki şadırvan
  for (const sx of [-1, 1]) {
    const x = sx * 12;
    p.cyl(3, 1, M.kirectasi, x, 0, -6, 8);
    for (let i = 0; i < 8; i++) {
      const a = (i / 8) * Math.PI * 2;
      p.cyl(0.18, 3.6, M.kirectasi, x + Math.cos(a) * 3.2, 0, -6 + Math.sin(a) * 3.2, 8, false);
    }
    p.add(new THREE.ConeGeometry(4.4, 2.6, 8), M.bazaltKoyu, x, 4.9, -6, { uv: 3 });
  }
  // Avlu taşları
  p.add(new THREE.BoxGeometry(W - 10, 0.08, 34), M.kirectasi, 0, 0.1, -6, { uv: 3, cast: false });
}

/** İki katlı, revaklı avlulu kervansaray (Hasan Paşa Hanı, Deliller Hanı). Avluya girilebilir. */
export function han(p: Place, w: number, d: number): void {
  const M = p.M;
  const t = 3;
  const H = 11;
  // Dış duvarlar (ön duvarda kapı)
  p.box(w, H, t, M.ablak, 0, 0, -d / 2 + t / 2);
  for (const sx of [-1, 1]) p.box(t, H, d, M.ablak, sx * (w / 2 - t / 2), 0, 0);
  p.arches(w, H, t, 4.4, 6.5, 1, M.ablak, 0, 0, d / 2 - t / 2);
  const a = p.at(-w / 2, 0, d / 2 - t / 2);
  const bb = p.at(-2.2, 0, d / 2 - t / 2);
  const c = p.at(2.2, 0, d / 2 - t / 2);
  const e = p.at(w / 2, 0, d / 2 - t / 2);
  p.col.addSeg(a.x, a.z, bb.x, bb.z, t / 2);
  p.col.addSeg(c.x, c.z, e.x, e.z, t / 2);
  for (const [lx, lz, ww, dd] of [[0, -d / 2 + t / 2, w + 0.4, t + 0.4], [0, d / 2 - t / 2, w + 0.4, t + 0.4], [-w / 2 + t / 2, 0, t + 0.4, d], [w / 2 - t / 2, 0, t + 0.4, d]] as const) {
    p.box(ww, 0.6, dd, M.kirectasi, lx, H, lz, { collide: false, uv: 2 });
  }
  // İç revaklar, iki kat
  const iw = w - 2 * t - 6;
  const id = d - 2 * t - 6;
  for (const [lx, lz, ry, len] of [
    [0, -id / 2, 0, iw],
    [0, id / 2, 0, iw],
    [-iw / 2, 0, Math.PI / 2, id],
    [iw / 2, 0, Math.PI / 2, id],
  ] as const) {
    const n = Math.max(3, Math.round(len / 4));
    p.arches(len + 0.8, 5.2, 0.9, (len / n) * 0.62, 4.2, n, M.ablak, lx, 0, lz, ry);
    p.arches(len + 0.8, 4.6, 0.9, (len / n) * 0.55, 3.6, n, M.ablak, lx, 5.2, lz, ry);
  }
  // Avlu ve havuz
  p.add(new THREE.BoxGeometry(iw - 1, 0.08, id - 1), M.kirectasi, 0, 0.1, 0, { uv: 3, cast: false });
  p.cyl(2.6, 0.7, M.bazalt, 0, 0, 0, 8);
  p.add(new THREE.CylinderGeometry(2.3, 2.3, 0.05, 8), M.su, 0, 0.6, 0, { uv: null, cast: false });
}

/** Eyvanlı, kubbeli medrese (Mesudiye, Zinciriye). */
export function medrese(p: Place, w: number, d: number): void {
  const M = p.M;
  const H = 8;
  p.box(w, H, 3, M.bazalt, 0, 0, -d / 2 + 1.5);
  for (const sx of [-1, 1]) p.box(3, H, d, M.bazalt, sx * (w / 2 - 1.5), 0, 0);
  p.arches(w, H, 3, 3.6, 5.6, 1, M.ablak, 0, 0, d / 2 - 1.5);
  const a = p.at(-w / 2, 0, d / 2 - 1.5);
  const bb = p.at(-1.8, 0, d / 2 - 1.5);
  const c = p.at(1.8, 0, d / 2 - 1.5);
  const e = p.at(w / 2, 0, d / 2 - 1.5);
  p.col.addSeg(a.x, a.z, bb.x, bb.z, 1.5);
  p.col.addSeg(c.x, c.z, e.x, e.z, 1.5);
  // Büyük eyvan (arkada) ve kubbeli dershane
  p.arches(w * 0.45, H + 3, 1.2, w * 0.28, H + 0.5, 1, M.ablak, 0, 0, -d / 2 + 3.6);
  kubbe(p, w * 0.32, H, -d / 2 + 6, 3.4, 1.2);
  // Yan revaklar
  for (const sx of [-1, 1]) p.arches(d - 8, 5, 0.8, 2.4, 3.8, Math.round((d - 8) / 3.4), M.ablak, sx * (w / 2 - 4.2), 0, 0, Math.PI / 2);
  p.add(new THREE.BoxGeometry(w - 7, 0.08, d - 7), M.kirectasi, 0, 0.1, 0, { uv: 3, cast: false });
}

/** Bazalt bazilika kilise: kırma çatı, doğuda apsisler, çan kulesi. */
export function kilise(p: Place, o: { w: number; d: number; h: number; kule: number; apsis?: number }): void {
  const M = p.M;
  const { w, d, h } = o;
  p.box(w, h, d, M.bazalt, 0, 0, 0);
  const gable = new THREE.Shape([new THREE.Vector2(-w / 2 - 0.5, 0), new THREE.Vector2(w / 2 + 0.5, 0), new THREE.Vector2(0, w * 0.32)]);
  p.add(new THREE.ExtrudeGeometry(gable, { depth: d + 0.8, bevelEnabled: false }).translate(0, 0, -(d + 0.8) / 2), M.bazaltKoyu, 0, h, 0, { uv: 4 });
  // Apsisler (doğu = yerel -z)
  const n = o.apsis ?? 1;
  for (let i = 0; i < n; i++) {
    const x = n === 1 ? 0 : -w / 2 + (w / n) * (i + 0.5);
    const r = n === 1 ? w * 0.3 : (w / n) * 0.42;
    p.add(new THREE.CylinderGeometry(r, r, h * 0.8, 16, 1, false, Math.PI / 2, Math.PI), M.bazalt, x, (h * 0.8) / 2, -d / 2, { uv: 3 });
    p.add(new THREE.SphereGeometry(r, 16, 8, Math.PI / 2, Math.PI, 0, Math.PI / 2), M.bazaltKoyu, x, h * 0.8, -d / 2, { uv: null });
  }
  // Batı kapısı ve gül pencere
  p.arches(5, 6.4, 0.5, 2.6, 5, 1, M.kirectasi, 0, 0, d / 2 + 0.2);
  p.add(new THREE.CylinderGeometry(1.6, 1.6, 0.3, 24).rotateX(Math.PI / 2), M.pencereCam, 0, h * 0.75, d / 2 + 0.1, { uv: null });
  for (const side of [-1, 1]) p.arches(d * 0.8, 3.2, 0.2, 1, 2.6, Math.round(d / 5), M.pencereCam, side * (w / 2 + 0.05), h * 0.45, 0, Math.PI / 2);
  // Avlu duvarı
  for (const [lx, lz, ww, dd] of [[-(w / 2 + 4) / 2 - 3, d / 2 + 9, w / 2, 1], [(w / 2 + 4) / 2 + 3, d / 2 + 9, w / 2, 1], [-(w / 2 + 7), d / 2 + 2, 1, 14], [w / 2 + 7, d / 2 + 2, 1, 14]] as const) p.box(ww, 3, dd, M.bazalt, lx, 0, lz);
  // Çan kulesi ve haç
  if (o.kule <= 0) return;
  const kx = w / 2 + 2.6;
  const kz = d / 2 - 2.6;
  p.box(4.6, o.kule, 4.6, M.bazalt, kx, 0, kz);
  for (const [sx, sz] of [[1, 0], [-1, 0], [0, 1], [0, -1]]) p.arches(4.62, 3.4, 0.4, 1.8, 2.8, 1, M.kirectasi, kx + sx * 2.3, o.kule - 3.6, kz + sz * 2.3, sx ? Math.PI / 2 : 0);
  p.add(new THREE.ConeGeometry(3.4, 3.2, 4), M.bazaltKoyu, kx, o.kule + 1.6, kz, { rot: new THREE.Euler(0, Math.PI / 4, 0), uv: 3 });
  p.add(new THREE.BoxGeometry(0.18, 1.6, 0.18), M.demir, kx, o.kule + 4, kz, { uv: null });
  p.add(new THREE.BoxGeometry(0.9, 0.16, 0.18), M.demir, kx, o.kule + 4.3, kz, { uv: null });
}

/** Dört Ayaklı Minare: dört sütun üstünde yükselen kare minare ve yanındaki cami. */
export function dortAyakli(p: Place): void {
  const M = p.M;
  // Şeyh Mutahhar (Kasım Padişah) Camii
  p.box(14, 8, 12, M.bazalt, -9, 0, 0);
  p.box(14.4, 0.5, 12.4, M.kirectasi, -9, 8, 0, { collide: false, uv: 2 });
  p.arches(14, 6, 0.5, 2.2, 4.4, 4, M.ablak, -9, 0, 6.2);
  // Dört bazalt sütun
  for (const [sx, sz] of [[1, 1], [-1, 1], [1, -1], [-1, -1]]) {
    p.cyl(0.42, 2.6, M.bazaltKoyu, sx * 1.4, 0, sz * 1.4, 12);
    p.box(1.1, 0.4, 1.1, M.kirectasi, sx * 1.4, 2.6, sz * 1.4, { collide: false, uv: 2 });
  }
  p.box(4, 0.6, 4, M.bazalt, 0, 3, 0, { collide: false });
  // Minare gövdesi
  p.box(3.6, 15, 3.6, M.bazalt, 0, 3.6, 0, { collide: false });
  for (const f of [8, 13]) p.box(3.9, 0.4, 3.9, M.kirectasi, 0, f, 0, { collide: false, uv: 2 });
  p.box(4.6, 0.5, 4.6, M.kirectasi, 0, 18.6, 0, { collide: false, uv: 2 });
  p.box(2.8, 2.6, 2.8, M.bazalt, 0, 19.1, 0, { collide: false });
  p.add(new THREE.ConeGeometry(2.3, 2.6, 4), M.bazaltKoyu, 0, 23, 0, { rot: new THREE.Euler(0, Math.PI / 4, 0), uv: 3 });
}

/** Ziyaret edilebilir geleneksel ev (müze evler). */
export function konak(p: Place, w: number, d: number, h: number): void {
  const M = p.M;
  p.box(w, h, 5, M.bazalt, 0, 0, -d / 2 + 2.5);
  p.box(4.5, h * 0.8, d - 5, M.bazalt, -w / 2 + 2.25, 0, 2.5);
  p.box(w, 3.6, 0.8, M.bazalt, 0, 0, d / 2 - 0.4);
  p.arches(w * 0.45, h - 0.5, 0.6, w * 0.26, h - 2.2, 1, M.ablak, w * 0.05, 0, -d / 2 + 5.3);
  p.box(w * 0.5, 2.2, 1.4, M.ahsapAcik, w * 0.2, h * 0.55, -d / 2 + 5.6, { collide: false });
  p.add(new THREE.BoxGeometry(w - 6, 0.08, d - 7), M.kirectasi, 1.5, 0.1, 2, { uv: 3, cast: false });
  p.cyl(1.3, 0.6, M.bazalt, 2, 0, 3, 8);
  p.add(new THREE.CylinderGeometry(1.1, 1.1, 0.05, 8), M.su, 2, 0.55, 3, { uv: null, cast: false });
}

/** Osmanlı dönemi iki katlı revaklı resmi bina (eski Adliye). */
export function adliye(p: Place, w: number, d: number): void {
  const M = p.M;
  p.box(w, 11, d, M.bazalt, 0, 0, 0);
  p.arches(w, 5.5, 1, 2.6, 4.4, Math.round(w / 3.6), M.ablak, 0, 0, d / 2 + 0.6);
  p.arches(w, 5.5, 1, 2.2, 3.8, Math.round(w / 3.6), M.ablak, 0, 5.5, d / 2 + 0.6);
  const hip = new THREE.ConeGeometry(Math.hypot(w, d) / 2 + 0.6, 4, 4).rotateY(Math.PI / 4).scale(w / Math.hypot(w, d) * 1.42, 1, d / Math.hypot(w, d) * 1.42);
  p.add(hip, M.kiremit, 0, 13, 0, { uv: 3 });
}

/** Gazi Köşkü: Hevsel'de iki katlı ablak köşk, havuzlu bahçe. */
export function kosk(p: Place): void {
  const M = p.M;
  p.box(16, 7, 12, M.ablak, 0, 0, 0);
  p.arches(16, 5, 0.8, 3, 4, 3, M.ablak, 0, 7, 5.6);
  p.box(16, 5, 6, M.ablak, 0, 7, -3);
  p.box(16.6, 0.5, 12.6, M.kirectasi, 0, 12, 0, { collide: false, uv: 2 });
  p.cyl(4, 0.7, M.bazalt, 0, 0, 14, 8);
  p.add(new THREE.CylinderGeometry(3.6, 3.6, 0.05, 8), M.su, 0, 0.6, 14, { uv: null, cast: false });
  for (const [lx, lz, ww, dd] of [[0, 24, 40, 1], [0, -16, 40, 1], [-20, 4, 1, 40], [20, 4, 1, 40]] as const) p.box(ww, 2.4, dd, M.bazalt, lx, 0, lz);
}
