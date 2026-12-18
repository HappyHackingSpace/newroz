import * as THREE from 'three';
import { Sky } from 'three/addons/objects/Sky.js';
import { damp } from '../util';
import { Clouds } from './Clouds';
import { glowTexture } from './textures';

/** Bir bölümün ışık/atmosfer ayarı. */
export interface Lighting {
  /** Güneşin ufuktan yüksekliği (derece). Negatifse gece: ışık aydan gelir. */
  sunElevation: number;
  /** Güneşin yönü (derece, 0 = kuzey, 90 = doğu). */
  sunAzimuth: number;
  turbidity: number;
  rayleigh: number;
  exposure: number;
  keyColor: number;
  keyIntensity: number;
  hemiSky: number;
  hemiGround: number;
  hemiIntensity: number;
  fogColor: number;
  fogDensity: number;
  stars: number;
  /** Fener, pencere ve ocak ışıklarının gücü. */
  lamps: number;
}

const toVec = (elevDeg: number, azimDeg: number) =>
  new THREE.Vector3().setFromSphericalCoords(1, THREE.MathUtils.degToRad(90 - elevDeg), THREE.MathUtils.degToRad(180 - azimDeg));

/**
 * three'nin Sky'ı güneş diskini ~60000, çevresindeki saçılımı onlarca kat
 * parlak üretir; bloom (eşik 1.6) bunu ekranın yarısını kaplayan beyaz bir
 * lekeye çevirir. Görünen gökyüzünde: saçılımı rengi koruyarak bloom eşiğinin
 * altına (en çok 1.5) yumuşakça sıkıştır, diski küçük bir parıltıya indir.
 * Ortam yansıması için ayrı gökyüzü bundan etkilenmez, sahnenin ışığı değişmez.
 */
const GUNES_DISKI = 0.0004;
function gunesiYumusat(sky: Sky): void {
  const m = sky.material;
  const eski = 'vec3 texColor = ( Lin + L0 ) * 0.04 + sundiscColor';
  if (!m.fragmentShader.includes(eski)) {
    console.warn('Sky gölgelendiricisi değişmiş: güneş yumuşatma uygulanamadı');
    return;
  }
  m.fragmentShader = m.fragmentShader
    .replace(
      'void main() {',
      `vec3 gokYumusat( vec3 c ) {
			float m = max( max( c.r, c.g ), c.b );
			if ( m <= 1.0 ) return c;
			return c * ( ( 1.0 + 0.5 * ( 1.0 - exp( -( m - 1.0 ) / 0.5 ) ) ) / m );
		}

		void main() {`,
    )
    .replace(eski, `vec3 texColor = gokYumusat( ( Lin + L0 ) * 0.04 ) + sundiscColor * ${GUNES_DISKI.toFixed(4)}`);
}

/**
 * Fiziksel gökyüzü (atmosfer saçılımı), güneş/ay ışığı, yıldızlar ve
 * gökyüzünden üretilen ortam yansıması (metaller ve taşlar gerçekçi parlasın diye).
 */
export class SkySystem {
  readonly key = new THREE.DirectionalLight(0xffffff, 3);
  readonly hemi = new THREE.HemisphereLight(0xffffff, 0x443322, 1);
  readonly sunDir = new THREE.Vector3(0, 1, 0);
  private readonly sky = new Sky();
  private readonly skyScene = new THREE.Scene();
  private readonly pmrem: THREE.PMREMGenerator;
  private envRT: THREE.WebGLRenderTarget | null = null;
  private readonly stars: THREE.Points;
  private readonly moon: THREE.Mesh;
  private readonly clouds = new Clouds();
  private readonly fog: THREE.FogExp2;
  private cur!: Lighting;
  private target!: Lighting;
  private envDirty = true;
  private envTimer = 0;

