import * as THREE from 'three';
import { EffectComposer } from 'three/addons/postprocessing/EffectComposer.js';
import { RenderPass } from 'three/addons/postprocessing/RenderPass.js';
import { UnrealBloomPass } from 'three/addons/postprocessing/UnrealBloomPass.js';
import { OutputPass } from 'three/addons/postprocessing/OutputPass.js';
import { GLTFLoader } from 'three/addons/loaders/GLTFLoader.js';
import { DRACOLoader } from 'three/addons/loaders/DRACOLoader.js';
import * as SkeletonUtils from 'three/addons/utils/SkeletonUtils.js';

// ============================================================
// Mezopotamya 0.1 · Bölüm I — Diyarbakır surlarının dibinde kısa bölüm
// ============================================================

// ---------- yardımcılar
let seed = 20;
const rand = (a = 0, b = 1) => { seed = (seed * 16807) % 2147483647; return a + (b - a) * ((seed - 1) / 2147483646); };
const clamp = (v, a, b) => Math.max(a, Math.min(b, v));
const damp = (a, b, l, dt) => a + (b - a) * (1 - Math.exp(-l * dt));
const lerpAngle = (a, b, t) => { const d = ((b - a + Math.PI) % (Math.PI * 2) + Math.PI * 2) % (Math.PI * 2) - Math.PI; return a + d * t; };
const $ = id => document.getElementById(id);
const V3 = THREE.Vector3;

// ---------- render
const renderer = new THREE.WebGLRenderer({ antialias: true });
renderer.setPixelRatio(Math.min(devicePixelRatio, 2));
renderer.setSize(innerWidth, innerHeight);
renderer.shadowMap.enabled = true;
renderer.shadowMap.type = THREE.PCFSoftShadowMap;
renderer.toneMapping = THREE.ACESFilmicToneMapping;
renderer.toneMappingExposure = 1.2;
document.body.prepend(renderer.domElement);
const canvas = renderer.domElement;

const scene = new THREE.Scene();
scene.fog = new THREE.FogExp2(0x7a6262, 0.0105);
const camera = new THREE.PerspectiveCamera(58, innerWidth / innerHeight, 0.1, 900);

const composer = new EffectComposer(renderer);
composer.addPass(new RenderPass(scene, camera));
composer.addPass(new UnrealBloomPass(new THREE.Vector2(innerWidth, innerHeight), 0.45, 0.6, 0.86));
composer.addPass(new OutputPass());
addEventListener('resize', () => {
  camera.aspect = innerWidth / innerHeight; camera.updateProjectionMatrix();
  renderer.setSize(innerWidth, innerHeight); composer.setSize(innerWidth, innerHeight);
});

// ---------- gökyüzü (gün batımı)
const SUN_DIR = new V3(1, 0.07, -0.45).normalize();
const sky = new THREE.Mesh(new THREE.SphereGeometry(800, 32, 16), new THREE.ShaderMaterial({
  side: THREE.BackSide, depthWrite: false, fog: false,
  uniforms: {
    top: { value: new THREE.Color(0x1c2246) }, mid: { value: new THREE.Color(0x7a5a78) },
    hor: { value: new THREE.Color(0xf09a5c) }, sunDir: { value: SUN_DIR },
  },
  vertexShader: `varying vec3 vP; void main(){ vP = normalize(position); gl_Position = projectionMatrix * modelViewMatrix * vec4(position, 1.0); }`,
  fragmentShader: `uniform vec3 top, mid, hor, sunDir; varying vec3 vP;
    void main(){
      float h = vP.y;
      vec3 c = mix(hor, mid, smoothstep(0.0, 0.2, h));
      c = mix(c, top, smoothstep(0.2, 0.65, h));
      float s = max(dot(vP, sunDir), 0.0);
      c += vec3(1.0, 0.6, 0.3) * (pow(s, 600.0) * 6.0 + pow(s, 12.0) * 0.35);
      if (h < 0.0) c = hor * 0.55;
      gl_FragColor = vec4(c, 1.0);
    }`,
}));
scene.add(sky);

// ---------- ışıklar
scene.add(new THREE.HemisphereLight(0x8a90c0, 0x4a3426, 0.9));
const sun = new THREE.DirectionalLight(0xffa868, 2.4);
sun.castShadow = true;
sun.shadow.mapSize.set(2048, 2048);
Object.assign(sun.shadow.camera, { left: -32, right: 32, top: 32, bottom: -32, near: 1, far: 220 });
sun.shadow.bias = -0.0004;
sun.shadow.normalBias = 0.03;
scene.add(sun, sun.target);
const SUN_LIGHT_DIR = new V3(1, 1.0, -0.4).normalize();

// ---------- dokular (kodla çizilen)
function tex(w, h, draw, rx = 1, ry = 1) {
  const c = document.createElement('canvas'); c.width = w; c.height = h;
  draw(c.getContext('2d'), w, h);
  const t = new THREE.CanvasTexture(c);
  t.wrapS = t.wrapT = THREE.RepeatWrapping; t.repeat.set(rx, ry);
  t.colorSpace = THREE.SRGBColorSpace; t.anisotropy = renderer.capabilities.getMaxAnisotropy();
  return t;
}
function speckle(g, w, h, n, a) {
  for (let i = 0; i < n; i++) {
    const v = rand() < 0.5 ? 0 : 255;
    g.fillStyle = `rgba(${v},${v},${v},${rand(0, a)})`;
    g.fillRect(rand(0, w), rand(0, h), rand(1, 3), rand(1, 3));
  }
}
// bazalt (kara taş) blok duvar
const basaltTex = tex(512, 512, (g, w, h) => {
  g.fillStyle = '#121116'; g.fillRect(0, 0, w, h);
  const rows = 8, rh = h / rows;
  for (let r = 0; r < rows; r++) {
    let x = -rand(0, 90);
    while (x < w) {
      const bw = rand(70, 150);
      const lime = rand() < 0.012;
      g.fillStyle = lime ? `hsl(36,16%,${rand(48, 58)}%)` : `hsl(${rand(210, 260)},${rand(3, 8)}%,${rand(14, 26)}%)`;
      for (const ox of [-w, 0, w]) g.fillRect(x + 3 + ox, r * rh + 3, bw - 6, rh - 6);
      g.fillStyle = 'rgba(255,255,255,0.05)';
      for (const ox of [-w, 0, w]) g.fillRect(x + 4 + ox, r * rh + 4, bw - 8, 5);
      x += bw;
    }
  }
  speckle(g, w, h, 9000, 0.12);
});
const limeTex = tex(256, 256, (g, w, h) => {
  g.fillStyle = '#cbb894'; g.fillRect(0, 0, w, h);
  speckle(g, w, h, 4000, 0.1);
  g.strokeStyle = 'rgba(60,40,20,.35)'; g.lineWidth = 2;
  for (let y = 0; y < h; y += 64) { g.beginPath(); g.moveTo(0, y); g.lineTo(w, y); g.stroke(); }
});
const roadTex = tex(512, 512, (g, w, h) => {
  g.fillStyle = '#4e4034'; g.fillRect(0, 0, w, h);
  for (let i = 0; i < 520; i++) {
    const x = rand(0, w), y = rand(0, h), r = rand(8, 20);
    g.fillStyle = `hsl(${rand(20, 38)},${rand(8, 18)}%,${rand(22, 38)}%)`;
    for (const ox of [-w, 0, w]) for (const oy of [-h, 0, h]) {
      g.beginPath(); g.ellipse(x + ox, y + oy, r, r * rand(0.6, 0.9), rand(0, 3), 0, Math.PI * 2); g.fill();
    }
  }
  speckle(g, w, h, 6000, 0.1);
}, 3, 36);
const grassTex = tex(256, 256, (g, w, h) => {
  g.fillStyle = '#3a4223'; g.fillRect(0, 0, w, h);
  for (let i = 0; i < 2600; i++) {
    g.strokeStyle = `hsla(${rand(55, 95)},${rand(25, 45)}%,${rand(18, 38)}%,0.8)`;
    const x = rand(0, w), y = rand(0, h);
    g.beginPath(); g.moveTo(x, y); g.lineTo(x + rand(-2, 2), y - rand(3, 8)); g.stroke();
  }
}, 160, 160);
const woodTex = tex(128, 128, (g, w, h) => {
  g.fillStyle = '#5b3f29'; g.fillRect(0, 0, w, h);
  for (let y = 0; y < h; y += 2) { g.fillStyle = `rgba(0,0,0,${rand(0, 0.25)})`; g.fillRect(0, y, w, 1); }
  g.fillStyle = 'rgba(0,0,0,.5)'; for (let x = 0; x < w; x += 32) g.fillRect(x, 0, 2, h);
});
const stripes = (a, b) => tex(64, 64, (g, w, h) => {
  for (let x = 0; x < w; x += 16) { g.fillStyle = a; g.fillRect(x, 0, 8, h); g.fillStyle = b; g.fillRect(x + 8, 0, 8, h); }
}, 3, 1);
const melonTex = tex(128, 64, (g, w, h) => {
  g.fillStyle = '#25491b'; g.fillRect(0, 0, w, h);
  g.strokeStyle = '#8fb553'; g.lineWidth = 5;
  for (let x = 0; x < w; x += 16) { g.beginPath(); g.moveTo(x, 0); for (let y = 0; y <= h; y += 8) g.lineTo(x + Math.sin(y * 0.5) * 2.5, y); g.stroke(); }
});
const kilimTex = tex(128, 192, (g, w, h) => {
  const cols = ['#8e1f1f', '#c0682a', '#24305e', '#e5d6b0', '#3c1a14'];
  g.fillStyle = '#8e1f1f'; g.fillRect(0, 0, w, h);
  g.fillStyle = '#24305e'; g.fillRect(10, 10, w - 20, h - 20);
  for (let y = 30; y < h - 20; y += 44) {
    for (let x = 24; x < w - 10; x += 40) {
      g.fillStyle = cols[(x + y) % 5 === 0 ? 1 : ((x / 40 + y / 44) | 0) % 4];
      g.beginPath(); g.moveTo(x, y - 18); g.lineTo(x + 16, y); g.lineTo(x, y + 18); g.lineTo(x - 16, y); g.fill();
      g.fillStyle = '#e5d6b0'; g.fillRect(x - 3, y - 3, 6, 6);
    }
  }
  g.fillStyle = '#e5d6b0'; for (let x = 0; x < w; x += 8) { g.fillRect(x, 0, 3, 6); g.fillRect(x, h - 6, 3, 6); }
});
const pusiTex = tex(64, 64, (g, w, h) => {
  g.fillStyle = '#efe9dc'; g.fillRect(0, 0, w, h);
  g.fillStyle = '#18161a';
  for (let y = 0; y < h; y += 8) for (let x = (y / 8) % 2 * 4; x < w; x += 8) g.fillRect(x, y, 4, 4);
});
const plaqueTex = (() => {
  const t = tex(512, 160, (g, w, h) => {
    g.fillStyle = '#cdb994'; g.fillRect(0, 0, w, h); speckle(g, w, h, 3000, 0.12);
    g.strokeStyle = '#6d5535'; g.lineWidth = 6; g.strokeRect(14, 14, w - 28, h - 28);
    g.fillStyle = '#3b2c1a'; g.font = '600 70px Georgia, serif'; g.textAlign = 'center'; g.textBaseline = 'middle';
    g.fillText('DAĞ KAPI', w / 2, h / 2 + 4);
  });
  t.wrapS = t.wrapT = THREE.ClampToEdgeWrapping; return t;
})();

