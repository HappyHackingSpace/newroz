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
