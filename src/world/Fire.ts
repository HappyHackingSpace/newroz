import * as THREE from 'three';
import { glowTexture } from './textures';

const flameVertex = /* glsl */ `
  varying vec2 vUv;
  void main() {
    vUv = uv;
    // Silindirik billboard: alev hep kameraya döner ama dik durur
    vec3 center = (modelMatrix * vec4(0.0, 0.0, 0.0, 1.0)).xyz;
    float sx = length(modelMatrix[0].xyz);
    float sy = length(modelMatrix[1].xyz);
    vec3 right = normalize(vec3(viewMatrix[0][0], viewMatrix[1][0], viewMatrix[2][0]));
    vec3 world = center + right * position.x * sx + vec3(0.0, 1.0, 0.0) * position.y * sy;
    gl_Position = projectionMatrix * viewMatrix * vec4(world, 1.0);
  }
`;

const flameFragment = /* glsl */ `
  uniform float uTime;
  uniform float uSeed;
  uniform float uIntensity;
  varying vec2 vUv;
  float hash(vec2 p) { return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453); }
  float noise(vec2 p) {
    vec2 i = floor(p), f = fract(p);
    vec2 u = f * f * (3.0 - 2.0 * f);
    return mix(mix(hash(i), hash(i + vec2(1, 0)), u.x), mix(hash(i + vec2(0, 1)), hash(i + vec2(1, 1)), u.x), u.y);
  }
  float fbm(vec2 p) {
    float v = 0.0, a = 0.5;
    for (int i = 0; i < 5; i++) { v += a * noise(p); p *= 2.03; a *= 0.5; }
    return v;
  }
  void main() {
    vec2 uv = vUv;
    float x = uv.x - 0.5;
    float y = uv.y;
    float n = fbm(vec2(x * 3.5 + uSeed, y * 2.6 - uTime * 2.4));
    float n2 = fbm(vec2(x * 7.0 - uSeed, y * 5.0 - uTime * 4.0));
    float width = mix(0.36, 0.02, pow(y, 0.9));
    float dx = abs(x + (n - 0.5) * 0.35 * y);
    float shape = 1.0 - smoothstep(width * 0.35, width, dx);
    float fade = smoothstep(1.0, 0.25, y + (n2 - 0.5) * 0.55) * smoothstep(0.0, 0.06, y);
    float body = clamp(shape * fade, 0.0, 1.0);
    vec3 col = mix(vec3(0.9, 0.12, 0.01), vec3(1.0, 0.55, 0.08), body);
    col = mix(col, vec3(1.0, 0.92, 0.65), pow(body, 3.0));
    float a = body * uIntensity;
    gl_FragColor = vec4(col * a * 2.2, a);
  }
`;

const smokeTex = glowTexture('rgba(60,56,52,0.55)', 'rgba(40,38,36,0.22)');
const glowTex = glowTexture('rgba(255,210,140,0.9)', 'rgba(255,110,30,0.35)');

interface Puff {
  s: THREE.Sprite;
  life: number;
  max: number;
  vx: number;
}

/** Gerçekçi ateş: gürültü tabanlı alev, ışık, kıvılcım ve duman. */
export class Fire {
  readonly group = new THREE.Group();
  private readonly flames: THREE.Mesh[] = [];
  private readonly mats: THREE.ShaderMaterial[] = [];
  readonly light: THREE.PointLight | null;
  private readonly embers: THREE.Points;
  private readonly emberVel: Float32Array;
  private readonly puffs: Puff[] = [];
  private readonly glow: THREE.Sprite;
  private t = Math.random() * 100;
  private grow = 0;
  /** 0 = sönük, 1 = tam yanıyor */
  intensity = 1;
  private target = 1;

  constructor(readonly size = 1, withLight = true, private readonly smoke = true) {
    const geo = new THREE.PlaneGeometry(1, 1).translate(0, 0.5, 0);
    for (let i = 0; i < 3; i++) {
      const mat = new THREE.ShaderMaterial({
        vertexShader: flameVertex,
        fragmentShader: flameFragment,
        uniforms: { uTime: { value: 0 }, uSeed: { value: Math.random() * 50 + i * 13 }, uIntensity: { value: 1 } },
        transparent: true,
        depthWrite: false,
        blending: THREE.AdditiveBlending,
        fog: false,
      });
      const m = new THREE.Mesh(geo, mat);
      m.scale.set(1.2 - i * 0.2, 2.2 - i * 0.3, 1);
      m.position.set((i - 1) * 0.12, 0, (i - 1) * 0.08);
      m.frustumCulled = false;
      this.flames.push(m);
      this.mats.push(mat);
      this.group.add(m);
    }

    this.glow = new THREE.Sprite(new THREE.SpriteMaterial({ map: glowTex, blending: THREE.AdditiveBlending, depthWrite: false, transparent: true }));
    this.glow.scale.set(4, 4, 1);
    this.glow.position.y = 0.8;
    this.group.add(this.glow);

    this.light = withLight ? new THREE.PointLight(0xff8a3a, 0, 30 * size, 1.8) : null;
    if (this.light) {
      this.light.position.y = 1.4;
      this.group.add(this.light);
    }

    const N = 50;
    const pos = new Float32Array(N * 3);
    this.emberVel = new Float32Array(N);
    for (let i = 0; i < N; i++) this.resetEmber(pos, i, true);
    const g = new THREE.BufferGeometry();
    g.setAttribute('position', new THREE.BufferAttribute(pos, 3));
    this.embers = new THREE.Points(
      g,
      new THREE.PointsMaterial({ color: 0xffa040, size: 0.07, transparent: true, blending: THREE.AdditiveBlending, depthWrite: false }),
    );
    this.group.add(this.embers);
    this.group.scale.setScalar(0.001);
  }

