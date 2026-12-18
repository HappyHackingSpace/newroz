import * as THREE from 'three';
import { mergeGeometries } from 'three/addons/utils/BufferGeometryUtils.js';

interface AddOpts {
  pos?: [number, number, number] | THREE.Vector3;
  rotY?: number;
  rot?: THREE.Euler;
  scale?: [number, number, number];
  matrix?: THREE.Matrix4;
  /** Dokunun dünya ölçeğinde kaç birimde bir tekrar edeceği. null: geometrinin kendi UV'si. */
  uv?: number | null;
  cast?: boolean;
  receive?: boolean;
}

interface Bucket {
  mat: THREE.Material;
  uv: number | null;
  cast: boolean;
  receive: boolean;
  geos: THREE.BufferGeometry[];
}

/**
 * Hareket etmeyen binlerce parçayı malzemeye göre tek bir mesh'te birleştirir
 * (az çizim çağrısı = yüksek FPS). UV'leri dünya koordinatından üretir; böylece
 * duvar ne kadar uzun olursa olsun taş dokusu esnemez.
 */
export class StaticBatch {
  private readonly buckets = new Map<string, Bucket>();
  private readonly m = new THREE.Matrix4();
  private readonly q = new THREE.Quaternion();

  add(geo: THREE.BufferGeometry, mat: THREE.Material, o: AddOpts = {}): void {
    const g = geo.clone();
    if (o.matrix) g.applyMatrix4(o.matrix);
    else {
      const p = o.pos instanceof THREE.Vector3 ? o.pos : new THREE.Vector3(...(o.pos ?? [0, 0, 0]));
      this.q.setFromEuler(o.rot ?? new THREE.Euler(0, o.rotY ?? 0, 0));
      this.m.compose(p, this.q, new THREE.Vector3(...(o.scale ?? [1, 1, 1])));
      g.applyMatrix4(this.m);
    }
    const uv = o.uv === undefined ? 4 : o.uv;
    const cast = o.cast ?? true;
    const receive = o.receive ?? true;
    const key = `${mat.uuid}|${uv}|${cast}|${receive}`;
    let b = this.buckets.get(key);
    if (!b) {
      b = { mat, uv, cast, receive, geos: [] };
      this.buckets.set(key, b);
    }
    b.geos.push(g);
  }

  build(parent: THREE.Object3D): THREE.Mesh[] {
    const out: THREE.Mesh[] = [];
    for (const b of this.buckets.values()) {
      const anyNonIndexed = b.geos.some((g) => !g.index);
      const geos = b.geos.map((g) => {
        const base = anyNonIndexed && g.index ? g.toNonIndexed() : g;
        // Sadece ortak öznitelikleri tut
        for (const name of Object.keys(base.attributes)) {
          if (!['position', 'normal', 'uv'].includes(name)) base.deleteAttribute(name);
        }
        return base;
      });
      const merged = mergeGeometries(geos, false);
      if (!merged) continue;
      if (b.uv !== null) worldBoxUV(merged, b.uv);
      const mesh = new THREE.Mesh(merged, b.mat);
      mesh.castShadow = b.cast;
      mesh.receiveShadow = b.receive;
      parent.add(mesh);
      out.push(mesh);
    }
    this.buckets.clear();
    return out;
  }
}

/** Yüzey yönüne göre (kutu izdüşümü) dünya koordinatından UV üretir. */
export function worldBoxUV(geo: THREE.BufferGeometry, tile: number): void {
  const pos = geo.getAttribute('position');
  const nor = geo.getAttribute('normal');
  const uv = new Float32Array(pos.count * 2);
  for (let i = 0; i < pos.count; i++) {
    const x = pos.getX(i);
    const y = pos.getY(i);
    const z = pos.getZ(i);
    const nx = Math.abs(nor.getX(i));
    const ny = Math.abs(nor.getY(i));
    const nz = Math.abs(nor.getZ(i));
    let u: number;
    let v: number;
    if (ny >= nx && ny >= nz) {
      u = x;
      v = z;
    } else if (nx >= nz) {
      u = z;
      v = y;
    } else {
      u = x;
      v = y;
    }
    uv[i * 2] = u / tile;
    uv[i * 2 + 1] = v / tile;
  }
  geo.setAttribute('uv', new THREE.BufferAttribute(uv, 2));
}

/** Yuvarlak kemerli açıklık (kapı, eyvan, köprü gözü) içeren düz duvar profili. */
export function archWallGeometry(width: number, height: number, depth: number, archW: number, archH: number, archCount = 1, pointed = false): THREE.BufferGeometry {
  const shape = new THREE.Shape();
  shape.moveTo(-width / 2, 0);
  shape.lineTo(width / 2, 0);
  shape.lineTo(width / 2, height);
  shape.lineTo(-width / 2, height);
  shape.closePath();
  const spacing = width / archCount;
  for (let i = 0; i < archCount; i++) {
    const cx = -width / 2 + spacing * (i + 0.5);
    const r = archW / 2;
    const springY = archH - r * (pointed ? 1.25 : 1);
    const hole = new THREE.Path();
    hole.moveTo(cx - r, 0);
    hole.lineTo(cx - r, springY);
    if (pointed) {
      // Sivri (Selçuklu/Artuklu) kemer
      hole.quadraticCurveTo(cx - r, archH - r * 0.2, cx, archH);
      hole.quadraticCurveTo(cx + r, archH - r * 0.2, cx + r, springY);
    } else {
      hole.absarc(cx, springY, r, Math.PI, 0, true);
    }
    hole.lineTo(cx + r, 0);
    hole.closePath();
    shape.holes.push(hole);
  }
  const g = new THREE.ExtrudeGeometry(shape, { depth, bevelEnabled: false, curveSegments: 10 });
  g.translate(0, 0, -depth / 2);
  return g;
}
