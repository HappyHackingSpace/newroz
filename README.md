# Newroz · Mezopotamya 0.1

Diyarbakır surlarının dibinde geçen, üçüncü şahıs kameralı kısa bir tarayıcı oyunu. Three.js ile yazıldı; surlar ve karakter Blender'da kodla üretildi.

Gün batımı. Kara bazalt surlar, yuvarlak burçlar ve siyah-beyaz taşlı kemeriyle Dağ Kapı var. Burçların önünde küçük bir pazar, sağda Hevsel bahçeleri, uzakta Dicle. Oyuncu surların dibinden yürüyüp Dağ Kapı'da bekleyen kervancıyı buluyor; onunla konuşunca bölüm bitiyor.

**Canlı:** https://mezopotamya-game.pages.dev/

## Çalıştırma

Derleme adımı yok. Tek bir statik klasör:

```bash
python3 -m http.server 8123 --directory mezopotamya
```

Sonra tarayıcıda http://localhost:8123 adresini aç. Modeller `fetch` ile yüklendiği için dosyayı doğrudan (`file://`) açmak çalışmaz.

| Tuş | İş |
|---|---|
| W A S D | Yürü |
| Shift | Koş |
| Space | Zıpla |
| E | Konuş |
| Fare | Etrafa bak |

## Klasörler

```
mezopotamya/          Oyunun kendisi (yayınlanan klasör)
  index.html          Arayüz, Three.js r160 importmap
  game.js             Sahne, ışık, çarpışma, kamera, NPC'ler, diyalog
  assets/             Küçültülmüş modeller (WebP doku + Draco)
    sur.glb           Surlar, burçlar, Dağ Kapı
    insan.glb         Gerçekçi oyuncu ve erkek NPC'ler (iskelet + Idle/Walk/Run/Jump)
    karakter.glb      Yedek karakter (insan.glb yüklenemezse)
  CREDITS.md          Varlık kaynakları ve lisanslar
blender/
  sur_kit.py          Surları taş taş kuran betik
  insan_kit.py        MPFB gövdesi üzerine kıyafet, sakal, animasyon
  karakter_kit.py     Yedek karakter
  *.blend             Hazır Blender sahneleri
  export/             Blender'dan çıkan ham GLB'ler
  optimize.sh         export/ → mezopotamya/assets/ küçültme adımları
docs/
  MEZOPOTAMYA_ASTRA_BRIEF.md   Ayrıntılı teknik dosya: mimari, koordinatlar, referanslar, yol haritası
```

## Modelleri yeniden üretmek

Gerekenler: Blender 5.2 ve Node.js (küçültme adımı için).

Gerçekçi karakter için iki aracın kurulu olması gerekir. Repoya konmadılar (biri 281 MB):

- MPFB 2.0.18 eklentisi (GPL-3.0): https://extensions.blender.org/add-ons/mpfb/
- MakeHuman sistem varlıkları (CC0): https://static.makehumancommunity.org/assets/assetpacks/makehuman_system_assets.html

Kur, MPFB'yi Blender'da etkinleştir ve varlık paketinin zip dosyasını MPFB panelindeki asset pack yükleme seçeneğiyle yükle.

Betikler Blender'ın Python konsolundan ya da `blender --background --python-expr` ile çalışır. Repo kökünde:

```python
import sys; sys.path.insert(0, 'blender')

import sur_kit as s
s.build_all(); s.bake_ao(); s.export('blender/export/sur.glb')

import insan_kit as h
h.human(); h.clothes(); h.beard_bake(); h.animate(); h.export('blender/export/insan.glb')
```

Ardından ham dosyaları küçültüp oyuna koy:

```bash
bash blender/optimize.sh
```

`game.js` düğüm, malzeme, kemik ve animasyon adlarına bağlıdır (Wall_A, Wall_B, Gate, hand_r, Aba, Yelek, Kusak, Pusi, Idle, Walk, Run, Jump). Bunları değiştirme; `optimize.sh` de bu yüzden join/flatten/palette kullanmaz.

## Lisans

Kod ve projeye ait modeller MIT lisanslıdır (bkz. `LICENSE`). Karakter gövdesi, yüzü ve cilt dokusu MakeHuman'ın CC0 varlıklarından gelir. MPFB yalnızca araç olarak kullanıldı; kodu repoda ve oyunda yok. Ayrıntı: `mezopotamya/CREDITS.md`.