// ---------- malzemeler
const std = (color, o = {}) => new THREE.MeshStandardMaterial({ color, roughness: 0.9, ...o });
const M = {
  basalt: std(0xffffff, { map: basaltTex, bumpMap: basaltTex, bumpScale: 1.4, roughness: 0.93 }),
  lime: std(0xffffff, { map: limeTex }),
  road: std(0xffffff, { map: roadTex }),
  grass: std(0xffffff, { map: grassTex, roughness: 1 }),
  wood: std(0xffffff, { map: woodTex }),
  darkWood: std(0x2b1d13),
  iron: std(0x19191d, { metalness: 0.6, roughness: 0.5 }),
  glow: new THREE.MeshStandardMaterial({ color: 0x331f0e, emissive: 0xffaa55, emissiveIntensity: 6 }),
  windowLit: new THREE.MeshStandardMaterial({ color: 0x2a1a08, emissive: 0xffa04a, emissiveIntensity: 3 }),
  slit: std(0x040405, { roughness: 1 }),
  copper: std(0xb86a3c, { metalness: 0.85, roughness: 0.32 }),
  melon: std(0xffffff, { map: melonTex, roughness: 0.45 }),
  melonIn: std(0xd8304a, { roughness: 0.6 }),
  kilim: std(0xffffff, { map: kilimTex, side: THREE.DoubleSide }),
  fabricRed: std(0xffffff, { map: stripes('#8e2a22', '#e2d3b0'), side: THREE.DoubleSide }),
  fabricBlue: std(0xffffff, { map: stripes('#2c3d6e', '#e2d3b0'), side: THREE.DoubleSide }),
  water: std(0x3e5f6e, { roughness: 0.1, metalness: 0.55 }),
  poplar: std(0x2f4a22), fruitTree: std(0x3c5a2a), trunk: std(0x4a3626),
  wool: std(0xe8e0cc, { roughness: 1 }), sheepFace: std(0x2a2420),
  hill: std(0x5a4a52, { flatShading: true, roughness: 1 }),
  plaster: std(0xb9a27e),
};

// ---------- geometri yardımcıları (dünya ölçeğinde UV)
function boxGeo(w, h, d, tile = 4) {
  const g = new THREE.BoxGeometry(w, h, d), uv = g.attributes.uv;
  const dims = [[d, h], [d, h], [w, d], [w, d], [w, h], [w, h]];
  for (let f = 0; f < 6; f++) for (let i = 0; i < 4; i++) {
    const k = f * 4 + i; uv.setXY(k, uv.getX(k) * dims[f][0] / tile, uv.getY(k) * dims[f][1] / tile);
  }
  return g;
}
function mesh(geo, mat, x, y, z, parent = scene, shadow = true) {
  const m = new THREE.Mesh(geo, mat); m.position.set(x, y, z);
  m.castShadow = shadow; m.receiveShadow = true; parent.add(m); return m;
}
const box = (w, h, d, mat, x, y, z, parent, tile) => mesh(boxGeo(w, h, d, tile), mat, x, y, z, parent);
function cylGeo(rt, rb, h, seg, tile = 4, open = false) {
  const g = new THREE.CylinderGeometry(rt, rb, h, seg, 1, open), uv = g.attributes.uv;
  const circ = Math.PI * 2 * Math.max(rt, rb);
  for (let i = 0; i < uv.count; i++) uv.setXY(i, uv.getX(i) * circ / tile, uv.getY(i) * h / tile);
  return g;
}
const cyl = (rt, rb, h, seg, mat, x, y, z, parent, tile) => mesh(cylGeo(rt, rb, h, seg, tile), mat, x, y, z, parent);

// ---------- çarpışma
const colliders = []; // kutu: {t:'b',x,z,hx,hz,top} · daire: {t:'c',x,z,r,top}

// ============================================================
// DÜNYA
// ============================================================
const WALL_FACE = -9, WALL_BACK = -12.2, WALL_H = 11, GATE_Z = -25;

// zemin + yol
const ground = mesh(new THREE.PlaneGeometry(1200, 1200), M.grass, 0, 0, 0, scene, false);
ground.rotation.x = -Math.PI / 2;
const road = mesh(new THREE.PlaneGeometry(14, 190), M.road, -2, 0.015, -8, scene, false);
road.rotation.x = -Math.PI / 2;

// --- sur duvarları
const towers = [
  { z: 60, r: 4.4, h: 14, seg: 30, band: true },
  { z: 31, r: 4.0, h: 13.5, seg: 12 },
  { z: 4, r: 4.7, h: 14.5, seg: 30, band: true },
  { z: -16.5, r: 3.8, h: 14.2, seg: 28 },
  { z: -33.5, r: 3.8, h: 14.2, seg: 28 },
  { z: -62, r: 5.4, h: 16, seg: 34, band: true },
];
const stops = [110, 60, 31, 4, -16.5, -33.5, -62, -130];
const GW = 2.3, GH = 5.2, GATE_H = WALL_H + 1.6, GL = (33.5 - 16.5) / 2;
const merlons = [], slits = [];
const _o = new THREE.Object3D();
const pushM = (arr, x, y, z, ry = 0) => { _o.position.set(x, y, z); _o.rotation.set(0, ry, 0); _o.updateMatrix(); arr.push(_o.matrix.clone()); };
for (const t of towers) colliders.push({ t: 'c', x: WALL_FACE - 0.8, z: t.z, r: t.r * 1.07, top: t.h });

