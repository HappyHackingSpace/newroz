# Newroz'u Nasıl Yaptım? Geliştirme Süreci

> Hazırlayan: [yakupturhan0](https://github.com/yakupturhan0)

Bu belgede Newroz'un ilk sürümünü **hangi yoldan ilerleyerek, hangi kararları alarak ve hangi sorunları çözerek** yaptığımı adım adım anlatıyorum.

Amacım, projeye yeni katılan birinin bunu okuyunca:

- neyin neden böyle olduğunu anlaması,
- kodun hangi parçasının ne işe yaradığını bilmesi,
- kendi katkısını nereden başlatacağını görmesi.

---

## İçindekiler

1. [Başlangıç: boş repo ve teknoloji seçimi](#1-başlangıç-boş-repo-ve-teknoloji-seçimi)
2. [Proje iskeleti](#2-proje-iskeleti)
3. [Temayı netleştirmek](#3-temayı-netleştirmek)
4. [Hikâye omurgası: Kawa ile Dehak](#4-hikâye-omurgası-kawa-ile-dehak)
5. [Simülasyon: karakterler, savaş, bölümler](#5-simülasyon-karakterler-savaş-bölümler)
6. [Ekipten gelen prototipi taşımak](#6-ekipten-gelen-prototipi-taşımak)
7. [Gerçekçilik: ışık, gökyüzü, taş, su, ateş](#7-gerçekçilik-ışık-gökyüzü-taş-su-ateş)
8. [Büyük ve gerçek Sur İçi](#8-büyük-ve-gerçek-sur-i̇çi)
9. [Gezme modu](#9-gezme-modu)
10. [Performans](#10-performans)
11. [Hatalar ve nasıl çözdüm](#11-hatalar-ve-nasıl-çözdüm)
12. [Nasıl test ettim](#12-nasıl-test-ettim)
13. [Mimari özeti](#13-mimari-özeti)
14. [Bilinen sınırlar ve sonraki adımlar](#14-bilinen-sınırlar-ve-sonraki-adımlar)

---

## 1. Başlangıç: boş repo ve teknoloji seçimi

[HappyHackingSpace/newroz](https://github.com/HappyHackingSpace/newroz) reposunda başlangıçta sadece `LICENSE` (MIT) vardı. Elimde tek bir bilgi vardı: **oyun 3D olacaktı.**

İlk iş teknolojiyi seçmekti. Üç seçeneği karşılaştırdım:

| Seçenek | Artısı | Eksisi | Kararım |
| --- | --- | --- | --- |
| Unity | Güçlü editör, hazır sistemler | Herkesin Unity kurması gerekir, büyük dosyalar, git'te zor | ✗ |
| Godot | Açık kaynak, hafif | Katkı için motoru öğrenmek gerekir | ✗ |
| **Three.js + TypeScript + Vite** | Sadece Node.js yeter, tarayıcıda çalışır, linkle paylaşılır | Hazır editör yok, her şey kodla | ✓ |

Neden bu seçim:

- **Topluluk projesi** olduğu için katkı eşiği düşük olmalıydı: `git clone` → `npm install` → `npm run dev`, bu kadar.
- Oyun **tarayıcıda** çalışınca bir linkle herkese gösterilebiliyor (ileride GitHub Pages, bkz. [#23](https://github.com/HappyHackingSpace/newroz/issues/23)).
- **TypeScript** büyüyen bir kod tabanında hataları çalıştırmadan önce yakalıyor. `strict` modu açık.
- **Vite** dosyayı kaydettiğin anda tarayıcıyı yeniliyor ve tek komutla derliyor.

## 2. Proje iskeleti

İlk commit'e şunları koydum:

| Dosya | Ne işe yarar |
| --- | --- |
| `package.json` | Bağımlılıklar (`three`, `vite`, `typescript`) ve komutlar (`dev`, `build`, `typecheck`) |
| `tsconfig.json` | TypeScript `strict`, kullanılmayan değişkenler hata sayılır |
| `vite.config.ts` | `base: './'`: derlenen oyun herhangi bir alt dizinde de çalışır |
| `.github/workflows/ci.yml` | Her push ve PR'da `npm run build`. Kırık kod birleşemez |
| `.editorconfig`, `.gitattributes`, `.nvmrc` | Herkeste aynı girinti, satır sonu ve Node sürümü |
| `README.md`, `CONTRIBUTING.md` | Kurulum, dal isimleri, commit mesajı kuralları |

## 3. Temayı netleştirmek

Bu aşamada iki kez yön değiştirdim:

1. İlk denemede "Newroz" adından yola çıkıp bir **bahar ateşi** sahnesi yaptım. Bu bir yanlış anlamaydı: Newroz sadece oyunun adıydı.
2. Tema netleşti: **surlarda geçen, Mezopotamya'yı anlatan bir oyun.**
3. Tasarımı ekiple birlikte yapmak için kısa bir süre her şeyi kaldırıp **nötr bir 3D iskelete** döndüm: sadece sahne, kamera ve oyun döngüsü.

Buradan çıkardığım ders: önce **hikâyeyi ve mekânı** netleştirip ondan sonra görsel yapmak daha az iş kaybettiriyor.

## 4. Hikâye omurgası: Kawa ile Dehak

Hikâye olarak Kürt halk anlatılarındaki **Demirci Kawa ile zalim Dehak** efsanesini seçtim. Nedenleri:

- Mezopotamya'da geçiyor.
- Oyunun adının kaynağı: Dehak'ın yenildiği gün *Newroz*, yani "yeni gün" olarak anılır.
- İçinde hem kahramanlar hem canavarlar var: Kawa, Dehak ve yılanları, Dêw'ler, Şahmaran.

Hikâyeyi `docs/HIKAYE.md` dosyasına yazdım. Burada iki kuralım var:

- **Kaynak göstermek:** Şehname, Şerefname gibi.
- **Uyarlamayı açıkça belirtmek:** Örneğin Şahmaran'ın Kawa ile karşılaşması özgün anlatılarda yok, oyun için eklendi. Deri Ustası ve Şahmaran Kuyusu da kurgusal.

## 5. Simülasyon: karakterler, savaş, bölümler

Hikâyeyi düz bir video gibi değil, **gerçekten çalışan bir simülasyon** olarak kurdum. Karakterler gerçekten yürüyor, savaşıyor ve ölüyor.

### Actor: bir karakter (`src/characters/Actor.ts`)

Her karakter bir `Actor`. Yaptıkları:

- `followPath([...noktalar])`: Verilen noktaları sırayla yürür. Varınca bir geri çağırma (callback) çalıştırır.
- `attack()` / `takeDamage()` / `die()`: Saldırı, can ve ölüm.
- `animate(dt, hız)`: Kalça, diz, omuz ve dirsek eklemlerini yürüme hızına göre sallar. Duruyorsa nefes alma animasyonu oynar.
- `onStrike`: Çekiç örse ya da düşmana değdiği **an** çağrılır. Kıvılcım, ses ve hasar bu ana bağlı.
- `setBanner()`, `setTorch()`: Sancak ve meşale.

### Battle: savaş (`src/characters/Battle.ts`)

Kural çok basit:

1. Her savaşçı en yakın düşmanı bulur.
2. Menzil dışındaysa ona yürür.
3. Menzildeyse bekleme süresi dolunca vurur.

**Rastgelelik yok.** Böylece savaş her seferinde aynı sonuçla bitiyor ve hikâye bozulmuyor.

### StoryDirector ve bölümler (`src/story/`)

Her bölüm bir nesne:

```ts
{
  title: 'Dehak’ın Sonu',
  lighting: { sunElevation: 1.5, ... }, // ışık ve atmosfer
  enter: (ctx) => { /* sahneyi sıfırdan kur */ },
  update: (ctx, dt) => { /* karakterlere ne yapacaklarını söyle */ },
  shot: (ctx) => ({ pos, look }),       // kamera nerede, nereye bakıyor
  isDone: (ctx) => ...,                 // bölüm bitti mi
}
```

Önemli bir karar: **Her bölüm sahneyi sıfırdan kuruyor** (`enter` içinde `stage()`). Bu sayede istediğin bölüme doğrudan atlayabiliyor, geri gidebiliyorsun ve önceki bölümden kalan bir durum hiçbir şeyi bozmuyor.

## 6. Ekipten gelen prototipi taşımak

Ekipten tek dosyalık bir HTML prototip geldi (~2.400 satır). İçinde şunlar vardı:

- Diyarbakır'ın kara bazalt surları
- Deri Ustası karakteri
- Gezme modu ve görevler
- Gömülü fotoğraf dokuları

Prototipi olduğu gibi yapıştırmak yerine **modüllere ayırarak taşıdım**. Tek dosyada 30 kişi aynı anda çalışamaz, modüllerde çalışabilir.

Taşırken bulduğum ve düzelttiğim sorunlar:

| Sorun | Nasıl düzelttim |
| --- | --- |
| "Kapı" denen yerler aslında düz duvardı, geçilemiyordu | `archWallGeometry` ile sivri kemerli gerçek kapı açıklıkları |
| Gezme modunda duvarların içinden geçiliyordu | `Colliders`: duvar, kule ve bina çarpışmaları |
| Etiket ve ateş koordinatları binalarla uyuşmuyordu | Tek bir yer tablosu (`landmarks.ts`); her şey oradan okur |
| Uzun duvarlarda doku esniyordu | Dünya ölçekli UV: doku yüzeyin gerçek boyuna göre tekrarlanır |
| 9 dokunun 6'sı döşenemeyen model dokusuydu | Sadece döşenebilen 3 doku kaldı (`public/textures/KAYNAK.md`) |
| Karakterler her karede ışınlanıyordu | Simülasyonu korudum; karakterler gerçekten yürüyor |

## 7. Gerçekçilik: ışık, gökyüzü, taş, su, ateş

Sahneyi gerçekçi yapmak için uyguladığım teknikler, en çok fark yaratandan aza doğru:

### 7.1 Fiziksel gökyüzü ve bölüm ışıkları (`src/world/SkySystem.ts`)

Three.js'in `Sky` nesnesi gerçek atmosfer saçılımını hesaplıyor. Her bölümün bir `Lighting` ayarı var:

- güneşin yüksekliği ve yönü
- pus ve sis
- pozlama
- fenerlerin gücü

Bölüm değişince değerler yumuşakça geçiyor. Gece güneş ufkun altına iniyor; ışık aydan geliyor ve yıldızlar beliriyor.

### 7.2 Ortam yansıması (PMREM)

Gökyüzünün bir kopyası `PMREMGenerator` ile ortam haritasına çevriliyor ve `scene.environment` olarak atanıyor. **Bu olmadan** bakır, altın ve demir neredeyse siyah görünüyordu. Ortam haritası sadece bölüm değişince yeniden hesaplanıyor, her karede değil.

### 7.3 Bloom ve ton eşleme (`src/game/Game.ts`)

Görüntü önce HDR bir hedefe çiziliyor, sonra `UnrealBloomPass` ve `OutputPass` uygulanıyor. Ateşler, fenerler ve Dêw'lerin kızıl gözleri 1'den parlak olduğu için etrafa taşıyor. Eşik yüksek tuttum ki güneşteki beyaz taş parlamasın.

### 7.4 Fotoğraftan bazalt (`src/world/textures.ts`)

Elimdeki taş fotoğrafı kahverengiydi, Diyarbakır ise **kara bazalt**. Yeni bir doku bulmak yerine:

1. Fotoğrafı bir `canvas`'a CSS filtresiyle çizdim: `grayscale(0.85) brightness(0.62) contrast(1.15)`. Böylece kahverengi taş kara bazalta döndü.
2. Aynı fotoğrafın parlaklığını yükseklik kabul edip **Sobel filtresiyle normal haritası** hesapladım. Taşlar kabartmalı görünüyor.
3. Aynı fotoğraftan farklı filtreyle **beyaz kireçtaşı** da elde ettim.

### 7.5 Dünya ölçekli UV ve statik birleştirme (`src/world/batch.ts`)

- **Dünya ölçekli UV:** Her yüzeyin UV'sini dünya koordinatından hesaplıyorum. 100 metrelik duvarda da 2 metrelik kulede de taşlar aynı boyda.
- **Statik birleştirme:** Hareket etmeyen binlerce parça aynı malzemedeyse tek bir ağda birleşiyor. GPU'ya binlerce çağrı yerine birkaç çağrı gidiyor.

### 7.6 Su, ateş, duman

- **Dicle** `Water` nesnesiyle gerçekten yansıtıyor. Dalga normal haritasını kodla ürettim.
- **Ateş** (`src/world/Fire.ts`) gürültü (fbm) tabanlı bir shader. Hep kameraya dönük duruyor, titriyor; kıvılcım, duman ve titreyen ışığı var.

### 7.7 Eklemli karakterler (`src/characters/models.ts`)

Karakterler hâlâ kodla üretiliyor ama gerçek bir iskeletleri var: kalça → diz, omuz → dirsek → el. Kıyafetler referans görsellere göre:

- **Kawa:** siyah-beyaz puşi, kırmızı-altın dokuma kuşak, şalvar, yelek, deri önlük
- **Deri Ustası:** bordo puşi, zeytin yeşili işlemeli yelek

Kumaş desenleri `textures.ts` içinde canvas ile çiziliyor.

## 8. Büyük ve gerçek Sur İçi

İlk şehir küçüktü. Yaklaşık **2,2 kat büyüttüm** ve gerçek yapılarla doldurdum.

### 8.1 Plan tek dosyada (`src/world/layout.ts`)

- Sur köşeleri (`OUTER_WALL`), büyük burçlar, dört kapı (`GATES`)
- İçkale iç suru ve Artuklu Kemeri
- Caddeler: Gazi, Melik Ahmet / Yenikapı, İnönü
- Amida Höyük
- Bütün önemli yapıların konumu (`P`)

**Kural:** Bir yapının yeri değişecekse sadece burası değişir. Etiketler, harita, görevler ve bölümler buradan okur.

### 8.2 Yapı kütüphanesi (`src/world/buildings.ts`)

Her yapıyı tek tek modellemek yerine yeniden kullanılabilir parçalar yazdım:

| Parça | Kullanıldığı yerler |
| --- | --- |
| `minareKare` (Artuklu) | Ulu Cami, Hz. Süleyman, Nebi |
| `minareYuvarlak` (Osmanlı, şerefeli, kurşun külahlı) | Behram Paşa, Fatih Paşa, Melek Ahmet, İskender Paşa |
| `kubbe` (sekizgen kasnak + kurşun) | Camiler, medreseler, türbe |
| `osmanliCami` | Son cemaat revaklı kubbeli camiler |
| `uluCami` | Kırma çatılı harim, iki katlı ablak revaklı avlu |
| `han` | Hasan Paşa ve Deliller hanları; avluya girilebilir |
| `medrese` | Mesudiye, Zinciriye |
| `kilise` | Surp Giragos (7 apsis), Meryem Ana, Aziz Giorgis |
| `dortAyakli` | Dört Ayaklı Minare |
| `konak`, `adliye`, `kosk` | Müze evler, eski Adliye, Gazi Köşkü |

`Place` sınıfı yerel koordinatı dünyaya çeviriyor. Yeni bir yapı birkaç satırda eklenebiliyor:

```ts
const p = place(x, z, dönüş);
p.box(14, 8, 12, M.bazalt, 0, 0, 0);   // gövde (çarpışma otomatik)
B.minareKare(p, -9, -4, 4.2, 24);      // minare
B.kubbe(p, 0, 8, 0, 5);                // kubbe
```

### 8.3 Avlulu evler ve dar sokaklar (`src/world/City.ts`)

Diyarbakır evleri **içe dönüktür**: sokağa yüksek bazalt duvar ve tek bir kapı verir, hayat avludadır. Bunu şöyle kurdum:

1. Şehri düzensiz bloklara böldüm (gürültüyle kaydırılmış ızgara).
2. Her bloğa 2×2 avlulu ev yerleştirdim. Her evde iki katlı arka kanat, yan kanat, sokak duvarı, kemerli kapı, eyvan, avlu taşı ve bazen ağaç ya da cumba var.
3. Aralarda **dar sokaklar** kaldı.
4. Boş kalan yerleri tek katlı küçük evlerle doldurdum.
5. Anıtların, caddelerin ve sur diplerinin çevresini boş bıraktım (`reserve`).

### 8.4 Çevre (`src/world/Nature.ts`)

- Şehir bir **bazalt yaylada**. Doğuda yamaçla Hevsel vadisine ve Dicle'ye iniliyor; bunu `heightAt()` hesaplıyor.
- Arazi ağı ortada sık (~4 m), ufukta seyrek (~40 m). Böylece büyük alan az maliyetle kaplanıyor.
- Hevsel'de 2.600 ağaç var: kavak ve dut, tek çizimle.
- On Gözlü Köprü, Gazi Köşkü ve Kırklar Dağı yerinde. Uzakta Toroslar ve Karacadağ var.
- Mart ayı olduğu için ova yeşil tarla ve sürülmüş toprak parselleriyle boyandı.

## 9. Gezme modu

`src/explore/ExploreMode.ts` dosyasında:

- **Hareket:** WASD ile yürü, Shift ile koş, Boşluk ile zıpla, Q ile yuvarlan. Yön kameraya göre hesaplanıyor.
- **Çarpışma:** Karakter her karede `Colliders.resolve()` ile engellerin dışına itiliyor. Nehre girmek engellendi.
- **Kamera:** Fareyle sürükleyerek döndürülüyor. Arkada duvar varsa kamera karaktere yaklaşıyor, duvarın içine girmiyor.
- **Görevler:** `missions.ts` içindeki zincir. E ile etkileşim; hedefte altın bir ışık sütunu var.
- **Arayüz:** Pusula, mini harita, M ile tam harita ve ışınlanma, yer bildirimleri.

## 10. Performans

| Sorun | Çözüm | Etki |
| --- | --- | --- |
| Binlerce bina parçası | Statik birleştirme | Bina çizim çağrısı birkaç düzine |
| Binlerce çarpışma şekli | Izgara (`Colliders`, 16 m hücre) | Karakter sadece yakınındakilere bakıyor |
| Karakterler su yansımasında tekrar çiziliyordu | Karakterler ayrı katmanda (layer 1) | Çizim ~3.000 → ~1.200 |
| Uzaktaki karakterler | 260 m'den uzaktakiler çizilmiyor | Kuşbakışı çekimler hafifledi |
| Ocak ışığının 6 yönlü gölgesi | Kapattım | Her karede 6 sahne çizimi azaldı |

## 11. Hatalar ve nasıl çözdüm

| Hata | Neden oluyordu | Çözüm |
| --- | --- | --- |
| **Tuş takılı kalıyordu** | Harita açıkken ya da G ile mod değişirken tuşu bırakma olayı kayboluyordu. Tuşlar harfe göre okunuyordu (Shift ve Türkçe klavyede eşleşmiyordu) | Tuşlar fiziksel konumla (`e.code`) okunuyor; bırakma her durumda işleniyor; odak kaybında hepsi sıfırlanıyor |
| Kamera duvarın içine giriyordu | Kameranın çarpışması yoktu | Karakterden geriye doğru ilk engelde duruyor |
| Taşlar uzaktan karıncalanıyordu | Normal haritası çok güçlüydü | Güç ve ölçek düşürüldü |
| Gece sahnesi aşırı parlaktı | Gökyüzü ortam ışığı çok güçlüydü | `environmentIntensity` gündüz 0,28, gece 0,08 |
| Su tutmayan hatalı arazi | Ters verilen `smoothstep` kenarları | Kendi `sstep()` fonksiyonumu yazdım |
| Stil dosyası boş geliyordu | Geliştirme sunucusu dosyayı yazılırken okumuştu | Dosyayı yeniden kaydetmek yetti |

## 12. Nasıl test ettim

1. `npm run build`: TypeScript strict denetimi ve derleme. CI her PR'da bunu çalıştırır.
2. Tarayıcıda her bölümü tek tek açıp ekran görüntüsüyle kontrol ettim.
3. Geliştirme modunda tarayıcı konsoluna şu kısayolları ekledim:

| Komut | Ne yapar |
| --- | --- |
| `newroz.bolum(5)` | 5. bölüme atlar |
| `newroz.step(10)` | Zamanı 10 saniye ileri sarar (yavaş bilgisayarda bile test için) |
| `newroz.gez()` | Gezme moduna geçer |
| `newroz.cast`, `newroz.world`, `newroz.director` | Sahnedeki nesnelere erişim |

Örnek: savaşın her seferinde aynı bittiğini şöyle doğruladım:

```js
newroz.bolum(6); newroz.step(40);
newroz.cast.dews.filter(d => d.alive).length // 0 olmalı
```

## 13. Mimari özeti

```
main.ts ──► Game (renderer, kamera, bloom, döngü)
        ├─► World ─► SkySystem, Walls, City (+ buildings), Nature, Fire, Colliders
        ├─► Cast ──► Actor (models.ts iskeleti) ◄── Battle
        ├─► StoryDirector ◄── chapters.ts, characters.ts, landmarks.ts
        ├─► ExploreMode ◄── missions.ts, landmarks.ts
        └─► StoryPanel, WorldLabels, AudioSys
```

| Klasör | İçinde ne var |
| --- | --- |
| `src/game/` | Motor çekirdeği: çizim, son işleme, döngü |
| `src/world/` | Şehir, surlar, doğa, gökyüzü, malzemeler, çarpışma |
| `src/characters/` | Modeller, davranış, savaş |
| `src/story/` | Bölümler, karakter verileri, yerler, görevler |
| `src/explore/` | Gezme modu |
| `src/ui/`, `src/audio/` | Arayüz ve ses |

## 14. Bilinen sınırlar ve sonraki adımlar

- Karakterler kodla üretilmiş yer tutucu modeller. Gerçek gerçekçilik için Blender modelleri gerekiyor ([#2](https://github.com/HappyHackingSpace/newroz/issues/2), [#3](https://github.com/HappyHackingSpace/newroz/issues/3)). Sağ üstteki `.GLB` düğmesiyle denenebilir.
- Yapıların konumları yaklaşık, şehir ölçeği sıkıştırılmış. Fotoğraflarla karşılaştırıp düzeltmek gerekiyor ([#4](https://github.com/HappyHackingSpace/newroz/issues/4), [#5](https://github.com/HappyHackingSpace/newroz/issues/5), [#42](https://github.com/HappyHackingSpace/newroz/issues/42)).
- Doku lisansı (Poly Haven, CC0) prototipteki nota dayanıyor; doğrulanmalı ([#9](https://github.com/HappyHackingSpace/newroz/issues/9)).
- Bütün görevler: [GOREVLER.md](GOREVLER.md)
