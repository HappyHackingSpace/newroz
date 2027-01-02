# Newroz

Türkçe · [Kurmancî](README.kmr.md)

**Newroz**, [Happy Hacking Space](https://github.com/HappyHackingSpace) topluluğunun bilgisayar ve telefon için açık kaynak 3D oyunudur.
Oyun Mezopotamya'da, **Diyarbakır Sur İçi**'nde, kara bazalt surların içinde geçer ve **Demirci Kawa ile zalim Dehak** efsanesini anlatır.
Hikâye, mekân ve karakterler: [docs/HIKAYE.md](docs/HIKAYE.md) ([yaşayan belge #70](https://github.com/HappyHackingSpace/newroz/issues/70)) · Oyunun vizyonu: [docs/NOTLAR.md](docs/NOTLAR.md) · Katkı için görevler: [docs/GOREVLER.md](docs/GOREVLER.md) · Paketleme: [docs/PAKETLEME.md](docs/PAKETLEME.md)

<p align="center">
  <img src="docs/gorseller/tanitim.webp" width="800" alt="Oyundan kısa görüntüler: Dicle, surlar, sur kapısı, demirhanenin önünde yürüyen Kawa, çarşıda bir satıcı ve eşeği, sancak ve Newroz ateşi">
</p>

## Oyundan görüntüler

<table>
  <tr>
    <td width="50%"><img src="docs/gorseller/surlar.webp" alt="Gün batımında surlar ve ardında Sur İçi"><br>Gün batımında surlar</td>
    <td width="50%"><img src="docs/gorseller/dicle.webp" alt="Sabah güneşinde parlayan Dicle ve uzakta surlar"><br>Sabah Dicle</td>
  </tr>
  <tr>
    <td width="50%"><img src="docs/gorseller/demirhane.webp" alt="Demirhanenin önünde yürüyen Kawa"><br>Kawa, demirhanenin önünde</td>
    <td width="50%"><img src="docs/gorseller/sancak.webp" alt="Sancağı sırtında taşıyan Kawa"><br>Kawa sancağı taşıyor</td>
  </tr>
  <tr>
    <td width="50%"><img src="docs/gorseller/carsi.webp" alt="Çarşıda yüklü eşeğini çeken satıcı"><br>Çarşıda satıcı ve eşeği</td>
    <td width="50%"><img src="docs/gorseller/newroz-atesi.webp" alt="Keçi Burcu'nda yanan ateşin çevresinde toplanan halk"><br>Keçi Burcu'nda Newroz ateşi</td>
  </tr>
</table>

<sub>Görüntüler oyunun yapım aşamasındaki sürümünden. Sancak ile satıcı ve eşeği henüz incelemede, `main`'i açtığında göremeyebilirsin.</sub>

## Oyunda neler var?

- **Sur İçi:** Bazalt surlar, burçlar ve kapılar gerçek kentin planından, ölçeği küçültülerek yerleştirildi. İçinde avlulu evler, çarşı tezgâhları ve gezilebilen Ulu Cami, dışarıda akan Dicle, bahar çayırları, ufukta Karacadağ ve Toroslar var.
- **Yedi görev:** Bakırcılar Çarşısı'nda Deri Ustası'yla buluşmaktan Keçi Burcu'nda Newroz ateşini yakmaya, oradan Hevsel'e ve İçkale'ye.
- **Dövüş ve son savaş:** İçkale'nin önünde nöbet tutan dêw'lere çekiçle hafif ve ağır vuruş, savunma, yuvarlanma. Yanında seninle dövüşen bir yoldaş var, sonunda Dehak'la karşılaşıyorsun.
- **Newroz ateşi ve halay:** Ateşi yakınca halk çevresinde el ele tutuşup davulun vuruşuna göre halaya duruyor, Kawa da halay başına geçebiliyor.
- **Dört Yol'da şenlik:** Yemek tezgâhları, davulcu ve üstünden atlanan küçük Newroz ateşleri.
- **Tavla:** Halktan biriyle masaya oturup tam kurallı tavla oynayabiliyorsun.
- **Yaşayan sokaklar:** Dolaşan ve konuşan halk, yaklaşınca havalanan güvercinler, değişen hava.
- **Sinematikler:** Mezopotamya'dan Amed'e inen açılış uçuşu, Kawa'nın oğullarını anlatan geri dönüş bölümü ve bitiş jeneriği.
- **Fotoğraf modu:** Zamanı durdur, kamerayı serbest bırak, filtre seç, çek.
- **Telefonda dokunmatik kontroller:** Ekran düğmeleri ve sürükleyerek bakma.

Şu an Kawa'yı oynuyoruz. Hikâyenin ileride nereye gideceği [docs/HIKAYE.md](docs/HIKAYE.md)'de.

> 🔁 **Unreal Engine'e geçtik.** Oyun artık Unreal Engine 5 ile yapılıyor. İlk sürüm Three.js ile tarayıcıda çalışan bir prototipti; o sürümün kodu [`web-surum`](https://github.com/HappyHackingSpace/newroz/tree/web-surum) dalında ve [`web-son-surum`](https://github.com/HappyHackingSpace/newroz/releases/tag/web-son-surum) etiketinde duruyor.

> 🚧 Unreal sürümü yeni başladı. Harita planı, arazi ve hikâye metinleri web sürümünden [`Veri/`](Veri/) klasörüne taşındı; Sur İçi Unreal'da bu planla yeniden kuruluyor.

## Gereksinimler

| | En az | Önerilen |
| --- | --- | --- |
| İşletim sistemi | Windows 10/11 64 bit | Windows 11 |
| Unreal Engine | 5.x (sürüm `Newroz.uproject` içinde yazar) | |
| Visual Studio | 2022, **"Game development with C++"** iş yükü | |
| RAM | 16 GB | 32 GB |
| Ekran kartı | DirectX 12 destekli, 6 GB | 8 GB ve üstü |
| Disk | ~100 GB boş (motor + proje) | SSD |
| Git | [Git](https://git-scm.com/) + [Git LFS](https://git-lfs.com/) | |
| Android'e derlemek için | Launcher → Unreal 5.9 → Seçenekler → **Android** bileşeni, [Android Studio](https://developer.android.com/studio) ve Unreal'ın istediği SDK/NDK | |

Oyun **bilgisayar (Windows) ve telefon (Android)** için yapılıyor. Telefonda Nanite, Lumen ve sanal gölgeler çalışmadığı için her şey düşük ayarda da güzel görünecek şekilde yapılmalı: modellere LOD, dokulara makul boyut, ışıkta ucuz çözümler.

## Kontroller

| | Klavye ve fare | Oyun kolu | Telefon |
| --- | --- | --- | --- |
| Yürü | `W A S D` / ok tuşları | Sol çubuk | Ekrandaki sol joystick |
| Bak | Fare | Sağ çubuk | Ekranı sürükle |
| Koş | `Shift` | Sol çubuğa bas | » düğmesini basılı tut |
| Zıpla | `Boşluk` | A / ✕ | Ok düğmesi |
| Yuvarlan | `Q` | B / ○ | Dönüş düğmesi |
| Çekiçle vur | Sol tık | X / □ | Çekiç düğmesi |
| Ağır vuruş | Sol tık (basılı tut) | X / □ (basılı tut) | |
| Savunma | Sağ tık (basılı tut) | LT / L2 | |
| Etkileşim (konuş, kullan) | `E` | Y / △ | Nokta düğmesi |
| Yoldaşa "bekle" / "gel" de (ona dönükken) | `E` | Y / △ | |
| Halay çek | `H` | Yön tuşu yukarı | |
| Halayda adım (yanan ateşin yanında) | Yön tuşları: sol, yukarı (vur), sağ | `LT`, `LB`, `RT` | Ekrandaki SOL / VUR / SAĞ |
| Demir döv (Demirhane'deki örste, etkileşimden sonra) | Sol tık / `Boşluk` | X / □ ya da A / ✕ | Ekrana dokun |
| Görevler, başarımlar (sırayla açılır, sonra kapanır) | `J` | Yön tuşu aşağı | Görev kutusuna dokun |
| Tarihçe kartı (kaynağı olan yerlerde) | `B` | Yön tuşu sol | Tarihçe yazısına dokun |
| Çanta (envanter) | `I` | Sağ omuz tuşu (RB / R1) | Çanta düğmesine dokun |
| Harita, hızlı seyahat | `M` | Yön tuşu sağ | Sol üstteki **Harita** düğmesi |
| Fotoğraf modu | `P` | Görünüm (Geri) tuşu | |
| Menü (ayarlar, tuş atama) | `Esc` | Menü (Start) tuşu | Sol üstteki **Menü** düğmesi ya da Android'in geri tuşu |

Ekrandaki tuş ipuçları kullanılan aygıta göre değişir: oyun kolunda bir tuşa basınca ya da çubuğu itince kol tuşlarını (Xbox harfleriyle: A, B, X, Y), klavye ya da fareye dönünce klavye tuşlarını gösterir.

Dört ana kapı ve İçkale Kapısı, yürüyerek gidilince hızlı seyahat noktası olarak açılır (kaydedilir). Haritada açık bir kapıyı seçip `E` ile (ya da tıklayarak) oraya gidilir; gidilmemiş kapılar kilitli görünür. Peşinde dêw varken, halayda ve tapınakta hızlı seyahat kapalıdır.

### Başarımlar

Sur İçi'ni gezerek, görevleri bitirerek, Newroz ateşini yakarak ve halay çekerek 10 başarım kazanılır. Gezilen yerler ve kazanılanlar `Saved/SaveGames/Basarimlar.sav` dosyasına kaydedilir. Liste `Source/Newroz/Basarimlar.cpp` içindeki `ListeyiKur()`'da; yeni bir gezme başarımı için yerin `Veri/hikaye.json`'daki kimliğini yazmak yeter.

### Fotoğraf modu

`P` ile zaman durur, arayüz kalkar ve kamera serbest kalır. Çekilen fotoğraf ekranın iki katı çözünürlükte (en çok 4K) PNG olarak `Saved/Screenshots/` klasörüne kaydedilir.

| | Klavye ve fare | Oyun kolu |
| --- | --- | --- |
| Gez / yukarı-aşağı | `W A S D`, `E` / `Q` (`Shift` hızlı) | Sol çubuk, tetikler |
| Bak | Fare | Sağ çubuk |
| Fotoğraf çek | `Boşluk`, `Enter` ya da sol tık | A / ✕ |
| Görüş açısı (yakınlaş) | Fare tekeri | Omuz tuşları |
| Pozlama | `1` / `2` | Yön tuşu aşağı / yukarı |
| Yatırma | `Z` / `C` | |
| Filtre (canlı, sıcak, soğuk, siyah-beyaz, sepya, eski film) | `F` | Yön tuşu sağ |
| Alan derinliği (ortadaki şeye odaklanır) | `O` | Sağ çubuğa bas |
| Vinyet | `V` | Yön tuşu sol |
| Kawa'yı gizle | `K` | Y / △ |
| Zamanı akıt / durdur | `T` | |
| Paneli gizle | `H` | X / □ |
| Sıfırla | `R` | |
| Çık | `P` ya da `Esc` | B / ○ ya da Menü (Start) tuşu |

### Sur üstü

Surların üstünde yürünebilir: Keçi, Yedi Kardeş ve Evli Beden burçlarının ve iki burcun daha yakınında, sur içinden sur üstüne çıkan taş merdivenler var. Yol köşe burçlarının tepesine çıkar, ara kuleleri ve kapıları basamaklarla aşar; dış kenardan düşülmez, sur içine doğru ise atlanabilir. İçkale'de Artuklu Sarayı surun üstüne oturduğu için yol yalnız orada kesilir.

### Gece ve gündüz

Oyunda zaman akar: bir gün varsayılan olarak 20 dakika sürer, oyun sabah 10'da başlar. Akşam kapılardaki ve önemli yerlerdeki fenerler yanar, gece ay ışığı vardır. Gün uzunluğu `Config/DefaultGame.ini` → `[/Script/Newroz.GunDongusu]` ile, oyunda da konsoldan `newroz.GunUzunlugu <dakika>` (0: saat durur) ve `newroz.Saat <saat>` ile değiştirilir.

### Errands

Now and then one of the townspeople near Kawa has something to ask, shown by a `!` over their head: carry word to a place, find what they dropped near one, or bring firewood from Hevsel. Talking to them takes it on; a panel on the right says what is left to do, and a `?` marks them when it is time to go back. Each errand done adds to Kawa's standing (itibar). The templates are in `Veri/yanGorevler.json`, and the same one never comes twice running.


### Talking to townspeople

E beside a townsperson starts one of the short conversations in `Veri/diyaloglar.json` (Kurmancî with the Turkish in brackets). While there is more to say the prompt reads "Devam et" and E moves to the next line; the line closes when Kawa walks more than 3.5 m away or after 6 seconds. Someone with an errand talks about the errand instead. To add a conversation, add a list of lines under `halk`; no code changes.


### Jumping the fire

Three small fires burn in a row near Dört Yol, 8 m apart. Jump over one (take off on one side, land on the other) and it counts; a jump within 6 seconds of the last builds a streak, shown at the top of the screen. Coming down in the flames costs 8 health, throws Kawa clear and ends the streak. The row is set out at runtime on the first clear stretch of ground around the crossroads, so it moves by itself when the city changes.

### Companions

A friend walks a step behind Kawa: she keeps his pace, is beside him again if she is left far behind or cannot get through, goes for any dêw that comes for him, and tends his wounds once the fight is over. Every finished quest makes her blow and her mending stronger. `E` on her asks her to wait, or to come along again. Who she is, what she wears and what she says is in `Veri/yoldaslar.json`; the one there now is a stand-in until the main characters are written.

### Fighting

A dêw that reaches Kawa strikes at him, and he can strike back with the hammer: a short press is a light blow, holding the button a heavy one that staggers. Holding the guard up takes most of a blow from the front, and a roll cannot be hit at all. Kawa's health shows at the bottom left while it matters and comes back on its own after a quiet moment; at zero he is back where he finished his last quest. The camera shake and the red flash of a blow can be switched off in the settings menu (Erişilebilirlik).

### Dêw patrols

Dêws keep watch in front of the citadel wall and at its gate until the last quest is done. They see 50° to either side out to 15 m, and not through walls; a `?` over one means it has noticed something, a `!` that it is coming. Walk behind them, or run and break their line of sight. Caught, Kawa is back where he finished his last quest. The routes are in `Veri/harita.json` under `devriye`. While a cutscene, the anvil or photo mode has the camera, dêws and the companion stand still. Mosques and churches are a refuge: a dêw does not see, follow or strike Kawa on their ground and walks round it, and his hammer stays down there too. Which places count is the `siginaklar` list in `Veri/harita.json`.

### Weather

The weather changes by itself: mostly clear, with rain, mist and dust in between. In the console (`~`), `newroz.Hava acik|yagmur|sis|toz` turns it by hand. How long a weather lasts and how slowly it turns are set in `Config/DefaultGame.ini` under `[/Script/Newroz.Weather]` (`ChangeMinutes`, `TurnSeconds`; `ChangeMinutes=0` keeps it as it is).

### Languages

The game starts in Kurmancî; Turkish and English can be chosen in the settings screen or with the console command `newroz.Dil ku|tr|en`, and the choice is kept for the next start. Texts are written in Turkish in the code as `NSLOCTEXT("Alan", "Anahtar", "metin")`. Their Kurmancî and English lines are in `Veri/ceviriler.json`, which can be edited on GitHub without Unreal. A text with no line in the chosen language shows in Turkish.

After adding or changing a text in the code, run `python3 Araclar/check_translations.py --write`: it adds the new text to the file and clears lines whose Turkish changed. Without `--write` it lists what is missing in each language. Kurmancî lines are written or read by someone who knows the language, never taken from a translation program.

### Tavla

Townspeople wait at tavla tables (set out from `tavla` in `Veri/harita.json`). `E` at a table sits down to a game with the full rules: entering from the bar, hits, bearing off, both dice played whenever they can be, mars. Getting up keeps the game on the board for next time.

| | Keyboard and mouse | Gamepad | Phone |
| --- | --- | --- | --- |
| Roll, new game | `Space`, `Enter` or a click | A / ✕ | Tap |
| Move | Click a checker, then where it goes | | Tap a checker, then where it goes |
| Choose a move, play it | `A` / `D`, then `Space` | D-pad left / right, then A / ✕ | |
| Get up | `E` or `Esc` | B / ○ | The Kalk button |

## Başlarken

1. **Unreal Engine'i kur:** [Epic Games Launcher](https://store.epicgames.com/download) → Unreal Engine → Kitaplık → Motor Sürümleri → **+**. `Newroz.uproject` içindeki sürümü seç.
2. **Visual Studio 2022'yi kur:** Kurulumda **"Game development with C++"** ve **"Desktop development with C++"** iş yüklerini işaretle.
3. **Git LFS'i aç ve repoyu klonla:**

   ```bash
   git lfs install
   git clone https://github.com/HappyHackingSpace/newroz.git
   ```

   Unreal varlıkları (`.uasset`, `.umap`) büyük dosyalar olduğu için **Git LFS** ile saklanıyor. LFS kurulu değilse haritalar bozuk açılır.
4. **Projeyi aç:** `Newroz.uproject` dosyasına çift tıkla. İlk açılışta "modülleri derleyelim mi?" diye sorarsa **Evet** de; ilk derleme ve shader hazırlığı birkaç dakika sürer.

## Proje yapısı

```
newroz/
├── Newroz.uproject     # Unreal projesi
├── Config/             # Proje ayarları (.ini)
├── Content/            # Haritalar, modeller, malzemeler (Git LFS)
├── Source/             # C++ kodu
├── Veri/               # Web sürümünden taşınan harita, arazi ve hikâye verisi
├── Kaynaklar/          # Ham kaynak dosyalar (dokular vb.) ve lisansları
└── docs/               # Hikâye, vizyon, görevler
```

## Git ile çalışırken

- **Bir haritayı ya da varlığı düzenlemeden önce kilitle:** `.uasset` ve `.umap` dosyaları birleştirilemez. İki kişi aynı haritayı aynı anda değiştirirse birinin işi kaybolur.

  ```bash
  git lfs lock Content/Haritalar/SurIci.umap
  # işin bitince
  git lfs unlock Content/Haritalar/SurIci.umap
  ```

- `Binaries/`, `Intermediate/`, `Saved/`, `DerivedDataCache/` klasörleri her bilgisayarda yeniden oluşur, repoya eklenmez.
- Büyük dosya eklerken `git lfs ls-files` ile LFS'e girdiğini kontrol et.

## Katkıda Bulunma

**Görevler kimseye atanmadı. İsteyen istediğini alabilir.**

👉 **[Proje panosu](https://github.com/orgs/HappyHackingSpace/projects/21)**: Yapılacak · Yapılıyor · İncelemede · Bitti.

1. Bir görev seç. İlk katkınsa [`good first issue`](https://github.com/HappyHackingSpace/newroz/labels/good%20first%20issue) etiketlilerden başla.
2. Issue'ya **"Bunu alıyorum"** yaz; görev otomatik olarak sana atanır. Vazgeçersen **"Bunu bırakıyorum"** yaz.
3. Fork'la, dal aç, Unreal'da çalış.
4. PR aç, açıklamaya `Closes #numara` yaz.

Kurallar: [CONTRIBUTING.md](CONTRIBUTING.md)

## Lisans

Kod: [MIT](LICENSE) © Happy Hacking Space. Dışarıdan alınan her varlığın lisansı ve atfı: [Veri/LISANSLAR.txt](Veri/LISANSLAR.txt); ayrıntılı kaynaklar `Kaynaklar/` altındaki `KAYNAK.md` dosyalarında.

Unreal Engine, Epic Games'in [Unreal Engine EULA](https://www.unrealengine.com/eula)'sı ile kullanılır; motorun kendisi bu repoda yer almaz. Fab, Megascans ya da Marketplace'ten alınan varlıkların çoğu açık kaynak bir repoda yeniden dağıtılamaz: bir varlık eklemeden önce lisansının buna izin verdiğini kontrol et ve kaynağını PR'a yaz.
