import * as THREE from 'three';
import { fbm2, pointInPolygon, seededRandom } from '../util';
import { StaticBatch } from './batch';
import * as B from './buildings';
import type { Colliders } from './Colliders';
import { Fire } from './Fire';
import { HOYUK, ICKALE_GATE, ICKALE_POLY, OUTER_WALL, P, ROAD_EW, ROAD_GAZI, ROADS } from './layout';
import type { Materials } from './materials';

export interface CityResult {
  braziers: Fire[];
  forgeFire: Fire;
  forgeLight: THREE.PointLight;
  wellLight: THREE.PointLight;
  lampLights: THREE.PointLight[];
  windowMats: THREE.MeshStandardMaterial[];
  anvilTop: THREE.Vector3;
  wellWater: THREE.Mesh;
}

const rand = seededRandom(1984);

type Road = { from: THREE.Vector3; to: THREE.Vector3; width: number };
function roadDist(x: number, z: number, r: Road): number {
  const dx = r.to.x - r.from.x;
  const dz = r.to.z - r.from.z;
  const t = Math.max(0, Math.min(1, ((x - r.from.x) * dx + (z - r.from.z) * dz) / (dx * dx + dz * dz)));
  return Math.hypot(x - (r.from.x + dx * t), z - (r.from.z + dz * t));
}
const nearRoad = (x: number, z: number, m: number) => ROADS.some((r) => roadDist(x, z, r) < r.width / 2 + m);

function wallDist(x: number, z: number): number {
  let best = Infinity;
  for (let i = 0; i < OUTER_WALL.length; i++) {
    const [ax, az] = OUTER_WALL[i];
    const [bx, bz] = OUTER_WALL[(i + 1) % OUTER_WALL.length];
    best = Math.min(best, roadDist(x, z, { from: new THREE.Vector3(ax, 0, az), to: new THREE.Vector3(bx, 0, bz), width: 0 }));
  }
  return best;
}

