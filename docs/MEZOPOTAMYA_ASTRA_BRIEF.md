# Mezopotamya 0.1 · Astra için geliştirme dosyası

> Bu dosya, "Mezopotamya 0.1" adlı tarayıcı oyununu bir yapay zekâ kodlama ajanının (Astra) aynı yönde geliştirmesi için hazırlandı. Oyunun bugünkü hâlini, nasıl yapıldığını, referansları, kuralları ve sıradaki işleri anlatır. İlk bölümdeki hazır metni olduğu gibi yapıştırabilirsin. Geri kalanı ajanın okuyacağı ayrıntılar.
>
> Hazırlanma tarihi: 18 Aralık 2026 · Canlı sürüm: https://mezopotamya-game.pages.dev/ · Kaynak: https://github.com/HappyHackingSpace/newroz

---

## 0. Kopyala-yapıştır: Astra'ya ilk mesaj

```text
Merhaba. "Mezopotamya 0.1" adlı bir Three.js tarayıcı oyununu geliştirmeni istiyorum.
Oyunun canlı hâli: https://mezopotamya-game.pages.dev/
Kaynak kodu ve modeller GitHub'da: https://github.com/HappyHackingSpace/newroz
(İlk PR birleşene kadar kod şu dalda: https://github.com/HalitGumus/newroz/tree/Feature/Mezopotamya/ilk_prototip)
Ayrıntılı teknik dosya: docs/MEZOPOTAMYA_ASTRA_BRIEF.md (bu dosya). Önce onu baştan sona oku.

Oyun: Diyarbakır surlarının dibinde geçen, üçüncü şahıs kameralı, kısa bir keşif bölümü.
Gün batımı. Kara bazalt surlar, yuvarlak burçlar, siyah-beyaz taşlı kemeriyle Dağ Kapı,
burçların önünde küçük bir pazar, sağda Hevsel bahçeleri ve uzakta Dicle var.
Oyuncu surların dibinden yürüyüp Dağ Kapı'da bekleyen kervancıyı buluyor ve onunla konuşunca bölüm bitiyor.

Hedef: Aynı oyunu bozmadan, görsel kaliteyi ve hissi "The General from France"
(https://lafayette.benjaminguillet.com/) seviyesine yaklaştırmak:
sinematik ışık ve sis, gerçekçi karakter, ayrıntılı ortam, akıcı kamera ve animasyon.
Ama o oyunun hiçbir adını, karakterini, modelini, görselini, metnini kopyalama. Her şey bizim olacak.

Çalışma şekli:
1. Önce repoyu klonla, projeyi yerelde çalıştır (python3 -m http.server 8123 --directory mezopotamya) ve mevcut hâli bana özetle.
   Her iş için main'den bir Feature/<Konu>/<iş> dalı aç, işi PR olarak öner; main'e doğrudan yazma.
2. Bu dosyanın 8. bölümündeki yol haritasından ilk 3 işi sırayla yap.
   Her işten sonra çalışan bir sürüm bırak ve ekran görüntüsüyle ne değiştiğini göster.
3. Çarpışma (colliders), kamera sınırları, diyalog akışı ve bölüm sonu çalışmaya devam etmeli.
4. Toplam indirme boyutu 8 MB'ı geçmesin. Masaüstü Chrome'da 60 fps hedefle.
5. Kullandığın her dış varlığın (doku, HDRI, ses, model) lisansını yaz. Yalnızca CC0 ya da kendin ürettiğin varlıkları kullan.
Arayüz metinleri Türkçe kalacak.
```

---

## 1. Oyunun özeti

| | |
|---|---|
| Ad | Mezopotamya 0.1 (Bölüm I · Diyarbakır) |
| Tür | Üçüncü şahıs keşif / anlatı, tek kısa bölüm (2–4 dk) |
| Görev | "Dağ Kapı'daki kervancıyı bul". Kervancıyla konuşunca bölüm biter, "Mühürlü mektup sende" ekranı çıkar |
| Ortam | Diyarbakır surlarının dış yüzü, gün batımı, sur boyunca uzanan taş/toprak yol |
| Motor | Three.js r160 (ES modülleri, importmap, CDN: unpkg) |
| Derleme | Yok. Düz `index.html` + `game.js` + `assets/*.glb`. Statik olarak sunulur |
| Barındırma | Cloudflare Pages, proje adı `mezopotamya-game` |
| Kaynak | https://github.com/HappyHackingSpace/newroz (MIT) |
| Canlı | https://mezopotamya-game.pages.dev/ |

### Kontroller
| Tuş | İş |
|---|---|
| W A S D / ok tuşları | Yürü |
| Shift | Koş |
| Space | Zıpla (tezgâhların üstüne çıkılabilir) |
| E / tıklama | Konuş, diyalogda ilerle |
| Fare | Kamera (pointer lock; izin yoksa sürükleyerek döner) |

