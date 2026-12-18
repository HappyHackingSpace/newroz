/**
 * Sentezlenmiş sesler (dosya gerektirmez): ortam uğultusu, çekiç, darbe, çan,
 * ateş çıtırtısı ve Newroz akoru. Tarayıcı kuralı gereği ilk tıklamadan sonra açılır.
 */
export class AudioSys {
  private ctx: AudioContext | null = null;
  private drone: GainNode | null = null;
  private fireGain: GainNode | null = null;
  muted = true;

  private init(): void {
    if (this.ctx) return;
    const C = window.AudioContext;
    if (!C) return;
    const ctx = (this.ctx = new C());
    // Ortam: alçak, filtrelenmiş iki ton
    const o1 = ctx.createOscillator();
    const o2 = ctx.createOscillator();
    const f = ctx.createBiquadFilter();
    this.drone = ctx.createGain();
    o1.type = 'sawtooth';
    o1.frequency.value = 73.42;
    o2.type = 'triangle';
    o2.frequency.value = 110;
    f.type = 'lowpass';
    f.frequency.value = 190;
    this.drone.gain.value = 0;
    o1.connect(f);
    o2.connect(f);
    f.connect(this.drone).connect(ctx.destination);
    o1.start();
    o2.start();
    // Ateş çıtırtısı: filtrelenmiş gürültü
    const buf = ctx.createBuffer(1, ctx.sampleRate * 2, ctx.sampleRate);
    const d = buf.getChannelData(0);
    for (let i = 0; i < d.length; i++) d[i] = (Math.random() * 2 - 1) * (Math.random() < 0.02 ? 1 : 0.15);
    const src = ctx.createBufferSource();
    src.buffer = buf;
    src.loop = true;
    const bp = ctx.createBiquadFilter();
    bp.type = 'bandpass';
    bp.frequency.value = 1800;
    this.fireGain = ctx.createGain();
    this.fireGain.gain.value = 0;
    src.connect(bp).connect(this.fireGain).connect(ctx.destination);
    src.start();
  }

  toggle(): boolean {
    this.init();
    if (!this.ctx) return false;
    if (this.ctx.state === 'suspended') void this.ctx.resume();
    this.muted = !this.muted;
    this.drone?.gain.setTargetAtTime(this.muted ? 0 : 0.035, this.ctx.currentTime, 0.3);
    if (!this.muted) this.chime(330, 0.1);
    return !this.muted;
  }

  /** Ateş sesinin gücü (0..1). */
  setFire(v: number): void {
    if (this.ctx && this.fireGain) this.fireGain.gain.setTargetAtTime(this.muted ? 0 : v * 0.05, this.ctx.currentTime, 0.4);
  }

  chime(freq: number, vol = 0.06): void {
    if (this.muted || !this.ctx) return;
    const now = this.ctx.currentTime;
    const o = this.ctx.createOscillator();
    const g = this.ctx.createGain();
    o.type = 'sine';
    o.frequency.setValueAtTime(freq, now);
    g.gain.setValueAtTime(vol, now);
    g.gain.exponentialRampToValueAtTime(0.0001, now + 0.7);
    o.connect(g).connect(this.ctx.destination);
    o.start(now);
    o.stop(now + 0.75);
  }

  hammer(): void {
    if (this.muted || !this.ctx) return;
    const now = this.ctx.currentTime;
    const g = this.ctx.createGain();
    g.gain.setValueAtTime(0.08, now);
    g.gain.exponentialRampToValueAtTime(0.0001, now + 0.35);
    for (const [f0, f1, type] of [[1180, 300, 'triangle'], [2450, 620, 'square'], [3900, 1400, 'sine']] as const) {
      const o = this.ctx.createOscillator();
      o.type = type;
      o.frequency.setValueAtTime(f0, now);
      o.frequency.exponentialRampToValueAtTime(f1, now + 0.2);
      o.connect(g);
      o.start(now);
      o.stop(now + 0.36);
    }
    g.connect(this.ctx.destination);
  }

  impact(): void {
    if (this.muted || !this.ctx) return;
    const now = this.ctx.currentTime;
    const o = this.ctx.createOscillator();
    const g = this.ctx.createGain();
    o.type = 'sawtooth';
    o.frequency.setValueAtTime(150, now);
    o.frequency.exponentialRampToValueAtTime(30, now + 0.5);
    g.gain.setValueAtTime(0.25, now);
    g.gain.exponentialRampToValueAtTime(0.0001, now + 0.55);
    o.connect(g).connect(this.ctx.destination);
    o.start(now);
    o.stop(now + 0.56);
  }

  newroz(): void {
    [220, 277.18, 329.63, 440, 554.37, 659.25].forEach((f, i) => setTimeout(() => this.chime(f, 0.05), i * 140));
  }
}
