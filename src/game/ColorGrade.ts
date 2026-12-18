import * as THREE from 'three';
import { ShaderPass } from 'three/addons/postprocessing/ShaderPass.js';

/**
 * Filmic grade applied after tone mapping, in display space: a gentle S-curve,
 * saturation, cool shadows / warm highlights, vignette and fine grain.
 * The grain also breaks up 8-bit banding in sky gradients.
 */
const shader = {
  name: 'ColorGrade',
  uniforms: {
    tDiffuse: { value: null as THREE.Texture | null },
    time: { value: 0 },
    aspect: { value: 1 },
    contrast: { value: 0.22 },
    saturation: { value: 1.08 },
    shadowTint: { value: new THREE.Vector3(-0.015, 0.004, 0.03) },
    highlightTint: { value: new THREE.Vector3(0.03, 0.012, -0.02) },
    vignette: { value: 0.32 },
    grain: { value: 0.03 },
  },
  vertexShader: /* glsl */ `
    varying vec2 vUv;
    void main() {
      vUv = uv;
      gl_Position = projectionMatrix * modelViewMatrix * vec4(position, 1.0);
    }`,
  fragmentShader: /* glsl */ `
    uniform sampler2D tDiffuse;
    uniform float time, aspect, contrast, saturation, vignette, grain;
    uniform vec3 shadowTint, highlightTint;
    varying vec2 vUv;

    float hash(vec2 p) {
      vec3 q = fract(vec3(p.xyx) * 0.1031);
      q += dot(q, q.yzx + 33.33);
      return fract((q.x + q.y) * q.z);
    }

    void main() {
      vec3 c = texture2D(tDiffuse, vUv).rgb;
      float l = dot(c, vec3(0.2126, 0.7152, 0.0722));
      c += shadowTint * (1.0 - l) * (1.0 - l) + highlightTint * l * l;
      c = mix(vec3(l), c, saturation);
      c = clamp(c, 0.0, 1.0);
      c = mix(c, c * c * (3.0 - 2.0 * c), contrast);
      vec2 d = (vUv - 0.5) * vec2(aspect, 1.0);
      c *= 1.0 - vignette * smoothstep(0.35, 1.05, length(d));
      c += (hash(gl_FragCoord.xy + fract(time) * 517.0) - 0.5) * grain;
      gl_FragColor = vec4(c, 1.0);
    }`,
};

export class ColorGrade extends ShaderPass {
  constructor() {
    super(shader);
  }

  update(time: number, aspect: number): void {
    this.uniforms.time.value = time;
    this.uniforms.aspect.value = aspect;
  }
}