### Bölüm akışı
1. Açılış ekranı: "Mezopotamya 0.1", kısa tanıtım, **Başla** düğmesi. Düğme modeller yüklenene kadar "Yükleniyor…" yazıp kapalı durur.
2. Oyuncu kuzey uçta (z ≈ +72) başlar, güneye doğru sur boyunca yürür. Üstte "GÖREV · Dağ Kapı'daki kervancıyı bul · İleride · 96 m" yazar.
3. Yol üstünde bakırcı, karpuzcu (yanında dev karpuz), kilimci tezgâhları, çay ocağında oturan iki dede, yürüyen yolcular, Hevsel tarafında çoban ve koyunlar vardır. Hepsiyle E ile konuşulur.
4. Dağ Kapı'nın önünde kervancı (elinde fener, yanında heybeli eşek) ve bekçi durur. Kervancının üç cümlelik diyaloğu bitince ekran kararır, bölüm sonu ve süre gösterilir.

---

## 2. Dosya yapısı (repoda)

```
README.md                 ← kısa tanıtım, çalıştırma, modelleri yeniden üretme
mezopotamya/              ← yayınlanan klasör (olduğu gibi Cloudflare Pages'e gider)
  index.html              ← arayüz (HUD, diyalog, açılış/bitiş ekranları), importmap
  game.js                 ← bütün oyun (~1000 satır, tek modül, top-level await)
  CREDITS.md              ← varlık kaynakları ve lisanslar
  assets/                 ← küçültülmüş modeller (optimize.sh çıktısı; elle düzenleme)
    sur.glb               ← surlar, burçlar, kapı (Draco, ~1.3 MB)
    insan.glb             ← gerçekçi oyuncu + erkek NPC'ler, 53 kemik, 4 animasyon (WebP doku + Draco, ~690 KB)
    karakter.glb          ← yedek karakter, 17 kemik, 4 animasyon (Draco, ~175 KB)
blender/                  ← kaynaklar (yayınlanmaz)
  sur_kit.py              ← sur modelleme betiği
  insan_kit.py            ← MPFB gövdesi üzerine kıyafet, sakal, iskelet animasyonu
  karakter_kit.py         ← yedek karakter: modelleme + iskelet + animasyon
  sur.blend, insan.blend, karakter.blend
  export/                 ← Blender'dan çıkan ham GLB'ler (sur 2.4 MB, insan 2.4 MB, karakter 180 KB)
  optimize.sh             ← export/ → mezopotamya/assets/ küçültme (glTF Transform)
docs/
  MEZOPOTAMYA_ASTRA_BRIEF.md  ← bu dosya
```

Repoda olmayanlar: `blender/vendor/` (MPFB eklentisi ve MakeHuman varlık paketi, 312 MB; 6. bölümdeki linklerden indirilir), `.blend1` yedekleri.

### game.js bölümleri (sırayla)
| Bölüm | Ne yapar |
|---|---|
| yardımcılar | tohumlu `rand`, `clamp`, `damp`, `lerpAngle` |
| render | WebGLRenderer, ACES tonlama, PCFSoft gölge, EffectComposer + UnrealBloom + OutputPass |
| gökyüzü | gün batımı gradyanlı küre (ShaderMaterial), güneş parlaması |
| ışıklar | HemisphereLight + oyuncuyu izleyen gölgeli DirectionalLight (`SUN_LIGHT_DIR`) |
| dokular | canvas ile kodla çizilen dokular (bazalt, toprak yol, çim, ahşap, karpuz, kilim, puşi, kitabe) |
| malzemeler | `M` nesnesi |
| çarpışma | `colliders` dizisi: kutu `{t:'b',x,z,hx,hz,top}` ve daire `{t:'c',x,z,r,top}` |
| DÜNYA | `WALL_FACE=-9`, `WALL_BACK=-12.2`, `WALL_H=11`, `GATE_Z=-25`; `towers` dizisi; `stops` |
| loadSur / stoneMat | `sur.glb` yüklenir; taş malzemesi köşe rengi × dünya-konumu gürültüsü (onBeforeCompile) |
| proceduralSur | GLB yüklenemezse kodla üretilen eski surlar (yedek) |
| kapı süsleri | kitabe (canvas yazı "DAĞ KAPI"), açık ahşap kanatlar, kapı içi ışığı, içerideki ev |
| siluet | sur içinden görünen kare minare ve kubbe |
| fenerler | duvar fenerleri (PointLight + titreme) |
| Hevsel | instanced kavaklar ve meyve ağaçları (+ çarpışma daireleri) |
| Dicle | su düzlemi, kodla On Gözlü Köprü (ExtrudeGeometry, 10 kemer), uzak tepeler |
| pazar | tezgâhlar, karpuz yığını, dev karpuz, kilimler, bakır kaplar, çay ocağı |
| KARAKTERLER | `KARAKTER` (önce insan.glb, olmazsa karakter.glb), `attachModel`, `animModel`, `makeChar` (yedek kutu karakter), `animChar` |
| NPC'ler | `addNPC` ile 10 kişi, `courier` = kervancı; eşek, koyunlar, toz zerrecikleri |
| girdi/kamera | klavye, pointer lock + sürükleme, `resolve` (çarpışma), `groundAt`, `updatePlayer`, `updateCamera` |
| konuşma/HUD | `interact`, `advanceDialog`, `finish`, `updateHUD` (yön + mesafe) |
| döngü | `tick()`; hata ayıklama için `window.__game = { P, courier, interact }` |