// Blender'da taş taş modellenen surlar (blender/sur_kit.py → assets/sur.glb).
// Yüklenemezse aşağıdaki kodla üretilen eski duvarlara düşer.
async function loadSur() {
  try {
    const draco = new DRACOLoader().setDecoderPath('https://unpkg.com/three@0.160.0/examples/jsm/libs/draco/gltf/');
    const gltf = await new GLTFLoader().setDRACOLoader(draco).loadAsync('./assets/sur.glb');
    const parts = {};
    gltf.scene.traverse(o => { if (o.isMesh) parts[o.name] = o.geometry; });
    return ['Wall_A', 'Wall_B', 'Tower_Band', 'Tower_Plain', 'Gate'].every(n => parts[n]) ? parts : null;
  } catch (e) { console.warn('sur.glb yüklenemedi, kodla üretilen surlar kullanılıyor', e); return null; }
}
// taş dokusu: köşe rengi (Blender'da pişirilmiş AO dahil) × dünya konumundan gürültü
function stoneMat() {
  const m = new THREE.MeshStandardMaterial({ vertexColors: true, roughness: 0.86, metalness: 0 });
  m.onBeforeCompile = sh => {
    sh.vertexShader = sh.vertexShader
      .replace('#include <common>', '#include <common>\nvarying vec3 vWP;')
      .replace('#include <project_vertex>', '#include <project_vertex>\nvWP = (modelMatrix * vec4(transformed, 1.0)).xyz;');
    sh.fragmentShader = sh.fragmentShader
      .replace('#include <common>', `#include <common>
varying vec3 vWP;
float h3(vec3 p) { p = fract(p * 0.3183099 + 0.1); p *= 17.0; return fract(p.x * p.y * p.z * (p.x + p.y + p.z)); }
float n3(vec3 x) { vec3 i = floor(x), f = fract(x); f = f * f * (3.0 - 2.0 * f);
  return mix(mix(mix(h3(i), h3(i + vec3(1,0,0)), f.x), mix(h3(i + vec3(0,1,0)), h3(i + vec3(1,1,0)), f.x), f.y),
             mix(mix(h3(i + vec3(0,0,1)), h3(i + vec3(1,0,1)), f.x), mix(h3(i + vec3(0,1,1)), h3(i + vec3(1,1,1)), f.x), f.y), f.z); }`)
      .replace('#include <color_fragment>', `#include <color_fragment>
float g = n3(vWP * 7.0) * 0.45 + n3(vWP * 23.0) * 0.3 + n3(vWP * 1.1) * 0.25;
diffuseColor.rgb *= 0.62 + 0.75 * g;`);
  };
  return m;
}
const sur = await loadSur();
if (sur) {
  const mat = stoneMat();
  const put = (geo, x, z, sx = 1, sy = 1, sz = 1, ry = 0) => {
    const m = new THREE.Mesh(geo, mat);
    m.position.set(x, 0, z); m.scale.set(sx, sy, sz); m.rotation.y = ry;
    m.castShadow = m.receiveShadow = true; scene.add(m); return m;
  };
  // duvar modülleri (10 m), iki burç arasını tam dolduracak kadar esnetilir
  let k = 0;
  for (let i = 0; i < stops.length - 1; i++) {
    const a = stops[i], b = stops[i + 1];
    if (a === -16.5) continue;
    const len = a - b, n = Math.ceil(len / 10), step = len / n;
    for (let j = 0; j < n; j++) put(k++ % 2 ? sur.Wall_B : sur.Wall_A, WALL_FACE, a - step * (j + 0.5), 1, 1, step / 10);
  }
  put(sur.Gate, WALL_FACE, GATE_Z);
  towers.forEach((t, i) => put(t.band ? sur.Tower_Band : sur.Tower_Plain, WALL_FACE - 0.8, t.z, t.r / 4.4, t.h / 14, t.r / 4.4, (i % 3 - 1) * 0.25));
} else proceduralSur();

function proceduralSur() {
  for (let i = 0; i < stops.length - 1; i++) {
    const a = stops[i], b = stops[i + 1];
    if (a === -16.5) continue; // kapı bölümü ayrı
    box(WALL_FACE - WALL_BACK, WALL_H, a - b, M.basalt, (WALL_FACE + WALL_BACK) / 2, WALL_H / 2, (a + b) / 2);
  }


  {
    const s = new THREE.Shape();
    s.moveTo(-GL, 0); s.lineTo(-GW, 0); s.lineTo(-GW, GH);
    s.absarc(0, GH, GW, Math.PI, 0, true);
    s.lineTo(GW, 0); s.lineTo(GL, 0); s.lineTo(GL, GATE_H); s.lineTo(-GL, GATE_H); s.lineTo(-GL, 0);
    const g = new THREE.ExtrudeGeometry(s, { depth: WALL_FACE - WALL_BACK, bevelEnabled: false, curveSegments: 24 });
    const uv = g.attributes.uv; for (let i = 0; i < uv.count; i++) uv.setXY(i, uv.getX(i) / 4, uv.getY(i) / 4);
    g.rotateY(Math.PI / 2);
    mesh(g, M.basalt, WALL_BACK, 0, GATE_Z);

    // ablak (siyah-beyaz dizili) kemer taşları
    const n = 13;
    for (let i = 0; i < n; i++) {
      const a = Math.PI * (i + 0.5) / n, R = GW + 0.32;
      const v = box(0.3, 0.64, R * Math.PI / n + 0.02, i % 2 ? M.lime : M.basalt,
        WALL_FACE + 0.12, GH + Math.sin(a) * R, GATE_Z + Math.cos(a) * R, scene, 1);
      v.rotation.x = Math.PI / 2 - a;
    }
    for (const side of [-1, 1]) for (let j = 0; j < 8; j++) {
      box(0.3, 0.64, 0.66, j % 2 ? M.lime : M.basalt, WALL_FACE + 0.12, 0.33 + j * 0.65, GATE_Z + side * (GW + 0.32), scene, 1);
    }

  }
  // --- burçlar
  const bandTex = tex(512, 64, (g, w, h) => {
    g.fillStyle = '#cbb68e'; g.fillRect(0, 0, w, h); speckle(g, w, h, 2500, 0.12);
    g.strokeStyle = '#5b4528'; g.lineWidth = 4;
    for (let x = 10; x < w; x += 22) { g.beginPath(); g.moveTo(x, 50); g.lineTo(x, 16); g.lineTo(x + 10, 16); g.stroke(); }
    g.strokeRect(2, 6, w - 4, h - 12);
  });

  for (const t of towers) {
    const cx = WALL_FACE - 0.8;
    const grp = new THREE.Group(); grp.position.set(cx, 0, t.z); scene.add(grp);
    cyl(t.r, t.r * 1.07, t.h, t.seg, M.basalt, 0, t.h / 2, 0, grp);
    cyl(t.r + 0.32, t.r + 0.32, 0.55, t.seg, M.basalt, 0, t.h - 0.9, 0, grp);
    if (t.band) mesh(new THREE.CylinderGeometry(t.r * 1.03 + 0.02, t.r * 1.03 + 0.02, 0.9, t.seg, 1, true),
      std(0xffffff, { map: bandTex }), 0, t.h * 0.6, 0, grp);
    const n = Math.floor(Math.PI * 2 * t.r / 1.9);
    for (let i = 0; i < n; i++) {
      const a = (i / n) * Math.PI * 2;
      pushM(merlons, cx + Math.cos(a) * (t.r + 0.05), t.h + 0.0, t.z + Math.sin(a) * (t.r + 0.05), -a);
    }
    for (const y of [4.5, 8.8]) for (let a = -1.1; a <= 1.11; a += 0.55) {
      const rr = t.r * (y < 6 ? 1.05 : 1.025) + 0.02;
      pushM(slits, cx + Math.cos(a) * rr, y, t.z + Math.sin(a) * rr, -a);
    }
  }
  // duvar dişleri
  for (let z = 109; z > -129; z -= 1.9) {
    if (towers.some(t => Math.abs(z - t.z) < t.r + 0.4)) continue;
    const top = (z < -16.5 && z > -33.5) ? GATE_H : WALL_H;
    pushM(merlons, WALL_FACE - 0.45, top + 0.0, z);
  }
  for (let z = 100; z > -120; z -= 7) {
    if (towers.some(t => Math.abs(z - t.z) < t.r + 1) || Math.abs(z - GATE_Z) < 9) continue;
    pushM(slits, WALL_FACE + 0.02, 7.5, z);
  }
  {
    const mg = boxGeo(0.9, 1.25, 1.05, 2); mg.translate(0, 0.62, 0);
    const im = new THREE.InstancedMesh(mg, M.basalt, merlons.length);
    merlons.forEach((m, i) => im.setMatrixAt(i, m)); im.castShadow = im.receiveShadow = true; scene.add(im);
    const sg = new THREE.BoxGeometry(0.14, 1.3, 0.22);
    const is = new THREE.InstancedMesh(sg, M.slit, slits.length);
    slits.forEach((m, i) => is.setMatrixAt(i, m)); scene.add(is);
  }


}

// kapı süsleri: kitabe yazısı, kanatlar, ışıklar, içerideki ev
{
  // kitabe
  const pl = new THREE.Mesh(new THREE.PlaneGeometry(4, 1.25), new THREE.MeshStandardMaterial({ map: plaqueTex, roughness: 0.9 }));
  pl.position.set(WALL_FACE + (sur ? 0.17 : 0.17), sur ? 9.2 : 9.1, GATE_Z); pl.rotation.y = Math.PI / 2; scene.add(pl);
  if (!sur) { const back = box(0.16, 1.25, 4, M.lime, WALL_FACE + 0.08, 9.1, GATE_Z); back.castShadow = true; }
  // açık ahşap kanatlar
  for (const side of [-1, 1]) box(2.6, GH + 0.6, 0.14, M.wood, WALL_FACE - 1.5, (GH + 0.6) / 2, GATE_Z + side * (GW - 0.1), scene, 1.5);
  // kapı içi ışığı
  const gl = new THREE.PointLight(0xffa050, 40, 18, 2); gl.position.set(WALL_FACE - 1.8, 3.8, GATE_Z); scene.add(gl);
  // içerideki ilk ev (kapıdan görünen)
  box(4, 7, 9, M.plaster, -20, 3.5, GATE_Z, scene, 3);
  box(0.1, 1.2, 0.9, M.windowLit, -17.95, 4.2, GATE_Z - 1.5);
  box(0.1, 1.2, 0.9, M.windowLit, -17.95, 4.2, GATE_Z + 1.8);
  const ground2 = new THREE.PointLight(0xffa860, 25, 14, 2); ground2.position.set(-16, 3, GATE_Z); scene.add(ground2);
}

