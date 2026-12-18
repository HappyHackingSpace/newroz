import * as THREE from 'three';
import * as T from './textures';

/** Dünyada kullanılan ortak malzemeler (her biri bir kez oluşturulur). */
export function createMaterials() {
  const tas = T.photoTexture('tas_duvar_diff.jpg', {
    filter: 'grayscale(0.85) brightness(0.62) contrast(1.15)',
    rough: 'tas_duvar_rough.jpg',
    normalStrength: 1.6,
  });
  const kirec = T.photoTexture('tas_duvar_diff.jpg', {
    filter: 'sepia(0.35) saturate(0.55) brightness(1.25) contrast(0.9)',
    rough: 'tas_duvar_rough.jpg',
    normalStrength: 2,
  });
  const kaldirim = T.photoTexture('arnavut_kaldirimi_diff.jpg', {
    filter: 'grayscale(0.7) brightness(0.62) contrast(1.15)',
    rough: 'arnavut_kaldirimi_rough.jpg',
    normalStrength: 3,
  });
  const cadde = T.photoTexture('arnavut_kaldirimi_diff.jpg', {
    filter: 'sepia(0.25) brightness(0.95)',
    rough: 'arnavut_kaldirimi_rough.jpg',
    normalStrength: 2.5,
  });
  const cakil = T.photoTexture('cakil_diff.jpg', { filter: 'grayscale(0.9) brightness(1.5) contrast(0.8)', normalStrength: 2 });

  const std = (p: THREE.MeshStandardMaterialParameters) =>
    new THREE.MeshStandardMaterial(Object.fromEntries(Object.entries(p).filter(([, v]) => v !== undefined)));

  return {
    /** Diyarbakır'ın kara bazaltı */
    bazalt: std({ ...tas, color: 0xb0aaa4, roughness: 0.95, metalness: 0, normalScale: new THREE.Vector2(0.8, 0.8) }),
    bazaltKoyu: std({ ...tas, color: 0x84807c, roughness: 0.97, normalScale: new THREE.Vector2(0.9, 0.9) }),
    kirectasi: std({ ...kirec, color: 0xf2e9da, roughness: 0.85 }),
    kaldirim: std({ ...kaldirim, color: 0xd8d2cc, roughness: 0.9 }),
    cadde: std({ ...cadde, color: 0xe6dccb, roughness: 0.85 }),
    toprak: std({ ...cakil, color: 0xffffff, roughness: 1, vertexColors: true }),
    ablak: std({ map: T.ablak(), normalMap: tas.normalMap, roughness: 0.82 }),
    siva: std({ map: T.siva(), color: 0xd8ccb8, roughness: 0.95 }),
    dam: std({ map: T.siva(), color: 0x9c8670, roughness: 1 }),
    ahsap: std({ map: T.ahsap(), roughness: 0.82 }),
    ahsapAcik: std({ map: T.ahsap('#7a5634'), roughness: 0.78 }),
    altin: std({ color: 0xd9a646, metalness: 1, roughness: 0.28 }),
    bakir: std({ color: 0xb8703e, metalness: 0.9, roughness: 0.45 }),
    demir: std({ color: 0x3a3e44, metalness: 0.9, roughness: 0.38 }),
    kilim: std({ map: T.kilim(), roughness: 0.95 }),
    tenteler: [
      ['#8c2d23', '#f0e2c8'],
      ['#234263', '#ebe1cc'],
      ['#b57c2c', '#f3e7ce'],
      ['#3f5e3e', '#ede2cb'],
    ].map(([a, b]) => std({ map: T.tente(a, b), roughness: 0.92, side: THREE.DoubleSide })),
    pencere: std({ color: 0x1a120c, emissive: 0xffb45e, emissiveIntensity: 0, roughness: 0.6 }),
    fener: std({ color: 0xffe2a8, emissive: 0xffa040, emissiveIntensity: 2 }),
    kor: std({ color: 0x401000, emissive: 0xff5a10, emissiveIntensity: 3 }),
    yaprak: std({ color: 0xffffff, roughness: 0.85, flatShading: false }),
    cimen: std({ ...cakil, color: 0x7d9a52, roughness: 1 }),
    kursun: std({ color: 0x8c949a, metalness: 0.7, roughness: 0.42 }),
    kiremit: std({ color: 0x8a4a32, roughness: 0.85 }),
    pencereCam: std({ color: 0x14100c, emissive: 0xffa94d, emissiveIntensity: 0, roughness: 0.4 }),
    su: std({ color: 0x1a3a40, roughness: 0.05, metalness: 0.3 }),
    kutuk: std({ map: T.ahsap('#5a4330'), roughness: 0.95 }),
  };
}

export type Materials = ReturnType<typeof createMaterials>;