  constructor(private readonly renderer: THREE.WebGLRenderer, private readonly scene: THREE.Scene, initial: Lighting) {
    this.pmrem = new THREE.PMREMGenerator(renderer);
    this.sky.scale.setScalar(4500);
    gunesiYumusat(this.sky);
    scene.add(this.sky);
    this.skyScene.add(new Sky());
    (this.skyScene.children[0] as Sky).scale.setScalar(4500);

    this.fog = new THREE.FogExp2(initial.fogColor, initial.fogDensity);
    scene.fog = this.fog;

    this.key.castShadow = true;
    this.key.shadow.mapSize.set(4096, 4096);
    this.key.shadow.bias = -0.0004;
    // One shadow texel is 140 m / 4096 ≈ 3.4 cm, so 3 texels give a ~10 cm penumbra
    this.key.shadow.radius = 3;
    this.key.shadow.normalBias = 0.04;
    Object.assign(this.key.shadow.camera, { left: -70, right: 70, top: 70, bottom: -70, near: 1, far: 500 });
    scene.add(this.key, this.key.target, this.hemi);

    // Yıldızlar
    const n = 2500;
    const pos = new Float32Array(n * 3);
    for (let i = 0; i < n; i++) {
      const v = new THREE.Vector3().setFromSphericalCoords(1800, Math.acos(Math.random() * 0.95), Math.random() * Math.PI * 2);
      pos.set([v.x, v.y, v.z], i * 3);
    }
    const g = new THREE.BufferGeometry();
    g.setAttribute('position', new THREE.BufferAttribute(pos, 3));
    this.stars = new THREE.Points(
      g,
      new THREE.PointsMaterial({ color: 0xfff6e8, size: 2.2, sizeAttenuation: false, transparent: true, opacity: 0, fog: false, depthWrite: false }),
    );
    scene.add(this.stars);

    // Ay
    this.moon = new THREE.Mesh(
      new THREE.SphereGeometry(30, 32, 16),
      new THREE.MeshBasicMaterial({ color: 0xf4eedf, fog: false, transparent: true }),
    );
    const halo = new THREE.Sprite(
      new THREE.SpriteMaterial({ map: glowTexture('rgba(220,230,255,0.6)', 'rgba(120,140,200,0.15)'), fog: false, depthWrite: false, blending: THREE.AdditiveBlending }),
    );
    halo.scale.setScalar(260);
    this.moon.add(halo);
    scene.add(this.moon);
    scene.add(this.clouds.group);

    this.set(initial, true);
  }

  /** Yeni bölümün ışığına yumuşakça geç. instant: hemen uygula. */
  set(l: Lighting, instant = false): void {
    this.target = { ...l };
    if (instant || !this.cur) this.cur = { ...l };
    this.envDirty = true;
  }

  get lamps(): number {
    return this.cur.lamps;
  }

  get isNight(): boolean {
    return this.cur.sunElevation < 0;
  }

  update(dt: number, focus: THREE.Vector3): void {
    const k = damp(1.4, dt);
    const c = this.cur;
    const t = this.target;
    for (const key of Object.keys(t) as (keyof Lighting)[]) {
      if (key.endsWith('Color') || key === 'hemiSky' || key === 'hemiGround') {
        c[key] = new THREE.Color(c[key]).lerp(new THREE.Color(t[key]), k).getHex();
      } else {
        c[key] += (t[key] - c[key]) * k;
      }
    }

    // Gökyüzü
    this.sunDir.copy(toVec(c.sunElevation, c.sunAzimuth));
    this.applySky(this.sky, c);
    this.renderer.toneMappingExposure = c.exposure;
    this.fog.color.setHex(c.fogColor);
    this.fog.density = c.fogDensity;
    (this.stars.material as THREE.PointsMaterial).opacity = c.stars;
    this.clouds.update(dt, c.sunElevation, c.keyColor);

    // Ana ışık: gündüz güneş, gece ay
    const night = c.sunElevation < 0;
    const lightDir = night ? toVec(38, c.sunAzimuth + 180) : this.sunDir;
    this.moon.position.copy(toVec(38, c.sunAzimuth + 180).multiplyScalar(1700));
    (this.moon.material as THREE.MeshBasicMaterial).opacity = THREE.MathUtils.clamp(-c.sunElevation / 6, 0, 1);
    this.key.color.setHex(c.keyColor);
    this.key.intensity = c.keyIntensity;
    this.hemi.color.setHex(c.hemiSky);
    this.hemi.groundColor.setHex(c.hemiGround);
    this.hemi.intensity = c.hemiIntensity;

    // Gölge kamerası odak noktasını izler (dev haritada keskin gölge)
    const snap = 4;
    const fx = Math.round(focus.x / snap) * snap;
    const fz = Math.round(focus.z / snap) * snap;
    this.key.target.position.set(fx, 0, fz);
    this.key.position.set(fx, 0, fz).addScaledVector(lightDir, 220);

    // Ortam yansımasını arada bir yenile
    this.envTimer -= dt;
    if (this.envDirty && this.envTimer <= 0) {
      this.envTimer = 0.6;
      const close = Math.abs(c.sunElevation - t.sunElevation) < 0.5 && Math.abs(c.exposure - t.exposure) < 0.02;
      if (close) this.envDirty = false;
      this.rebuildEnv(c);
    }
  }

  private applySky(sky: Sky, l: Lighting): void {
    const u = sky.material.uniforms;
    u.turbidity.value = l.turbidity;
    u.rayleigh.value = l.rayleigh;
    u.mieCoefficient.value = 0.004;
    u.mieDirectionalG.value = 0.82;
    u.sunPosition.value.copy(toVec(l.sunElevation, l.sunAzimuth));
  }

  private rebuildEnv(l: Lighting): void {
    this.applySky(this.skyScene.children[0] as Sky, l);
    const prev = this.envRT;
    this.envRT = this.pmrem.fromScene(this.skyScene, 0, 0.1, 5000);
    this.scene.environment = this.envRT.texture;
    // Gece ortam yansıması da kararsın
    this.scene.environmentIntensity = l.sunElevation < 0 ? 0.08 : 0.28;
    prev?.dispose();
  }
}