// --- sur içinden görünen siluet: kare minare + kubbe
{
  const mx = -26, mz = -6;
  box(3.4, 30, 3.4, M.basalt, mx, 15, mz);
  for (const y of [8, 15, 22, 28.5]) box(3.6, 0.45, 3.6, M.lime, mx, y, mz, scene, 2);
  box(2.6, 2.4, 2.6, M.basalt, mx, 31.2, mz);
  const cap = mesh(new THREE.ConeGeometry(2.2, 2.4, 4), M.lime, mx, 33.6, mz); cap.rotation.y = Math.PI / 4;
  const dx = -34, dz = 32;
  cyl(8, 8, 14, 24, M.basalt, dx, 7, dz);
  mesh(new THREE.SphereGeometry(8.2, 28, 14, 0, Math.PI * 2, 0, Math.PI / 2), M.lime, dx, 14, dz);
  cyl(1.1, 1.3, 32, 14, M.lime, dx + 10, 16, dz - 6);
  mesh(new THREE.ConeGeometry(1.25, 4, 14), M.darkWood, dx + 10, 34, dz - 6);
}

// --- duvar fenerleri
const flickers = [];
function lantern(x, y, z, parent = scene, intensity = 30) {
  const g = new THREE.Group(); g.position.set(x, y, z); parent.add(g);
  box(0.06, 0.06, 0.06, M.iron, 0, 0.42, 0, g, 1);
  box(0.36, 0.06, 0.36, M.iron, 0, 0.3, 0, g, 1);
  mesh(new THREE.BoxGeometry(0.24, 0.4, 0.24), M.glow, 0, 0.05, 0, g, false);
  box(0.34, 0.05, 0.34, M.iron, 0, -0.18, 0, g, 1);
  mesh(new THREE.ConeGeometry(0.26, 0.2, 4), M.iron, 0, 0.42, 0, g).rotation.y = Math.PI / 4;
  if (intensity) {
    const l = new THREE.PointLight(0xffa64d, intensity, 22, 2); l.position.y = 0.05; g.add(l);
    flickers.push({ l, base: intensity, p: rand(0, 10) });
  }
  return g;
}
for (const z of [74, 46, 18, -7, -46, -76]) {
  box(0.7, 0.08, 0.08, M.iron, WALL_FACE + 0.35, 4.9, z, scene, 1);
  lantern(WALL_FACE + 0.65, 4.4, z);
}
lantern(WALL_FACE + 0.5, GH + 2.9, GATE_Z - 3.2, scene, 25);

// --- Hevsel bahçeleri: kavaklar ve meyve ağaçları
{
  const P = [], F = [];
  for (let i = 0; i < 260; i++) {
    const x = rand(17, 85), z = rand(-170, 170);
    if (rand() < 0.7) P.push([x, z, rand(0.8, 1.3)]); else F.push([x, z, rand(0.8, 1.2)]);
  }
  // kavak sıraları (bahçe sınırları)
  for (let z = -160; z < 160; z += 3.2) { P.push([16 + rand(-0.3, 0.3), z, rand(0.9, 1.2)]); }
  const trunkG = new THREE.CylinderGeometry(0.14, 0.22, 3, 6); trunkG.translate(0, 1.5, 0);
  const crownG = new THREE.SphereGeometry(1, 9, 7);
  const fruitG = new THREE.IcosahedronGeometry(1.7, 1);
  const tr = new THREE.InstancedMesh(trunkG, M.trunk, P.length + F.length);
  const pc = new THREE.InstancedMesh(crownG, M.poplar, P.length);
  const fc = new THREE.InstancedMesh(fruitG, M.fruitTree, F.length);
  let k = 0;
  P.forEach(([x, z, s], i) => {
    _o.position.set(x, 0, z); _o.rotation.set(0, 0, 0); _o.scale.set(s, s, s); _o.updateMatrix(); tr.setMatrixAt(k++, _o.matrix);
    _o.position.set(x, 2.2 + 5 * s, z); _o.scale.set(1.25 * s, 6 * s, 1.25 * s); _o.updateMatrix(); pc.setMatrixAt(i, _o.matrix);
    colliders.push({ t: 'c', x, z, r: 0.35, top: 20 });
  });
  F.forEach(([x, z, s], i) => {
    _o.position.set(x, 0, z); _o.scale.set(s, s * 0.7, s); _o.updateMatrix(); tr.setMatrixAt(k++, _o.matrix);
    _o.position.set(x, 2.6 * s + 0.6, z); _o.scale.set(s, s * 0.8, s); _o.rotation.set(0, rand(0, 3), 0); _o.updateMatrix(); fc.setMatrixAt(i, _o.matrix);
    colliders.push({ t: 'c', x, z, r: 0.4, top: 20 });
  });
  for (const m of [tr, pc, fc]) { m.castShadow = m.receiveShadow = true; scene.add(m); }
}

// --- Dicle, On Gözlü Köprü ve uzak tepeler
{
  const w = mesh(new THREE.PlaneGeometry(120, 1200), M.water, 150, 0.04, 0, scene, false);
  w.rotation.x = -Math.PI / 2;
  const L = 130, s = new THREE.Shape();
  s.moveTo(-L / 2, -1); s.lineTo(L / 2, -1); s.lineTo(L / 2, 8); s.lineTo(-L / 2, 8); s.lineTo(-L / 2, -1);
  for (let i = 0; i < 10; i++) {
    const cx = -L / 2 + (L / 10) * (i + 0.5), hw = 4.2, h = s.holes;
    const p = new THREE.Path(); p.moveTo(cx - hw, -0.5); p.lineTo(cx + hw, -0.5); p.lineTo(cx + hw, 2.6);
    p.absarc(cx, 2.6, hw, 0, Math.PI, false); p.lineTo(cx - hw, -0.5); h.push(p);
  }
  const g = new THREE.ExtrudeGeometry(s, { depth: 6, bevelEnabled: false, curveSegments: 16 });
  const uv = g.attributes.uv; for (let i = 0; i < uv.count; i++) uv.setXY(i, uv.getX(i) / 4, uv.getY(i) / 4);
  mesh(g, M.basalt, 150, 0, -140, scene, false);
  for (let i = 0; i < 9; i++) {
    const c = mesh(new THREE.ConeGeometry(rand(50, 90), rand(18, 34), 7), M.hill, rand(250, 330), 0, rand(-350, 350), scene, false);
    c.position.y = c.geometry.parameters.height / 2 - 2;
  }
}

