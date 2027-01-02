# Veri: web sürümünden taşınan harita ve hikâye

Bu klasördeki dosyalar Three.js web sürümünün (`web-son-surum` etiketi) kodundan çıkarıldı. Unreal'da Sur İçi'ni aynı planla kurmak için kullanıyoruz.

| Dosya | İçinde ne var |
| --- | --- |
| `harita.json` | Dış sur köşeleri, büyük burçlar, dört kapı ve her birinin yapısı (`yapi`: geçit sayısı, burçlar, kitabe, kabartma), İçkale suru ve kapısı, Amida Höyük, caddeler, önemli yapıların konumları, Dicle'nin yolu, köprü, su seviyesi, dêw devriye yolları (#12), tavla masalarının yerleri |
| `hikaye.json` | 38 önemli yer, 7 görev, karakterler ve 8 bölümün metinleri |
| `senlik.json` | Newroz şenliğindeki yemek tezgâhları |
| `sonSavas.json` | Altı arkadaşın sözleri, tapınak ve son savaşın yazıları (#167) |
| `dicleKiyisi.json` | Dicle kıyısı: Fiskaya, değirmen, iskele, pınar modellerinin yeri; dönen çark, basamakların üstündeki görünmez rampa, yüzen sandal ve kelekler, patika ve dere yolları, sesler, ot bitmeyen alanlar. `y` yoksa parça zemine oturur; `yon` ve `yatis` derece |
| `LISANSLAR.txt` | Oyunla dağıtılan lisanslar ve atıflar. Dışarıdan bir varlık eklenince buraya, jeneriğe (`sinema.json`) ve `Kaynaklar/` altındaki `KAYNAK.md`'ye yazılır |
| `sinema.json` | Açılış uçuşunun ve jeneriğin kamera yolu ile yazıları; Sîmir'in uçuş rotası ve çekimleri (#16) |
| `katkida_bulunanlar.json` | Jenerikteki isimler; derlerken `Araclar/katkida_bulunanlar.py` git geçmişinden günceller |
| `ceviriler.json` | Koddaki metinlerin (`NSLOCTEXT`) Kurmancî ve İngilizce karşılıkları; boş satır oyunda Türkçe görünür. `Araclar/check_translations.py --write` koddan günceller |
| `arazi_1009.r16` | Arazi yükseklik haritası (16 bit RAW, 1009×1009, 2 m aralık, merkez 0,0) |
| `arazi.json` | Yükseklik haritasının ölçüleri ve Unreal'a aktarma değerleri |
| `ufuk.r16` | Ufuktaki dağlar: Diyarbakır çevresindeki 95 km'nin gerçek yükseklikleri, 720 yön × 96 uzaklık, metre (16 bit, işaretli). `Araclar/ufuk_verisi.py` üretir. Veri: [Terrain Tiles](https://registry.opendata.aws/terrain-tiles/) (bu bölgede SRTM, ABD Jeoloji Araştırmaları Kurumu) |
| `isimler.json` | 73 Kurmancî ad (37 kadın, 36 erkek) ve anlamları; karakter oluşturma ve ad önerici (#93) için. Listeyi Bawer hazırladı (#130). |
| `esyalar.json` | Envanterdeki eşyalar: ad, açıklama, renk (#29) |
| `yoldaslar.json` | Kawa'nın yanında yürüyen yoldaşlar: ad, kıyafet, işi ve söyledikleri (#168) |
| `kiyafetler.json` | Yöresel kıyafet parçaları, renk takımları ve halkın hangi parçaları birlikte giydiği (#90, [docs/KIYAFETLER.md](../docs/KIYAFETLER.md)) |
| `yanGorevler.json` | Halkın verdiği küçük işlerin şablonları: haber götürme, kayıp emanet, odun getirme (#108) |
| `kuslar.json` | Yörenin kuşları: leylek yuvaları, süzülen leylekler, ebabil sürüleri, akbalıkçılların durakları, çamurcun öbekleri (#45). Türlerin kaynakları `docs/HIKAYE.md`'de |
| `diyaloglar.json` | Halkın Kawa'ya söylediği kısa konuşmalar, satır satır (#10) |

## Koordinatlar

Web sürümünde 1 birim = 1 metre, kuzey = -z, doğu = +x, yukarı = +y.
Unreal'da santimetre ve Z yukarı kullanılır:

```
Unreal X = x * 100
Unreal Y = z * 100
Unreal Z = y * 100
```

## Araziyi Unreal'a aktarma

`Araclar/haritayi_kur.py` imports the terrain itself: it reads `arazi.json`, creates the Landscape from `arazi_1009.r16` (every second sample, a 4 m grid) and gives it `M_Terrain`. Nothing has to be imported by hand. Run `Araclar/build_kit.py` first, which builds that material and its mask from `harita.json`.

The ground inside the walls is a flat basalt plateau at 0 m; to the east it slopes down to Hevsel and the bed of the Dicle.
