# Katkı Rehberi

Newroz'a katkıda bulunmak istediğin için teşekkürler!

Ne yapabileceğine bakmak için: [proje panosu](https://github.com/orgs/HappyHackingSpace/projects/21). Kurulum: [README.md](README.md#başlarken).

## Nasıl katkı veririm?

1. Repoyu fork'la ve klonla (`git lfs install` unutma).
2. Yeni bir dal aç: `git switch -c ozellik/kisa-aciklama`
3. Değişikliklerini Unreal'da yap. Proje hatasız açılmalı ve derlenmeli; Output Log'da kırmızı hata kalmamalı.
4. Anlamlı bir commit mesajı yaz (aşağıya bak).
5. Pull request aç; neyi neden değiştirdiğini anlat ve ekran görüntüsü ekle.

## Dal isimleri

- `ozellik/...` — yeni özellik
- `duzeltme/...` — hata düzeltmesi
- `varlik/...` — model, ses, doku gibi varlıklar
- `harita/...` — seviye ve harita düzenlemeleri
- `belge/...` — dokümantasyon

## Commit mesajları

[Conventional Commits](https://www.conventionalcommits.org/) tarzını tercih ediyoruz:

```
feat: Mardin Kapı'ya meşaleler eklendi
fix: Kawa duvarın içinden geçiyordu
docs: README'ye kurulum adımları eklendi
```

## Haritalar ve varlıklar

- `.uasset` ve `.umap` dosyaları **birleştirilemez**. Düzenlemeden önce `git lfs lock <dosya>` ile kilitle, işin bitince `git lfs unlock <dosya>`.
- Bir PR'da mümkün olduğunca az haritaya dokun. Büyük değişiklikleri parçala.
- İsimlendirme: `SM_` statik model, `SK_` iskeletli model, `M_` malzeme, `MI_` malzeme örneği, `T_` doku, `BP_` Blueprint, `ABP_` animasyon Blueprint'i, `S_` ses.
- Klasörler: `Content/Haritalar`, `Content/Modeller`, `Content/Malzemeler`, `Content/Karakterler`, `Content/Blueprintler`, `Content/Sesler`.
- **Lisans:** Yalnızca açık kaynağa uygun (CC0, CC-BY vb.) varlıkları ekle ve kaynağını PR açıklamasına yaz. Fab / Megascans / Marketplace varlıklarının çoğu bu repoda yeniden dağıtılamaz.
- **Kullanılamayanlar:** GPL ve CC BY-SA (Unreal Engine sözleşmesiyle bağdaşmaz), NC ve ND lisanslı varlıklar, lisansı belli olmayan müzik ve görseller. CC BY ya da atıf isteyen bir varlık eklersen `Veri/LISANSLAR.txt` ile jeneriğe de yaz.
- Ham kaynak dosyaları (Blender, yüksek çözünürlüklü doku) `Kaynaklar/` altına, lisans notuyla koy.

## Hikâye ve mekân

Oyun gerçek bir şehri ve yaşayan bir kültürü anlatıyor. Bu yüzden tarihsel içerikte iki kuralımız var:

- **Her tarihsel öğe için kaynak:** Yapı, karakter, efsane, olay, kıyafet ya da yazıt eklerken kaynağını (kitap, makale, kurum kaydı, derleme) künyesiyle [docs/HIKAYE.md](docs/HIKAYE.md) dosyasına yaz.
- **Uyarlamalar açıkça belirtilir:** Oyun için değiştirdiğin ya da uydurduğun her şeyi "uyarlama" diye işaretle ve neyin değiştiğini bir cümleyle yaz.

`docs/HIKAYE.md` içindeki **Doğrulama durumu** tablosunda her yer ve karakter ✅ doğrulandı, ❓ doğrulanmadı ya da 🎭 uyarlama olarak işaretli. Yeni öğeyi bu tabloya eklemeyi unutma. Kaynağın yoksa öğe ❓ etiketiyle girebilir.
Neyin kaynak sayıldığı, kaynağın nasıl yazıldığı ve inceleme adımları: [docs/DOGRULAMA.md](docs/DOGRULAMA.md). Kutsal sayılan figürler ve ibadethaneler için [hassasiyet rehberine](docs/HASSASIYET.md) uy.
`docs/HIKAYE.md` ve `Veri/hikaye.json` dosyalarına dokunan PR'lar [CODEOWNERS](.github/CODEOWNERS) ile hikâye sorumlularına incelemeye gider.
Sur İçi'nin planı [`Veri/harita.json`](Veri/harita.json) içinde: sur köşeleri, kapılar, caddeler ve önemli yapıların konumları. Haritayı kurarken bu koordinatlara uy.

## Kurmancî ve çeviri

Oyunun ana dili Kurmancî. Yer, karakter ve nesne adlarını [docs/SOZLUK.md](docs/SOZLUK.md) içindeki gibi yaz. Kurmancî biliyorsan oradaki ❓ ve 🔎 satırları okuyup onaylaman büyük katkı olur.

## Kod stili

- C++: Unreal'ın kodlama standardı (sekme girinti, `F`/`U`/`A` önekleri).
- Blueprint'lerde düğümleri yorum kutularıyla grupla, değişkenlere açıklama yaz.

## Tests

The project has Unreal automation tests (`Source/Newroz/*Tests.cpp`). Run them before you open a PR that touches C++ or `Veri/`. They run without a window and take about a minute:

```
UnrealEditor-Cmd Newroz.uproject -ExecCmds="Automation RunTests Newroz; Quit" -nullrhi -nosound -unattended -nosplash -stdout
```

`UnrealEditor-Cmd` is in the engine's `Engine/Binaries/<platform>` folder (`UnrealEditor-Cmd.exe` on Windows). The run ends with `TEST COMPLETE. EXIT CODE: 0` when everything passes; a failed test is listed above that line with the check that failed. In the editor the same tests are under Tools → Session Frontend → Automation.

A new test goes next to the code it checks, inside `#if WITH_DEV_AUTOMATION_TESTS`, with a name that starts with `Newroz.`.

Soruların için issue açabilir ya da toplulukta bize ulaşabilirsin. İyi hack'ler! 🚀