// --- pazar tezgâhları
function stall(x, z, len, fabric) {
  const g = new THREE.Group(); g.position.set(x, 0, z); scene.add(g);
  box(1.3, 0.85, len, M.wood, 0, 0.425, 0, g, 1.5);
  for (const sx of [-0.6, 0.6]) for (const sz of [-1, 1]) cyl(0.05, 0.05, sx > 0 ? 2.7 : 2.3, 6, M.darkWood, sx, sx > 0 ? 1.35 : 1.15, sz * (len / 2 - 0.05), g, 1);
  const c = box(1.9, 0.04, len + 0.5, fabric, 0.05, 2.5, 0, g, 1); c.rotation.z = -0.22;
  colliders.push({ t: 'b', x, z, hx: 0.68, hz: len / 2 + 0.05, top: 0.85 });
  return g;
}
const melonGeo = new THREE.SphereGeometry(0.22, 16, 12); melonGeo.scale(1, 0.85, 1.25);
function melon(x, y, z, parent, s = 1) { const m = mesh(melonGeo, M.melon, x, y, z, parent); m.scale.setScalar(s); m.rotation.y = rand(-0.4, 0.4); return m; }
// karpuz tezgâhı
{
  const g = stall(2.2, -19, 2.8, M.fabricRed);
  for (let i = 0; i < 3; i++) for (let j = 0; j < 5; j++) melon(-0.35 + i * 0.35, 1.04, -1.05 + j * 0.52, g);
  for (let i = 0; i < 2; i++) for (let j = 0; j < 4; j++) melon(-0.17 + i * 0.35, 1.36, -0.8 + j * 0.52, g);
  const half = new THREE.SphereGeometry(0.24, 16, 8, 0, Math.PI * 2, 0, Math.PI / 2); half.rotateX(Math.PI);
  for (const z of [0.6, 1.1]) {
    mesh(half, M.melon, -0.45, 1.12, z + 0.2, g).scale.set(1, 0.8, 1.2);
    const cut = mesh(new THREE.CircleGeometry(0.235, 18), M.melonIn, -0.45, 1.125, z + 0.2, g); cut.rotation.x = -Math.PI / 2; cut.scale.set(1, 1.2, 1);
  }
  // yerde yığın + meşhur dev karpuz
  const pile = new THREE.Group(); pile.position.set(1.0, 0, -20.6); scene.add(pile);
  [[0, 0.19, 0], [0.42, 0.19, 0.1], [0.2, 0.19, 0.45], [0.2, 0.5, 0.18]].forEach(p => melon(...p, pile));
  const giant = melon(1.0, 0.55, -17.2, scene, 2.6);
  colliders.push({ t: 'c', x: 1.0, z: -17.2, r: 0.6, top: 1.0 });
  lantern(2.9, 2.15, -19, scene, 12);
}
// kilim tezgâhı
{
  const g = stall(2.2, -33, 2.6, M.fabricBlue);
  for (let i = 0; i < 3; i++) { const k = box(0.9, 0.04, 0.7, M.kilim, rand(-0.2, 0.2), 0.88 + i * 0.05, rand(-0.6, 0.6), g, 1); k.rotation.y = rand(-0.3, 0.3); }
  box(0.08, 0.08, 2.9, M.darkWood, 0.62, 2.35, 0, g, 1);
  for (const z of [-0.9, 0.05, 1.0]) {
    const p = mesh(new THREE.PlaneGeometry(0.85, 1.4), M.kilim, 0.62, 1.6, z, g); p.rotation.y = Math.PI / 2;
  }
  lantern(2.9, 2.15, -33.4, scene, 12);
}
// bakırcı tezgâhı
{
  const g = stall(2.2, 40, 2.6, M.fabricRed);
  for (let j = 0; j < 5; j++) {
    cyl(0.18, 0.16, 0.22, 16, M.copper, -0.2, 0.97, -1.0 + j * 0.5, g, 1);
    mesh(new THREE.SphereGeometry(0.14, 14, 10), M.copper, 0.25, 0.98, -1.0 + j * 0.5, g);
  }
  for (const z of [-0.8, 0, 0.8]) mesh(new THREE.SphereGeometry(0.16, 14, 10, 0, Math.PI * 2, Math.PI / 2, Math.PI / 2), M.copper, 0.6, 2.05, z, g);
  lantern(2.9, 2.15, 40, scene, 12);
}
// çay ocağı
const CAY = { x: 0.8, z: -47 };
{
  box(0.8, 0.5, 0.8, M.wood, CAY.x, 0.25, CAY.z, scene, 1);
  colliders.push({ t: 'b', x: CAY.x, z: CAY.z, hx: 0.42, hz: 0.42, top: 0.5 });
  for (const sx of [-0.75, 0.75]) cyl(0.2, 0.18, 0.42, 10, M.darkWood, CAY.x + sx, 0.21, CAY.z);
  for (let i = 0; i < 3; i++) mesh(new THREE.CylinderGeometry(0.03, 0.025, 0.08, 8), new THREE.MeshStandardMaterial({ color: 0x6a1c08, emissive: 0x7a2a0a, emissiveIntensity: 0.6, roughness: 0.2 }), CAY.x - 0.2 + i * 0.2, 0.54, CAY.z + rand(-0.15, 0.15));
  box(0.5, 0.7, 0.5, M.darkWood, CAY.x, 0.35, CAY.z + 1.2, scene, 1);
  cyl(0.15, 0.19, 0.5, 16, M.copper, CAY.x, 0.95, CAY.z + 1.2);
  mesh(new THREE.SphereGeometry(0.12, 12, 8), M.copper, CAY.x, 1.25, CAY.z + 1.2);
  mesh(new THREE.BoxGeometry(0.18, 0.06, 0.18), M.glow, CAY.x, 0.73, CAY.z + 1.2, scene, false);
  colliders.push({ t: 'b', x: CAY.x, z: CAY.z + 1.2, hx: 0.3, hz: 0.3, top: 1.4 });
  cyl(0.05, 0.05, 2.6, 6, M.darkWood, CAY.x + 1.4, 1.3, CAY.z + 0.6);
  lantern(CAY.x + 1.4, 2.75, CAY.z + 0.6, scene, 14);
}

// ============================================================
// KARAKTERLER
// ============================================================
// --- Gerçekçi karakter: MPFB/MakeHuman (CC0) gövde + Blender'da dikilen kıyafet (blender/insan_kit.py → assets/insan.glb)
// Klipler: Idle, Walk, Run, Jump. Yüklenemezse önceki basit Blender karakterine (karakter.glb), o da olmazsa kutu karaktere düşülür.
const KARAKTER = await (async () => {
  const draco = new DRACOLoader().setDecoderPath('https://unpkg.com/three@0.160.0/examples/jsm/libs/draco/gltf/');
  const loader = new GLTFLoader().setDRACOLoader(draco);
  for (const file of ['./assets/insan.glb', './assets/karakter.glb']) {
    try {
      const g = await loader.loadAsync(file);
      if (!g.animations.length) continue;
      g.scene.traverse(x => {
        if (!x.isMesh) return;
        const m = x.material, n = m.name || '';
        if (/eyebrow|eyelash/i.test(n)) { m.transparent = false; m.alphaTest = 0.35; m.side = THREE.DoubleSide; }
        else if (m.transparent) { m.transparent = false; m.depthWrite = true; }   // gövde ve gözler opak çizilsin
      });
      g.realistic = file.includes('insan');
      return g;
    } catch (e) { console.warn(file + ' yüklenemedi', e); }
  }
  return null;
})();
const HAT_TINT = { fes: 0xa02424, kece: 0x8a6a4a, sarik: 0xf2ecdf };
function attachModel(c, o) {
  const m = SkeletonUtils.clone(KARAKTER.scene);
  const tint = o.keepColors ? {} : { Aba: o.coat, Yelek: o.coat, Kusak: o.sash, Pusi: HAT_TINT[o.hat] };
  m.traverse(x => {
    if (!x.isMesh) return;
    x.castShadow = true; x.receiveShadow = true; x.frustumCulled = false;
    const col = tint[x.material.name];
    if (col != null) { x.material = x.material.clone(); x.material.color.set(col); }
  });
  c.root.add(m);
  c.body.visible = false;
  c.model = m;
  c.mixer = new THREE.AnimationMixer(m);
  c.acts = {};
  for (const clip of KARAKTER.animations) {
    const a = c.mixer.clipAction(clip); a.play(); a.setEffectiveWeight(clip.name === 'Idle' ? 1 : 0);
    a.time = rand(0, clip.duration); c.acts[clip.name] = a;
  }
  c.w = { Idle: 1, Walk: 0, Run: 0, Jump: 0 };
  c.hand = m.getObjectByName('hand_r') || m.getObjectByName('handR');
  if (o.staff) {
    const st = mesh(new THREE.CylinderGeometry(0.025, 0.03, 1.9, 6), M.darkWood, 0, 0, 0);
    c.handProp = st; c.propOffset = -0.05;
  }
}
const _hp = new V3();
function animModel(c, speed, dt, air) {
  const target = air ? 'Jump' : speed < 0.2 ? 'Idle' : speed < 4.2 ? 'Walk' : 'Run';
  for (const k in c.w) {
    c.w[k] = damp(c.w[k], k === target ? 1 : 0, 9, dt);
    c.acts[k].setEffectiveWeight(c.w[k]);
  }
  c.acts.Walk.timeScale = Math.max(speed, 0.6) / 1.55;
  c.acts.Run.timeScale = Math.max(speed, 3) / (KARAKTER.realistic ? 4.5 : 3.9);
  c.mixer.update(dt);
  c.root.rotation.y = c.facing;
  if (c.handProp && c.hand) {
    c.root.updateMatrixWorld(true);
    c.hand.getWorldPosition(_hp);
    c.handProp.position.set(_hp.x, _hp.y + (c.propOffset ?? 0), _hp.z);
  }
}

