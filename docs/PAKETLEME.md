# Paketleme

Oyunu Unreal kurmadan açılacak bir klasöre (ya da zip'e) çevirmenin adımları.

| Platform | Durum |
| --- | --- |
| Windows | ✅ Denendi: aşağıdaki komutla paketlendi, proje klasörünün dışına kopyalanıp açıldı |
| Android | ⏳ Henüz denenmedi. Ayarları `Config/DefaultEngine.ini` içinde hazır ([#143](https://github.com/HappyHackingSpace/newroz/issues/143)) |

## Windows

### Gerekenler

- README'deki [Başlarken](../README.md#başlarken) adımları: Unreal Engine 5.9, Visual Studio 2022, Git LFS
- 15 GB kadar boş yer (`Intermediate/`, `Saved/` ve `Binaries/` büyür)

Paketlemeden önce projeyi bir kez editörde aç ve oynat. LFS dosyaları inmemişse (`git lfs pull`) paket bozuk çıkar.

### Komutla

Proje klasöründe PowerShell aç. İlk satırdaki yolu kendi kurulumuna göre değiştir:

```powershell
$UE = "C:\Program Files\Epic Games\UE_5.9"
& "$UE\Engine\Build\BatchFiles\RunUAT.bat" BuildCookRun "-project=$PWD\Newroz.uproject" -noP4 -platform=Win64 -clientconfig=Shipping -build -cook -stage -pak -prereqs -nodebuginfo -archive "-archivedirectory=$PWD\Paket"
```

Sonunda `BUILD SUCCESSFUL` yazmalı. Çıktı `Paket/Windows/` klasöründedir; `Paket/` git'e girmez.

| Seçenek | Ne yapar? |
| --- | --- |
| `-clientconfig=Shipping` | Oyuncuya verilecek sürüm: konsol, geliştirici komutları ve günlük dosyası yok |
| `-prereqs` | Visual C++ kurucusunu pakete koyar; eksikse oyun ilk açılışta kurmayı önerir |
| `-nodebuginfo` | Büyük `.pdb` dosyalarını pakete koymaz |

Hata ararken `-clientconfig=Development` ile paketle. O sürümde konsol açılır ve günlük `Newroz/Saved/Logs/` altına yazılır.

### Editörden

**Platforms → Windows → Shipping** seç, sonra **Platforms → Windows → Package Project**. Aynı işi yapar, çıktı klasörünü sana sorar.

### Paylaşmadan önce dene

1. `Paket/Windows` klasörünü **proje klasörünün dışına** kopyala. Yanlışlıkla projeden okunan bir dosya varsa ancak böyle belli olur.
2. `Newroz.exe` dosyasını aç: açılış filmi oynamalı, `Sur İçi` gelmeli, sağ üstte ilk görev görünmeli.
3. Yürü, bir göreve git, Keçi Burcu'nda Newroz ateşini yak.
4. Oyunu kapatıp aç: görev kaldığı yerden sürmeli. Kayıtlar `%LOCALAPPDATA%\Newroz\Saved` altındadır.
5. Mümkünse Unreal kurulu olmayan bir bilgisayarda da aç.

### Zip

```powershell
Compress-Archive -Path Paket\Windows\* -DestinationPath Paket\Newroz-Windows.zip -Force
```

Bugünkü `main` ile klasör 511 MB, zip 359 MB. GitHub Releases dosya başına 2 GB'a kadar kabul ediyor.

## Pakette bir şey eksikse

Editörde görünüp pakette görünmeyen şeyin sebebi çoğu zaman şu ikisinden biridir:

- **Yalnız yoluyla yüklenen varlık.** Unreal, haritanın ya da kodun kurucusunun (`ConstructorHelpers`) gösterdiği varlıkları pakete kendisi koyar. Çalışırken `LoadObject(TEXT("/Game/..."))` ile yüklenenleri göremez. Klasörünü `Config/DefaultGame.ini` içinde `DirectoriesToAlwaysCook` satırlarına ekle.
- **`Veri/` dışından okunan dosya.** `Veri/` klasörü pakete olduğu gibi kopyalanır (`DirectoriesToAlwaysStageAsNonUFS`). Kod başka bir klasörden dosya okuyorsa o klasör de buraya eklenmeli.

## Android

> Bu bölüm denenmedi; #143'teki adımların kısa hâli. Deneyen kişi lütfen düzeltsin.

1. Epic Games Launcher → Unreal Engine 5.9 → **Seçenekler** → **Android** bileşenini kur.
2. Android Studio'yu ve Unreal 5.9'un istediği SDK/NDK sürümlerini kur.
3. **Platforms → Android → Package Project**, doku biçimi **ASTC**.
4. APK'yı gerçek bir telefonda aç ve ekrandaki joystick ile oyna.

İmzalama anahtarını (`.keystore`) ve parolasını **asla** repoya koyma.

## Sürüm yayınlama

Bunu repo yöneticileri yapar:

1. Paketi güncel `main` üzerinden al ve yukarıdaki denemeyi yap.
2. GitHub → **Releases → Draft a new release**: yeni bir etiket ver (örneğin `v0.1.0`), `Newroz-Windows.zip` dosyasını ekle.
3. Notlara bilinen eksikleri yaz. Oyun yapım aşamasında olduğu için **pre-release** işaretle.
