# Newroz

Türkçe · [Kurmancî](README.kmr.md)

**Newroz**, [Happy Hacking Space](https://github.com/HappyHackingSpace) topluluğunun açık kaynak 3D tarayıcı oyunudur.
Oyun Mezopotamya'da, **Diyarbakır Sur İçi**'nde, kara bazalt surların içinde geçer ve **Demirci Kawa ile zalim Dehak** efsanesini anlatır.
Hikâye, mekân ve karakterler: [docs/HIKAYE.md](docs/HIKAYE.md) ([yaşayan belge #70](https://github.com/HappyHackingSpace/newroz/issues/70)) · Oyunun vizyonu: [docs/NOTLAR.md](docs/NOTLAR.md) · Nasıl yapıldı: [docs/GELISTIRME_SURECI.md](docs/GELISTIRME_SURECI.md) · Katkı için görevler: [docs/GOREVLER.md](docs/GOREVLER.md)

> 🗺️ **Yol haritası:** Hikâye → karakter oluşturma → açık dünya Amed. Ana dil **Kurmancî**, yan diller İngilizce ve Türkçe. Ayrıntılar: [docs/NOTLAR.md](docs/NOTLAR.md)

> 🚧 Erken prototip. Karakterler kodla üretilmiş yer tutucu modellerdir; gerçek modeller (`.glb`) geldikçe değiştirilecek.

## Neler var?

- **Hikâye modu:** Sekiz bölüm. Her bölümün kendi ışığı, kamerası ve sahnesi var; karakterler yürür, savaşır, ateş yakar. Bölümler arasında ileri ve geri gidilebilir, otomatik oynatılabilir.
- **Gezme modu:** Kawa'yı üçüncü şahıs kamerayla yönet. Yürü, koş, zıpla, yuvarlan. Sur ve binalarla çarpışma var. Pusula, mini harita, ışınlanmalı tam harita ve beş görevlik zincir.
- **Sur İçi:** Kara bazalt surlar, dört kapı, burçlar. İçkale'de Hz. Süleyman Camii, Artuklu Sarayı, Aziz Giorgis Kilisesi. Ulu Cami, hanlar, medreseler, kiliseler, Osmanlı camileri, Dört Ayaklı Minare ve yüzlerce avlulu ev. Hevsel, yansımalı Dicle, Gazi Köşkü, On Gözlü Köprü, Toroslar ve Karacadağ.
- **Görüntü:** Fiziksel gökyüzü, gökyüzünden ortam yansıması, ışık parlaması (bloom), yumuşak gölgeler, gürültü tabanlı ateş ve duman, foto dokular.
- **Ses:** Dosyasız, kodla üretilen ortam sesi, çekiç, darbe ve Newroz akoru.

## Teknolojiler

- [Three.js](https://threejs.org/) — 3D grafik
- [TypeScript](https://www.typescriptlang.org/)
- [Vite](https://vite.dev/) — geliştirme sunucusu ve build

## Başlarken

Gereksinim: **Node.js 22+**

```bash
git clone https://github.com/HappyHackingSpace/newroz.git
cd newroz
npm install
npm run dev
```

Terminalde yazan adresi (varsayılan `http://localhost:5173`) tarayıcıda aç.

### Kontroller

| Hikâye modu | | Gezme modu | |
| --- | --- | --- | --- |
| `Boşluk` / `→` | Metni geç / sonraki bölüm | `W A S D` | Yürü |
| `←` | Önceki bölüm | `Shift` | Koş |
| `A` | Otomatik oynat | `Boşluk` | Zıpla |
| `R` | Kamerayı sıfırla | `Q` | Yuvarlan |
| Sürükle / tekerlek | Kamerayı çevir / yakınlaştır | `E` | Etkileşim |
| `G` | Gezme moduna geç | `M` | Harita |

Sağ üstteki **.GLB** düğmesiyle Blender'dan dışa aktarılmış bir karakteri Kawa'nın yerine yükleyip deneyebilirsin.
**Yüksek / Orta / Düşük** düğmesi zayıf bilgisayarlar için çözünürlüğü düşürür (Düşük'te gölgeler kapanır).
`Esc` → **Ayarlar**: ortam ve efekt sesi, fare hassasiyeti ve ters Y ekseni, grafik kalitesi ve gezme modu tuş atamaları. Ayarlar tarayıcıda saklanır.

### Geliştirici kısayolları

Geliştirme modunda tarayıcı konsolunda:

| Komut | Ne yapar? |
| --- | --- |
| `newroz.bolum(5)` | 5. bölüme atlar |
| `newroz.gez()` | Gezme moduna geçer |
| `newroz.step(10)` | Zamanı 10 saniye ileri sarar |

### Komutlar

| Komut | Açıklama |
| --- | --- |
| `npm run dev` | Geliştirme sunucusunu başlatır |
| `npm run build` | Tip kontrolü yapar ve `dist/` içine üretim çıktısı alır |
| `npm run preview` | Build çıktısını yerelde önizler |
| `npm run typecheck` | Sadece TypeScript tip kontrolü |

## Proje Yapısı

```
newroz/
├── index.html              # Sayfa ve arayüz iskeleti
├── docs/
│   ├── HIKAYE.md           # Hikâye, mekân, karakterler, kaynaklar
│   ├── NOTLAR.md           # Oyunun vizyonu: hikâye, mitoloji, karakter oluşturma, dil, harita
│   ├── GELISTIRME_SURECI.md # Proje nasıl, hangi adımlarla yapıldı
│   └── GOREVLER.md         # Katkı için görev listesi
├── public/textures/        # Foto dokular (bkz. KAYNAK.md)
└── src/
    ├── main.ts             # Her şeyi birbirine bağlar
    ├── game/Game.ts        # Çekirdek: renderer, kamera, bloom, oyun döngüsü
    ├── world/              # Sur İçi
    │   ├── layout.ts       # Harita: sur köşeleri, kapılar, caddeler, gerçek yapıların yerleri
    │   ├── Walls.ts        # Surlar, burçlar, kapılar, İçkale suru
    │   ├── City.ts         # İçkale, anıtlar, demirhane, kuyu, avlulu evler, çarşı, fenerler
    │   ├── buildings.ts    # Yapı kütüphanesi: minare, kubbe, cami, han, medrese, kilise...
    │   ├── Nature.ts       # Arazi, Dicle, Hevsel, ağaçlar, köprü, dağlar
    │   ├── SkySystem.ts    # Gökyüzü, güneş/ay, sis, ortam yansıması
    │   ├── Fire.ts         # Ateş, duman, kıvılcım
    │   ├── materials.ts    # Ortak malzemeler
    │   ├── textures.ts     # Foto ve kodla üretilen dokular
    │   ├── batch.ts        # Statik birleştirme, dünya ölçekli UV, kemer geometrisi
    │   └── Colliders.ts    # Gezme modu çarpışmaları
    ├── characters/
    │   ├── models.ts       # Eklemli karakter modelleri ve kıyafetler
    │   ├── Actor.ts        # Yürüme, saldırı, can, ölüm, sancak, meşale
    │   ├── Cast.ts         # Sahnedeki karakterler
    │   └── Battle.ts       # Savaş simülasyonu
    ├── story/
    │   ├── characters.ts   # Karakter verileri
    │   ├── chapters.ts     # 8 bölüm: ışık, kamera, sahne
    │   ├── landmarks.ts    # Önemli yerler (etiket, harita, görev)
    │   ├── missions.ts     # Gezme modu görevleri
    │   └── StoryDirector.ts
    ├── explore/ExploreMode.ts  # Üçüncü şahıs kontrol, pusula, harita
    ├── ui/                 # Hikâye paneli, dünya etiketleri
    └── audio/Audio.ts      # Sentezlenmiş sesler
```

## Katkıda Bulunma

**Görevler kimseye atanmadı. İsteyen istediğini alabilir.**

👉 **[Proje panosu](https://github.com/orgs/HappyHackingSpace/projects/21)**: Yapılacak · Yapılıyor · İncelemede · Bitti. Kim neyi almış tek bakışta görünür.

👉 **[Görev Panosu (#69)](https://github.com/HappyHackingSpace/newroz/issues/69)**: 100 görev, alanlarına ve zorluklarına göre listeli.

1. Bir görev seç. İlk katkınsa [`good first issue`](https://github.com/HappyHackingSpace/newroz/labels/good%20first%20issue) etiketlilerden başla.
2. Issue'ya **"Bunu alıyorum"** yaz; görev otomatik olarak sana atanır. Vazgeçersen **"Bunu bırakıyorum"** yaz.
3. Fork'la, dal aç, çalıştır (`npm install`, `npm run dev`).
4. PR aç, açıklamaya `Closes #numara` yaz.

Her issue'da adım adım ne yapılacağı, ipuçları, ilgili dosyalar ve test adımları var.

- Görev listesinin ayrıntılı hali: [docs/GOREVLER.md](docs/GOREVLER.md)
- Projenin nasıl kurulduğu: [docs/GELISTIRME_SURECI.md](docs/GELISTIRME_SURECI.md)
- Kurallar: [CONTRIBUTING.md](CONTRIBUTING.md)

## Lisans

Kod: [MIT](LICENSE) © Happy Hacking Space. Dokuların kaynağı için: [public/textures/KAYNAK.md](public/textures/KAYNAK.md)

---

## Mezopotamya 0.1 (ayrı prototip)

Bu repoda Newroz oyunundan bağımsız, derleme adımı olmayan ikinci bir prototip de var: `mezopotamya/` ve `blender/` klasörleri. Vite projesine dokunmaz; kendi başına statik olarak çalışır.

Diyarbakır surlarının dibinde geçen, üçüncü şahıs kameralı kısa bir tarayıcı oyunu. Three.js ile yazıldı; surlar ve karakter Blender'da kodla üretildi.

Gün batımı. Kara bazalt surlar, yuvarlak burçlar ve siyah-beyaz taşlı kemeriyle Dağ Kapı var. Burçların önünde küçük bir pazar, sağda Hevsel bahçeleri, uzakta Dicle. Oyuncu surların dibinden yürüyüp Dağ Kapı'da bekleyen kervancıyı buluyor; onunla konuşunca bölüm bitiyor.

**Canlı:** https://mezopotamya-game.pages.dev/

### Çalıştırma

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

### Klasörler

```
mezopotamya/          Oyunun kendisi (yayınlanan klasör)
  index.html          Arayüz, Three.js r160 importmap
  game.js             Sahne, ışık, çarpışma, kamera, NPC'ler, diyalog
  assets/             Küçültülmüş modeller (WebP doku + Draco)
    sur.glb           Surlar, burçlar, Dağ Kapı
    insan.glb         Gerçekçi oyuncu ve erkek NPC'ler (iskelet + Idle/Walk/Run/Jump/Sit)
    kadin.glb         Kadın NPC'ler: entari, yazma (aynı klipler)
    karakter.glb      Yedek karakter (insan.glb yüklenemezse)
  CREDITS.md          Varlık kaynakları ve lisanslar
blender/
  sur_kit.py          Surları taş taş kuran betik
  insan_kit.py        MPFB gövdesi üzerine kıyafet, sakal, animasyon
  kadin_kit.py        MPFB kadın gövdesi, entari, yazma
  karakter_kit.py     Yedek karakter
  *.blend             Hazır Blender sahneleri
  export/             Blender'dan çıkan ham GLB'ler
  optimize.sh         export/ → mezopotamya/assets/ küçültme adımları
docs/
  MEZOPOTAMYA_ASTRA_BRIEF.md   Ayrıntılı teknik dosya: mimari, koordinatlar, referanslar, yol haritası
```

### Modelleri yeniden üretmek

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

### Lisans

Kod ve projeye ait modeller MIT lisanslıdır (bkz. `LICENSE`). Karakter gövdesi, yüzü ve cilt dokusu MakeHuman'ın CC0 varlıklarından gelir. MPFB yalnızca araç olarak kullanıldı; kodu repoda ve oyunda yok. Ayrıntı: `mezopotamya/CREDITS.md`.
