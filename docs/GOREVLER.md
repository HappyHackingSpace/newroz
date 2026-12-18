# Görev Listesi

> 📌 Kısa liste ve görev alma kuralları: **[Görev Panosu (#69)](https://github.com/HappyHackingSpace/newroz/issues/69)**. Görevler kimseye atanmadı; isteyen istediğini alır.

Newroz'u birlikte geliştirmek için hazırlanmış **66 görev**. Her görevin GitHub'da ayrıntılı bir issue'su var. Issue'larda şunlar yazıyor:

- **Neden önemli:** görevin oyuna ne kattığı
- **Ne yapılacak**
- **Adım adım nasıl yapılır**
- **İpuçları:** hangi Three.js özelliği, projede neyin nerede olduğu
- **İlgili dosyalar**
- **Bitti sayılması için:** işaretlenebilir maddeler
- **Nasıl test edilir**
- **Projeyi çalıştırma ve PR gönderme adımları**

Başlamadan önce [GELISTIRME_SURECI.md](GELISTIRME_SURECI.md) dosyasını oku. Projenin nasıl kurulduğunu, hangi dosyanın ne işe yaradığını ve mimariyi orada anlatıyorum. Hikâye ve mekân için: [HIKAYE.md](HIKAYE.md).

---

## Nasıl görev seçerim?

| Zorluk | Ne demek? | Kimler için |
| --- | --- | --- |
| 🟢 Kolay | Tek dosya ya da birkaç küçük değişiklik, birkaç saatlik iş | Projeye yeni gelenler, ilk PR |
| 🟡 Orta | Birkaç dosyaya dokunur, yeni bir sistem ekler, 1–3 günlük iş | Kodu biraz tanıyanlar |
| 🔴 Zor | Mimariye dokunur, araştırma ya da model/animasyon gerektirir | Deneyimliler ya da ekip çalışması |

**İlk katkın için önerilen kolay görevler:**
- [#7](https://github.com/HappyHackingSpace/newroz/issues/7) Sokaklara kabaltı (üstü örtülü geçit) ve çeşmeler
- [#9](https://github.com/HappyHackingSpace/newroz/issues/9) Doku lisanslarını doğrula
- [#11](https://github.com/HappyHackingSpace/newroz/issues/11) Yeni görevler: İçkale'ye gizlice girme, Hevsel'de gençleri bulma
- [#13](https://github.com/HappyHackingSpace/newroz/issues/13) Kaydet / yükle (localStorage)
- [#17](https://github.com/HappyHackingSpace/newroz/issues/17) Yerlerin açıklamalarını kaynaklarla zenginleştir
- [#20](https://github.com/HappyHackingSpace/newroz/issues/20) Adım sesleri ve kalabalık uğultusu
- [#23](https://github.com/HappyHackingSpace/newroz/issues/23) GitHub Pages'e otomatik yayın
- [#25](https://github.com/HappyHackingSpace/newroz/issues/25) Yükleme ekranında ilerleme çubuğu

**Birlikte yapılması iyi olan görevler:**
- Karakter modelleri ([#2](https://github.com/HappyHackingSpace/newroz/issues/2), [#3](https://github.com/HappyHackingSpace/newroz/issues/3)) → yakın dövüş ([#26](https://github.com/HappyHackingSpace/newroz/issues/26)) → Dêw devriyesi ([#12](https://github.com/HappyHackingSpace/newroz/issues/12))
- Envanter ([#29](https://github.com/HappyHackingSpace/newroz/issues/29)) → demircilik ([#27](https://github.com/HappyHackingSpace/newroz/issues/27)), odun toplama ([#32](https://github.com/HappyHackingSpace/newroz/issues/32)), Deri Ustası yan görevi ([#48](https://github.com/HappyHackingSpace/newroz/issues/48))
- Gece-gündüz döngüsü ([#37](https://github.com/HappyHackingSpace/newroz/issues/37)) → NPC günlük rutini ([#33](https://github.com/HappyHackingSpace/newroz/issues/33))
- Dil desteği ([#18](https://github.com/HappyHackingSpace/newroz/issues/18)) → seslendirme ([#58](https://github.com/HappyHackingSpace/newroz/issues/58))

---

## 🎮 Oynanış

Oyuncunun ne yaptığı: dövüş, mini oyunlar, görevler, envanter, NPC davranışı. Çoğu `src/explore/` ve `src/story/missions.ts` içinde.

| Issue | Görev | Zorluk | Neden önemli? |
| --- | --- | --- | --- |
| [#10](https://github.com/HappyHackingSpace/newroz/issues/10) | NPC'lerle konuşma (E ile diyalog) | 🟡 | Halkla konuşabilmek, şehri yaşayan bir yer gibi hissettirir ve hikâyeyi anlatmanın en doğal yolu |
| [#11](https://github.com/HappyHackingSpace/newroz/issues/11) | Yeni görevler: İçkale'ye gizlice girme, Hevsel'de gençleri bulma | 🟢 | Görev zinciri şu an kısa |
| [#12](https://github.com/HappyHackingSpace/newroz/issues/12) | Gezme modunda Dêw devriyesi ve yakalanma | 🔴 | Gizlilik ve tehlike, gezme modunu oyun haline getirir |
| [#13](https://github.com/HappyHackingSpace/newroz/issues/13) | Kaydet / yükle (localStorage) | 🟢 | Sayfa yenilenince ilerleme kayboluyor |
| [#14](https://github.com/HappyHackingSpace/newroz/issues/14) | Mobil kontroller: joystick ve kamera kaydırma | 🟡 | Çoğu kişi linki telefondan açacak |
| [#26](https://github.com/HappyHackingSpace/newroz/issues/26) | Kawa için yakın dövüş sistemi (hafif/ağır vuruş, savunma, kaçınma) | 🔴 | Kawa bir demirci ve isyancı |
| [#27](https://github.com/HappyHackingSpace/newroz/issues/27) | Demircilik mini oyunu: ritimle örse vurma | 🟡 | Kawa'nın mesleğini oynanabilir kılar |
| [#28](https://github.com/HappyHackingSpace/newroz/issues/28) | Halay mini oyunu (Newroz ateşi etrafında) | 🟡 | Halay Newroz'un kalbi |
| [#29](https://github.com/HappyHackingSpace/newroz/issues/29) | Envanter: sancak, meşale, çekiç, odun | 🟡 | Görevler eşya alıp vermeye dayanınca daha anlamlı olur |
| [#30](https://github.com/HappyHackingSpace/newroz/issues/30) | Görev günlüğü ekranı (J) | 🟢 | Oyuncu ne yapacağını unutursa kaybolur |
| [#31](https://github.com/HappyHackingSpace/newroz/issues/31) | Surların üstünde yürüme (burç merdivenleri) | 🟡 | Gerçek Diyarbakır surlarının üstünde yürünebiliyor |
| [#32](https://github.com/HappyHackingSpace/newroz/issues/32) | Odun toplama görevi: Newroz ateşini hazırla | 🟢 | Newroz ateşini yakmak için odun toplamak görevi daha anlamlı ve gerçekçi kılar |
| [#33](https://github.com/HappyHackingSpace/newroz/issues/33) | NPC günlük rutini (çarşı açılır, akşam herkes evine) | 🔴 | Şehir saate göre yaşarsa inandırıcı olur |
| [#34](https://github.com/HappyHackingSpace/newroz/issues/34) | Kuyu, kapı gibi etkileşimli nesneler | 🟢 | Dünyayla etkileşim keşfi ödüllendirir |
| [#35](https://github.com/HappyHackingSpace/newroz/issues/35) | Hızlı seyahat: kapılar arasında | 🟢 | Büyük haritada yürümek uzun sürebilir |
| [#36](https://github.com/HappyHackingSpace/newroz/issues/36) | Başarımlar (tüm yerleri keşfet, bütün burçlara çık...) | 🟢 | Başarımlar oyuncuyu bütün şehri gezmeye teşvik eder |

## 🏛️ Dünya

Sur İçi ve çevresinin kendisi: gece-gündüz, hava, bitki örtüsü, yapı detayları, iç mekânlar. Çoğu `src/world/` içinde.

| Issue | Görev | Zorluk | Neden önemli? |
| --- | --- | --- | --- |
| [#37](https://github.com/HappyHackingSpace/newroz/issues/37) | Gezme modunda gece–gündüz döngüsü | 🟡 | Gezme modunda hep aynı ışık var |
| [#38](https://github.com/HappyHackingSpace/newroz/issues/38) | Hava durumu: yağmur, toz fırtınası, sabah sisi | 🟡 | Bahar havası değişkendir |
| [#39](https://github.com/HappyHackingSpace/newroz/issues/39) | Gökyüzüne bulutlar | 🟢 | Bulutsuz gökyüzü yapay görünüyor |
| [#40](https://github.com/HappyHackingSpace/newroz/issues/40) | Newroz çiçekleri ve çimen (nergis, gelincik) | 🟡 | Newroz mart ayı: çiçekler ve taze çimen baharın simgesi |
| [#41](https://github.com/HappyHackingSpace/newroz/issues/41) | El-Cezeri'nin su saati İçkale'de | 🟡 | El-Cezeri, Artuklu sarayında (Diyarbakır) çalıştı ve otomatik makineler üzerine ünlü kitabını burada yazdı |
| [#42](https://github.com/HappyHackingSpace/newroz/issues/42) | Kapıların gerçek detayları (Dağ Kapı, Mardin Kapı, Urfa Kapı) | 🟡 | Kapılar şehrin girişleri |
| [#43](https://github.com/HappyHackingSpace/newroz/issues/43) | İç mekânlar: Ulu Cami harimi ve han odaları | 🔴 | Büyük yapıların içine girebilmek keşfin en güzel kısmı |
| [#44](https://github.com/HappyHackingSpace/newroz/issues/44) | Pencere parmaklıkları, kapı tokmakları, saçak detayları | 🟢 | Küçük detaylar gerçekçiliği büyük ölçüde artırır |
| [#45](https://github.com/HappyHackingSpace/newroz/issues/45) | Çarşıda hayvanlar: kediler, güvercinler, eşekli satıcı | 🟢 | Kediler, güvercinler ve eşekler Sur İçi sokaklarının ayrılmaz parçası |

## 🎨 Görsel

Modeller ve görsel doğruluk: karakter modelleri (Blender), gerçek yapılarla karşılaştırma, doku lisansları.

| Issue | Görev | Zorluk | Neden önemli? |
| --- | --- | --- | --- |
| [#2](https://github.com/HappyHackingSpace/newroz/issues/2) | Kawa'nın Blender modeli (.glb, yürüme + çekiç animasyonu) | 🔴 | Oyunun yüzü Kawa |
| [#3](https://github.com/HappyHackingSpace/newroz/issues/3) | Dehak, Dêw, Şahmaran ve Deri Ustası modelleri | 🔴 | Hikâyenin canavarları ve müttefikleri şu an basit şekillerden oluşuyor |
| [#4](https://github.com/HappyHackingSpace/newroz/issues/4) | Ulu Cami'yi fotoğraflarla karşılaştırıp düzelt | 🟡 | Ulu Cami Anadolu'nun en eski camilerinden ve şehrin kalbi |
| [#5](https://github.com/HappyHackingSpace/newroz/issues/5) | Hz. Süleyman Camii ve türbeyi detaylandır | 🟡 | Hz |
| [#6](https://github.com/HappyHackingSpace/newroz/issues/6) | Surlara kabartmalar ve kitabeler | 🟡 | Diyarbakır surları kitabe ve kabartmalarıyla ünlü |
| [#7](https://github.com/HappyHackingSpace/newroz/issues/7) | Sokaklara kabaltı (üstü örtülü geçit) ve çeşmeler | 🟢 | Kabaltı (üstü örtülü geçit) ve çeşmeler Sur İçi sokaklarının en tanıdık ögeleri |
| [#8](https://github.com/HappyHackingSpace/newroz/issues/8) | Hevsel'e bostanlar, su kanalları ve köprü yolu | 🟡 | Hevsel Bahçeleri UNESCO Dünya Mirası |
| [#9](https://github.com/HappyHackingSpace/newroz/issues/9) | Doku lisanslarını doğrula | 🟢 | Açık kaynak projede lisansı belirsiz dosya bulunmamalı |

## 📖 Hikâye

Anlatı ve içerik: yeni bölümler, yan görevler, dil desteği, tarih bilgisi. `src/story/` ve `docs/HIKAYE.md`.

| Issue | Görev | Zorluk | Neden önemli? |
| --- | --- | --- | --- |
| [#15](https://github.com/HappyHackingSpace/newroz/issues/15) | Yeni bölüm: Rostemê Zal ve Ak Dêw | 🟡 | Rostemê Zal, Kürt dengbêj anlatılarının en güçlü kahramanlarından |
| [#16](https://github.com/HappyHackingSpace/newroz/issues/16) | Sîmir (dev kuş) ile dağlara uçuş sahnesi | 🔴 | Sîmir masallarda kahramanları taşıyan dev kuş |
| [#17](https://github.com/HappyHackingSpace/newroz/issues/17) | Yerlerin açıklamalarını kaynaklarla zenginleştir | 🟢 | Oyun eğitsel bir yönü de olan bir proje |
| [#18](https://github.com/HappyHackingSpace/newroz/issues/18) | Kurmancî / Zazaca / İngilizce dil desteği | 🟡 | Oyun Kürt mitolojisini anlatıyor |
| [#46](https://github.com/HappyHackingSpace/newroz/issues/46) | Hikâye ile gezme modunu birleştir (bölümleri oyunda tetikle) | 🔴 | Hikâye ve gezme şu an ayrı dünyalar |
| [#47](https://github.com/HappyHackingSpace/newroz/issues/47) | Geri dönüş bölümü: Kawa'nın oğulları | 🟡 | Kawa'nın öfkesinin kaynağını göstermek hikâyeyi duygusal olarak güçlendirir |
| [#48](https://github.com/HappyHackingSpace/newroz/issues/48) | Deri Ustası'nın yan görevi: sancağın hazırlanışı | 🟢 | Deri Ustası oyuna eklenmiş bir karakter |
| [#49](https://github.com/HappyHackingSpace/newroz/issues/49) | Açılış sinematiği ve bitiş jeneriği | 🟡 | İyi bir açılış oyuncuyu içeri çeker |
| [#50](https://github.com/HappyHackingSpace/newroz/issues/50) | Tarih köşesi: yerler için bilgi kartı | 🟢 | Oyun aynı zamanda Diyarbakır'ın tarihini tanıtıyor |

## 🖥️ Arayüz

Menüler, ayarlar, erişilebilirlik, oyun kolu, harita. `index.html`, `src/style.css`, `src/ui/`.

| Issue | Görev | Zorluk | Neden önemli? |
| --- | --- | --- | --- |
| [#51](https://github.com/HappyHackingSpace/newroz/issues/51) | Ayarlar menüsü (ses, fare hassasiyeti, grafik, tuşlar) | 🟡 | Herkesin bilgisayarı ve alışkanlığı farklı |
| [#52](https://github.com/HappyHackingSpace/newroz/issues/52) | Duraklatma menüsü (Esc) | 🟢 | Oyunu durdurmadan çıkamamak can sıkıcı |
| [#53](https://github.com/HappyHackingSpace/newroz/issues/53) | Erişilebilirlik: altyazı boyutu, kamera sarsıntısını kapatma, renk körlüğü | 🟢 | Daha çok kişinin oynayabilmesi için temel erişilebilirlik gerekli |
| [#54](https://github.com/HappyHackingSpace/newroz/issues/54) | Oyun kolu (gamepad) desteği | 🟡 | Oyun kolu ile oynamak daha rahat |
| [#55](https://github.com/HappyHackingSpace/newroz/issues/55) | Mini haritada keşfedilmemiş alanlar (savaş sisi) | 🟢 | Haritanın tamamının baştan açık olması keşfin heyecanını azaltır |
| [#56](https://github.com/HappyHackingSpace/newroz/issues/56) | Fotoğraf modu | 🟢 | Sur İçi manzaraları paylaşmak projeyi tanıtır |

## 🔊 Ses

Ortam sesleri, müzik, seslendirme. `src/audio/Audio.ts`.

| Issue | Görev | Zorluk | Neden önemli? |
| --- | --- | --- | --- |
| [#19](https://github.com/HappyHackingSpace/newroz/issues/19) | Dengbêj klamı ve ortam sesleri (çarşı, su, kuş) | 🟡 | Ses atmosferin yarısı |
| [#20](https://github.com/HappyHackingSpace/newroz/issues/20) | Adım sesleri ve kalabalık uğultusu | 🟢 | Adım sesleri ve kalabalık uğultusu hareket hissini büyük ölçüde artırır |
| [#57](https://github.com/HappyHackingSpace/newroz/issues/57) | Konumsal ses: ateş, örs, su, kalabalık | 🟡 | Sesin yönü ve mesafesi oyuncuya nerede olduğunu hissettirir |
| [#58](https://github.com/HappyHackingSpace/newroz/issues/58) | Kurmancî anlatıcı seslendirmesi | 🟡 | Anlatıcı sesi hikâyeyi çok daha etkileyici yapar |

## ⚙️ Teknik

Performans, test, yayın, geliştirici araçları. Oyun büyüdükçe en çok fark yaratan alan.

| Issue | Görev | Zorluk | Neden önemli? |
| --- | --- | --- | --- |
| [#21](https://github.com/HappyHackingSpace/newroz/issues/21) | Karakter parçalarını birleştir / LOD | 🔴 | Her karakter ~40 parça |
| [#22](https://github.com/HappyHackingSpace/newroz/issues/22) | FPS düşünce kaliteyi otomatik düşür | 🟡 | Zayıf bilgisayarda oyun takılırsa insanlar bırakır |
| [#23](https://github.com/HappyHackingSpace/newroz/issues/23) | GitHub Pages'e otomatik yayın | 🟢 | Link paylaşmak, katkıcı ve oyuncu çekmenin en kolay yolu |
| [#24](https://github.com/HappyHackingSpace/newroz/issues/24) | Birim testleri (Colliders, Battle, layout) | 🟡 | Test olmadan büyüyen projede bir yer düzeltilirken başka yer bozulur |
| [#25](https://github.com/HappyHackingSpace/newroz/issues/25) | Yükleme ekranında ilerleme çubuğu | 🟢 | Açılışta kısa bir bekleme var |
| [#59](https://github.com/HappyHackingSpace/newroz/issues/59) | Kod bölme ve hızlı açılış | 🟡 | İlk açılışta ~830 KB JS ve dünya kurulumu var |
| [#60](https://github.com/HappyHackingSpace/newroz/issues/60) | Geliştirici paneli (lil-gui): ışık, sis, kamera ayarı | 🟢 | Bölüm ışıklarını kodda sayı değiştirip yenileyerek ayarlamak çok yavaş |
| [#61](https://github.com/HappyHackingSpace/newroz/issues/61) | ESLint + Prettier ve CI denetimi | 🟢 | Ortak kod stili, PR incelemesini kolaylaştırır |
| [#62](https://github.com/HappyHackingSpace/newroz/issues/62) | Uçtan uca duman testi (Playwright) | 🟡 | Her PR'da oyunun gerçekten açıldığını otomatik görmek büyük güven verir |
| [#63](https://github.com/HappyHackingSpace/newroz/issues/63) | Büyük harita için kademeli gölgeler (CSM) | 🟡 | Harita büyüdü |
| [#64](https://github.com/HappyHackingSpace/newroz/issues/64) | PWA: çevrimdışı oynama ve ana ekrana ekleme | 🟢 | Bir kez açılınca internetsiz oynanabilmesi ve telefona yüklenebilmesi erişimi artırır |

## 🤝 Topluluk

Projenin düzeni ve tanıtımı: şablonlar, README, içerik doğrulama.

| Issue | Görev | Zorluk | Neden önemli? |
| --- | --- | --- | --- |
| [#65](https://github.com/HappyHackingSpace/newroz/issues/65) | Issue ve PR şablonları | 🟢 | Şablonlar, gelen issue ve PR'ların düzenli ve eksiksiz olmasını sağlar |
| [#66](https://github.com/HappyHackingSpace/newroz/issues/66) | README'ye ekran görüntüleri ve kısa video | 🟢 | İlk izlenim README'den oluşuyor |
| [#67](https://github.com/HappyHackingSpace/newroz/issues/67) | Tarihsel içerik doğrulama süreci | 🟢 | Oyun gerçek bir şehri ve yaşayan bir kültürü anlatıyor |

---

## Nasıl çalışıyoruz?

1. **Görevi al:** Issue'ya "Bunu alıyorum" yaz ki iki kişi aynı işi yapmasın.
2. **Fork'la ve dal aç:** `git switch -c ozellik/kisa-aciklama`. Dal isimleri için bkz. [CONTRIBUTING.md](../CONTRIBUTING.md).
3. **Çalıştır:** `npm install` ve `npm run dev`. Konsolda `newroz.bolum(n)`, `newroz.gez()`, `newroz.step(s)` kısayolları var.
4. **Küçük tut:** Bir PR bir görev. Büyük görevleri parçalara böl.
5. **Kontrol et:** `npm run build` hatasız geçmeli; görsel değişiklikse önce/sonra ekran görüntüsü ekle.
6. **Bağla:** PR açıklamasına `Closes #numara` yaz.
7. **Kaynak göster:** Tarihsel bir yapı, karakter ya da olay eklediysen kaynağını ve uyarlama olup olmadığını `docs/HIKAYE.md`'ye yaz.

Takıldığın yerde issue'ya yorum yaz; birlikte çözeriz.
