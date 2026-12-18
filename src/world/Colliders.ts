import type * as THREE from 'three';
import { closestOnSegment } from '../util';

interface Seg { k: 0; ax: number; az: number; bx: number; bz: number; r: number }
interface Circle { k: 1; x: number; z: number; r: number }
interface Box { k: 2; x: number; z: number; hw: number; hd: number; c: number; s: number }
type Shape = Seg | Circle | Box;

const CELL = 16;

/**
 * Gezme modunda karakterin duvarlardan ve binalardan geçmesini engeller.
 * Binlerce engel olduğu için hücrelere bölünür; karakter sadece yakınındakilere bakar.
 */
export class Colliders {
  private readonly grid = new Map<string, Shape[]>();

  private insert(s: Shape, minX: number, minZ: number, maxX: number, maxZ: number): void {
    for (let cx = Math.floor(minX / CELL); cx <= Math.floor(maxX / CELL); cx++) {
      for (let cz = Math.floor(minZ / CELL); cz <= Math.floor(maxZ / CELL); cz++) {
        const key = `${cx},${cz}`;
        let list = this.grid.get(key);
        if (!list) this.grid.set(key, (list = []));
        list.push(s);
      }
    }
  }

  addSeg(ax: number, az: number, bx: number, bz: number, r: number): void {
    this.insert({ k: 0, ax, az, bx, bz, r }, Math.min(ax, bx) - r, Math.min(az, bz) - r, Math.max(ax, bx) + r, Math.max(az, bz) + r);
  }

  addCircle(x: number, z: number, r: number): void {
    this.insert({ k: 1, x, z, r }, x - r, z - r, x + r, z + r);
  }

  /** rotY: three.js'teki y ekseni dönüşüyle aynı. */
  addBox(x: number, z: number, w: number, d: number, rotY = 0): void {
    const e = Math.hypot(w, d) / 2;
    this.insert({ k: 2, x, z, hw: w / 2, hd: d / 2, c: Math.cos(rotY), s: Math.sin(rotY) }, x - e, z - e, x + e, z + e);
  }

  /** p'yi engellerin dışına iter. */
  resolve(p: THREE.Vector3, radius: number): void {
    for (let iter = 0; iter < 3; iter++) {
      const seen = new Set<Shape>();
      for (let cx = Math.floor((p.x - radius) / CELL); cx <= Math.floor((p.x + radius) / CELL); cx++) {
        for (let cz = Math.floor((p.z - radius) / CELL); cz <= Math.floor((p.z + radius) / CELL); cz++) {
          for (const g of this.grid.get(`${cx},${cz}`) ?? []) {
            if (seen.has(g)) continue;
            seen.add(g);
            this.push(g, p, radius);
          }
        }
      }
    }
  }

  /** Nokta bir engelin içinde mi? (kamera çarpışması için) */
  blocked(x: number, z: number, radius: number): boolean {
    const probe = { x, z } as THREE.Vector3;
    for (const g of this.grid.get(`${Math.floor(x / CELL)},${Math.floor(z / CELL)}`) ?? []) {
      probe.x = x;
      probe.z = z;
      this.push(g, probe, radius);
      if (probe.x !== x || probe.z !== z) return true;
    }
    return false;
  }

  private push(g: Shape, p: THREE.Vector3, radius: number): void {
    if (g.k === 0) {
      const c = closestOnSegment(p.x, p.z, g.ax, g.az, g.bx, g.bz);
      const min = g.r + radius;
      if (c.d < min) {
        const d = c.d || 1e-6;
        p.x = c.x + ((p.x - c.x) / d) * min;
        p.z = c.z + ((p.z - c.z) / d) * min;
      }
    } else if (g.k === 1) {
      const dx = p.x - g.x;
      const dz = p.z - g.z;
      const d = Math.hypot(dx, dz) || 1e-6;
      const min = g.r + radius;
      if (d < min) {
        p.x = g.x + (dx / d) * min;
        p.z = g.z + (dz / d) * min;
      }
    } else {
      const dx = p.x - g.x;
      const dz = p.z - g.z;
      // Dünya → kutunun yerel ekseni
      const lx = dx * g.c - dz * g.s;
      const lz = dx * g.s + dz * g.c;
      const cx = Math.max(-g.hw, Math.min(g.hw, lx));
      const cz = Math.max(-g.hd, Math.min(g.hd, lz));
      const ox = lx - cx;
      const oz = lz - cz;
      const d = Math.hypot(ox, oz);
      let nlx = lx;
      let nlz = lz;
      if (d === 0) {
        if (g.hw - Math.abs(lx) < g.hd - Math.abs(lz)) nlx = Math.sign(lx || 1) * (g.hw + radius);
        else nlz = Math.sign(lz || 1) * (g.hd + radius);
      } else if (d < radius) {
        nlx = cx + (ox / d) * radius;
        nlz = cz + (oz / d) * radius;
      } else return;
      p.x = g.x + nlx * g.c + nlz * g.s;
      p.z = g.z - nlx * g.s + nlz * g.c;
    }
  }
}
