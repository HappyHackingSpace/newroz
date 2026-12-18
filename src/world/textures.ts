import * as THREE from 'three';

const BASE = import.meta.env.BASE_URL;

/** Canvas üzerinde çizilen tekrarlanabilir doku. */
export function canvasTexture(size: number, draw: (ctx: CanvasRenderingContext2D, s: number) => void, color = true): THREE.CanvasTexture {
  const c = document.createElement('canvas');
  c.width = c.height = size;
  draw(c.getContext('2d')!, size);
  const t = new THREE.CanvasTexture(c);
  t.wrapS = t.wrapT = THREE.RepeatWrapping;
  if (color) t.colorSpace = THREE.SRGBColorSpace;
  t.anisotropy = 8;
  return t;
}

/** Yüksekliği (parlaklık) normal haritasına çevirir (Sobel). */
function heightToNormal(src: ImageData, strength: number): ImageData {
  const { width: w, height: h, data } = src;
  const out = new ImageData(w, h);
  const lum = (x: number, y: number) => {
    const i = (((y + h) % h) * w + ((x + w) % w)) * 4;
    return (data[i] * 0.299 + data[i + 1] * 0.587 + data[i + 2] * 0.114) / 255;
  };
  for (let y = 0; y < h; y++) {
    for (let x = 0; x < w; x++) {
      const dx =
        lum(x + 1, y - 1) + 2 * lum(x + 1, y) + lum(x + 1, y + 1) - lum(x - 1, y - 1) - 2 * lum(x - 1, y) - lum(x - 1, y + 1);
      const dy =
        lum(x - 1, y + 1) + 2 * lum(x, y + 1) + lum(x + 1, y + 1) - lum(x - 1, y - 1) - 2 * lum(x, y - 1) - lum(x + 1, y - 1);
      const nx = -dx * strength;
      const ny = -dy * strength;
      const len = Math.hypot(nx, ny, 1);
      const i = (y * w + x) * 4;
      out.data[i] = ((nx / len) * 0.5 + 0.5) * 255;
      out.data[i + 1] = ((ny / len) * 0.5 + 0.5) * 255;
      out.data[i + 2] = (1 / len) * 0.5 * 255 + 127;
      out.data[i + 3] = 255;
    }
  }
  return out;
}

export interface PhotoSet {
  map: THREE.Texture;
  roughnessMap?: THREE.Texture;
  normalMap: THREE.Texture;
}

/**
 * Fotoğraf dokusunu yükler; istenirse CSS filtresiyle renk varyantı üretir
 * (ör. kahverengi taşı kara bazalta çevirmek) ve normal haritasını kendisi hesaplar.
 */
export function photoTexture(file: string, opts: { filter?: string; rough?: string; normalStrength?: number } = {}): PhotoSet {
  const mk = (color: boolean) => {
    const c = document.createElement('canvas');
    c.width = c.height = 4;
    const ctx = c.getContext('2d')!;
    ctx.fillStyle = color ? '#777' : '#8080ff';
    ctx.fillRect(0, 0, 4, 4);
    const t = new THREE.CanvasTexture(c);
    t.wrapS = t.wrapT = THREE.RepeatWrapping;
    t.anisotropy = 8;
    if (color) t.colorSpace = THREE.SRGBColorSpace;
    return t;
  };
  const map = mk(true);
  const normalMap = mk(false);
  const img = new Image();
  img.onload = () => {
    const s = img.width;
    const c = document.createElement('canvas');
    c.width = c.height = s;
    const ctx = c.getContext('2d', { willReadFrequently: true })!;
    ctx.filter = opts.filter ?? 'none';
    ctx.drawImage(img, 0, 0);
    map.image = c;
    map.needsUpdate = true;

    const n = document.createElement('canvas');
    n.width = n.height = s;
    const hctx = document.createElement('canvas').getContext('2d', { willReadFrequently: true })!;
    hctx.canvas.width = hctx.canvas.height = s;
    hctx.drawImage(img, 0, 0);
    n.getContext('2d')!.putImageData(heightToNormal(hctx.getImageData(0, 0, s, s), opts.normalStrength ?? 2.5), 0, 0);
    normalMap.image = n;
    normalMap.needsUpdate = true;
  };
  img.src = `${BASE}textures/${file}`;

  let roughnessMap: THREE.Texture | undefined;
  if (opts.rough) {
    roughnessMap = new THREE.TextureLoader().load(`${BASE}textures/${opts.rough}`);
    roughnessMap.wrapS = roughnessMap.wrapT = THREE.RepeatWrapping;
    roughnessMap.anisotropy = 8;
  }
  return { map, roughnessMap, normalMap };
}

