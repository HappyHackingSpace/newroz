#!/usr/bin/env bash
# Blender'dan çıkan ham GLB'leri (blender/export/) küçültüp oyuna koyar (mezopotamya/assets/).
# Kullanım: NewApp klasöründen  bash blender/optimize.sh
# Not: join/flatten/palette/instance kullanılmaz; game.js düğüm, malzeme, kemik ve klip adlarına bağlı.
set -euo pipefail
cd "$(dirname "$0")/.."
SRC=blender/export
OUT=mezopotamya/assets
TMP=$(mktemp -d)
gt() { npx -y @gltf-transform/cli@4 "$@" 2>&1 | grep -E "^(info|error)" | tail -1; }

# İnsan: dokular WebP, animasyonlar seyreltilir, geometri Draco
gt webp     "$SRC/insan.glb" "$TMP/i1.glb" --quality 85
gt resample "$TMP/i1.glb"    "$TMP/i2.glb"
gt prune    "$TMP/i2.glb"    "$TMP/i3.glb"
gt draco    "$TMP/i3.glb"    "$OUT/insan.glb"

# Kadın: insanla aynı adımlar
gt webp     "$SRC/kadin.glb" "$TMP/k1.glb" --quality 85
gt resample "$TMP/k1.glb"    "$TMP/k2.glb"
gt prune    "$TMP/k2.glb"    "$TMP/k3.glb"
gt draco    "$TMP/k3.glb"    "$OUT/kadin.glb"

# Surlar: köşe noktaları kaynaştırılır, görünüm bozulmadan sadeleştirilir, Draco
gt weld     "$SRC/sur.glb"   "$TMP/s1.glb"
gt simplify "$TMP/s1.glb"    "$TMP/s2.glb" --ratio 0.5 --error 0.001
gt draco    "$TMP/s2.glb"    "$OUT/sur.glb"

# Yedek karakter: zaten küçük, yalnız Draco
gt draco    "$SRC/karakter.glb" "$OUT/karakter.glb"

rm -rf "$TMP"
ls -la "$OUT"
