import * as THREE from 'three';
import type { AudioSys } from '../audio/Audio';
import type { Battle } from '../characters/Battle';
import type { Cast } from '../characters/Cast';
import { damp } from '../util';
import type { Lighting } from '../world/SkySystem';
import type { World } from '../world/World';
import type { CharacterId } from './characters';

export interface Shot {
  pos: THREE.Vector3;
  look: THREE.Vector3;
}

/** Bölümlerin erişebildiği her şey. */
export interface StoryContext {
  world: World;
  cast: Cast;
  audio: AudioSys;
  battle: Battle | null;
  /** Bölüm başından beri geçen süre (saniye). */
  t: number;
  /** Bölüme özel geçici değerler. */
  vars: Record<string, number>;
  shake(amount: number): void;
}

export interface Chapter {
  title: string;
  lines: string[];
  /** Küçük açıklama notu (ör. "oyun uyarlaması"). */
  note?: string;
  /** Karakter panelinde görünenler. */
  cast: CharacterId[];
  lighting: Lighting;
  shot(ctx: StoryContext): Shot;
  /** Bölümü sıfırdan kurar (geri/ileri atlamada da çalışır). */
  enter?(ctx: StoryContext): void;
  update?(ctx: StoryContext, dt: number): void;
  /** Bölümün bitip bitmediği; yoksa metin bitince biter. */
  isDone?(ctx: StoryContext): boolean;
}

/** Arayüzün hikâye yönetmeninden beklediği şeyler. */
export interface StoryView {
  setChapter(index: number, total: number, title: string): void;
  setText(text: string): void;
  setNote(note?: string): void;
  setHint(hint: string): void;
  setCast(ids: CharacterId[]): void;
  setAuto(on: boolean): void;
}

const TYPE_SPEED = 48;
const READ_TIME = 3.2;

/** Bölümleri oynatır, kamerayı, anlatımı ve otomatik oynatmayı yönetir. */
export class StoryDirector {
  index = -1;
  active = true;
  autoPlay = false;
  private typed = 0;
  private fullText = '';
  private readyTimer = 0;
  private shakeAmt = 0;
  readonly camPos = new THREE.Vector3(160, 90, 200);
  readonly camLook = new THREE.Vector3(0, 0, 0);
  /** Kullanıcı fareyle kamerayı çevirdiyse yönetmen kamerası durur. */
  private orbit: { az: number; el: number; dist: number } | null = null;

  constructor(
    private readonly camera: THREE.PerspectiveCamera,
    readonly ctx: StoryContext,
    readonly chapters: Chapter[],
    private readonly view: StoryView,
  ) {
    ctx.shake = (a) => (this.shakeAmt = Math.max(this.shakeAmt, a));
  }

  get chapter(): Chapter {
    return this.chapters[Math.max(0, this.index)];
  }

  get focus(): THREE.Vector3 {
    return this.camLook;
  }

  goTo(i: number): void {
    this.index = THREE.MathUtils.clamp(i, 0, this.chapters.length - 1);
    const ch = this.chapter;
    this.ctx.t = 0;
    this.ctx.vars = {};
    this.ctx.battle = null;
    this.typed = 0;
    this.readyTimer = 0;
    this.orbit = null;
    this.fullText = ch.lines.join('\n\n');
    this.view.setChapter(this.index, this.chapters.length, ch.title);
    this.view.setNote(ch.note);
    this.view.setCast(ch.cast);
    this.ctx.world.sky.set(ch.lighting);
    ch.enter?.(this.ctx);
    if (this.index === this.chapters.length - 1) this.ctx.audio.newroz();
    else this.ctx.audio.chime(260 + this.index * 24, 0.05);
  }

  next(): void {
    this.goTo(this.index >= this.chapters.length - 1 ? 0 : this.index + 1);
  }

  prev(): void {
    this.goTo(this.index - 1);
  }

  /** Boşluk/→: önce metni tamamla, sonra sonraki bölüm. */
  advance(): void {
    if (this.typed < this.fullText.length) this.typed = this.fullText.length;
    else this.next();
  }

  setAuto(on: boolean): void {
    this.autoPlay = on;
    this.view.setAuto(on);
  }

  // --- Kamera ---

  userOrbit(dx: number, dy: number): void {
    if (!this.orbit) {
      const off = this.camPos.clone().sub(this.camLook);
      const dist = off.length();
      this.orbit = { az: Math.atan2(off.x, off.z), el: Math.asin(THREE.MathUtils.clamp(off.y / dist, -1, 1)), dist };
    }
    this.orbit.az -= dx * 0.005;
    this.orbit.el = THREE.MathUtils.clamp(this.orbit.el + dy * 0.004, 0.02, 1.45);
  }

  userZoom(delta: number): void {
    if (!this.orbit) this.userOrbit(0, 0);
    this.orbit!.dist = THREE.MathUtils.clamp(this.orbit!.dist * (1 + delta * 0.001), 2.5, 600);
  }

  resetCamera(): void {
    this.orbit = null;
  }

  private get canAdvance(): boolean {
    return this.typed >= this.fullText.length && (this.chapter.isDone?.(this.ctx) ?? true);
  }

  update(dt: number): void {
    if (this.index < 0) return;
    const ch = this.chapter;
    this.ctx.t += dt;
    ch.update?.(this.ctx, dt);
    this.ctx.battle?.update(dt);

    this.typed = Math.min(this.fullText.length, this.typed + dt * TYPE_SPEED);
    this.view.setText(this.fullText.slice(0, Math.floor(this.typed)));
    if (this.typed < this.fullText.length) this.view.setHint('Boşluk: metni geç · ← → bölümler · A otomatik · sürükle: kamerayı çevir');
    else if (!this.canAdvance) this.view.setHint('Simülasyon sürüyor… · → ile geçebilirsin');
    else this.view.setHint('Boşluk / →: devam · ←: geri · A otomatik · R kamera');

    if (this.autoPlay && this.canAdvance) {
      this.readyTimer += dt;
      if (this.readyTimer > READ_TIME) {
        if (this.index < this.chapters.length - 1) this.next();
        else this.setAuto(false);
      }
    }

    // Kamera
    const shot = ch.shot(this.ctx);
    const k = damp(1.8, dt);
    this.camLook.lerp(shot.look, k);
    if (this.orbit) {
      const o = this.orbit;
      const goal = this.camLook.clone().add(new THREE.Vector3(Math.sin(o.az) * Math.cos(o.el), Math.sin(o.el), Math.cos(o.az) * Math.cos(o.el)).multiplyScalar(o.dist));
      this.camPos.lerp(goal, damp(10, dt));
    } else this.camPos.lerp(shot.pos, k);
    this.applyCamera(dt);
  }

  applyCamera(dt: number): void {
    this.camera.position.copy(this.camPos);
    if (this.shakeAmt > 0.003) {
      this.camera.position.x += (Math.random() - 0.5) * this.shakeAmt;
      this.camera.position.y += (Math.random() - 0.5) * this.shakeAmt * 0.6;
      this.shakeAmt *= Math.exp(-dt * 6);
    }
    this.camera.lookAt(this.camLook);
  }
}
