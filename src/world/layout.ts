import * as THREE from 'three';
import type { Vec2 } from '../util';

/**
 * Sur İçi'nin planı. Kuzey = -z, doğu = +x, 1 birim ≈ 1 metre (binalar ve insanlar
 * gerçek boyda). Şehrin dış ölçüsü oyun için sıkıştırılmıştır: gerçek surlar ~5,5 km,
 * burada ~1,2 km çevre (doğu-batı ~400 m).
 *
 * Yerler gerçek Diyarbakır'daki konumlarına göre YAKLAŞIK yerleştirilmiştir.
 */
export const OUTER_WALL: Vec2[] = [
  [101, -154], // 0 İçkale kuzey
  [189, -92], // 1 İçkale burnu (Dicle'ye bakar)
  [180, -18], // 2  ─┐ Yeni Kapı
  [154, 53], // 3
  [123, 132], // 4 Keçi Burcu
  [48, 163], // 5  ─┐ Mardin Kapı
  [-48, 167], // 6
  [-102, 152], // 7 Yedi Kardeş Burcu
  [-145, 128], // 8 Evli Beden (Ulu Beden) Burcu
  [-198, 57], // 9  ─┐ Urfa Kapı
  [-211, -9], // 10
  [-180, -88], // 11
  [-97, -136], // 12
  [-31, -143], // 13 ─┐ Dağ Kapı
  [31, -147], // 14
];

/** Büyük burçların köşe indeksleri. */
export const MAJOR_TOWERS = new Set([1, 4, 7, 8]);

export interface GateDef {
  id: string;
  name: string;
  /** Kapının ortasına denk gelen duvar kenarı (i → i+1). */
  edge: number;
}

export const GATES: GateDef[] = [
  { id: 'yeniKapi', name: 'Yeni Kapı', edge: 2 },
  { id: 'mardinKapi', name: 'Mardin Kapı', edge: 5 },
  { id: 'urfaKapi', name: 'Urfa Kapı', edge: 9 },
  { id: 'dagKapi', name: 'Dağ Kapı', edge: 13 },
];

export const GATE_WIDTH = 8;

export function edgeMid(i: number): THREE.Vector3 {
  const [ax, az] = OUTER_WALL[i];
  const [bx, bz] = OUTER_WALL[(i + 1) % OUTER_WALL.length];
  return new THREE.Vector3((ax + bx) / 2, 0, (az + bz) / 2);
}

export const gatePos = (id: string) => edgeMid(GATES.find((g) => g.id === id)!.edge);

/** İçkale iç suru: dış surdan ayrılır, tekrar dış sura bağlanır. */
export const ICKALE_WALL: Vec2[] = [
  [66, -150.5],
  [74, -62],
  [185, -57],
];
/** İçkale'nin bütün alanı (dış sur köşesi + iç sur). */
export const ICKALE_POLY: Vec2[] = [[66, -150.5], [101, -154], [189, -92], [185, -57], [74, -62]];
/** İçkale kapısı (Artuklu Kemeri / Saray Kapı). */
export const ICKALE_GATE = new THREE.Vector3(130, 0, -59.5);
/** Amida Höyük: İçkale'deki eski yerleşim tepesi; Artuklu Sarayı üstünde. */
export const HOYUK = { x: 140, z: -112, r: 30, h: 6 };

const v = (x: number, z: number) => new THREE.Vector3(x, 0, z);

/** Caddeler. */
export const ROAD_GAZI = { from: gatePos('dagKapi'), to: gatePos('mardinKapi'), width: 10 };
export const ROAD_EW = { from: gatePos('urfaKapi'), to: gatePos('yeniKapi'), width: 9 };
const ewZ = (x: number) => ROAD_EW.from.z + ((ROAD_EW.to.z - ROAD_EW.from.z) * (x - ROAD_EW.from.x)) / (ROAD_EW.to.x - ROAD_EW.from.x);
/** Ana yoldan İçkale kapısına çıkan yol. */
export const ROAD_ICKALE = { from: v(130, ewZ(130)), to: v(130, -54), width: 8 };
/** İnönü Caddesi: Gazi'den İçkale kapısına çapraz. */
export const ROAD_INONU = { from: v(0, -104), to: v(124, -54), width: 7 };
export const ROADS = [ROAD_GAZI, ROAD_EW, ROAD_ICKALE, ROAD_INONU];

/** Önemli yerler (dünya koordinatı). Bina konumları City.ts'te bunlardan okunur. */
export const P = {
  dortYol: v(0, ewZ(0)),
  // İçkale
  saray: v(140, -117),
  sarayOnu: v(140, -102),
  suleymanCamii: v(96, -122),
  aziz: v(98, -80),
  adliye: v(160, -74),
  // Merkez
  uluCami: v(40, -24),
  mesudiye: v(80, -30),
  zinciriye: v(40, -64),
  hasanPasa: v(-30, -22),
  demirhane: v(34, 50),
  ors: v(33, 50.6),
  dortAyakli: v(78, 42),
  surpGiragos: v(80, 96),
  meryemAna: v(-112, -22),
  behramPasa: v(-70, 84),
  fatihPasa: v(36, 112),
  nebiCamii: v(14, -126),
  melekAhmet: v(-92, 42),
  iskenderPasa: v(-150, 46),
  deliller: v(-28, 142),
  dengbej: v(-50, 4),
  cahitSitki: v(-58, -62),
  ziyaGokalp: v(-28, -84),
  kuyu: v(-168, 6),
  keciBurcu: v(123, 132),
  evliBeden: v(-145, 128),
  yediKardes: v(-102, 152),
  // Dış
  hevsel: v(270, 40),
  gaziKosku: v(300, 330),
  kirklar: v(262, 478),
};

/** Dicle'nin yatağı (kuzeyden güneye). */
export const DICLE = new THREE.CatmullRomCurve3(
  [
    [264, -2000],
    [282, -1140],
    [326, -570],
    [356, -176],
    [378, 88],
    [340, 396],
    [392, 790],
    [352, 1360],
    [374, 2000],
  ].map(([x, z]) => new THREE.Vector3(x, 0, z)),
);
export const DICLE_POINTS = DICLE.getPoints(320);
export const BRIDGE_Z = 420;
