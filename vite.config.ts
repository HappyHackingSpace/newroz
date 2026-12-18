import { defineConfig } from 'vite';

// base: './' sayesinde build çıktısı GitHub Pages gibi alt dizinlerde de çalışır.
export default defineConfig({
  base: './',
  build: {
    // Three.js tek başına ~500 kB; uyarı eşiğini buna göre ayarlıyoruz.
    chunkSizeWarningLimit: 1000,
  },
});