export function buildCity(root: THREE.Object3D, M: Materials, col: Colliders): CityResult {
  const b = new StaticBatch();
  const place = (x: number, z: number, rot = 0, y = 0) => new B.Place(b, M, col, x, z, rot, y);
  /** Anıtların kapladığı alan (evler buraya girmesin). */
  const reserved: { x: number; z: number; r: number }[] = [];
  const reserve = (v: THREE.Vector3, r: number) => reserved.push({ x: v.x, z: v.z, r });
  const treeSpots: THREE.Vector3[] = [];

  // --- Zemin: Sur İçi bazalt kaldırımı, İçkale çimen ---
  const shape = new THREE.Shape(OUTER_WALL.map(([x, z]) => new THREE.Vector2(x, -z)));
  b.add(new THREE.ShapeGeometry(shape).rotateX(-Math.PI / 2), M.kaldirim, { pos: [0, 0.03, 0], uv: 3.5, cast: false });
  const ick = new THREE.Shape(ICKALE_POLY.map(([x, z]) => new THREE.Vector2(x, -z)));
  b.add(new THREE.ShapeGeometry(ick).rotateX(-Math.PI / 2), M.cimen, { pos: [0, 0.05, 0], uv: 6, cast: false });

  // Caddeler ve meydan
  for (const [i, r] of ROADS.entries()) {
    const len = r.from.distanceTo(r.to) + 4;
    const mid = r.from.clone().add(r.to).multiplyScalar(0.5);
    const rot = -Math.atan2(r.to.z - r.from.z, r.to.x - r.from.x);
    b.add(new THREE.BoxGeometry(len, 0.08, r.width), M.cadde, { pos: [mid.x, 0.07 + i * 0.004, mid.z], rotY: rot, uv: 3, cast: false });
  }
  b.add(new THREE.CylinderGeometry(15, 15, 0.09, 48), M.cadde, { pos: [P.dortYol.x, 0.09, P.dortYol.z], uv: 3, cast: false });
  reserve(P.dortYol, 20);

  // ================= İÇKALE =================
  // Artuklu Sarayı (Dehak'ın sarayı) Amida Höyük'ün tepesinde
  const sp = place(P.saray.x, P.saray.z, 0, HOYUK.h);
  sp.box(26, 1.2, 17, M.bazaltKoyu, 0, 0, 0, { collide: false });
  sp.box(22, 10, 11, M.ablak, 0, 1.2, -1, { collide: false });
  sp.arches(22, 12, 1.4, 6.5, 9.5, 1, M.kirectasi, 0, 1.2, 5.2);
  sp.box(15, 4.5, 8, M.bazalt, 0, 11.2, -2, { collide: false });
  sp.box(22.6, 0.5, 11.6, M.altin, 0, 11.2, -1, { collide: false, uv: null });
  for (const x of [-8, -4.8, 4.8, 8]) {
    sp.cyl(0.5, 9, M.kirectasi, x, 1.2, 7.2, 16, false);
    sp.box(1.4, 0.6, 1.4, M.kirectasi, x, 10.2, 7.2, { collide: false, uv: 2 });
  }
  sp.box(5, 22, 5, M.ablak, 14.5, 0, -2, { collide: false });
  sp.add(new THREE.ConeGeometry(3.8, 4.5, 4), M.bazaltKoyu, 14.5, 24.2, -2, { rot: new THREE.Euler(0, Math.PI / 4, 0), uv: 3 });
  const sc = sp.at(0, 0, -1);
  col.addBox(sc.x, sc.z, 23, 12);
  col.addBox(sp.at(14.5, 0, -2).x, sp.at(14.5, 0, -2).z, 5, 5);
  for (const x of [-8, -4.8, 4.8, 8]) col.addCircle(sp.at(x, 0, 7.2).x, sp.at(x, 0, 7.2).z, 0.6);
  const braziers: Fire[] = [];
  for (const x of [-6, 6]) {
    sp.cyl(0.5, 1.8, M.altin, x, 0, 11, 10);
    const f = new Fire(0.85, true, true);
    f.group.position.copy(sp.at(x, 1.8, 11));
    root.add(f.group);
    braziers.push(f);
  }

  // Hz. Süleyman Camii (Nasuhiye, 1155–1160): uzun harim, avlu, yüksek kare minare, türbe
  const sl = place(P.suleymanCamii.x, P.suleymanCamii.z, 0);
  sl.box(34, 10, 11, M.bazalt, 0, 0, 10);
  sl.box(34.4, 0.5, 11.4, M.kirectasi, 0, 10, 10, { collide: false, uv: 2 });
  sl.arches(34, 9, 0.8, 3, 6.4, 7, M.ablak, 0, 0, 4.2);
  for (const [lx, lz, w, d] of [[0, -12, 34, 1.2], [-17, -2, 1.2, 20], [17, -2, 1.2, 20]] as const) sl.box(w, 5, d, M.bazalt, lx, 0, lz);
  B.minareKare(sl, -15, -9, 5.2, 34);
  B.kubbe(sl, 12, 0, -6, 3.2, 4.5);
  sl.box(7, 4.5, 7, M.bazalt, 12, 0, -6, { collide: true });
  sl.add(new THREE.BoxGeometry(30, 0.08, 18), M.kirectasi, 0, 0.1, -2, { uv: 3, cast: false });
  reserve(P.suleymanCamii, 24);

  // Aziz Giorgis (Saint George) Kilisesi
  B.kilise(place(P.aziz.x, P.aziz.z, -Math.PI / 2), { w: 13, d: 20, h: 10, kule: 0, apsis: 1 });
  B.kubbe(place(P.aziz.x, P.aziz.z), 0, 10, 0, 4, 1.5);
  reserve(P.aziz, 16);

  // Eski Adliye (Osmanlı)
  B.adliye(place(P.adliye.x, P.adliye.z, 0), 30, 13);
  reserve(P.adliye, 18);

  // ================= MERKEZ =================
  B.uluCami(place(P.uluCami.x, P.uluCami.z, 0));
  reserve(P.uluCami.clone().setZ(P.uluCami.z + 3), 42);
  B.medrese(place(P.mesudiye.x + 12, P.mesudiye.z - 4, -Math.PI / 2), 22, 24);
  reserve(P.mesudiye.clone().setX(P.mesudiye.x + 12), 16);
  B.medrese(place(P.zinciriye.x, P.zinciriye.z, Math.PI), 18, 20);
  reserve(P.zinciriye, 14);
  B.han(place(P.hasanPasa.x, P.hasanPasa.z, Math.PI / 2), 40, 36);
  reserve(P.hasanPasa, 28);
  B.dortAyakli(place(P.dortAyakli.x, P.dortAyakli.z, 0));
  reserve(P.dortAyakli.clone().setX(P.dortAyakli.x - 4), 16);

  // Kiliseler (apsis doğuya)
  B.kilise(place(P.surpGiragos.x, P.surpGiragos.z, -Math.PI / 2), { w: 24, d: 38, h: 13, kule: 22, apsis: 5 });
  reserve(P.surpGiragos, 30);
  B.kilise(place(P.meryemAna.x, P.meryemAna.z, -Math.PI / 2), { w: 15, d: 24, h: 10, kule: 16, apsis: 3 });
  reserve(P.meryemAna, 22);

  // Osmanlı camileri (son cemaat yeri kuzeye)
  B.osmanliCami(place(P.behramPasa.x, P.behramPasa.z, Math.PI), { w: 18, h: 10, domeR: 8, minH: 32 });
  reserve(P.behramPasa, 22);
  B.osmanliCami(place(P.fatihPasa.x, P.fatihPasa.z, Math.PI), { w: 16, h: 9, domeR: 7, minH: 28 });
  reserve(P.fatihPasa, 20);
  B.osmanliCami(place(P.melekAhmet.x, P.melekAhmet.z, Math.PI), { w: 14, h: 9, domeR: 6, minH: 26 });
  reserve(P.melekAhmet, 18);
  B.osmanliCami(place(P.iskenderPasa.x, P.iskenderPasa.z, Math.PI), { w: 14, h: 9, domeR: 6, minH: 26, mat: M.bazalt });
  reserve(P.iskenderPasa, 18);

  // Nebi Camii (Dağ Kapı'da, ablak kare minare)
  const nb = place(P.nebiCamii.x, P.nebiCamii.z, Math.PI / 2);
  nb.box(14, 8, 12, M.bazalt, 0, 0, 0);
  nb.box(14.4, 0.5, 12.4, M.kirectasi, 0, 8, 0, { collide: false, uv: 2 });
  nb.arches(14, 6, 0.5, 2.2, 4.4, 4, M.ablak, 0, 0, 6.2);
  B.minareKare(nb, -9, -4, 4.2, 24, M.ablak);
  reserve(P.nebiCamii, 16);

  // Hanlar ve müze evler
  B.han(place(P.deliller.x, P.deliller.z, Math.PI / 2), 34, 30);
  reserve(P.deliller, 24);
  for (const v of [P.dengbej, P.cahitSitki, P.ziyaGokalp]) {
    B.konak(place(v.x, v.z, 0), 16, 16, 8);
    reserve(v, 12);
  }

  // ================= BAKIRCILAR ÇARŞISI & DEMİRHANE =================
  const d = P.demirhane;
  const dm = place(d.x, d.z, 0);
  dm.box(10, 5.5, 0.8, M.bazalt, 0, 0, -3.6);
  for (const sx of [-1, 1]) dm.box(0.8, 5.5, 7.2, M.bazalt, sx * 4.6, 0, 0);
  dm.box(10.4, 0.5, 8, M.bazaltKoyu, 0, 5.5, 0.2, { collide: false });
  dm.add(new THREE.BoxGeometry(10.4, 0.25, 2.6), M.ahsap, 0, 4.3, 4.9, { rot: new THREE.Euler(0.25, 0, 0), uv: 2 });
  dm.box(2.4, 1.6, 1.8, M.bazaltKoyu, -2.4, 0, -2.4);
  dm.box(1.6, 0.25, 1.2, M.kor, -2.4, 1.5, -2.3, { collide: false, uv: null });
  dm.box(1.1, 6, 1.1, M.bazaltKoyu, -2.4, 1.6, -2.9, { collide: false });
  const ors = P.ors;
  b.add(new THREE.CylinderGeometry(0.42, 0.48, 0.6, 14), M.kutuk, { pos: [ors.x, 0.3, ors.z], uv: 1 });
  b.add(new THREE.BoxGeometry(0.9, 0.32, 0.38), M.demir, { pos: [ors.x, 0.76, ors.z], uv: null });
  b.add(new THREE.BoxGeometry(0.5, 0.06, 0.06), new THREE.MeshStandardMaterial({ color: 0x331000, emissive: 0xff6a1a, emissiveIntensity: 4 }), { pos: [ors.x, 0.95, ors.z], uv: null });
  col.addCircle(ors.x, ors.z, 0.55);
  dm.cyl(0.5, 0.9, M.ahsap, 2.6, 0, -1.8, 16);
  for (let i = 0; i < 7; i++) dm.add(new THREE.SphereGeometry(0.16 + (i % 3) * 0.05, 16, 12).scale(1, 0.8, 1), M.bakir, -3.6 + i * 1.15, 3.6 - (i % 2) * 0.3, -3.0, { uv: null });
  dm.box(2.6, 0.9, 1.1, M.ahsap, 2.6, 0, 0.6);
  // Çarşının diğer bakırcı dükkânları
  for (let i = 1; i <= 4; i++) {
    for (const s of [-1, 1]) {
      const sx = s * (i * 11);
      const shop = place(d.x + sx, d.z, 0);
      shop.box(10, 5, 0.8, M.bazalt, 0, 0, -3.6);
      for (const ex of [-1, 1]) shop.box(0.8, 5, 7.2, M.bazalt, ex * 4.6, 0, 0);
      shop.box(10.4, 0.5, 8, M.dam, 0, 5, 0.2, { collide: false });
      for (let k = 0; k < 6; k++) shop.add(new THREE.SphereGeometry(0.22, 14, 10).scale(1, 0.8, 1), M.bakir, -3 + k * 1.2, 1 + (k % 2) * 0.9, -3, { uv: null });
      shop.box(3, 0.9, 1, M.ahsap, 0, 0, 1);
    }
  }
  reserve(d, 52);
  const forgeFire = new Fire(0.45, false, true);
  forgeFire.group.position.copy(dm.at(-2.4, 1.6, -2.3));
  root.add(forgeFire.group);
  const forgeLight = new THREE.PointLight(0xff7a2a, 40, 18, 1.6);
  forgeLight.position.copy(dm.at(-1.8, 2.4, -1.2));
  root.add(forgeLight);

  // ================= ŞAHMARAN KUYUSU =================
  const k = P.kuyu;
  b.add(new THREE.CylinderGeometry(2.3, 2.5, 1, 24, 1, true), M.bazalt, { pos: [k.x, 0.5, k.z], uv: 2 });
  b.add(new THREE.TorusGeometry(2.3, 0.32, 10, 32).rotateX(Math.PI / 2), M.bazaltKoyu, { pos: [k.x, 1, k.z], uv: 1 });
  for (const sx of [-1, 1]) b.add(new THREE.CylinderGeometry(0.14, 0.16, 3.4, 8), M.ahsap, { pos: [k.x + sx * 2.1, 2.1, k.z], uv: 2 });
  b.add(new THREE.CylinderGeometry(0.16, 0.16, 4.6, 8).rotateZ(Math.PI / 2), M.ahsap, { pos: [k.x, 3.7, k.z], uv: 2 });
  b.add(new THREE.CylinderGeometry(9, 9, 0.1, 40), M.cadde, { pos: [k.x, 0.05, k.z], uv: 3, cast: false });
  col.addCircle(k.x, k.z, 2.6);
  reserve(k, 14);
  const wellWater = new THREE.Mesh(
    new THREE.CircleGeometry(2.0, 32).rotateX(-Math.PI / 2),
    new THREE.MeshStandardMaterial({ color: 0x0a2a26, roughness: 0.05, metalness: 0.2, emissive: 0x22d4a0, emissiveIntensity: 0 }),
  );
  wellWater.position.set(k.x, 0.6, k.z);
  root.add(wellWater);
  const wellLight = new THREE.PointLight(0x2dd4a0, 0, 26, 1.5);
  wellLight.position.set(k.x + 1.5, 0.9, k.z + 1.5);
  root.add(wellLight);

  // ================= AVLULU EVLER VE DAR SOKAKLAR =================
  const windowMats = [0.6, 1, 1.5].map(() => new THREE.MeshStandardMaterial({ color: 0x120c08, emissive: 0xffa94d, emissiveIntensity: 0, roughness: 0.5 }));
  windowMats.push(M.pencereCam);
  const free = (x: number, z: number, r: number) =>
    pointInPolygon(x, z, OUTER_WALL) &&
    wallDist(x, z) > 8 + r &&
    !pointInPolygon(x, z, ICKALE_POLY) &&
    !nearRoad(x, z, r + 1) &&
    reserved.every((q) => Math.hypot(x - q.x, z - q.z) > q.r + r);

  const occupied: { x: number; z: number; r: number }[] = [];
  const filled = (x: number, z: number) => occupied.some((o) => Math.abs(x - o.x) < o.r + 3 && Math.abs(z - o.z) < o.r + 3 && Math.hypot(x - o.x, z - o.z) < o.r + 4.4);
  const house = (x: number, z: number, w: number, dd: number, rot: number) => {
    const h = 5 + rand() * 4;
    const hp = place(x, z, rot);
    const mat = rand() < 0.2 ? M.siva : M.bazalt;
    const wm = windowMats[Math.floor(rand() * 3)];
    // Arka kanat (iki katlı), yan kanat, sokak duvarı
    hp.box(w, h, 4.4, mat, 0, 0, -dd / 2 + 2.2);
    hp.box(w + 0.2, 0.35, 4.6, M.dam, 0, h, -dd / 2 + 2.2, { collide: false });
    const side = rand() < 0.5 ? -1 : 1;
    const h2 = h * (0.6 + rand() * 0.3);
    hp.box(3.6, h2, dd - 5.2, mat, side * (w / 2 - 1.8), 0, 0.4);
    hp.box(3.8, 0.35, dd - 5, M.dam, side * (w / 2 - 1.8), h2, 0.4, { collide: false });
    const streetTall = rand() < 0.35;
    hp.box(w, streetTall ? h * 0.9 : 3.6, 0.7, mat, 0, 0, dd / 2 - 0.35);
    // Sokak kapısı (kemerli, ahşap)
    hp.arches(2, 3, 0.3, 1.5, 2.7, 1, M.kirectasi, -side * w * 0.2, 0, dd / 2 + 0.05);
    hp.box(1.5, 2.4, 0.12, M.ahsap, -side * w * 0.2, 0, dd / 2 - 0.02, { collide: false, uv: 2 });
    // Avlu, eyvan, pencereler
    hp.add(new THREE.BoxGeometry(w - 4, 0.06, dd - 5), M.kirectasi, -side * 1.8, 0.08, 0.6, { uv: 2.5, cast: false });
    hp.arches(w * 0.35, h * 0.62, 0.4, w * 0.2, h * 0.5, 1, M.ablak, -side * w * 0.15, 0, -dd / 2 + 4.6);
    for (const sx of [-1, 1]) hp.box(0.8, 1, 0.12, wm, sx * w * 0.32 - side * 0.8, h * 0.66, -dd / 2 + 4.45, { collide: false, uv: null });
    if (streetTall) {
      for (const sx of [-1, 1]) hp.box(0.6, 0.8, 0.12, wm, sx * w * 0.3, h * 0.6, dd / 2 + 0.02, { collide: false, uv: null });
      if (rand() < 0.6) hp.box(w * 0.42, 2, 1.1, M.ahsapAcik, side * w * 0.12, h * 0.48, dd / 2 + 0.55, { collide: false, uv: 2 });
    }
    if (rand() < 0.7) treeSpots.push(hp.at(-side * 1.8 + (rand() - 0.5) * 2, 0, 1 + (rand() - 0.5) * 2));
  };

  for (let gx = -215; gx <= 195; gx += 29) {
    for (let gz = -150; gz <= 172; gz += 25) {
      const cx = gx + (fbm2(gx * 0.05, gz * 0.05) - 0.5) * 10;
      const cz = gz + (fbm2(gx * 0.05 + 7, gz * 0.05) - 0.5) * 8;
      const brot = (fbm2(gx * 0.02 + 3, gz * 0.02) - 0.5) * 0.5;
      const right = new THREE.Vector3(Math.cos(brot), 0, -Math.sin(brot));
      const fwd = new THREE.Vector3(Math.sin(brot), 0, Math.cos(brot));
      // Her blokta 2×2 avlulu ev; aralarında dar sokaklar
      for (const [i, j] of [[-1, -1], [1, -1], [-1, 1], [1, 1]]) {
        const w = 10 + rand() * 2.5;
        const dd = 9.5 + rand() * 2;
        const lot = new THREE.Vector3(cx, 0, cz).addScaledVector(right, i * 6.6).addScaledVector(fwd, j * 5.9);
        if (!free(lot.x, lot.z, 6)) continue;
        // Ön yüz bloğun dışına (sokağa) baksın
        house(lot.x, lot.z, w, dd, brot + (j > 0 ? 0 : Math.PI));
        occupied.push({ x: lot.x, z: lot.z, r: 7.2 });
      }
    }
  }

  // Boşluk doldurma: kalan aralara tek katlı küçük evler (dar sokak dokusu)
  for (let x = -214; x <= 194; x += 9) {
    for (let z = -152; z <= 172; z += 8) {
      const jx = x + (rand() - 0.5) * 3;
      const jz = z + (rand() - 0.5) * 3;
      if (!free(jx, jz, 4.2) || filled(jx, jz)) continue;
      const rot = (fbm2(jx * 0.02 + 3, jz * 0.02) - 0.5) * 0.5;
      const w = 6 + rand() * 2;
      const dd = 5.5 + rand() * 2;
      const h = 3.6 + rand() * 2.4;
      const hp = place(jx, jz, rot + (rand() < 0.5 ? 0 : Math.PI / 2));
      hp.box(w, h, dd, rand() < 0.2 ? M.siva : M.bazalt, 0, 0, 0);
      hp.box(w + 0.2, 0.3, dd + 0.2, M.dam, 0, h, 0, { collide: false });
      hp.box(1.2, 2.2, 0.12, M.ahsap, w * 0.2, 0, dd / 2 + 0.02, { collide: false, uv: 2 });
      hp.box(0.6, 0.7, 0.12, windowMats[Math.floor(rand() * 3)], -w * 0.25, h * 0.6, dd / 2 + 0.02, { collide: false, uv: null });
      occupied.push({ x: jx, z: jz, r: 4.6 });
    }
  }

  // Avlu ağaçları (dut, nar, ayva)
  const tg = new THREE.IcosahedronGeometry(1, 2);
  const tp = tg.getAttribute('position');
  for (let i = 0; i < tp.count; i++) {
    const vv = new THREE.Vector3().fromBufferAttribute(tp, i);
    const n = 0.8 + fbm2(vv.x * 2 + 5, vv.y * 2 + vv.z * 2) * 0.45;
    tp.setXYZ(i, vv.x * n, vv.y * n, vv.z * n);
  }
  tg.computeVertexNormals();
  const crowns = new THREE.InstancedMesh(tg, M.yaprak, treeSpots.length);
  const trunks = new THREE.InstancedMesh(new THREE.CylinderGeometry(0.12, 0.2, 1, 7).translate(0, 0.5, 0), M.kutuk, treeSpots.length);
  const m4 = new THREE.Matrix4();
  treeSpots.forEach((t, i) => {
    const s = 0.9 + rand() * 0.8;
    trunks.setMatrixAt(i, m4.compose(t, new THREE.Quaternion(), new THREE.Vector3(s, 2.6 * s, s)));
    crowns.setMatrixAt(i, m4.compose(t.clone().setY(2.6 * s + 1.4 * s), new THREE.Quaternion().setFromEuler(new THREE.Euler(0, rand() * 6, 0)), new THREE.Vector3(2.2 * s, 1.7 * s, 2.2 * s)));
    crowns.setColorAt(i, new THREE.Color().setHSL(0.22 + rand() * 0.06, 0.35 + rand() * 0.15, 0.15 + rand() * 0.07));
  });
  for (const im of [crowns, trunks]) {
    im.castShadow = im.receiveShadow = true;
    root.add(im);
  }

  // ================= ÇARŞI TEZGÂHLARI =================
  const stall = (x: number, z: number, rot: number, i: number) => {
    const s = place(x, z, rot);
    for (const [r, f] of [[-1.6, -1], [1.6, -1], [-1.6, 1], [1.6, 1]]) s.box(0.12, 2.7, 0.12, M.ahsap, r, 0, f, { collide: false, uv: 1 });
    s.add(new THREE.PlaneGeometry(3.7, 2.6).rotateX(-Math.PI / 2 + 0.2), M.tenteler[i % 4], 0, 2.75, 0, { uv: null });
    s.box(3.1, 0.85, 0.95, M.ahsap, 0, 0, -0.4, { uv: 2 });
    s.add(new THREE.PlaneGeometry(1.7, 0.95).rotateX(-Math.PI / 2), M.kilim, 0, 0.87, -0.4, { uv: null, cast: false });
    for (let c = 0; c < 3; c++) s.add(new THREE.SphereGeometry(0.22, 14, 10).scale(1, 0.8, 1), c === 1 ? M.siva : M.bakir, -0.9 + c * 0.9, 1.02, -0.4, { uv: null });
    s.add(new THREE.CylinderGeometry(0.3, 0.36, 0.6, 10), M.kilim, 1.25, 0.3, 0.5, { uv: null });
  };
  const stallOk = (x: number, z: number) => reserved.every((q) => Math.hypot(x - q.x, z - q.z) > q.r + 2) && wallDist(x, z) > 14;
  let si = 0;
  for (let z = ROAD_GAZI.from.z + 16; z <= ROAD_GAZI.to.z - 16; z += 10) {
    if (stallOk(-8, z)) stall(-8, z, Math.PI / 2, si++);
    if (stallOk(8, z)) stall(8, z, -Math.PI / 2, si++);
  }
  for (let x = ROAD_EW.from.x + 20; x <= ROAD_EW.to.x - 20; x += 11) {
    if (Math.abs(x - 130) < 10) continue;
    const t = (x - ROAD_EW.from.x) / (ROAD_EW.to.x - ROAD_EW.from.x);
    const zc = ROAD_EW.from.z + (ROAD_EW.to.z - ROAD_EW.from.z) * t;
    if (stallOk(x, zc - 7.5)) stall(x, zc - 7.5, 0, si++);
    if (stallOk(x, zc + 7.5)) stall(x, zc + 7.5, Math.PI, si++);
  }

  // ================= SOKAK FENERLERİ =================
  const lampPos: THREE.Vector3[] = [];
  for (const r of ROADS) {
    const len = r.from.distanceTo(r.to);
    const dir = r.to.clone().sub(r.from).normalize();
    const nrm = new THREE.Vector3(-dir.z, 0, dir.x);
    for (let t = 10; t < len - 6; t += 22) lampPos.push(r.from.clone().addScaledVector(dir, t).addScaledVector(nrm, ((t / 22) % 2 ? 1 : -1) * (r.width / 2 + 0.6)));
  }
  lampPos.push(new THREE.Vector3(k.x - 6, 0, k.z - 5), new THREE.Vector3(ICKALE_GATE.x - 7, 0, ICKALE_GATE.z + 4), new THREE.Vector3(ICKALE_GATE.x + 7, 0, ICKALE_GATE.z + 4));
  const bulbs = new THREE.InstancedMesh(new THREE.BoxGeometry(0.34, 0.46, 0.34), M.fener, lampPos.length);
  lampPos.forEach((p, i) => {
    b.add(new THREE.CylinderGeometry(0.07, 0.1, 3.6, 6), M.demir, { pos: [p.x, 1.8, p.z], uv: null });
    b.add(new THREE.BoxGeometry(0.5, 0.08, 0.08), M.demir, { pos: [p.x, 3.6, p.z], uv: null });
    bulbs.setMatrixAt(i, new THREE.Matrix4().makeTranslation(p.x, 3.35, p.z));
    col.addCircle(p.x, p.z, 0.2);
  });
  root.add(bulbs);
  const lampLights = [
    new THREE.Vector3(ICKALE_GATE.x - 7, 0, ICKALE_GATE.z + 4),
    new THREE.Vector3(ICKALE_GATE.x + 7, 0, ICKALE_GATE.z + 4),
    new THREE.Vector3(k.x - 6, 0, k.z - 5),
    P.dortYol.clone().add(new THREE.Vector3(-6, 0, -6)),
    P.dortYol.clone().add(new THREE.Vector3(6, 0, 8)),
    P.sarayOnu.clone().add(new THREE.Vector3(0, HOYUK.h, 2)),
  ].map((p) => {
    const l = new THREE.PointLight(0xffa04a, 0, 24, 1.6);
    l.position.set(p.x, p.y + 3.2, p.z);
    root.add(l);
    return l;
  });

  b.build(root);

  return {
    braziers,
    forgeFire,
    forgeLight,
    wellLight,
    lampLights,
    windowMats,
    anvilTop: new THREE.Vector3(ors.x, 0.95, ors.z),
    wellWater,
  };
}
