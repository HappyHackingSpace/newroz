import * as THREE from 'three';
import { CHARACTERS, type CharacterId } from '../story/characters';
import { Actor, type Team } from './Actor';
import { SkinnedBody, type KitAssets, type Look } from './SkinnedBody';

/** Which kit dresses whom. Dehak, the Dêws and Şahmaran have no kit yet and stay procedural. */
function lookFor(id: CharacterId, v: number): Look | null {
  switch (id) {
    case 'kawa':
      return { kit: 'man_peasant', cloth: 1, wear: ['Hair_Beard'], height: 1.86, hair: 0x4a4542, posu: 'siyahBeyaz' };
    case 'deriUstasi':
      return { kit: 'man_ranger', wear: ['Hood', 'Hair_Beard'], height: 1.76, hair: 0x1c1816 };
    case 'genc':
      return { kit: 'man_peasant', cloth: 3, wear: ['Hair_Buzzed'], height: 1.66 + (v % 2) * 0.04, hair: 0x1f1a16 };
    case 'halk': {
      const cloth = ((v % 3) + 1) as 1 | 2 | 3;
      if (v % 3 === 1) return { kit: 'woman_peasant', cloth, wear: [v % 2 ? 'Hair_Buns' : 'Hair_Long'], height: 1.62 + (v % 4) * 0.03, hair: 0x1a1210 };
      return { kit: 'man_peasant', cloth, wear: v % 4 < 3 ? ['Hair_Beard'] : [], height: 1.72 + (v % 5) * 0.03, hair: 0x1f1a16, posu: v % 2 ? 'siyahBeyaz' : 'bordo' };
    }
    default:
      return null;
  }
}

/** Sahnedeki tüm karakterler. Yerleşimleri her bölüm kendisi yapar. */
export class Cast {
  readonly all: Actor[] = [];
  readonly kawa: Actor;
  readonly usta: Actor;
  readonly dehak: Actor;
  readonly sahmaran: Actor;
  readonly dews: Actor[];
  readonly youths: Actor[];
  readonly people: Actor[] = [];
  private readonly variants = new Map<Actor, number>();

  constructor(private readonly parent: THREE.Object3D) {
    this.kawa = this.spawn('kawa', 'halk');
    this.usta = this.spawn('deriUstasi', 'halk');
    this.dehak = this.spawn('dehak', 'zulum');
    this.sahmaran = this.spawn('sahmaran', 'notr');
    this.dews = [0, 1, 2, 3].map(() => this.spawn('dew', 'zulum'));
    this.youths = [0, 1].map((i) => this.spawn('genc', 'notr', 100 + i));
    for (let i = 0; i < 18; i++) this.people.push(this.spawn('halk', 'halk', i));
  }

  private spawn(id: CharacterId, team: Team, variant = 0): Actor {
    const a = new Actor(CHARACTERS[id], team, variant);
    this.variants.set(a, variant);
    // Karakterler 1. katmanda: ana kamera ve gölge görür, su yansıması görmez (performans)
    a.root.traverse((o) => o.layers.set(1));
    this.parent.add(a.root);
    this.all.push(a);
    return a;
  }

  /** Swaps in the rigged models; until this runs the procedural ones stand in. */
  dress(kits: KitAssets): void {
    for (const a of this.all) {
      const look = lookFor(a.def.id, this.variants.get(a) ?? 0);
      if (!look) continue;
      const body = new SkinnedBody(kits, look);
      body.root.traverse((o) => o.layers.set(1));
      a.useSkinned(body);
    }
  }

  /** camera: uzaktaki karakterlerin çizimini atlamak için. */
  update(dt: number, camera?: THREE.Camera): void {
    for (const a of this.all) {
      if (!a.root.visible) continue;
      a.update(dt);
      if (!camera || a.customModel) continue;
      const near = camera.position.distanceTo(a.position) < 260;
      if (a.body) a.body.root.visible = near;
      else a.rig.root.visible = near;
    }
  }
}