### Koordinatlar
- Three.js: Y yukarı. Sur yüzü `x = -9` çizgisinde, gövdesi `-x` yönünde. Yol `x ∈ [-9, 5]`. Bahçeler `x > 16`. Dicle `x ≈ 90–210`.
- Kuzey `+z` (başlangıç `z = 72`), kapı `z = -25`, çay ocağı `z = -47`, büyük burç `z = -62`.
- Burçlar: `z = 60, 31, 4, -16.5, -33.5, -62`. Merkez `x = WALL_FACE - 0.8`, yarıçap 3.8–5.4.
- Karakterlerin önü `+z` yönüne bakar; `facing` açısı `atan2(vx, vz)`.

---

## 3. Bugüne kadar ne yaptık, ne öğrendik

### 3.1 Referans oyunu inceledik (yalnızca öğrenmek için)
- **The General from France / Lafayette**: https://lafayette.benjaminguillet.com/ · Astra Games sayfası: https://astra-games.ycombinator.com/g/the-general-from-france-1v
- Sayfa incelemesinde görülenler:
  - Three.js **r160** kullanıyor (`window.__THREE__ = "160"`), WebGL2.
  - Sahne ~45 MB'lık parçalar hâlinde yükleniyor (`data/city-*.bin`, `street-*.bin`, `sound-*.bin`). Bunlar glTF değil, **gzip'li özel ikili dosyalar**.
  - Oyun kodunda `vertexColors`, `InstancedMesh`, `onBeforeCompile` (21 yerde), tek bir `SkinnedMesh`, `FogExp2`, `PCFSoft` gölge var.
  - Sonuç: Modeller dışarıda (büyük ihtimalle Blender'da) hazırlanmış, ışık ve gölge köşe renklerine pişirilmiş, malzemeler shader yamalarıyla özelleştirilmiş. Tek iskeletli karakter animasyonlu.
  - Açılışta sinematik bir yükleme ekranı var ("Reading city data", "Balancing light and fog", "Play early with reduced detail").
- **Kural:** Bu oyunun adını, karakterini, metinlerini, modellerini ya da görsellerini kopyalama. Yalnızca teknik yaklaşımı örnek al.

### 3.2 X'te paylaşılan yöntemler (kullanıcının gönderdiği linkler)
| Link | Ne anlatıyor | Bizim için çıkarım |
|---|---|---|
| https://x.com/Gal1an0/status/2132191656073974269 | "GPT-6.3 Astra + Blender + 8 ücretsiz repo" ile oyun yapımı: Codex, Blender, Blender MCP, React Three Fiber, Rapier, postprocessing, three-mesh-bvh, glTF Transform | Araç listesi işe yarar. Not: gönderinin altındaki yanıtlarda videodaki oyunun aslında "Where Winds Meet" olduğu söyleniyor; gönderi abartılı olabilir |
| https://x.com/rasulhasancom/status/2132567675243282845 | 1936 Bakü İstiklaliyyat caddesini Astra 6.3 ile Blender'da kurup Unreal Engine'e taşımış | Tarihî bir sokağı gerçeğe yakın kurmak için Blender'da bina bina modelleme |
| https://x.com/pradeepXkapoor/status/2133526140291821755 | Astra 6.3 ile tarayıcıda çalışan "Vesper" oyunu, açık kaynak | Kodla üretilen arazi + Poly Haven CC0 dokuları/HDRI + kendi shader'ları. Oyna: https://vesper-sunfall.lazypers.chatgpt.site/ · Kaynak: https://github.com/pradeepxkapoor/vesper-sunfall-source (**lisans yok**, kodu kopyalama; yalnızca yaklaşıma bak) |

### 3.3 Bizim yaptıklarımız
1. **İlk sürüm**: Her şey kodla (kutu ve silindirlerle) üretildi. Basit kaldı.
2. **Surlar Blender'da** (`blender/sur_kit.py`):
   - Her taş ayrı, pahlı (bevel), hafif yamuk ve eğik bir kutu. Taş boyları sıra sıra rastgele, arada açık renk harç.
   - Duvar modülü 10 m (Wall_A, Wall_B), iki burç türü (kireçtaşı kuşaklı / kuşaksız), mazgal delikleri, konsol sırası, dişler.
   - Dağ Kapı: siyah-beyaz dizili (ablak) kemer ve söve taşları, taştan tonoz, kitabe taşı. Boolean kullanılmadı, tonoz taş taş örüldü.
   - Ortam gölgesi (AO) Cycles ile **köşe renklerine pişirildi** (Lafayette'teki yaklaşım).
   - glTF + Draco ile dışa aktarıldı (`sur.glb`). Oyunda modüller burçlar arasına esnetilerek diziliyor.
   - **Dikkat:** bmesh'te renk katmanı `float_color` olmalı. `color` katmanı değerleri sRGB sayıyor ve taşlar 10 kat koyu çıkıyor.
3. **Karakter Blender'da** (`blender/karakter_kit.py`):
   - Kendi tasarımımız: Diyarbakırlı bir yolcu. Puşi (siyah-beyaz desenli), bıyık ve kısa sakal, kahverengi aba, desenli kuşak, pirinç tokalı kemer, bol şalvar, deri çizme.
   - Gövde Skin + Subdivision ile yumuşak. 17 kemikli iskelet. Ağırlıklar kemik doğrularına uzaklıkla hesaplanıyor.
   - Animasyonlar: `Idle`, `Walk`, `Run`, `Jump`. Oyunda hıza göre ağırlıklar yumuşak geçişle karışıyor, adım hızı yürüme hızına uyuyor.
   - Ayakta duran erkek NPC'ler aynı modeli kullanıyor; aba ve başlık rengi her birinde farklı.
   - Kadınlar ve oturan dedeler hâlâ eski kutu karakter.
   - **Gerçekçi değil:** Oranlar ve hareket iyi, ama yüz ve kumaş sade. Sıradaki en büyük iş bu (bkz. 8. bölüm).
4. **Gerçekçi karakter (MPFB)** (`blender/insan_kit.py` → `assets/insan.glb`): MakeHuman CC0 gövde, yüz, cilt, göz, kaş ve kirpik, MPFB 2.0.18 ile Blender'da üretildi. Üstüne kendi kıyafetlerimiz dikildi: puşi (sarım + örtü), krem mintan, koyu yelek, desenli kuşak, bol siyah şalvar, çizme. Bıyık ve sakal gölgesi cilt dokusuna pişirildi. İskelet MPFB `game_engine` (53 kemik; el kemiği `hand_r`). Kıyafetin altındaki gövde gizlenir (MASK). Oyun önce `insan.glb`'yi, olmazsa `karakter.glb`'yi yükler. Lisanslar: `mezopotamya/CREDITS.md`. Kurulum: Blender'da MPFB eklentisi (https://extensions.blender.org/add-ons/mpfb/) ve MakeHuman sistem varlıkları (https://static.makehumancommunity.org/assets/assetpacks/makehuman_system_assets.html).
5. **Küçük düzeltmeler**: Başla düğmesi yükleme bitene kadar kapalı. Pointer lock hatası yakalanıyor (uygulama içi tarayıcıda izin yok, sürükleme ile dönüyor).
6. **Yürürken eller**: Kollar MPFB iskeletinin gerçek omuz ve dirsek eksenleri etrafında sallanıyor; beklerken el uyluğun yanında, avuç içe, parmaklar hafif kıvrık.
7. **Modeller küçültüldü** (glTF Transform, `blender/optimize.sh`): insan 2.4 MB → 690 KB, sur 2.4 MB → 1.3 MB. Adlar, klipler, iskelet ve malzemeler değişmedi.
8. **GitHub**: Kod ve modeller https://github.com/HappyHackingSpace/newroz reposunda (MIT).

---

## 4. Sanat yönü: gerçek Diyarbakır

Oyun gerçek bir yerde geçiyor; ayrıntılar gerçeğe sadık olmalı, ama oyunlaştırılmış ölçekte.

### Kaynaklar
- Diyarbakır Kalesi ve Hevsel Bahçeleri (UNESCO Dünya Mirası, 2015): https://whc.unesco.org/en/list/1488 (sayfa otomatik istekleri engelleyebilir, tarayıcıda aç)
- https://en.wikipedia.org/wiki/Diyarbak%C4%B1r_Fortress
- https://tr.wikipedia.org/wiki/Diyarbak%C4%B1r_Surlar%C4%B1
- Dağ Kapı (Harput Kapısı): https://tr.wikipedia.org/wiki/Da%C4%9F_Kap%C4%B1
- Hevsel Bahçeleri: https://en.wikipedia.org/wiki/Hevsel_Gardens · https://tr.wikipedia.org/wiki/Hevsel_Bah%C3%A7eleri
- On Gözlü Köprü (Dicle Köprüsü): https://en.wikipedia.org/wiki/Dicle_Bridge · https://tr.wikipedia.org/wiki/Dicle_K%C3%B6pr%C3%BCs%C3%BC
- Ulu Cami (kare minare): https://en.wikipedia.org/wiki/Great_Mosque_of_Diyarbak%C4%B1r

### Görsel kurallar
- **Taş:** Koyu, mat, gözenekli bazalt (gri-siyah, hafif mavimsi). Yer yer açık renk kireçtaşı blok ve kitabe kuşakları. Harç açık gri.
- **Burçlar:** Yuvarlak ya da çokgen, tabanda hafif şev. Üstte konsol sırası ve dişler, gövdede dar mazgal delikleri.
- **Kapı:** Sivri ya da yuvarlak kemer. Siyah-beyaz dizili taşlar (ablak), üstte kitabe, ağır ahşap kanatlar.
- **Hevsel:** Sur ile Dicle arasında, yamaçtan aşağı inen bahçeler. Kavak sıraları, meyve ağaçları, sebze tarhları, su arkları.
- **Işık:** Gün batımı. Turuncu-pembe ufuk, mor-lacivert üst gök. Taşlara alçak açıyla turuncu güneş, gölgeler uzun. Fenerler sıcak sarı. Hafif sis, havada altın tozu.
- **Kültürel ayrıntı:** Puşi, aba, şalvar, kuşak, yazma; karpuz (Diyarbakır'ın meşhur dev karpuzu), bakır kaplar, kilim, ince belli bardakta çay, eşek ve heybe. Saygılı ve doğru olsun; karikatürleştirme yok.

---

## 5. Teknik kurallar (bozulmaması gerekenler)

1. **Three.js r160 sabit.** `index.html`'deki importmap: `three` → `https://unpkg.com/three@0.160.0/build/three.module.js`, `three/addons/` → `https://unpkg.com/three@0.160.0/examples/jsm/`. Bütün eklentiler (GLTFLoader, DRACOLoader, SkeletonUtils, postprocessing) **aynı sürümden** gelmeli. Sürüm yükseltilecekse bir kerede, her şey birlikte yükseltilmeli.
2. **Draco çözücüsü:** `https://unpkg.com/three@0.160.0/examples/jsm/libs/draco/gltf/`.
3. **Derleme adımı yok** (şimdilik). Bir derleme eklersen çıktısı yine düz statik dosyalar olmalı ve `mezopotamya/` klasörüne konmalı. React Three Fiber'a geçmek şart değil.
4. **Çarpışma:** `colliders` dizisi + `WALL_FACE` sınırı. Kamera, burçların içine girmemek için `towers` dizisini kullanır. Modelleri değiştirirsen bu ikisini modelle uyumlu tut.
5. **Yedekler:** Karakterde sıra `insan.glb` → `karakter.glb` → kodla çizilen kutu karakter. `sur.glb` yüklenemezse kodla üretilen eski surlar gelir. Bu davranış kalsın.
6. **Yükleme:** Modüllerde top-level await var. Başla düğmesi yükleme bitince açılır. Gerçek ilerleme çubuğu eklenirse iyi olur (bayt sayısıyla).
7. **Boyut bütçesi:** Toplam ≤ 8 MB (şu an modeller ~2.2 MB). Ham dosyalar `blender/export/`'ta durur; oyuna yalnız `bash blender/optimize.sh` çıktısı girer (WebP doku, seyreltilmiş animasyon, Draco; surlarda weld + simplify). `mezopotamya/assets/` içine Blender'dan doğrudan yazma.
8. **Performans:** Masaüstünde 60 fps. Gölge haritası 2048 ve oyuncuyu izliyor. Nokta ışık sayısı ~15'i geçmesin; fazlası için ışık haritası ya da köşe rengine pişirme kullan.
9. **Pointer lock:** `canvas.requestPointerLock()` her zaman try/catch içinde. İzin yoksa sürükleyerek bakma çalışmalı.
10. **Dil:** Bütün arayüz ve diyaloglar Türkçe. Kod yorumları Türkçe ya da İngilizce olabilir.
11. **Lisans:** Yalnızca CC0 (örn. Poly Haven) ya da kendi ürettiğin varlıklar. Lisanssız repolardan kod kopyalama. Her dış varlığı bir `CREDITS.md`'ye yaz.

---

## 6. Varlık hattı (Blender → glTF → oyun)

- **Blender** (5.x): https://www.blender.org · Python API: https://docs.blender.org/api/current/
- **glTF dışa aktarma ayarları:** https://docs.blender.org/manual/en/4.2/addons/import_export/scene_gltf2.html
- **Blender MCP** (ajanın Blender'ı doğrudan sürmesi için): https://github.com/ahujasid/blender-mcp

Akış: **Blender betiği → `blender/export/*.glb` (ham) → `bash blender/optimize.sh` → `mezopotamya/assets/*.glb` (oyun)**. Betikler repo kökünden çalıştırılır.

### Sur kiti
```python
import sys, importlib; sys.path.insert(0, 'blender')
import sur_kit; importlib.reload(sur_kit)
sur_kit.build_all()          # Wall_A, Wall_B, Tower_Band, Tower_Plain, Gate
sur_kit.bake_ao(samples=32)  # Cycles AO → köşe rengi
sur_kit.export('blender/export/sur.glb')  # Draco, COLOR_0
```
- Blender'da Z yukarı; duvar yüzü `+X`'e bakar, duvar gövdesi `-X`'te. glTF Y-yukarıya çevrilir, oyunda `x = WALL_FACE` konumuna yerleşir.
- Burç modeli R = 4.4 m, H = 14 m için. Oyunda her burç `r/4.4`, `h/14` ölçeklenir.

### Gerçekçi karakter kiti (MPFB)
```python
import insan_kit as h
h.human(); h.clothes(); h.beard_bake(2048); h.animate(); h.export('blender/export/insan.glb')
```
- Gerekenler: MPFB 2.0.18 eklentisi (https://extensions.blender.org/add-ons/mpfb/) ve MakeHuman sistem varlıkları (https://static.makehumancommunity.org/assets/assetpacks/makehuman_system_assets.html). İkisi de repoda yok, indirilip Blender'a kurulur.
- Dikkat: `create_human(detailed_helpers=True)` (yoksa iskelet kayar), kıyafet kabuklarında gövdenin deform katmanını sil, Mix düğümünde `Result_Color` çıktısını kullan.

### Basit karakter kiti (yedek)
```python
import karakter_kit as k; importlib.reload(k)
k.build(); k.rig(); k.animate(); k.export('blender/export/karakter.glb')
```
- Karakter Blender'da `-Y`'ye bakar (glTF'te `+Z`). Boy ~1.84 m (puşi dahil).
- Kemik adları: `hips, spine, chest, neck, head, thigh.L/R, shin.L/R, foot.L/R, upper_arm.L/R, forearm.L/R, hand.L/R`. GLTFLoader noktaları siler, yani oyunda `handR`, `thighL` gibi görünür.
- Malzeme adları oyunda renk değiştirmek için kullanılır: `Aba`, `Kusak`, `Pusi`, `Salvar`, `Ten`, `Cizme`…
- Kliplerin adı oyunda sabit: `Idle`, `Walk`, `Run`, `Jump`. Yeni klip eklenirse adı ve `animModel` içindeki eşiği güncelle.

### Küçültme (optimize.sh)
```bash
bash blender/optimize.sh   # repo kökünden; Node.js gerekir (npx @gltf-transform/cli@4)
```
- insan: `webp` (kalite 85) → `resample` → `prune` → `draco`. sur: `weld` → `simplify` (oran 0.5, hata 0.001) → `draco`. karakter: yalnız `draco`.
- **join, flatten, palette, instance kullanma:** `game.js` düğüm (`Wall_A`, `Wall_B`, `Gate`, burçlar), kemik (`hand_r`, `handR`), malzeme (`Aba`, `Yelek`, `Kusak`, `Pusi`, kaş/kirpik) ve klip (`Idle`, `Walk`, `Run`, `Jump`) adlarına bağlı.
- Çıktıdan sonra oyunu açıp konsolda hata olmadığını, animasyonların ve NPC renklerinin yerinde olduğunu kontrol et.

### Diğer işe yarar araçlar
| Araç | Link | Ne için |
|---|---|---|
| Codex | https://github.com/openai/codex | Terminalde kodlama ajanı |
| glTF Transform | https://github.com/donmccurdy/glTF-Transform | Modelleri küçültme (meshopt, KTX2, doku boyutu) |
| three-mesh-bvh | https://github.com/gkjohnson/three-mesh-bvh | Hızlı ışın ve çarpışma testi (kamera duvara çarpınca yaklaşma, zemin yüksekliği) |
| Rapier | https://github.com/dimforge/rapier.js | Fizik (karakter denetleyicisi, merdiven, eğim) |
| postprocessing | https://github.com/pmndrs/postprocessing | SMAA, SSAO/N8AO, alan derinliği (DOF), renk düzeltme (LUT), vinyet |
| N8AO | https://github.com/N8python/n8ao | Kaliteli ekran-uzayı AO |
| React Three Fiber / drei | https://github.com/pmndrs/react-three-fiber · https://github.com/pmndrs/drei | İstenirse; şart değil |
| Poly Haven | https://polyhaven.com/textures · https://polyhaven.com/hdris · lisans: https://polyhaven.com/license | CC0 taş, toprak, çim dokuları ve gün batımı HDRI'ları |
| reference-to-game | https://github.com/gokayfem/reference-to-game | Referans görselden Three.js sahnesi (MIT) |
| video-to-game | https://github.com/lovisdotio/video-to-game | Oynanış videosundan Three.js oyunu (MIT) |
| Three.js belgeleri | https://threejs.org/docs/ · GLTFLoader: https://threejs.org/docs/#examples/en/loaders/GLTFLoader · AnimationMixer: https://threejs.org/docs/#api/en/animation/AnimationMixer · SkeletonUtils: https://threejs.org/docs/#examples/en/utils/SkeletonUtils | |
| Three.js r160 kaynağı | https://github.com/mrdoob/three.js/tree/r160 | Eklentilerin tam sürümü |

---

## 7. Bilinen eksikler

- Gerçekçi karakter (insan.glb) var, ama Lafayette seviyesinde değil: kumaşta kıvrım ve normal haritası yok, çizmeler köşeli, yeleğin omuz kenarı yakından tırtıklı, saç yok (puşi örtüyor).
- Kadın NPC'ler ve oturan dedeler hâlâ kutu karakter.
- Animasyonlar elle yazılmış basit döngüler. Ayak kayması var, dönüş ve duruş geçişleri yok.
- Yol ve zemin dokusu kodla çizilmiş, düz bir düzlem. Hevsel'e inen eğim yok.
- Dicle düz bir su düzlemi; yansıma ve dalga yok. Köprü uzakta, basit.
- Sur içi (kapının ardı) boş; tek bir ev var.
- Ses hiç yok.
- Kamera duvara çok yaklaşınca taşların içine girebiliyor (yalnızca burçlar ve duvar düzlemi kontrol ediliyor).
- Mobil dokunmatik kontrol yok.

---

## 8. Yol haritası (öncelik sırasıyla)

### 1) Gerçekçi karakter (en önemli)
- Yüz: belirgin elmacık, kaş, göz kapağı, burun yapısı, dudak. Cilt için doku + normal haritası (Blender'da heykel/bake ya da CC0 doku).
- Kıyafet: aba kumaşında kıvrım (normal map), kuşakta dokuma deseni, puşide saçak. Şalvarda büzgü.
- Saç ve bıyık: kartlarla (alpha'lı düzlemler) ya da yoğun geometriyle.
- Animasyon: yürüme ve koşmayı ayak kaymasız yap, dönerken gövde eğilsin, durunca küçük bir duruş animasyonu olsun. Konuşma ve oturma klipleri ekle (çay ocağındaki dedeler için).
- Aynı iskelete kadın modeli: yazma, entari, yelek. Kilimci ve yolcu kadın onu kullansın.
- İskelet adları ve klip adları korunsun (5. ve 6. bölüm). Hedef karakter başına ≤ 25 bin üçgen, ≤ 2 MB.

### 2) Işık ve görüntü işleme (sinematik his)
- Gün batımı HDRI'ı (Poly Haven, CC0) ile PMREM ortam ışığı. Taşlarda yumuşak yansıma.
- SSAO/N8AO, hafif alan derinliği (yakın plan konuşmalarda), renk düzeltme ve film greni, vinyet.
- Hacimli ışık hissi: fenerlerin etrafında hafif hâle, kapı içinden süzülen ışık huzmesi.
- Gölge kademeleri (CSM) ya da gölge kamerasını kameraya göre akıllı yerleştirme.

### 3) Ortam ayrıntısı
- Taş döşemeli yol (Blender'da taş taş ya da CC0 doku + normal + parallax), kenarlarda çakıl ve ot.
- Hevsel'e doğru inen gerçek bir eğim (heightmap), tarhlar, su arkları, kavak sıraları.
- Dicle'de su shader'ı (yansıma, hafif dalga, gün batımı parıltısı). On Gözlü Köprü'yü Blender'da ayrıntılı yap.
- Kapının ardında kısa bir sokak: taş evler, ahşap cumbalar, bir han avlusu. Bölüm sonu oraya bağlanabilir.
- Sur üstünde birkaç martı ya da güvercin, uzakta duman.

### 4) Ses
- Ambiyans: rüzgâr, uzaktan kalabalık, kuşlar, su. Ayak sesleri (taş/toprak), eşek, koyun çanı, çay bardağı şıngırtısı.
- Yalnızca CC0 ya da kendin ürettiğin sesler. Ses ilk tıklamadan sonra başlasın.

### 5) Oynanış ve sunum
- Sinematik yükleme ekranı (gerçek ilerleme), açılışta kısa kamera turu.
- Kervancıyla konuşurken kamera yakın plana geçsin, karakterler birbirine dönsün.
- Fotoğraf modu (P), harita (M), dokunmatik kontroller.
- Bölüm II için kanca: mektup + Mardin yolu.

---

## 9. Kabul kriterleri (her teslimde kontrol et)

- [ ] `python3 -m http.server` ile `mezopotamya/` açılıyor, konsolda hata yok.
- [ ] Başla düğmesi yükleme bitene kadar kapalı, sonra açılıyor.
- [ ] Oyuncu W/A/S/D + Shift + Space ile hareket ediyor; animasyon hıza uyuyor; ayak kayması belirgin değil.
- [ ] Surların, burçların, tezgâhların ve ağaçların içinden geçilemiyor. Tezgâhın üstüne zıplanabiliyor.
- [ ] Kamera burçların ve duvarın içine girmiyor.
- [ ] Bütün NPC'lerle E ile konuşulabiliyor. Kervancı diyaloğu bitince bölüm sonu ekranı çıkıyor ve süre doğru.
- [ ] Üstteki görev yazısında yön (İleride/Sağında/Solunda/Arkanda) ve mesafe doğru.
- [ ] Toplam indirme ≤ 8 MB. Masaüstü Chrome'da ~60 fps.
- [ ] Uygulama içi tarayıcıda (pointer lock yok) sürükleyerek bakma çalışıyor.
- [ ] `CREDITS.md`'de bütün dış varlıklar ve lisansları yazılı.
- [ ] Referans oyundan (Lafayette) hiçbir isim, metin, model ya da görsel yok.

---

## 10. Yayınlama

- Kod: https://github.com/HappyHackingSpace/newroz. main'e doğrudan yazılmaz. Her iş `Feature/<Konu>/<iş>` dalında yapılır ve PR ile önerilir; birleştirmeyi repo sahibi yapar. Yazma iznin yoksa önce forkla.
- Statik site; bütün `mezopotamya/` klasörü yayınlanır. `blender/` ve `docs/` klasörleri **yayınlanmaz**.
- Cloudflare Pages (proje `mezopotamya-game`), repo kökünden:
  ```bash
  npx wrangler@4 pages deploy mezopotamya --project-name mezopotamya-game --branch main
  ```
- Yayınlamayı proje sahibi onaylar. Ajan yeni bir sürümü kendiliğinden canlıya almasın; önce yerelde çalışan sürümü ve ekran görüntülerini göstersin.
- Belgeler: https://developers.cloudflare.com/pages/

---

## 11. Bütün linkler (tek liste)

**Bizim oyun**
- Canlı: https://mezopotamya-game.pages.dev/
- Kaynak: https://github.com/HappyHackingSpace/newroz
- İlk PR: https://github.com/HappyHackingSpace/newroz/pull/1 · dal: https://github.com/HalitGumus/newroz/tree/Feature/Mezopotamya/ilk_prototip

**Referans (yalnızca öğrenmek için, kopyalama yok)**
- https://lafayette.benjaminguillet.com/
- https://astra-games.ycombinator.com/g/the-general-from-france-1v

**Kullanıcının gönderdiği X gönderileri**
- https://x.com/Gal1an0/status/2132191656073974269
- https://x.com/rasulhasancom/status/2132567675243282845
- https://x.com/pradeepXkapoor/status/2133526140291821755
- Vesper (3. gönderideki oyun): https://vesper-sunfall.lazypers.chatgpt.site/ · https://github.com/pradeepxkapoor/vesper-sunfall-source (lisans yok)

**Araçlar**
- https://github.com/openai/codex
- https://github.com/blender/blender · https://www.blender.org
- https://github.com/ahujasid/blender-mcp
- https://github.com/pmndrs/react-three-fiber · https://github.com/pmndrs/drei
- https://github.com/dimforge/rapier.js
- https://github.com/pmndrs/postprocessing · https://github.com/N8python/n8ao
- https://github.com/gkjohnson/three-mesh-bvh
- https://github.com/donmccurdy/glTF-Transform
- https://github.com/gokayfem/reference-to-game · https://github.com/lovisdotio/video-to-game

**Belgeler**
- https://threejs.org/docs/ · https://github.com/mrdoob/three.js/tree/r160
- https://docs.blender.org/api/current/ · https://docs.blender.org/manual/en/4.2/addons/import_export/scene_gltf2.html
- https://developers.cloudflare.com/pages/

**CC0 varlıklar**
- https://polyhaven.com/textures · https://polyhaven.com/hdris · https://polyhaven.com/license

**Diyarbakır**
- https://whc.unesco.org/en/list/1488
- https://en.wikipedia.org/wiki/Diyarbak%C4%B1r_Fortress · https://tr.wikipedia.org/wiki/Diyarbak%C4%B1r_Surlar%C4%B1
- https://tr.wikipedia.org/wiki/Da%C4%9F_Kap%C4%B1
- https://en.wikipedia.org/wiki/Hevsel_Gardens · https://tr.wikipedia.org/wiki/Hevsel_Bah%C3%A7eleri
- https://en.wikipedia.org/wiki/Dicle_Bridge · https://tr.wikipedia.org/wiki/Dicle_K%C3%B6pr%C3%BCs%C3%BC
- https://en.wikipedia.org/wiki/Great_Mosque_of_Diyarbak%C4%B1r