/** Yumuşak, ortası parlak dairesel parıltı dokusu. */
export function glowTexture(inner: string, mid: string): THREE.CanvasTexture {
  return canvasTexture(128, (ctx, s) => {
    const g = ctx.createRadialGradient(s / 2, s / 2, 1, s / 2, s / 2, s / 2);
    g.addColorStop(0, inner);
    g.addColorStop(0.35, mid);
    g.addColorStop(1, 'rgba(0,0,0,0)');
    ctx.fillStyle = g;
    ctx.fillRect(0, 0, s, s);
  });
}

function noiseFill(ctx: CanvasRenderingContext2D, s: number, count: number, a: string, b: string, size = 6): void {
  for (let i = 0; i < count; i++) {
    ctx.fillStyle = Math.random() > 0.5 ? a : b;
    ctx.fillRect(Math.random() * s, Math.random() * s, 1 + Math.random() * size, 1 + Math.random() * size);
  }
}

// --- Kumaş ve yüzey dokuları (karakter referanslarından) ---

/** Kawa'nın siyah-beyaz puşisi. */
export const posuSiyahBeyaz = () =>
  canvasTexture(256, (ctx, s) => {
    ctx.fillStyle = '#e6e1d6';
    ctx.fillRect(0, 0, s, s);
    ctx.strokeStyle = '#18181a';
    ctx.lineWidth = 5;
    for (let i = -s; i < s * 2; i += 20) {
      ctx.beginPath();
      ctx.moveTo(i, 0);
      ctx.lineTo(i + s, s);
      ctx.stroke();
      ctx.beginPath();
      ctx.moveTo(i, s);
      ctx.lineTo(i + s, 0);
      ctx.stroke();
    }
    ctx.fillStyle = 'rgba(20,20,22,0.7)';
    for (let i = 0; i < s; i += 42) ctx.fillRect(0, i, s, 7);
    noiseFill(ctx, s, 900, 'rgba(255,255,255,0.05)', 'rgba(0,0,0,0.06)', 3);
  });

/** Deri Ustası'nın bordo puşisi. */
export const posuBordo = () =>
  canvasTexture(256, (ctx, s) => {
    ctx.fillStyle = '#5a2236';
    ctx.fillRect(0, 0, s, s);
    ctx.strokeStyle = '#2b0f19';
    ctx.lineWidth = 4;
    for (let i = 0; i < s; i += 22) {
      ctx.beginPath();
      ctx.moveTo(0, i);
      ctx.lineTo(s, i + 11);
      ctx.stroke();
    }
    ctx.fillStyle = '#a2626b';
    for (let y = 10; y < s; y += 30) for (let x = 10; x < s; x += 30) ctx.fillRect(x, y, 8, 4);
    noiseFill(ctx, s, 700, 'rgba(255,255,255,0.04)', 'rgba(0,0,0,0.08)', 3);
  });

/** Kırmızı-altın dokuma kuşak. */
export const kusak = () =>
  canvasTexture(256, (ctx, s) => {
    const colors = ['#a83424', '#c98a32', '#26140e', '#7d261a', '#d9a44c'];
    for (let y = 0; y < s; y += 16) {
      ctx.fillStyle = colors[(y / 16) % colors.length];
      ctx.fillRect(0, y, s, 16);
      ctx.fillStyle = 'rgba(224,170,78,0.9)';
      for (let x = (y / 16) % 2 ? 14 : 0; x < s; x += 28) ctx.fillRect(x + 4, y + 5, 10, 4);
    }
    noiseFill(ctx, s, 800, 'rgba(255,255,255,0.05)', 'rgba(0,0,0,0.1)', 2);
  });

