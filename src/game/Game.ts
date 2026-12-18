import * as THREE from 'three';
import { EffectComposer } from 'three/addons/postprocessing/EffectComposer.js';
import { OutputPass } from 'three/addons/postprocessing/OutputPass.js';
import { RenderPass } from 'three/addons/postprocessing/RenderPass.js';
import { UnrealBloomPass } from 'three/addons/postprocessing/UnrealBloomPass.js';

export type UpdateFn = (dt: number) => void;
export type Quality = 'yuksek' | 'orta';

/**
 * Oyunun çekirdeği: renderer, sahne, kamera, son işleme (bloom + ton eşleme)
 * ve oyun döngüsü. İçerik onUpdate ile döngüye bağlanır.
 */
export class Game {
  readonly renderer: THREE.WebGLRenderer;
  readonly scene = new THREE.Scene();
  readonly camera: THREE.PerspectiveCamera;
  private readonly composer: EffectComposer;
  private readonly bloom: UnrealBloomPass;
  private readonly clock = new THREE.Clock();
  private readonly updaters: UpdateFn[] = [];
  private readonly afterRender: (() => void)[] = [];
  quality: Quality = 'yuksek';

  constructor(container: HTMLElement) {
    this.renderer = new THREE.WebGLRenderer({ antialias: false, powerPreference: 'high-performance' });
    this.renderer.setPixelRatio(Math.min(window.devicePixelRatio, 2));
    this.renderer.setSize(window.innerWidth, window.innerHeight);
    this.renderer.shadowMap.enabled = true;
    this.renderer.shadowMap.type = THREE.PCFSoftShadowMap;
    this.renderer.toneMapping = THREE.ACESFilmicToneMapping;
    container.appendChild(this.renderer.domElement);

    this.camera = new THREE.PerspectiveCamera(50, window.innerWidth / window.innerHeight, 0.25, 9000);

    // MSAA'lı HDR hedef: kenar yumuşatma + parlak ateşlerin taşması
    const rt = new THREE.WebGLRenderTarget(1, 1, { type: THREE.HalfFloatType, samples: 4 });
    this.composer = new EffectComposer(this.renderer, rt);
    this.composer.addPass(new RenderPass(this.scene, this.camera));
    this.bloom = new UnrealBloomPass(new THREE.Vector2(1, 1), 0.35, 0.5, 1.6);
    this.composer.addPass(this.bloom);
    this.composer.addPass(new OutputPass());
    this.onResize();
    window.addEventListener('resize', () => this.onResize());
  }

  setQuality(q: Quality): void {
    this.quality = q;
    const pr = Math.min(window.devicePixelRatio, q === 'yuksek' ? 2 : 1);
    this.renderer.setPixelRatio(pr);
    this.composer.setPixelRatio(pr);
    this.bloom.enabled = true;
    this.renderer.shadowMap.type = q === 'yuksek' ? THREE.PCFSoftShadowMap : THREE.PCFShadowMap;
    this.onResize();
  }

  /** Her karede çağrılacak bir fonksiyon ekler. dt: saniye. */
  onUpdate(fn: UpdateFn): void {
    this.updaters.push(fn);
  }

  /** Çizimden sonra çalışır (ekran üstü etiketler gibi). */
  onAfterRender(fn: () => void): void {
    this.afterRender.push(fn);
  }

  /** Zamanı elle ileri sarar (test ve hata ayıklama için). */
  step(seconds: number, fps = 30): void {
    const dt = 1 / fps;
    for (let t = 0; t < seconds; t += dt) for (const fn of this.updaters) fn(dt);
    this.render();
  }

  start(): void {
    this.renderer.setAnimationLoop(() => {
      const dt = Math.min(this.clock.getDelta(), 0.1);
      for (const fn of this.updaters) fn(dt);
      this.render();
    });
  }

  private render(): void {
    this.composer.render();
    for (const fn of this.afterRender) fn();
  }

  private onResize(): void {
    const w = window.innerWidth;
    const h = window.innerHeight;
    this.camera.aspect = w / h;
    this.camera.updateProjectionMatrix();
    this.renderer.setSize(w, h);
    this.composer.setSize(w, h);
    this.bloom.setSize(w, h);
  }
}
