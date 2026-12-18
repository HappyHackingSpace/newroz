import * as THREE from 'three';
import { GTAOPass } from 'three/addons/postprocessing/GTAOPass.js';

/**
 * Ambient occlusion (GTAO): darkens corners, alley floors, arch soffits and
 * contact points so buildings and characters sit on the ground.
 *
 * GTAOPass only hides points and lines from its depth/normal buffer. Fire,
 * smoke and glow sprites do not write depth either; left in, they would cast a
 * dark halo around themselves, so they are hidden too.
 */
export class AmbientOcclusion extends GTAOPass {
  private readonly hidden: THREE.Object3D[] = [];

  constructor(scene: THREE.Scene, camera: THREE.PerspectiveCamera) {
    super(scene, camera, 1, 1);
    // Units are metres: alleys are ~3 m wide, houses ~8 m tall. A larger radius lets facing walls darken each other.
    this.updateGtaoMaterial({ radius: 1.6, distanceExponent: 1.4, thickness: 1.2, scale: 1, samples: 12 });
    this.updatePdMaterial({ lumaPhi: 10, depthPhi: 2, normalPhi: 3, radius: 6, rings: 2, samples: 16 });
    this.blendIntensity = 0.9;
  }

  override render(...args: Parameters<GTAOPass['render']>): void {
    this.scene.traverseVisible((o) => {
      const m = (o as THREE.Mesh).material as THREE.Material | undefined;
      if ((o as THREE.Sprite).isSprite || (m && !Array.isArray(m) && m.transparent && !m.depthWrite)) this.hidden.push(o);
    });
    for (const o of this.hidden) o.visible = false;
    try {
      super.render(...args);
    } finally {
      for (const o of this.hidden) o.visible = true;
      this.hidden.length = 0;
    }
  }
}