/** Zeytin yeşili işlemeli yelek. */
export const zeytinYelek = () =>
  canvasTexture(256, (ctx, s) => {
    ctx.fillStyle = '#4f5433';
    ctx.fillRect(0, 0, s, s);
    noiseFill(ctx, s, 1200, 'rgba(98,104,64,0.25)', 'rgba(30,34,16,0.25)', 5);
    ctx.fillStyle = '#b88537';
    ctx.fillRect(0, 0, 18, s);
    ctx.fillRect(s - 18, 0, 18, s);
    ctx.fillStyle = '#3d2814';
    for (let y = 6; y < s; y += 22) {
      ctx.fillRect(4, y, 10, 10);
      ctx.fillRect(s - 14, y, 10, 10);
    }
  });

/** Pas kahvesi deri. */
export const deri = () =>
  canvasTexture(256, (ctx, s) => {
    ctx.fillStyle = '#7e3f1c';
    ctx.fillRect(0, 0, s, s);
    noiseFill(ctx, s, 2400, 'rgba(182,102,48,0.14)', 'rgba(50,20,8,0.16)', 7);
    ctx.strokeStyle = 'rgba(40,16,6,0.8)';
    ctx.setLineDash([6, 6]);
    ctx.lineWidth = 3;
    ctx.strokeRect(10, 10, s - 20, s - 20);
  });

/** Kaba keten/pamuk kumaş (gömlek, şalvar). */
export const kumas = (base: string) =>
  canvasTexture(128, (ctx, s) => {
    ctx.fillStyle = base;
    ctx.fillRect(0, 0, s, s);
    for (let y = 0; y < s; y += 2) {
      ctx.fillStyle = y % 4 ? 'rgba(255,255,255,0.035)' : 'rgba(0,0,0,0.05)';
      ctx.fillRect(0, y, s, 1);
    }
    for (let x = 0; x < s; x += 2) {
      ctx.fillStyle = x % 4 ? 'rgba(255,255,255,0.03)' : 'rgba(0,0,0,0.04)';
      ctx.fillRect(x, 0, 1, s);
    }
    noiseFill(ctx, s, 300, 'rgba(255,255,255,0.04)', 'rgba(0,0,0,0.06)', 4);
  });

/** Yılan pulu. */
export const yilanPulu = (a: string, b: string) =>
  canvasTexture(256, (ctx, s) => {
    ctx.fillStyle = b;
    ctx.fillRect(0, 0, s, s);
    const r = 12;
    for (let y = 0; y < s + r; y += r) {
      for (let x = 0; x < s + r * 2; x += r * 2) {
        const ox = (y / r) % 2 ? r : 0;
        const g = ctx.createRadialGradient(x + ox, y, 1, x + ox, y, r * 1.1);
        g.addColorStop(0, a);
        g.addColorStop(1, b);
        ctx.fillStyle = g;
        ctx.beginPath();
        ctx.arc(x + ox, y, r, 0, Math.PI);
        ctx.fill();
      }
    }
  });

/** Siyah bazalt + beyaz kireçtaşı sıralı (ablak) örgü. */
export const ablak = () =>
  canvasTexture(512, (ctx, s) => {
    const rows = 8;
    const bh = s / rows;
    for (let r = 0; r < rows; r++) {
      const light = r % 2 === 0;
      const cols = 4;
      const bw = s / cols;
      const off = (r % 2) * bw * 0.5;
      for (let c = -1; c <= cols; c++) {
        const v = Math.floor((Math.random() - 0.5) * 16);
        ctx.fillStyle = light ? `rgb(${206 + v},${192 + v},${164 + v})` : `rgb(${48 + v},${45 + v},${46 + v})`;
        ctx.fillRect(c * bw + off + 2, r * bh + 2, bw - 4, bh - 4);
      }
      ctx.fillStyle = 'rgba(60,52,44,0.9)';
      ctx.fillRect(0, r * bh, s, 2);
    }
    noiseFill(ctx, s, 5000, 'rgba(255,255,255,0.04)', 'rgba(0,0,0,0.07)', 3);
  });

