import * as THREE from 'three';

interface Label {
  el: HTMLDivElement;
  pos: () => THREE.Vector3;
  visible: () => boolean;
  maxDist: number;
}

/** 3B dünyadaki yer ve karakter adlarını ekrana yansıtır. */
export class WorldLabels {
  private readonly labels: Label[] = [];
  private readonly layer = document.getElementById('labels')!;
  private readonly v = new THREE.Vector3();

  constructor(private readonly camera: THREE.PerspectiveCamera) {}

  add(text: string, cls: string, pos: () => THREE.Vector3, visible: () => boolean = () => true, maxDist = 400): void {
    const el = document.createElement('div');
    el.className = `wl ${cls}`;
    el.textContent = text;
    this.layer.appendChild(el);
    this.labels.push({ el, pos, visible, maxDist });
  }

  update(): void {
    const w = window.innerWidth;
    const h = window.innerHeight;
    for (const l of this.labels) {
      const p = l.pos();
      let show = l.visible() && this.camera.position.distanceTo(p) < l.maxDist;
      if (show) {
        this.v.copy(p).project(this.camera);
        const x = (this.v.x * 0.5 + 0.5) * w;
        const y = (-this.v.y * 0.5 + 0.5) * h;
        show = this.v.z > -1 && this.v.z < 1 && x > -40 && x < w + 40 && y > -30 && y < h + 30;
        if (show) {
          l.el.style.left = `${x}px`;
          l.el.style.top = `${y}px`;
        }
      }
      l.el.style.opacity = show ? '1' : '0';
    }
  }
}