  /** Ateşi yak / söndür (yumuşak geçiş). */
  setLit(lit: boolean, instant = false): void {
    this.target = lit ? 1 : 0;
    if (instant) {
      this.grow = this.target;
      this.intensity = this.target;
    }
  }

  private resetEmber(pos: Float32Array, i: number, randomY = false): void {
    pos[i * 3] = (Math.random() - 0.5) * 0.5;
    pos[i * 3 + 1] = randomY ? Math.random() * 3 : 0.5;
    pos[i * 3 + 2] = (Math.random() - 0.5) * 0.5;
    this.emberVel[i] = 0.8 + Math.random() * 1.6;
  }

  update(dt: number): void {
    this.t += dt;
    this.grow += (this.target - this.grow) * Math.min(1, dt * 1.6);
    this.intensity = this.grow;
    const vis = this.grow > 0.01;
    this.group.visible = vis;
    if (!vis) return;
    this.group.scale.setScalar(this.size * (0.15 + 0.85 * this.grow));

    const flicker = 0.85 + Math.sin(this.t * 13) * 0.08 + Math.sin(this.t * 7.7) * 0.06 + Math.random() * 0.06;
    for (const m of this.mats) {
      m.uniforms.uTime.value = this.t;
      m.uniforms.uIntensity.value = this.grow;
    }
    (this.glow.material as THREE.SpriteMaterial).opacity = 0.55 * flicker * this.grow;
    if (this.light) this.light.intensity = 60 * this.size * flicker * this.grow;

    const attr = this.embers.geometry.getAttribute('position') as THREE.BufferAttribute;
    const p = attr.array as Float32Array;
    for (let i = 0; i < this.emberVel.length; i++) {
      p[i * 3 + 1] += this.emberVel[i] * dt;
      p[i * 3] += Math.sin(this.t * 3 + i) * dt * 0.25;
      if (p[i * 3 + 1] > 2.5 + (i % 4)) this.resetEmber(p, i);
    }
    attr.needsUpdate = true;

    // Duman
    if (this.smoke && this.puffs.length < 10 && Math.random() < dt * 4) {
      const s = new THREE.Sprite(new THREE.SpriteMaterial({ map: smokeTex, transparent: true, depthWrite: false, opacity: 0 }));
      s.position.set((Math.random() - 0.5) * 0.3, 1.8, (Math.random() - 0.5) * 0.3);
      this.group.add(s);
      this.puffs.push({ s, life: 0, max: 3 + Math.random() * 2, vx: (Math.random() - 0.3) * 0.4 });
    }
    for (let i = this.puffs.length - 1; i >= 0; i--) {
      const pf = this.puffs[i];
      pf.life += dt;
      const k = pf.life / pf.max;
      pf.s.position.y += dt * 1.2;
      pf.s.position.x += pf.vx * dt;
      pf.s.scale.setScalar(0.8 + k * 3.5);
      (pf.s.material as THREE.SpriteMaterial).opacity = Math.sin(Math.PI * k) * 0.35 * this.grow;
      if (k >= 1) {
        this.group.remove(pf.s);
        pf.s.material.dispose();
        this.puffs.splice(i, 1);
      }
    }
  }
}

/** Örs üzerindeki çekiç kıvılcımları. */
export class Sparks {
  readonly points: THREE.Points;
  private readonly vel: Float32Array;
  private readonly life: Float32Array;
  private cursor = 0;

  constructor(private readonly max = 240) {
    const pos = new Float32Array(max * 3).fill(-999);
    this.vel = new Float32Array(max * 3);
    this.life = new Float32Array(max);
    const g = new THREE.BufferGeometry();
    g.setAttribute('position', new THREE.BufferAttribute(pos, 3));
    this.points = new THREE.Points(
      g,
      new THREE.PointsMaterial({ color: 0xffc070, size: 0.06, transparent: true, blending: THREE.AdditiveBlending, depthWrite: false }),
    );
    this.points.frustumCulled = false;
  }

  emit(at: THREE.Vector3, count: number): void {
    const p = this.points.geometry.getAttribute('position').array as Float32Array;
    for (let n = 0; n < count; n++) {
      const i = this.cursor;
      this.cursor = (this.cursor + 1) % this.max;
      p.set([at.x, at.y, at.z], i * 3);
      const a = Math.random() * Math.PI * 2;
      const s = 1.5 + Math.random() * 3.5;
      this.vel.set([Math.cos(a) * s, 1.5 + Math.random() * 3.5, Math.sin(a) * s], i * 3);
      this.life[i] = 0.4 + Math.random() * 0.6;
    }
  }

  update(dt: number): void {
    const attr = this.points.geometry.getAttribute('position') as THREE.BufferAttribute;
    const p = attr.array as Float32Array;
    for (let i = 0; i < this.max; i++) {
      if (this.life[i] <= 0) continue;
      this.life[i] -= dt;
      this.vel[i * 3 + 1] -= 9.8 * dt;
      for (let k = 0; k < 3; k++) p[i * 3 + k] += this.vel[i * 3 + k] * dt;
      if (p[i * 3 + 1] < 0.05) this.vel[i * 3 + 1] *= -0.3;
      if (this.life[i] <= 0) p[i * 3 + 1] = -999;
    }
    attr.needsUpdate = true;
  }
}