/** Kireç sıva. */
export const siva = () =>
  canvasTexture(256, (ctx, s) => {
    ctx.fillStyle = '#d9cfbf';
    ctx.fillRect(0, 0, s, s);
    noiseFill(ctx, s, 4000, 'rgba(255,250,240,0.08)', 'rgba(90,70,50,0.07)', 8);
    for (let i = 0; i < 14; i++) {
      ctx.fillStyle = 'rgba(120,96,70,0.06)';
      ctx.fillRect(Math.random() * s, Math.random() * s, 30 + Math.random() * 60, 10 + Math.random() * 40);
    }
  });

/** Ahşap. */
export const ahsap = (base = '#4a2f1a') =>
  canvasTexture(256, (ctx, s) => {
    ctx.fillStyle = base;
    ctx.fillRect(0, 0, s, s);
    for (let i = 0; i < 90; i++) {
      ctx.strokeStyle = Math.random() > 0.5 ? 'rgba(0,0,0,0.12)' : 'rgba(255,220,170,0.06)';
      ctx.lineWidth = 1 + Math.random() * 2;
      const y = Math.random() * s;
      ctx.beginPath();
      ctx.moveTo(0, y);
      ctx.bezierCurveTo(s * 0.3, y + 4, s * 0.6, y - 4, s, y + (Math.random() - 0.5) * 6);
      ctx.stroke();
    }
  });

/** Çizgili tente kumaşı. */
export const tente = (c1: string, c2: string) =>
  canvasTexture(128, (ctx, s) => {
    for (let i = 0; i < 8; i++) {
      ctx.fillStyle = i % 2 ? c2 : c1;
      ctx.fillRect(i * 16, 0, 16, s);
    }
    noiseFill(ctx, s, 300, 'rgba(255,255,255,0.05)', 'rgba(0,0,0,0.08)', 3);
  });

/** Kilim. */
export const kilim = () =>
  canvasTexture(128, (ctx, s) => {
    ctx.fillStyle = '#8e2a22';
    ctx.fillRect(0, 0, s, s);
    const cols = ['#d8a24a', '#1f3550', '#efe2c8', '#2d1a12'];
    for (let y = 8; y < s; y += 24) {
      for (let x = 8; x < s; x += 24) {
        ctx.fillStyle = cols[((x + y) / 24) % cols.length | 0];
        ctx.beginPath();
        ctx.moveTo(x + 8, y);
        ctx.lineTo(x + 16, y + 8);
        ctx.lineTo(x + 8, y + 16);
        ctx.lineTo(x, y + 8);
        ctx.fill();
      }
    }
  });

/** Su yüzeyi için döşenebilir normal haritası. */
export const suNormali = () =>
  canvasTexture(
    256,
    (ctx, s) => {
      const img = ctx.createImageData(s, s);
      const h = (x: number, y: number) => {
        const u = (x / s) * Math.PI * 2;
        const v = (y / s) * Math.PI * 2;
        return (
          Math.sin(u * 3 + Math.sin(v * 2) * 1.5) * 0.5 +
          Math.sin(v * 5 + u * 2) * 0.3 +
          Math.sin((u - v) * 7) * 0.15 +
          Math.sin(u * 11 + v * 4) * 0.08
        );
      };
      for (let y = 0; y < s; y++) {
        for (let x = 0; x < s; x++) {
          const dx = h(x + 1, y) - h(x - 1, y);
          const dy = h(x, y + 1) - h(x, y - 1);
          const len = Math.hypot(dx * 3, dy * 3, 1);
          const i = (y * s + x) * 4;
          img.data[i] = ((-dx * 3) / len) * 127 + 128;
          img.data[i + 1] = ((-dy * 3) / len) * 127 + 128;
          img.data[i + 2] = (1 / len) * 127 + 128;
          img.data[i + 3] = 255;
        }
      }
      ctx.putImageData(img, 0, 0);
    },
    false,
  );