function makeChar(o) {
  const root = new THREE.Group(), body = new THREE.Group(); root.add(body);
  const coat = std(o.coat), pants = std(o.pants ?? 0x1c1a1a), skin = std(o.skin ?? 0xc08a62, { roughness: 0.7 });
  const boot = std(0x18120e, { roughness: 0.6 }), sash = std(o.sash ?? 0x8a2a1e);
  const P = (geo, mat, x, y, z, parent = body) => mesh(geo, mat, x, y, z, parent);
  const legs = [];
  for (const sx of [-1, 1]) {
    const hip = new THREE.Group(); hip.position.set(sx * 0.12, 0.92, 0); body.add(hip);
    P(new THREE.BoxGeometry(o.salvar ? 0.25 : 0.17, 0.52, o.salvar ? 0.27 : 0.19), pants, 0, -0.26, 0, hip);
    P(new THREE.BoxGeometry(0.17, 0.4, 0.25), boot, 0, -0.7, 0.03, hip);
    legs.push(hip);
  }
  if (o.skirt) P(new THREE.CylinderGeometry(0.24, 0.5, 1.05, 14), coat, 0, 0.6, 0);
  const tl = o.longCoat ? 1.15 : 0.78;
  P(new THREE.CylinderGeometry(0.23, 0.32, tl, 14), coat, 0, 1.76 - tl / 2, 0);
  if (o.vest) P(new THREE.CylinderGeometry(0.245, 0.29, 0.46, 14), std(o.vest), 0, 1.54, 0);
  P(new THREE.CylinderGeometry(0.29, 0.3, 0.16, 14), sash, 0, 1.28, 0);
  const arms = [];
  for (const sx of [-1, 1]) {
    const sh = new THREE.Group(); sh.position.set(sx * 0.31, 1.7, 0); body.add(sh);
    P(new THREE.BoxGeometry(0.13, 0.62, 0.15), coat, 0, -0.31, 0, sh);
    P(new THREE.SphereGeometry(0.065, 8, 6), skin, 0, -0.66, 0, sh);
    arms.push(sh);
  }
  P(new THREE.CylinderGeometry(0.07, 0.08, 0.1, 8), skin, 0, 1.8, 0);
  P(new THREE.SphereGeometry(0.16, 16, 12), skin, 0, 1.97, 0);
  if (o.beard) P(new THREE.SphereGeometry(0.13, 10, 8), std(o.beard), 0, 1.87, 0.07).scale.set(1, 1.15, 0.8);
  if (o.mustache) P(new THREE.BoxGeometry(0.15, 0.035, 0.04), std(0x1a1210), 0, 1.92, 0.155);
  switch (o.hat) {
    case 'kece': P(new THREE.CylinderGeometry(0.13, 0.165, 0.2, 14), std(0x6a5038), 0, 2.13, 0); break;
    case 'fes': P(new THREE.CylinderGeometry(0.11, 0.14, 0.2, 14), std(0x9a1c1c), 0, 2.14, 0); break;
    case 'sarik': {
      P(new THREE.CylinderGeometry(0.11, 0.14, 0.18, 12), std(0x7a1f1a), 0, 2.15, 0);
      const t = P(new THREE.TorusGeometry(0.15, 0.065, 8, 18), std(o.turban ?? 0xe8e0cc), 0, 2.09, 0); t.rotation.x = Math.PI / 2; break;
    }
    case 'pusi': {
      P(new THREE.SphereGeometry(0.178, 16, 10, 0, Math.PI * 2, 0, Math.PI * 0.52), std(0xffffff, { map: pusiTex }), 0, 1.985, -0.005);
      const t = P(new THREE.TorusGeometry(0.16, 0.04, 6, 18), std(0x1c1a1e), 0, 2.03, 0); t.rotation.x = Math.PI / 2; break;
    }
    case 'yazma': {
      const sm = std(o.scarf ?? 0xa8322a, { side: THREE.DoubleSide });
      P(new THREE.SphereGeometry(0.182, 16, 10, 0, Math.PI * 2, 0, Math.PI * 0.55), sm, 0, 1.98, -0.01);
      P(new THREE.CylinderGeometry(0.17, 0.26, 0.4, 14, 1, true), sm, 0, 1.8, -0.04); break;
    }
  }
  if (o.staff) { const st = P(new THREE.CylinderGeometry(0.025, 0.03, 1.9, 6), M.darkWood, 0, -0.3, 0.08, arms[1]); st.rotation.x = 0.1; }
  scene.add(root);
  const c = { root, body, legs, arms, phase: rand(0, 6), facing: 0, sit: false, holdRight: !!o.staff };
  if (KARAKTER && !o.skirt && !o.noModel) attachModel(c, o);
  return c;
}
function animChar(c, speed, dt, air = false, t = 0) {
  if (c.mixer) { animModel(c, speed, dt, air); return; }
  if (c.sit) {
    c.body.position.y = -0.48;
    c.legs.forEach(l => l.rotation.x = -1.45);
    c.arms[0].rotation.x = -0.6 + Math.sin(t * 0.8 + c.phase) * 0.05;
    c.arms[1].rotation.x = -0.5;
    return;
  }
  c.phase += dt * (1.5 + speed * 1.7);
  const amp = Math.min(speed / 5, 1) * 0.85;
  const s = Math.sin(c.phase);
  if (air) {
    c.legs[0].rotation.x = damp(c.legs[0].rotation.x, -0.7, 12, dt);
    c.legs[1].rotation.x = damp(c.legs[1].rotation.x, 0.3, 12, dt);
    c.arms[0].rotation.x = damp(c.arms[0].rotation.x, -1.2, 10, dt);
    if (!c.holdRight) c.arms[1].rotation.x = damp(c.arms[1].rotation.x, -1.0, 10, dt);
  } else {
    const idle = speed < 0.15 ? Math.sin(t * 1.6 + c.phase) * 0.04 : 0;
    c.legs[0].rotation.x = damp(c.legs[0].rotation.x, s * amp, 20, dt);
    c.legs[1].rotation.x = damp(c.legs[1].rotation.x, -s * amp, 20, dt);
    c.arms[0].rotation.x = damp(c.arms[0].rotation.x, -s * amp * 0.8 + idle, 20, dt);
    if (!c.holdRight) c.arms[1].rotation.x = damp(c.arms[1].rotation.x, s * amp * 0.8 - idle, 20, dt);
    c.body.position.y = Math.abs(s) * 0.07 * amp;
    c.body.rotation.x = damp(c.body.rotation.x, speed > 4 ? 0.12 : 0, 6, dt);
  }
  c.root.rotation.y = c.facing;
}

// --- oyuncu
const player = makeChar({ coat: 0x3b2a20, longCoat: true, pants: 0x151314, salvar: true, sash: 0x9a3b1e, hat: 'pusi', mustache: true, keepColors: true });
const P = { pos: new V3(-2.5, 0, 72), vel: new V3(), vy: 0, onGround: true };
player.facing = Math.PI;

// --- NPC'ler
const npcs = [];
function addNPC(d) {
  const c = makeChar(d.sit ? { ...d.o, noModel: true } : d.o);
  c.root.position.set(d.x ?? d.walk.x, 0, d.z ?? d.walk.z1);
  c.facing = d.face ?? 0; c.sit = !!d.sit;
  const n = { c, name: d.name, lines: d.lines, walk: d.walk, dir: -1, baseFace: c.facing, talkT: 0, courier: !!d.courier, r: 0.4 };
  npcs.push(n); return n;
}
addNPC({ name: 'Karpuzcu', x: 3.5, z: -19, face: -Math.PI / 2, o: { coat: 0x5b4a3a, vest: 0x262222, salvar: true, pants: 0x2b2622, hat: 'kece', mustache: true },
  lines: ['Karpuzlar Dicle kıyısından, bal gibi! Şu yerdeki devi görüyor musun? Tek başına bir düğünü doyurur.', 'Kervancıyı mı arıyorsun? Kapının dibinde, eşeğinin yanında bekliyor.'] });
addNPC({ name: 'Kilimci', x: 3.5, z: -33, face: -Math.PI / 2, o: { skirt: true, coat: 0x6a2230, hat: 'yazma', scarf: 0x2c3a6a },
  lines: ['Bu kilimleri anam dokudu. Her desen bir yolun hikâyesini anlatır.'] });
addNPC({ name: 'Bakırcı', x: 3.5, z: 40, face: -Math.PI / 2, o: { coat: 0x4a3b2c, hat: 'fes', mustache: true, salvar: true, vest: 0x5a1e1e },
  lines: ['Bakır tencere ömürlüktür, oğul. Tıpkı bu surlar gibi.'] });
addNPC({ name: 'Çaycı Dede', x: CAY.x - 0.75, z: CAY.z, face: Math.PI / 2, sit: true, o: { coat: 0x3a3a40, longCoat: true, hat: 'sarik', turban: 0xd9d2c0, beard: 0xbcbcbc },
  lines: ['Otur bir çay iç. Sur kaçmaz; bin yıllardır burada duruyor.'] });
addNPC({ name: 'Hüseyin Dede', x: CAY.x + 0.75, z: CAY.z, face: -Math.PI / 2, sit: true, o: { coat: 0x4a3a2a, longCoat: true, hat: 'kece', beard: 0x9a9a9a },
  lines: ['Akşamüstü Hevsel bahçelerinin kokusu surlara kadar gelir. Dicle de sesini buraya taşır.'] });
addNPC({ name: 'Çoban', x: 11, z: 20, face: -Math.PI / 2, o: { coat: 0x5a4b36, longCoat: true, hat: 'kece', beard: 0x2a2018, staff: true },
  lines: ['Koyunlar Dicle’ye inmek istiyor, ben kapıya. Her akşam aynı kavga.'] });
addNPC({ name: 'Yolcu', walk: { x: -1.5, z1: 64, z2: -12, speed: 1.0 }, o: { skirt: true, coat: 0x3a5a4a, hat: 'yazma', scarf: 0xc9a227 },
  lines: ['Kapılar akşam ezanıyla kapanır, acele et yolcu.'] });
addNPC({ name: 'Gezgin', walk: { x: -0.2, z1: -44, z2: 52, speed: 1.35 }, o: { coat: 0x2e3a4a, hat: 'pusi', salvar: true, mustache: true },
  lines: ['Burçları saydın mı? Ben her gün sayarım, her seferinde başka bir sayı çıkar.'] });
addNPC({ name: 'Bekçi', x: -7.1, z: -20.9, face: Math.PI / 2, o: { coat: 0x3a2e28, longCoat: true, hat: 'kece', mustache: true, staff: true },
  lines: ['Kervancı seni bekliyor. Gecikme, kapı kapanmak üzere.'] });
