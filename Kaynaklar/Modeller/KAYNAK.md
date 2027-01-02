# Model kaynakları

Karakter modelleri ve animasyonlar [Quaternius](https://quaternius.com)'a ait ve [CC0](https://creativecommons.org/publicdomain/zero/1.0/) (kamu malı) lisanslı. Modelleri ve animasyonları Doğan Can Bakır seçip web sürümü için hazırladı ([#132](https://github.com/HappyHackingSpace/newroz/pull/132)); buradaki dosyalar onun hazırladığı dosyalardan Unreal için çevrildi.

| Paket | Ne için |
| --- | --- |
| [Universal Base Characters](https://quaternius.com/packs/universalbasecharacters.html) | Baş, göz, kaş, saç, sakal; köylü erkeğin önkolları ve elleri |
| [Modular Character Outfits - Fantasy](https://quaternius.com/packs/modularcharacteroutfitsfantasy.html) | Köylü (kadın ve erkek) ve Ranger kıyafetleri |
| [Universal Animation Library](https://quaternius.com/packs/universalanimationlibrary.html) | Bekleme, yürüme, koşma, depar, vuruşlar, ölüm, zıplama, yuvarlanma, meşale tutma, dans |

Üç paket de aynı iskeleti kullanıyor; her animasyon her kıyafette çalışıyor.

| Dosya | İçinde ne var |
| --- | --- |
| `kawa.glb` | Kawa: köylü kıyafeti (`man_peasant`), sakal ve 14 animasyon tek dosyada |
| `halk_erkek.glb` | Halk: köylü erkek (`man_peasant`), kısa saç |
| `halk_kadin.glb` | Halk: köylü kadın (`woman_peasant`), uzun saç |
| `halk_ranger.glb` | Halk: kapüşonlu ve sakallı yolcu (`man_ranger`) |

## Yeniden üretmek

Web sürümündeki `characters.glb` ve `animations.glb` (#132, `public/models/`) meshopt ile sıkıştırılmış ve WebP doku kullanıyor; Unreal bunları açamıyor. `Araclar/glb_cevir.mjs` sıkıştırmayı açıp dokuları PNG'ye çeviriyor ve seçilen kıyafeti animasyonlarla birleştiriyor. `Araclar/glb_tek_iskelet.mjs` de her parçanın ayrı bağlama duruşunu tek iskelete indiriyor; bunu yapmazsak Unreal modeli yamuk aktarıyor:

```bash
npm install @gltf-transform/core@4 @gltf-transform/extensions@4 @gltf-transform/functions@4 meshoptimizer sharp
node Araclar/glb_cevir.mjs man_peasant Hair_Beard cikti/kawa.glb   # kıyafet, giyilecekler, çıktı
node Araclar/glb_tek_iskelet.mjs cikti/kawa.glb kawa.glb     # bütün parçaları tek iskelete bağlar
```

Köylü erkeğin kıyafetinde kol, dirseğin biraz altında bitiyor. Önkolları ve elleri `Araclar/kol_ekle.py` ekliyor; ten modeli Universal Base Characters paketinin ücretsiz sürümünde, `Base Characters/Godot - UE/` klasöründe:

```bash
pip install numpy
python Araclar/kol_ekle.py Superhero_Male_FullBody.gltf Kaynaklar/Modeller/kawa.glb Kaynaklar/Modeller/halk_erkek.glb
```

Unreal'a aktarmak için: `Araclar/karakter_aktar.py`.

## Sîmir

`simir.glb` bu oyun için yapıldı: gövdeyi, kemikleri ve tüyleri `Araclar/simir_modeli.py` kurar, tüylerin rengini ve kabartmasını `Araclar/simir_dokusu.py` çizer. Dışarıdan model, fotoğraf ya da doku kullanılmadı.

```bash
pip install numpy opencv-python
python Araclar/simir_dokusu.py
blender -b --factory-startup -P Araclar/simir_modeli.py   # Blender 4.5
```

Unreal'a aktarmak için: `Araclar/simir_aktar.py`.

## Dicle kıyısı

`dicle_kiyisi/` altındaki modeller (Fiskaya, su kemeri, değirmen ve çarkı, iskele, sandal, kelek, pınar, dere taşları) bu proje için `Araclar/dicle_modelleri.py` ile kuruluyor; dışarıdan model yok, projenin lisansıyla dağıtılıyor. Dokuları için: [Kaynaklar/Dokular/KAYNAK.md](../Dokular/KAYNAK.md).

```bash
blender -b --factory-startup -P Araclar/dicle_modelleri.py            # hepsi; sonuna "-- sandal kelek" gibi adlar da verilebilir
UnrealEditor-Cmd.exe Newroz.uproject -run=pythonscript -script=Araclar/dicle_kiyisi_kur.py -AllowCommandletRendering
```

## Çarşı hayvanları

| Dosya | Kaynak | Lisans |
| --- | --- | --- |
| `kedi.glb`, `kedi_renkleri/` | [3d modelling my cat: Fripouille](https://sketchfab.com/3d-models/3d-modelling-my-cat-fripouille-0ab14bf98e754f8d90fe1bf1c84ca66c), [guillaume bolis](https://sketchfab.com/guillaume.bolis.neko) | [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/) |
| `esek.glb`: eşek | [Donkey](https://vinish.dev/free-3d-models/farm-animals) ([dosyası](https://vinish-models.pages.dev/farm-animals/donkey.glb)), [vinish.dev](https://vinish.dev/) | [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/) |
| `esek.glb`: küfeler | [Wicker Basket 02](https://polyhaven.com/a/wicker_basket_02), Poly Haven | [CC0](https://creativecommons.org/publicdomain/zero/1.0/) |
| `esek.glb`: ip ve yular dokuları | [Hessian 230](https://polyhaven.com/a/hessian_230), [Brown Leather](https://polyhaven.com/a/brown_leather), Poly Haven | [CC0](https://creativecommons.org/publicdomain/zero/1.0/) |

Lisansın istediği gibi, özgün modellerde değiştirilenler:

- **Kedi:** iskeleti sadeleştirildi, ölçüsü gerçek kediye getirildi, göz kapağı eklendi. Turuncu tekir özgün renktir; gri tekir, siyah beyaz ve sarı tüy ile kehribar göz ondan türetildi.
- **Eşek:** parçaları birleştirilip üçgen sayısı azaltıldı. Başı yeniden biçimlendirildi; kulakları, göz yuvarı, göz kapakları ve burun delikleri yeniden modellendi, göz kapağı kemikleri eklendi. Tüyü, sırt çizgisi, omuz haçı ve gözü yeniden boyandı; yelesi, kuyruğu, kirpikleri ve kaba tüyü tel tel yeniden yapıldı. Kilim, küfe, ceviz, ip ve yular eklendi. Kilimin deseni bu oyun için çizildi, belirli bir yörenin kilimi değildir.

Unreal'a aktarmak için: `Araclar/hayvan_aktar.py`.

## Kuşlar

`kuslar/` klasöründeki güvercin, leylek, küçük akbalıkçıl, çamurcun ve ebabil modelleri, leylek yuvası ve bütün tüy dokuları bu proje için `Araclar/kuslar/` altındaki betiklerle üretildi; dışarıdan model ya da doku kullanılmadı. Boy, kanat açıklığı ve renkler `Araclar/kuslar/olcu.py` ile `doku.py`'de sayı olarak durur. Yeniden üretmek için:

```bash
pip install numpy opencv-python
python Araclar/kuslar/doku.py Kaynaklar/Modeller/kuslar
blender -b --factory-startup -P Araclar/kuslar/model.py -- Kaynaklar/Modeller/kuslar Kaynaklar/Modeller/kuslar
UnrealEditor-Cmd.exe Newroz.uproject -run=pythonscript -script="Araclar/kuslar/aktar.py" -unattended -nosplash -AllowCommandletRendering

## Hevsel'in ağaçları, sebzeleri ve kayaları

`/Game/Modeller/Doga/Bahce` altındaki kavak, söğüt, meyve ağacı, dut, meşe, alıç, çalı, geven, kamış, ot, marul, soğan, yeşillik ve kaya modelleri ile yaprak dokusu bu oyun için `Araclar/bahce_modelleri.py` ile üretildi; dışarıdan model alınmadı. Kabuk, toprak ve taş dokuları için: `Kaynaklar/Dokular/KAYNAK.md`.

Hangi türün neden orada olduğu:

- Hevsel'de sebze parsellerini kavaklar ve meyve ağaçları ayırıyordu; kavak ile söğüt kereste, dut ipekböceği için yetiştiriliyordu. Bugün 4000 dekarın üçte birinden fazlası kavaklık, 2500 dekarı meyve ve sebze ([UNESCO değerlendirmesi, 1488](https://whc.unesco.org/archive/advisory_body_evaluation/1488.pdf)). Ürünler arasında lahana, ıspanak, marul, turp, yeşil soğan, maydanoz ve tere; meyvelerde kayısı, erik, kiraz, dut var ([Hevsel Gardens](https://en.wikipedia.org/wiki/Hevsel_Gardens)).
- Mevsim Newroz, mart sonu. Diyarbakır'ın Eğil ve Ergani ilçelerindeki yabani bademler martın ikinci ve üçüncü haftasında tam çiçekte, çiçeklenme 18-30 Mart arasında bitiyor ([Acar, Kazankaya, Doğan 2018](https://dergipark.org.tr/download/article-file/617244)). Kayısı Malatya'da martın üçüncü haftasında, yapraktan önce çiçek açmaya başlıyor ([Habertürk](https://www.haberturk.com/malatya-haberleri/117212092-gecen-yil-zirai-dondan-etkilenen-kayisi-agaclari-cicek-acti)).
- Kırdaki meşe (Quercus brantii), alıç (Crataegus aronia) ve geven Karacadağ'ın bitki örtüsünden ([Kaya, Ketenoğlu, Bingöl 2009](https://dergipark.org.tr/en/pub/kastorman/issue/17239/180102); [Doğa Derneği, Karacadağ](https://dogadernegi.org/wp-content/uploads/2018/11/gda011-karacadag-onemli-doga-alanlari-kitabi.pdf)). Meşelerin seyrekliği de oradan: ağaçlar yakacak olarak kesilmiş. Yerdeki taşlar Karacadağ'ın bazaltı.

Yeniden üretmek için:

```bash
blender -b --factory-startup -P Araclar/bahce_modelleri.py
UnrealEditor-Cmd.exe Newroz.uproject -run=pythonscript -script=Araclar/bahce_kur.py -AllowCommandletRendering
```

## Köyler ve sürüler

`koy/` klasöründeki evler, ahır, samanlık, tezek ve odun yığını, kuru duvar, yalak, kuyu, kara çadır, yayık ve ocak bu oyun için `Araclar/koy_modelleri.py` ile üretildi; dışarıdan model alınmadı.

`suru/` klasöründeki hayvanlar:

| Dosya | Kaynak | Lisans |
| --- | --- | --- |
| `Koyun`, `Koc`, `Kuzu`, `Keci` | [Sheep, Ram, Lamb, Goat](https://vinish.dev/free-3d-models/farm-animals) (dosyaları: [sheep](https://vinish-models.pages.dev/farm-animals/sheep.glb), [ram](https://vinish-models.pages.dev/farm-animals/ram.glb), [lamb](https://vinish-models.pages.dev/farm-animals/lamb.glb), [goat](https://vinish-models.pages.dev/farm-animals/goat.glb)), [vinish.dev](https://vinish.dev/) | [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/) |

Lisansın istediği gibi, özgün modellerde değiştirilenler: `Araclar/suru_modelleri.py` parçaları birleştirip üçgen sayısını üç kademeye indirdi, koyuna ivesinin yağlı kuyruğunu ve kahverengi başını verdi, yünün rengini oyunda boyanabilir yaptı, yürüme, otlama ve bekleme hareketini dokuya (`_hareket.exr`, `_yon.exr`) yazdı.

```bash
pip install numpy opencv-python
python Araclar/koy_modelleri.py
blender -b --factory-startup --python Araclar/suru_modelleri.py -- <indirilen glb'lerin klasörü>
UnrealEditor-Cmd.exe Newroz.uproject -run=pythonscript -script="Araclar/koy_kur.py" -unattended -AllowCommandletRendering
```

## Yapı parçaları

`yapi/` klasöründeki pencere, kapı, köşe taşı, kemer, silme, cumba, çeşme, tezgâh ve öteki parçalar bu proje için `Araclar/yapi_parcalari.py` ile, anıtların kubbe, kasnak, minare, sütun, taç kapı, mihrap, minber, şadırvan, havuz bileziği, mazgal dişi, çan, sur eteği ve ok deliği parçaları `Araclar/yapi_anitlar.py` ile üretildi; dışarıdan model kullanılmadı. Dokularının künyesi [Dokular/KAYNAK.md](../Dokular/KAYNAK.md)'de. Yeniden üretmek için:

```bash
pip install numpy
python Araclar/yapi_parcalari.py
python Araclar/yapi_anitlar.py
UnrealEditor-Cmd.exe Newroz.uproject -run=pythonscript -script="Araclar/yapi_kur.py" -unattended
```
