import * as THREE from 'three';
import { CHARACTERS, type CharacterId } from '../story/characters';
import { Actor, type Team } from './Actor';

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
    // Karakterler 1. katmanda: ana kamera ve gölge görür, su yansıması görmez (performans)
    a.root.traverse((o) => o.layers.set(1));
    this.parent.add(a.root);
    this.all.push(a);
    return a;
  }

  /** camera: uzaktaki karakterlerin çizimini atlamak için. */
  update(dt: number, camera?: THREE.Camera): void {
    for (const a of this.all) {
      if (!a.root.visible) continue;
      a.update(dt);
      if (camera && !a.customModel) a.rig.root.visible = camera.position.distanceTo(a.position) < 260;
    }
  }
}
