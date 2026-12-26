# Newroz

[Türkçe](README.md) · Kurmancî

> ⚠️ **Not (Türkçe):** Oyun Unreal Engine 5'e geçti. Bu sayfanın kurulum kısmı hâlâ eski web sürümünü anlatıyor; güncel kurulum için [Türkçe README](README.md#başlarken)'ye bak. Kurmancî çeviriye yardım etmek istersen issue aç.

**Newroz** lîstika gerokê ya 3D û çavkaniya vekirî ya civaka [Happy Hacking Space](https://github.com/HappyHackingSpace) e.
Lîstik li Mezopotamyayê, li **Diyarbakır Sur İçi**, di nav sûrên bazalta reş de derbas dibe û efsaneya **Kawayê Hesinker û Dehaqê zalim** vedibêje.
Çîrok, cih û karakter: [docs/HIKAYE.md](docs/HIKAYE.md) ([belgeya zindî #70](https://github.com/HappyHackingSpace/newroz/issues/70)) · Vîzyona lîstikê: [docs/NOTLAR.md](docs/NOTLAR.md) · Çawa hat çêkirin: [docs/GELISTIRME_SURECI.md](docs/GELISTIRME_SURECI.md) · Erkên ji bo beşdariyê: [docs/GOREVLER.md](docs/GOREVLER.md)

<p align="center">
  <img src="docs/gorseller/tanitim.webp" width="800" alt="Newroz">
</p>

> 🗺️ **Rêxer:** Çîrok → afirandina karakteran → Ameda cîhana vekirî. Zimanê sereke **Kurmancî** ye, zimanên alîkar Îngilîzî û Tirkî ne. Hûrgilî: [docs/NOTLAR.md](docs/NOTLAR.md)

> 🚧 Prototîpa destpêkê. Karakter modelên cihgir in ku bi kodê hatine çêkirin; gava modelên rastîn (`.glb`) werin, dê werin guhertin.

## Çi heye?

- **Moda çîrokê:** Heşt beş. Her beş ronahî, kamera û dîmena xwe heye; karakter dimeşin, şer dikin, agir pê dixin. Mirov dikare di navbera beşan de pêş û paş ve biçe, an wan bi xweber bilîze.
- **Moda gerê:** Kawa bi kameraya kesê sêyem bi rê ve bibe. Bimeşe, bireve, baz bide, gindir bibe. Lihevketina bi sûr û avahiyan re heye. Qiblenime, nexşeya biçûk, nexşeya tevahî ya bi teleportkirinê û zincîreke ji pênc erkan.
- **Sur İçi:** Sûrên bazalta reş, çar derî, birc. Di İçkale de Mizgefta Hz. Silêman, Qesra Artûqiyan, Dêra Aziz Giorgis. Mizgefta Mezin, xan, medrese, dêr, mizgeftên Osmanî, Minareya Çarling û bi sedan xaniyên bi hewş. Hevsel, Dicleya ku ronahiyê vedide, Gazi Köşkü, Pira Dehderî, Toros û Qerejdax.
- **Dîmen:** Ezmanê fîzîkî, vegerandina hawîrdorê ji ezmên, biriqîna ronahiyê (bloom), siyên nerm, agir û dûkêla li ser bingeha noise, tekstûrên wêneyî.
- **Deng:** Dengê hawîrdorê, çakûç, lêdan û akorda Newrozê ku bê pel, bi kodê têne çêkirin.

## Teknolojî

- [Three.js](https://threejs.org/): grafîka 3D
- [TypeScript](https://www.typescriptlang.org/)
- [Vite](https://vite.dev/): servera pêşxistinê û build

## Destpêk

Pêdivî: **Node.js 22+**

```bash
git clone https://github.com/HappyHackingSpace/newroz.git
cd newroz
npm install
npm run dev
```

Navnîşana ku di termînalê de tê nivîsandin (pêşdanasîn `http://localhost:5173`) di gerokê de veke.

### Kontrol

| Moda çîrokê | | Moda gerê | |
| --- | --- | --- | --- |
| `Boşluk` / `→` | Nivîsê derbas bike / beşa din | `W A S D` | Bimeşe |
| `←` | Beşa berê | `Shift` | Bireve |
| `A` | Bi xweber bilîze | `Boşluk` | Baz bide |
| `R` | Kamerayê vegerîne destpêkê | `Q` | Gindir bibe |
| Kaşkirin / teker | Kamerayê bizivirîne / nêzîk bike | `E` | Têkilî |
| `G` | Derbasî moda gerê bibe | `M` | Nexşe |

Bi bişkoka **.GLB** ya li jor û rastê, tu dikarî karakterekî ku ji Blenderê hatiye derxistin li şûna Kawa bar bikî û biceribînî.
Bişkoka **Yüksek / Orta** ji bo kompîturên qels çareseriyê kêm dike.

### Kurterêyên pêşdebiran

Di moda pêşxistinê de, di konsola gerokê de:

| Ferman | Çi dike? |
| --- | --- |
| `newroz.bolum(5)` | Diçe beşa 5an |
| `newroz.gez()` | Derbasî moda gerê dibe |
| `newroz.step(10)` | Demê 10 çirkeyan pêş ve dibe |

### Ferman

| Ferman | Danasîn |
| --- | --- |
| `npm run dev` | Servera pêşxistinê dide destpêkirin |
| `npm run build` | Kontrola tîpan dike û derketina productionê di `dist/` de çêdike |
| `npm run preview` | Derketina buildê li herêmî pêşdîtin dike |
| `npm run typecheck` | Tenê kontrola tîpan a TypeScript |

## Avahiya projeyê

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

## Beşdarî

**Erk ji kesî re nehatine spartin. Kî çi bixwaze dikare bigire.**

👉 **[Panoya projeyê](https://github.com/orgs/HappyHackingSpace/projects/21)**: Dê bê kirin · Tê kirin · Di nirxandinê de · Qediya. Kê çi girtiye bi nêrînekê xuya dibe.

👉 **[Panoya erkan (#69)](https://github.com/HappyHackingSpace/newroz/issues/69)**: 100 erk, li gorî qad û dijwariya xwe rêzkirî.

1. Erkekê hilbijêre. Heke beşdariya te ya yekem e, bi yên bi etîketa [`good first issue`](https://github.com/HappyHackingSpace/newroz/labels/good%20first%20issue) dest pê bike.
2. Di issueyê de **"Bunu alıyorum"** binivîse; erk bi xweber ji te re tê spartin. Heke dev jê berdî, **"Bunu bırakıyorum"** binivîse.
3. Fork bike, branchekê veke, bixebitîne (`npm install`, `npm run dev`).
4. PRekê veke, di danasînê de `Closes #numara` binivîse.

Di her issueyê de gav bi gav çi divê were kirin, şîret, pelên têkildar û gavên testê hene.

- Guhertoya hûrgilî ya lîsteya erkan: [docs/GOREVLER.md](docs/GOREVLER.md)
- Proje çawa hat avakirin: [docs/GELISTIRME_SURECI.md](docs/GELISTIRME_SURECI.md)
- Qayde: [CONTRIBUTING.md](CONTRIBUTING.md)

## Lîsans

Kod: [MIT](LICENSE) © Happy Hacking Space. Ji bo çavkaniya tekstûran: [public/textures/KAYNAK.md](public/textures/KAYNAK.md)
