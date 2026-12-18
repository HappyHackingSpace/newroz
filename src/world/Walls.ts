import * as THREE from 'three';
import type { Vec2 } from '../util';
import { archWallGeometry, StaticBatch } from './batch';
import type { Colliders } from './Colliders';
import { GATE_WIDTH, GATES, ICKALE_GATE, ICKALE_WALL, MAJOR_TOWERS, OUTER_WALL } from './layout';
import type { Materials } from './materials';

const WALL_H = 12;
const WALL_T = 3.2;

export interface WallsResult {
  /** Burç tepeleri (Newroz ateşleri için). */
  towerTops: THREE.Vector3[];
  keciBurcuTop: THREE.Vector3;
}

/**
 * Kara bazalt surlar: burçlar, ara burçlar, beyaz kitabe bantları, mazgallar,
 * sivri kemerli dört ana kapı ve İçkale iç suru.
 */
export function buildWalls(root: THREE.Object3D, M: Materials, col: Colliders): WallsResult {
  const batch = new StaticBatch();
  const merlons: THREE.Matrix4[] = [];
  const towerTops: THREE.Vector3[] = [];
  let keciBurcuTop = new THREE.Vector3();
  const centroid = new THREE.Vector2(-4, 4);

  const tower = (x: number, z: number, r: number, h: number, sides = 14) => {
    batch.add(new THREE.CylinderGeometry(r, r * 1.08, h, sides), M.bazalt, { pos: [x, h / 2, z], uv: 6 });
    batch.add(new THREE.CylinderGeometry(r * 1.15, r * 1.25, 1.6, sides), M.bazaltKoyu, { pos: [x, 0.8, z], uv: 6 });
    batch.add(new THREE.CylinderGeometry(r + 0.12, r + 0.12, 0.6, sides), M.kirectasi, { pos: [x, h - 1.4, z], uv: 2 });
    const n = Math.max(8, Math.round((r * Math.PI * 2) / 2.2));
    for (let m = 0; m < n; m++) {
      const a = (m / n) * Math.PI * 2;
      merlons.push(
        new THREE.Matrix4().compose(
          new THREE.Vector3(x + Math.sin(a) * (r - 0.3), h + 0.5, z + Math.cos(a) * (r - 0.3)),
          new THREE.Quaternion().setFromAxisAngle(new THREE.Vector3(0, 1, 0), a),
          new THREE.Vector3(1, 1, 1),
        ),
      );
    }
    col.addCircle(x, z, r);
  };

  const wall = (ax: number, az: number, bx: number, bz: number, h: number, t: number) => {
    const len = Math.hypot(bx - ax, bz - az);
    if (len < 0.5) return;
    const mx = (ax + bx) / 2;
    const mz = (az + bz) / 2;
    const rot = -Math.atan2(bz - az, bx - ax);
    batch.add(new THREE.BoxGeometry(len, h, t), M.bazalt, { pos: [mx, h / 2, mz], rotY: rot, uv: 6 });
    // Eğimli kaide (şev)
    batch.add(new THREE.BoxGeometry(len, 1.8, t + 1.4), M.bazaltKoyu, { pos: [mx, 0.9, mz], rotY: rot, uv: 6 });
    // Beyaz kitabe bandı
    batch.add(new THREE.BoxGeometry(len, 0.55, t + 0.15), M.kirectasi, { pos: [mx, h - 1.5, mz], rotY: rot, uv: 2 });
    // Dış yüze mazgallar
    const dirX = (bx - ax) / len;
    const dirZ = (bz - az) / len;
    let nx = -dirZ;
    let nz = dirX;
    if ((mx - centroid.x) * nx + (mz - centroid.y) * nz < 0) {
      nx = -nx;
      nz = -nz;
    }
    const count = Math.floor(len / 2.3);
    for (let i = 0; i < count; i++) {
      const f = (i + 0.5) / count - 0.5;
      merlons.push(
        new THREE.Matrix4().compose(
          new THREE.Vector3(mx + dirX * f * len + nx * (t / 2 - 0.35), h + 0.5, mz + dirZ * f * len + nz * (t / 2 - 0.35)),
          new THREE.Quaternion().setFromAxisAngle(new THREE.Vector3(0, 1, 0), rot),
          new THREE.Vector3(1, 1, 1),
        ),
      );
    }
    col.addSeg(ax, az, bx, bz, t / 2);
    return { nx, nz, dirX, dirZ, len };
  };

  const gate = (x: number, z: number, rot: number, w: number, h: number, t: number) => {
    const g = archWallGeometry(w + 6, h + 2, t + 1.6, 6.2, 8.2, 1, true);
    batch.add(g, M.bazalt, { pos: [x, 0, z], rotY: rot, uv: 6 });
    // Kemer üstü kitabe
    for (const s of [-1, 1]) {
      const off = (t / 2 + 0.85) * s;
      batch.add(new THREE.BoxGeometry(4.2, 1.1, 0.3), M.kirectasi, {
        pos: [x + Math.sin(rot) * off, 9.6, z + Math.cos(rot) * off],
        rotY: rot,
        uv: 2,
      });
    }
    // Açık ahşap kapı kanatları
    for (const s of [-1, 1]) {
      const hinge = new THREE.Vector3(x + Math.cos(rot) * s * 3.1, 0, z - Math.sin(rot) * s * 3.1);
      const open = rot + s * 1.25;
      const center = hinge.clone().add(new THREE.Vector3(-Math.cos(open) * s * 1.45, 3.2, Math.sin(open) * s * 1.45));
      batch.add(new THREE.BoxGeometry(2.9, 6.4, 0.3), M.ahsap, { pos: center, rotY: open, uv: 2 });
    }
  };

  // --- Dış sur ---
  const N = OUTER_WALL.length;
  for (let i = 0; i < N; i++) {
    const [ax, az] = OUTER_WALL[i];
    const [bx, bz] = OUTER_WALL[(i + 1) % N];
    const major = MAJOR_TOWERS.has(i);
    const tr = major ? 9.5 : 6;
    const th = major ? 19 : 15;
    tower(ax, az, tr, th, major ? 16 : 12);
    const top = new THREE.Vector3(ax, th + 0.6, az);
    towerTops.push(top);
    if (i === 4) keciBurcuTop = top;

    const len = Math.hypot(bx - ax, bz - az);
    const dirX = (bx - ax) / len;
    const dirZ = (bz - az) / len;
    const g = GATES.find((gd) => gd.edge === i);
    const rot = -Math.atan2(bz - az, bx - ax);
    if (g) {
      const mx = (ax + bx) / 2;
      const mz = (az + bz) / 2;
      const half = GATE_WIDTH / 2 + 3;
      wall(ax, az, mx - dirX * half, mz - dirZ * half, WALL_H, WALL_T);
      wall(mx + dirX * half, mz + dirZ * half, bx, bz, WALL_H, WALL_T);
      gate(mx, mz, rot, GATE_WIDTH, WALL_H + 1, WALL_T);
      for (const s of [-1, 1]) {
        const tx = mx + dirX * s * (half + 1.5);
        const tz = mz + dirZ * s * (half + 1.5);
        tower(tx, tz, 5, 16.5, 12);
        towerTops.push(new THREE.Vector3(tx, 17.1, tz));
      }
      // Kapı geçidinin kenarları
      col.addSeg(mx - dirX * half, mz - dirZ * half, mx - dirX * 3.1, mz - dirZ * 3.1, WALL_T / 2 + 0.8);
      col.addSeg(mx + dirX * half, mz + dirZ * half, mx + dirX * 3.1, mz + dirZ * 3.1, WALL_T / 2 + 0.8);
    } else {
      const info = wall(ax, az, bx, bz, WALL_H, WALL_T);
      // Ara burçlar (gerçek surlarda 82 burç var)
      if (info) {
        const n = Math.floor(len / 30);
        for (let k = 1; k <= n; k++) {
          const f = k / (n + 1);
          const x = ax + (bx - ax) * f + info.nx * 1.8;
          const z = az + (bz - az) * f + info.nz * 1.8;
          tower(x, z, 4.4, 14, 12);
          towerTops.push(new THREE.Vector3(x, 14.6, z));
        }
      }
    }
  }

  // --- İçkale iç suru ---
  for (let i = 0; i < ICKALE_WALL.length - 1; i++) {
    const [ax, az] = ICKALE_WALL[i] as Vec2;
    const [bx, bz] = ICKALE_WALL[i + 1] as Vec2;
    if (i === 1) {
      // Kapılı kenar
      const gx = ICKALE_GATE.x;
      const gz = ICKALE_GATE.z;
      const len = Math.hypot(bx - ax, bz - az);
      const dx = (bx - ax) / len;
      const dz = (bz - az) / len;
      const half = GATE_WIDTH / 2 + 3;
      wall(ax, az, gx - dx * half, gz - dz * half, 8, 2.6);
      wall(gx + dx * half, gz + dz * half, bx, bz, 8, 2.6);
      gate(gx, gz, -Math.atan2(bz - az, bx - ax), GATE_WIDTH, 8, 2.6);
      for (const s of [-1, 1]) tower(gx + dx * s * (half + 1.2), gz + dz * s * (half + 1.2), 3.8, 11, 12);
      col.addSeg(gx - dx * half, gz - dz * half, gx - dx * 3.1, gz - dz * 3.1, 2.1);
      col.addSeg(gx + dx * half, gz + dz * half, gx + dx * 3.1, gz + dz * 3.1, 2.1);
    } else {
      wall(ax, az, bx, bz, 8, 2.6);
    }
  }
  tower(ICKALE_WALL[1][0], ICKALE_WALL[1][1], 4.4, 11.5, 12);

  batch.build(root);

  const inst = new THREE.InstancedMesh(new THREE.BoxGeometry(1.15, 1.05, 0.75), M.bazalt, merlons.length);
  merlons.forEach((m, i) => inst.setMatrixAt(i, m));
  inst.castShadow = inst.receiveShadow = true;
  root.add(inst);

  return { towerTops, keciBurcuTop };
}
