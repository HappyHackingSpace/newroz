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
├── public/models/          # Rigged CC0 characters and animations (see SOURCES.md)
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
    │   ├── SkinnedBody.ts  # Rigged CC0 character models and their animations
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

Kod: [MIT](LICENSE) © Happy Hacking Space. Dokuların kaynağı için: [public/textures/KAYNAK.md](public/textures/KAYNAK.md) Character models: [public/models/SOURCES.md](public/models/SOURCES.md)