const courier = addNPC({ name: 'Kervancı', x: -6.3, z: -24.2, face: Math.PI / 2, courier: true,
  o: { coat: 0x2b3358, longCoat: true, hat: 'sarik', turban: 0xe8e0cc, beard: 0x8a8a8a, sash: 0xb0702a },
  lines: [
    'Hoş geldin yolcu. Surların dibinden yürüyerek gelmişsin, iyi etmişsin; kapılar birazdan kapanır.',
    'Kervan sabah ezanıyla Mardin’e yola çıkıyor. Bu mühürlü mektubu oraya sen götüreceksin.',
    'Şimdi gir içeri, han seni bekliyor. Yolun açık olsun.',
  ] });
// kervancının elinde fener
if (courier.c.model) { // fener elde: her karede el kemiğinin konumuna taşınır
  courier.c.handProp = lantern(0, 0, 0, scene, 8); courier.c.handProp.scale.setScalar(0.6); courier.c.propOffset = -0.12;
} else {
  courier.c.holdRight = true; courier.c.arms[1].rotation.x = -0.35;
  lantern(0, -0.95, 0.05, courier.c.arms[1], 8).scale.setScalar(0.6);
}
// hedef işareti
const marker = new THREE.Mesh(new THREE.OctahedronGeometry(0.2), new THREE.MeshBasicMaterial({ color: 0xffcf6a, fog: false }));
marker.scale.y = 1.6; scene.add(marker);

// --- eşek
const donkey = new THREE.Group(); donkey.position.set(-5.7, 0, -28); donkey.rotation.y = Math.PI * 0.95; scene.add(donkey);
{
  const fur = std(0x6e6258), dark = std(0x2a2420);
  box(0.5, 0.55, 1.2, fur, 0, 1.0, 0, donkey, 1);
  for (const [x, z] of [[-0.17, 0.45], [0.17, 0.45], [-0.17, -0.45], [0.17, -0.45]]) box(0.12, 0.75, 0.12, fur, x, 0.38, z, donkey, 1);
  const neck = box(0.22, 0.6, 0.3, fur, 0, 1.4, 0.65, donkey, 1); neck.rotation.x = 0.5;
  box(0.24, 0.26, 0.5, fur, 0, 1.6, 0.95, donkey, 1);
  box(0.18, 0.18, 0.12, dark, 0, 1.55, 1.2, donkey, 1);
  for (const x of [-0.08, 0.08]) { const e = box(0.05, 0.3, 0.08, fur, x, 1.85, 0.82, donkey, 1); e.rotation.z = x * 3; }
  for (const x of [-0.33, 0.33]) box(0.18, 0.45, 0.55, M.kilim, x, 0.95, -0.1, donkey, 1);
  donkey.userData.tail = box(0.05, 0.45, 0.05, dark, 0, 0.9, -0.62, donkey, 1);
  colliders.push({ t: 'c', x: -5.7, z: -28, r: 0.75, top: 1.3 });
}

// --- koyunlar
const sheep = [];
for (let i = 0; i < 8; i++) {
  const g = new THREE.Group(); g.position.set(rand(8, 18), 0, rand(8, 32)); scene.add(g);
  const b = mesh(new THREE.SphereGeometry(0.42, 12, 10), M.wool, 0, 0.62, 0, g); b.scale.set(1, 0.85, 1.35);
  box(0.22, 0.26, 0.32, M.sheepFace, 0, 0.72, 0.6, g, 1);
  const legs = [];
  for (const [x, z] of [[-0.18, 0.3], [0.18, 0.3], [-0.18, -0.3], [0.18, -0.3]]) legs.push(box(0.08, 0.42, 0.08, M.sheepFace, x, 0.21, z, g, 1));
  sheep.push({ g, legs, target: g.position.clone(), wait: rand(0, 4), ph: rand(0, 6) });
}

// --- toz zerrecikleri (gün batımında altın tozu)
const dust = (() => {
  const n = 500, pos = new Float32Array(n * 3);
  for (let i = 0; i < n; i++) { pos[i * 3] = rand(-8, 14); pos[i * 3 + 1] = rand(0.3, 7); pos[i * 3 + 2] = rand(-60, 80); }
  const g = new THREE.BufferGeometry(); g.setAttribute('position', new THREE.BufferAttribute(pos, 3));
  const p = new THREE.Points(g, new THREE.PointsMaterial({ color: 0xffd39a, size: 0.05, transparent: true, opacity: 0.7, depthWrite: false, blending: THREE.AdditiveBlending }));
  scene.add(p); return p;
})();

// ============================================================
// GİRDİ, KAMERA, HAREKET
// ============================================================
const keys = {};
let state = 'intro'; // intro | play | dialog | end
let camYaw = 0, camPitch = 0.22, dragging = false;
const camTarget = new V3().copy(P.pos).setY(1.6);
let startTime = 0, dialog = null, talked = false;

addEventListener('keydown', e => {
  keys[e.code] = true;
  if (e.code === 'Space') { e.preventDefault(); if (state === 'play' && P.onGround) { P.vy = 6.2; P.onGround = false; } }
  if (e.code === 'KeyE') interact();
});
addEventListener('keyup', e => { keys[e.code] = false; });
canvas.addEventListener('mousedown', () => {
  if (state === 'dialog') { advanceDialog(); return; }
  if (state === 'play' && document.pointerLockElement !== canvas) lockMouse();
  dragging = true;
});
addEventListener('mouseup', () => dragging = false);
addEventListener('mousemove', e => {
  if (state === 'intro' || state === 'end') return;
  if (document.pointerLockElement === canvas || dragging) {
    camYaw -= e.movementX * 0.0028;
    camPitch = clamp(camPitch + e.movementY * 0.0022, -0.25, 1.0);
  }
});
$('dialog').addEventListener('mousedown', advanceDialog);

function lockMouse() { try { const p = canvas.requestPointerLock?.(); p?.catch?.(() => {}); } catch (e) {} }

function resolve(pos, r) {
  for (const c of colliders) {
    if (pos.y >= c.top - 0.3) continue;
    if (c.t === 'c') {
      const dx = pos.x - c.x, dz = pos.z - c.z, d = Math.hypot(dx, dz), m = c.r + r;
      if (d < m && d > 1e-5) { pos.x = c.x + dx / d * m; pos.z = c.z + dz / d * m; }
    } else {
      const cx = clamp(pos.x, c.x - c.hx, c.x + c.hx), cz = clamp(pos.z, c.z - c.hz, c.z + c.hz);
      const dx = pos.x - cx, dz = pos.z - cz, d2 = dx * dx + dz * dz;
      if (d2 < r * r) {
        if (d2 > 1e-8) { const d = Math.sqrt(d2); pos.x += dx / d * (r - d); pos.z += dz / d * (r - d); }
        else { // içerde kaldıysa en kısa kenardan çıkar
          const ox = c.hx + r - Math.abs(pos.x - c.x), oz = c.hz + r - Math.abs(pos.z - c.z);
          if (ox < oz) pos.x += Math.sign(pos.x - c.x || 1) * ox; else pos.z += Math.sign(pos.z - c.z || 1) * oz;
        }
      }
    }
  }
  for (const n of npcs) {
    const p = n.c.root.position, dx = pos.x - p.x, dz = pos.z - p.z, d = Math.hypot(dx, dz), m = n.r + r;
    if (d < m && d > 1e-5) { pos.x = p.x + dx / d * m; pos.z = p.z + dz / d * m; }
  }
  pos.x = clamp(pos.x, WALL_FACE + 0.4, 70);
  pos.z = clamp(pos.z, -110, 100);
}
function groundAt(x, z, y) {
  let g = 0;
  for (const c of colliders) {
    if (c.top > 3 || y < c.top - 0.3) continue;
    const inside = c.t === 'c' ? Math.hypot(x - c.x, z - c.z) < c.r : (Math.abs(x - c.x) < c.hx + 0.15 && Math.abs(z - c.z) < c.hz + 0.15);
    if (inside) g = Math.max(g, c.top);
  }
  return g;
}

function updatePlayer(dt) {
  const fwd = new V3(-Math.sin(camYaw), 0, -Math.cos(camYaw));
  const right = new V3(Math.cos(camYaw), 0, -Math.sin(camYaw));
  const ix = (keys.KeyD || keys.ArrowRight ? 1 : 0) - (keys.KeyA || keys.ArrowLeft ? 1 : 0);
  const iz = (keys.KeyW || keys.ArrowUp ? 1 : 0) - (keys.KeyS || keys.ArrowDown ? 1 : 0);
  const wish = fwd.multiplyScalar(iz).add(right.multiplyScalar(ix));
  const run = keys.ShiftLeft || keys.ShiftRight;
  if (wish.lengthSq() > 0) wish.normalize().multiplyScalar(run ? 6.4 : 2.9);
  const k = P.onGround ? 10 : 3;
  P.vel.x = damp(P.vel.x, wish.x, k, dt); P.vel.z = damp(P.vel.z, wish.z, k, dt);
  P.pos.x += P.vel.x * dt; P.pos.z += P.vel.z * dt;
  resolve(P.pos, 0.35);
  P.vy -= 18 * dt; P.pos.y += P.vy * dt;
  const g = groundAt(P.pos.x, P.pos.z, P.pos.y);
  if (P.pos.y <= g) { P.pos.y = g; P.vy = 0; P.onGround = true; } else if (P.pos.y - g > 0.05) P.onGround = false;
  const sp = Math.hypot(P.vel.x, P.vel.z);
  if (sp > 0.2) player.facing = lerpAngle(player.facing, Math.atan2(P.vel.x, P.vel.z), 1 - Math.exp(-12 * dt));
  player.root.position.copy(P.pos);
  return sp;
}

