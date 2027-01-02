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
| `kawa.glb` | Kawa'nın ilk hâli: köylü kıyafeti (`man_peasant`), sakal ve 14 animasyon tek dosyada. Kawa artık `halk_erkek.glb` iskeletinde, `kiyafet_erkek.glb` ve `yuz_erkek.glb` içindeki kendi parçalarını giyer |
| `halk_erkek.glb` | Halk: köylü erkek (`man_peasant`), kısa saç |
| `halk_kadin.glb` | Halk: köylü kadın (`woman_peasant`), uzun saç |
| `halk_ranger.glb` | Halk: kapüşonlu ve sakallı yolcu (`man_ranger`) |
| `dehak.glb`, `dehak_yilani.glb` | Dehak ve omzundan çıkan yılan (14 kemikli zincir, ayrı çene kemiği) |
| `dew.glb` | Dêw: boynuzlu miğfer, yüz maskesi, örme zırh, gürz |
| `sahmaran.glb`, `sahmaran_kuyrugu.glb` | Şahmaran ve belden aşağısı (48 kemikli zincir) |
| `deri_ustasi.glb` | Deri Ustası: puşi, işlemeli yelek, kuşak, deri önlük, saraç bıçağı |

## Hikâye karakterleri

Dehak, Dêw, Şahmaran ve Deri Ustası yukarıdaki halk modellerinin gövdesi, başı, iskeleti ve animasyonları üstüne kuruldu. Giysi, zırh, saç, sakal, taç, yılan ve kuyruk bu depo için yapıldı: `Araclar/hikaye_karakterleri.py` hepsini, dokularıyla birlikte, sıfırdan üretiyor. Dışarıdan alınmış başka model ya da resim yok; depo lisansıyla kullanılabilirler.

```bash
pip install numpy opencv-python-headless
python Araclar/hikaye_karakterleri.py            # hepsi
python Araclar/hikaye_karakterleri.py dew        # yalnız biri
```

Unreal'a aktarmak için: `Araclar/hikaye_aktar.py`.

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

## Yöresel kıyafetler

`kiyafet_erkek.glb`, `kiyafet_kadin.glb` ve `kiyafet/` altındaki desen ile kumaş dokuları bu proje için `Araclar/kiyafet_parcalari.py` ile üretiliyor, projenin lisansıyla dağıtılıyor. Parçaların iskeleti, kadının elleri ve kıyafetin üstünde durduğu beden yukarıdaki halk modellerinden (Quaternius, CC0) geliyor. Neyin neye dayandığı: [docs/KIYAFETLER.md](../../docs/KIYAFETLER.md).

```bash
python Araclar/kiyafet_parcalari.py
UnrealEditor-Cmd.exe Newroz.uproject -run=pythonscript -script="Araclar/kiyafet_aktar.py" -unattended -nosplash -AllowCommandletRendering
```

## Halkın yüzleri

`yuz_erkek.glb`, `yuz_kadin.glb` (yüzler ve sakallar) ve `yuz/` altındaki dokular `Araclar/yuz_parcalari.py` ile yukarıdaki halk modellerinin (Quaternius, CC0) başından türetiliyor: biçim, kırışıklık, ten, göz, kaş ve sakal bu proje için üretildi, projenin lisansıyla dağıtılıyor. Gerçek bir kişinin fotoğrafı ya da taraması kullanılmadı.

```bash
python Araclar/yuz_parcalari.py
UnrealEditor-Cmd.exe Newroz.uproject -run=pythonscript -script="Araclar/yuz_aktar.py" -unattended -nosplash -AllowCommandletRendering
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
```
