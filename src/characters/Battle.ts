import type { Actor } from './Actor';

/**
 * Basit savaş simülasyonu: her savaşçı en yakın düşmanına yürür,
 * menzile girince belirli aralıklarla vurur. Rastgelelik yok; her seferinde aynı sonuç.
 */
export class Battle {
  constructor(private readonly actors: Actor[]) {
    actors.forEach((a) => a.setHpVisible(true));
  }

  update(dt: number): void {
    for (const a of this.actors) {
      if (!a.alive || a.team === 'notr') continue;
      a.cooldown -= dt;
      const enemy = this.nearestEnemy(a);
      if (!enemy) {
        a.stop();
        continue;
      }
      const d = a.position.distanceTo(enemy.position);
      if (d > a.def.stats.range + enemy.radius) {
        a.moveTo(enemy.position);
      } else {
        a.stop();
        a.faceTowards(enemy.position);
        if (a.cooldown <= 0) {
          a.attack();
          enemy.takeDamage(a.def.stats.attack);
          a.cooldown = a.def.stats.interval;
        }
      }
    }
    this.separate();
  }

  isDefeated(team: Actor['team']): boolean {
    return this.actors.filter((a) => a.team === team).every((a) => !a.alive);
  }

  private nearestEnemy(a: Actor): Actor | null {
    let best: Actor | null = null;
    let bestD = Infinity;
    for (const b of this.actors) {
      if (!b.alive || b.team === a.team || b.team === 'notr') continue;
      const d = a.position.distanceToSquared(b.position);
      if (d < bestD) {
        bestD = d;
        best = b;
      }
    }
    return best;
  }

  private separate(): void {
    const live = this.actors.filter((a) => a.alive);
    for (let i = 0; i < live.length; i++) {
      for (let j = i + 1; j < live.length; j++) {
        const a = live[i].position;
        const b = live[j].position;
        const min = live[i].radius + live[j].radius;
        const dx = b.x - a.x;
        const dz = b.z - a.z;
        const d = Math.hypot(dx, dz) || 0.001;
        if (d < min) {
          const push = (min - d) / 2;
          a.x -= (dx / d) * push;
          a.z -= (dz / d) * push;
          b.x += (dx / d) * push;
          b.z += (dz / d) * push;
        }
      }
    }
  }
}