function updateCamera(dt) {
  camTarget.x = damp(camTarget.x, P.pos.x, 12, dt);
  camTarget.y = damp(camTarget.y, P.pos.y + 1.6, 8, dt);
  camTarget.z = damp(camTarget.z, P.pos.z, 12, dt);
  const dist = 4.3;
  const right = new V3(Math.cos(camYaw), 0, -Math.sin(camYaw)).multiplyScalar(0.45);
  const off = new V3(Math.sin(camYaw) * Math.cos(camPitch), Math.sin(camPitch), Math.cos(camYaw) * Math.cos(camPitch)).multiplyScalar(dist);
  const look = camTarget.clone().add(right);
  const pos = look.clone().add(off);
  pos.x = Math.max(pos.x, WALL_FACE + 0.3);
  pos.y = Math.max(pos.y, 0.4);
  for (const t of towers) { // kamerayı burcun içine sokma
    const cx = WALL_FACE - 0.8, dx = pos.x - cx, dz = pos.z - t.z, d = Math.hypot(dx, dz), m = t.r * 1.07 + 0.3;
    if (d < m && pos.y < t.h) { pos.x = cx + dx / d * m; pos.z = t.z + dz / d * m; }
  }
  camera.position.copy(pos);
  camera.lookAt(look);
}

// ---------- NPC & hayvan güncellemesi
function updateNPCs(dt, t) {
  for (const n of npcs) {
    const c = n.c, p = c.root.position;
    let speed = 0;
    if (n.talkT > 0) {
      n.talkT -= dt;
      if (!c.sit) c.facing = lerpAngle(c.facing, Math.atan2(P.pos.x - p.x, P.pos.z - p.z), 1 - Math.exp(-8 * dt));
    } else if (n.walk) {
      const tz = n.dir < 0 ? Math.min(n.walk.z1, n.walk.z2) : Math.max(n.walk.z1, n.walk.z2);
      const dz = tz - p.z;
      const near = Math.hypot(P.pos.x - p.x, P.pos.z - p.z) < 1.2; // oyuncuya çarpmamak için dur
      if (Math.abs(dz) < 0.2) n.dir *= -1;
      else if (!near) { speed = n.walk.speed; p.z += Math.sign(dz) * speed * dt; }
      c.facing = lerpAngle(c.facing, Math.atan2(0, Math.sign(dz)), 1 - Math.exp(-6 * dt));
    } else if (!c.sit) {
      c.facing = lerpAngle(c.facing, n.baseFace, 1 - Math.exp(-3 * dt));
    }
    animChar(c, speed, dt, false, t);
  }
  for (const s of sheep) {
    const p = s.g.position;
    if (s.wait > 0) { s.wait -= dt; s.legs.forEach(l => l.rotation.x = 0); continue; }
    const d = s.target.clone().sub(p); d.y = 0;
    if (d.length() < 0.2) { s.wait = rand(2, 6); s.target.set(clamp(p.x + rand(-4, 4), 7, 20), 0, clamp(p.z + rand(-4, 4), 5, 36)); continue; }
    d.normalize(); p.addScaledVector(d, 0.6 * dt);
    s.g.rotation.y = lerpAngle(s.g.rotation.y, Math.atan2(d.x, d.z), 1 - Math.exp(-4 * dt));
    s.ph += dt * 8; s.legs.forEach((l, i) => l.rotation.x = Math.sin(s.ph + (i % 2) * Math.PI) * 0.4);
  }
  donkey.userData.tail.rotation.z = Math.sin(t * 2.3) * 0.25;
}

// ---------- konuşma
function nearestNPC() {
  let best = null, bd = 2.6;
  for (const n of npcs) { const d = n.c.root.position.distanceTo(P.pos); if (d < bd) { bd = d; best = n; } }
  return best;
}
function interact() {
  if (state === 'dialog') { advanceDialog(); return; }
  if (state !== 'play') return;
  const n = nearestNPC(); if (!n) return;
  dialog = { n, i: 0 }; state = 'dialog';
  n.talkT = 999;
  showLine();
}
function showLine() {
  $('dlgName').textContent = dialog.n.name;
  $('dlgText').textContent = dialog.n.lines[dialog.i];
  $('dialog').classList.remove('hidden');
}
function advanceDialog() {
  if (!dialog) return;
  dialog.i++;
  if (dialog.i < dialog.n.lines.length) { showLine(); return; }
  $('dialog').classList.add('hidden');
  dialog.n.talkT = 1.5;
  const wasCourier = dialog.n.courier;
  dialog = null; state = 'play';
  if (wasCourier) finish();
}
function finish() {
  talked = true; state = 'end'; marker.visible = false;
  document.exitPointerLock?.();
  const s = Math.round((performance.now() - startTime) / 1000);
  $('endTime').textContent = `Süre: ${Math.floor(s / 60)}:${String(s % 60).padStart(2, '0')} · Diyarbakır, Dağ Kapı`;
  $('objective').classList.add('hidden'); $('controls').classList.add('hidden'); $('prompt').classList.add('hidden');
  setTimeout(() => $('fade').style.opacity = 0.75, 600);
  setTimeout(() => $('end').classList.remove('hidden'), 1600);
}

// ---------- HUD
function updateHUD() {
  if (state !== 'play' && state !== 'dialog') return;
  const cp = courier.c.root.position;
  const d = new V3(cp.x - P.pos.x, 0, cp.z - P.pos.z);
  const dist = d.length(); d.normalize();
  const f = new V3(-Math.sin(camYaw), 0, -Math.cos(camYaw));
  const dot = f.dot(d), cross = f.x * d.z - f.z * d.x;
  let where = 'İleride';
  if (dot < -0.6) where = 'Arkanda'; else if (dot < 0.75) where = cross > 0 ? 'Sağında' : 'Solunda';
  $('dirText').textContent = `${where} · ${Math.round(dist)} m`;
  const n = nearestNPC();
  $('prompt').classList.toggle('hidden', !(n && state === 'play'));
  if (n) $('prompt').innerHTML = `<kbd>E</kbd> &nbsp;${n.name} ile konuş`;
}

// ---------- başlat
$('startBtn').addEventListener('click', () => {
  $('start').classList.add('hidden');
  state = 'play'; startTime = performance.now(); camYaw = 0; camPitch = 0.22;
  lockMouse();
  $('card').classList.remove('hidden'); $('objective').classList.remove('hidden'); $('controls').classList.remove('hidden');
  setTimeout(() => $('card').classList.add('hidden'), 6500);
});
$('againBtn').addEventListener('click', () => location.reload());

// ============================================================
// DÖNGÜ
// ============================================================
const clock = new THREE.Clock();
let time = 0, introYaw = 0.6;
function tick() {
  const dt = Math.min(clock.getDelta(), 0.05); time += dt;
  let sp = 0;
  if (state === 'play') sp = updatePlayer(dt);
  else { P.vel.multiplyScalar(0.8); player.root.position.copy(P.pos); }
  animChar(player, sp, dt, !P.onGround, time);
  updateNPCs(dt, time);

  if (state === 'intro') { // açılışta yavaş kamera dönüşü
    introYaw += dt * 0.05; camYaw = introYaw; camPitch = 0.12;
  }
  updateCamera(dt);

  // güneş gölgesi oyuncuyu takip eder
  sun.target.position.set(P.pos.x, 0, P.pos.z);
  sun.position.copy(sun.target.position).addScaledVector(SUN_LIGHT_DIR, 120);
  sky.position.copy(camera.position);

  for (const f of flickers) f.l.intensity = f.base * (0.88 + Math.sin(time * 9 + f.p) * 0.06 + Math.sin(time * 23 + f.p * 2) * 0.05);

  const cp = courier.c.root.position;
  marker.position.set(cp.x, 2.75 + Math.sin(time * 2.2) * 0.1, cp.z);
  marker.rotation.y += dt * 1.5;

  const arr = dust.geometry.attributes.position.array;
  for (let i = 0; i < arr.length; i += 3) {
    arr[i + 1] += Math.sin(time * 0.7 + i) * 0.002 + 0.0015;
    arr[i] += Math.cos(time * 0.5 + i) * 0.002;
    if (arr[i + 1] > 7) arr[i + 1] = 0.3;
  }
  dust.geometry.attributes.position.needsUpdate = true;

  updateHUD();
  composer.render();
  requestAnimationFrame(tick);
}
window.__game = { P, courier, interact }; // hata ayıklama için
$('loading').remove();
$('startBtn').disabled = false; $('startBtn').textContent = 'Başla';
tick();
