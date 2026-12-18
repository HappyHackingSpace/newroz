import * as THREE from 'three';
import type { Water } from 'three/addons/objects/Water.js';
import { buildCity, type CityResult } from './City';
import { Colliders } from './Colliders';
import { Fire, Sparks } from './Fire';
import { buildNature, type NatureResult } from './Nature';
import { createMaterials, type Materials } from './materials';
import { SkySystem, type Lighting } from './SkySystem';
import { buildWalls, type WallsResult } from './Walls';
import { P } from './layout';

/**
 * Diyarbakır Sur İçi: surlar, şehir, Hevsel, Dicle, dağlar, gökyüzü ve ışık.
 */
export class World {
  readonly root = new THREE.Group();
  readonly colliders = new Colliders();
  readonly sky: SkySystem;
  readonly M: Materials;
  readonly walls: WallsResult;
  readonly city: CityResult;
  readonly nature: NatureResult;
  readonly sparks = new Sparks();
  /** Newroz'da sırayla yakılacak ateşler (ilk ikisi Keçi Burcu ve dört yol). */
  readonly newrozFires: Fire[] = [];
  private readonly allFires: Fire[] = [];
  private t = 0;
  /** Şahmaran'ın kuyusundaki büyülü ışık (0..1). */
  mystic = 0;
  /** Demirhanede çalışılıyor mu (ocak ışığı güçlenir). */
  forgeActive = 0;

  constructor(renderer: THREE.WebGLRenderer, readonly scene: THREE.Scene, initial: Lighting) {
    scene.add(this.root);
    this.sky = new SkySystem(renderer, scene, initial);
    this.M = createMaterials();
    this.walls = buildWalls(this.root, this.M, this.colliders);
    this.city = buildCity(this.root, this.M, this.colliders);
    this.nature = buildNature(this.root, this.M, this.sky.sunDir, this.colliders);
    this.root.add(this.sparks.points);

    this.allFires.push(...this.city.braziers, this.city.forgeFire);
    this.city.forgeFire.setLit(true, true);

    // Newroz ateşleri: Keçi Burcu, dört yol, tüm burçlar, köprü, dağ tepeleri
    const spots: { at: THREE.Vector3; size: number; light: boolean }[] = [
      { at: this.walls.keciBurcuTop, size: 2.4, light: true },
      { at: P.dortYol.clone().setY(0.1), size: 2.4, light: true },
      ...this.walls.towerTops.filter((p) => p !== this.walls.keciBurcuTop).map((at, i) => ({ at, size: 1.4, light: i % 6 === 0 })),
      { at: this.nature.bridgeTop, size: 1.8, light: true },
      ...this.nature.peaks.map((at, i) => ({ at, size: i === 0 ? 4 : 14, light: i === 0 })),
    ];
    for (const s of spots) {
      const f = new Fire(s.size, s.light, true);
      f.group.position.copy(s.at);
      f.setLit(false, true);
      this.root.add(f.group);
      this.newrozFires.push(f);
      this.allFires.push(f);
    }
  }

  get water(): Water {
    return this.nature.water;
  }

  setBraziers(lit: boolean): void {
    this.city.braziers.forEach((b) => b.setLit(lit));
  }

  update(dt: number, focus: THREE.Vector3): void {
    this.t += dt;
    const t = this.t;
    this.sky.update(dt, focus);
    const lamps = this.sky.lamps;

    const wu = this.water.material.uniforms;
    wu.time.value += dt * 0.6;
    wu.sunDirection.value.copy(this.sky.sunDir.y > 0 ? this.sky.sunDir : new THREE.Vector3(0.3, 0.6, -0.7).normalize());

    for (const f of this.allFires) f.update(dt);
    this.sparks.update(dt);

    // Fenerler, pencereler, ocak
    (this.M.fener as THREE.MeshStandardMaterial).emissiveIntensity = 0.3 + lamps * 3;
    this.city.windowMats.forEach((m, i) => (m.emissiveIntensity = lamps * (0.8 + i * 0.6) * (0.92 + Math.sin(t * 3 + i) * 0.04)));
    this.city.lampLights.forEach((l, i) => (l.intensity = lamps * 30 * (0.95 + Math.sin(t * 7 + i * 2) * 0.05)));
    this.city.forgeLight.intensity = (25 + this.forgeActive * 35) * (0.85 + Math.sin(t * 9.5) * 0.1 + Math.random() * 0.05);

    // Şahmaran kuyusu
    this.city.wellLight.intensity = this.mystic * 18 * (0.9 + Math.sin(t * 2.2) * 0.1);
    (this.city.wellWater.material as THREE.MeshStandardMaterial).emissiveIntensity = this.mystic * 1.6;

    // Kuşlar ve toz
    for (const b of this.nature.birds) {
      const u = b.userData;
      u.a += dt * u.sp;
      b.position.set(Math.sin(u.a) * u.rad + 20, u.h + Math.sin(t * 2 + u.a) * 0.8, Math.cos(u.a) * u.rad - 10);
      b.rotation.y = u.a + Math.PI / 2;
      const flap = Math.sin(t * 9 + u.a * 4) * 0.6;
      u.l.rotation.z = flap;
      u.r.rotation.z = -flap;
    }
    this.nature.dust.rotation.y += dt * 0.01;
    (this.nature.dust.material as THREE.PointsMaterial).opacity = this.sky.isNight ? 0.08 : 0.35;
  }
}
