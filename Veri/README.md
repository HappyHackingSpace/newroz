# Veri: web sürümünden taşınan harita ve hikâye

Bu klasördeki dosyalar Three.js web sürümünün (`web-son-surum` etiketi) kodundan çıkarıldı. Unreal'da Sur İçi'ni aynı planla kurmak için kullanıyoruz.

| Dosya | İçinde ne var |
| --- | --- |
| `harita.json` | Dış sur köşeleri, büyük burçlar, dört kapı, İçkale suru ve kapısı, Amida Höyük, caddeler, önemli yapıların konumları, Dicle'nin yolu, köprü, su seviyesi, dêw devriye yolları (#12) |
| `hikaye.json` | 37 önemli yer, 7 görev, karakterler ve 8 bölümün metinleri |
| `senlik.json` | Newroz şenliğindeki yemek tezgâhları |
| `sonSavas.json` | Altı arkadaşın sözleri, tapınak ve son savaşın yazıları (#167) |
| `arazi_1009.r16` | Arazi yükseklik haritası (16 bit RAW, 1009×1009, 2 m aralık, merkez 0,0) |
| `arazi.json` | Yükseklik haritasının ölçüleri ve Unreal'a aktarma değerleri |
| `isimler.json` | 73 Kurmancî ad (37 kadın, 36 erkek) ve anlamları; karakter oluşturma ve ad önerici (#93) için. Listeyi Bawer hazırladı (#130). |
| `esyalar.json` | Envanterdeki eşyalar: ad, açıklama, renk (#29) |
| `yoldaslar.json` | Kawa'nın yanında yürüyen yoldaşlar: ad, kıyafet, işi ve söyledikleri (#168) |
| `yanGorevler.json` | Halkın verdiği küçük işlerin şablonları: haber götürme, kayıp emanet, odun getirme (#108) |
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

1. Landscape Mode → Manage → Import from File.
2. Dosya olarak `arazi_1009.r16` seç. Boyut 1009 × 1009 olarak gelir.
3. `arazi.json` içindeki `unrealIcin` değerlerini gir: Scale X/Y = 200, Scale Z = 25, Location Z = 2400.
4. Surların içi 0 m yükseklikte düz bir bazalt plato olarak gelir; doğuda Hevsel'e inen yamaç ve Dicle yatağı var.
