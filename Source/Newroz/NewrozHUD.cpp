#include "NewrozHUD.h"

#include "CanvasItem.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "EngineUtils.h"
#include "Etkilesimli.h"
#include "FotografModu.h"
#include "GorevHedefi.h"
#include "GorevYoneticisi.h"
#include "HaritaKesfi.h"
#include "HizliSeyahat.h"
#include "KawaCharacter.h"

void ANewrozHUD::Yaz(const FString& Metin, float X, float Y, const FLinearColor& Renk, UFont* Yazi, float Olcek, bool bOrtala)
{
	FCanvasTextItem Oge(FVector2D(X, Y), FText::FromString(Metin), Yazi, Renk);
	Oge.Scale = FVector2D(Olcek);
	Oge.bCentreX = bOrtala;
	Oge.EnableShadow(FLinearColor(0.f, 0.f, 0.f, 0.8f));
	Canvas->DrawItem(Oge);
}

void ANewrozHUD::BeginPlay()
{
	Super::BeginPlay();
	if (PlayerOwner && PlayerOwner->IsLocalController())
	{
		FActorSpawnParameters Ayar;
		Ayar.Owner = PlayerOwner;
		Ayar.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		Foto = GetWorld()->SpawnActor<AFotografModu>(AFotografModu::StaticClass(), FTransform::Identity, Ayar);
	}
}

void ANewrozHUD::Kutu(float X, float Y, float G, float Y2, const FLinearColor& Renk)
{
	FCanvasTileItem Oge(FVector2D(X, Y), FVector2D(G, Y2), Renk);
	Oge.BlendMode = SE_BLEND_Translucent;
	Canvas->DrawItem(Oge);
}

void ANewrozHUD::DrawHUD()
{
	Super::DrawHUD();
	Tiklanabilir.Reset();
	if (!Canvas) return;

	// Fotoğraf modunda oyunun yazıları gizlenir, yalnızca fotoğraf paneli çizilir
	if (Foto && Foto->Acik())
	{
		FotoPaneli(FMath::Clamp(Canvas->ClipY / 1080.f, 0.6f, 2.f));
		return;
	}

	const AKawaCharacter* Kawa = Cast<AKawaCharacter>(GetOwningPawn());
	if (!Kawa) return;

	const float G = Canvas->ClipX;
	const float Y = Canvas->ClipY;
	const float Olcek = FMath::Clamp(Y / 1080.f, 0.6f, 2.f);
	UFont* Kucuk = GEngine->GetSmallFont();
	UFont* Buyuk = GEngine->GetLargeFont();

	// Harita bütün ekranı kaplar: oyunun yazıları ve dokunma düğmeleri (görev kutusu, Etkileşim)
	// altında kalıp haritaya dokunuşları almasın diye o sırada çizilmez.
	UHizliSeyahat* Seyahat = GetWorld()->GetSubsystem<UHizliSeyahat>();
	if (Seyahat && Seyahat->HaritaAcik())
	{
		HaritayiCiz(*Seyahat, Olcek);
		SeyahatBildirimi(*Seyahat, 0.93f, Olcek);
		return;
	}

#if !(PLATFORM_ANDROID || PLATFORM_IOS)
	// Tuşlar (sol üst); telefonda klavye yok, yerine dokunulacak düğmeler var
	Yaz(TEXT("WASD yürü · Shift koş · Boşluk zıpla · Q yuvarlan · Sol tık çekiç · H halay · E etkileşim · J görevler · M harita"),
		20.f * Olcek, 16.f * Olcek, FLinearColor(1.f, 1.f, 1.f, 0.75f), Kucuk, 1.2f * Olcek, false);
#endif

	// Etkileşim (alt orta)
	if (const IEtkilesimli* Hedef = Cast<IEtkilesimli>(Kawa->GetOdak()))
	{
#if PLATFORM_ANDROID || PLATFORM_IOS
		// Telefonda E tuşu yok: sağ çubuğun üstünde dokunulacak bir düğme (Keçi Burcu ateşi, konuşmalar)
		Yaz(Hedef->EtkilesimYazisi().ToString(), G * 0.5f, Y * 0.78f, FLinearColor(1.f, 0.82f, 0.3f), Buyuk, 1.1f * Olcek, true);
		const FVector2D Boyut(220.f * Olcek, 90.f * Olcek);
		const FVector2D Yer(G - Boyut.X - 60.f * Olcek, Y * 0.5f - Boyut.Y * 0.5f);
		FCanvasTileItem Zemin(Yer, Boyut, FLinearColor(0.f, 0.f, 0.f, 0.5f));
		Zemin.BlendMode = SE_BLEND_Translucent;
		Canvas->DrawItem(Zemin);
		Yaz(TEXT("Etkileşim"), Yer.X + Boyut.X * 0.5f, Yer.Y + 24.f * Olcek, FLinearColor(1.f, 0.82f, 0.3f), Kucuk, 1.7f * Olcek, true);
		AddHitBox(Yer, Boyut, TEXT("EtkilesimDugmesi"), true);
#else
		Yaz(FString::Printf(TEXT("[E]  %s"), *Hedef->EtkilesimYazisi().ToString()),
			G * 0.5f, Y * 0.78f, FLinearColor(1.f, 0.82f, 0.3f), Buyuk, 1.1f * Olcek, true);
#endif
	}

	// Konuşma satırı (alt)
	if (Kawa->KonusmaVar())
	{
		Yaz(Kawa->GetKonusan().ToString(), G * 0.5f, Y * 0.84f, FLinearColor(1.f, 0.6f, 0.2f), Buyuk, 1.f * Olcek, true);
		Yaz(Kawa->GetKonusma().ToString(), G * 0.5f, Y * 0.88f, FLinearColor::White, Buyuk, 1.1f * Olcek, true);
	}

#if !(PLATFORM_ANDROID || PLATFORM_IOS)
	// Fotoğraf modu ipucu (sağ alt); telefonda P tuşu olmadığından gösterilmez
	if (Foto)
	{
		Yaz(TEXT("P: fotoğraf modu"), G - 190.f * Olcek, Y - 40.f * Olcek, FLinearColor(1.f, 1.f, 1.f, 0.6f), Kucuk, 1.2f * Olcek, false);
	}
#endif

	GoreviCiz(Olcek);

	if (!Seyahat || Seyahat->Duraklar().IsEmpty()) return;

#if PLATFORM_ANDROID || PLATFORM_IOS
	// Telefonda M tuşu yok: sol üstte dokunulacak bir harita düğmesi. Sağ üst görev kutusunun (#154),
	// en sol menü düğmesinin (#152) yeri; harita düğmesi menü düğmesinin sağında durur.
	{
		const FVector2D Boyut(150.f * Olcek, 64.f * Olcek);
		const FVector2D Yer(190.f * Olcek, 24.f * Olcek);
		FCanvasTileItem Zemin(Yer, Boyut, FLinearColor(0.f, 0.f, 0.f, 0.45f));
		Zemin.BlendMode = SE_BLEND_Translucent;
		Canvas->DrawItem(Zemin);
		Yaz(TEXT("Harita"), Yer.X + Boyut.X * 0.5f, Yer.Y + 14.f * Olcek, FLinearColor(1.f, 0.82f, 0.3f), Kucuk, 1.6f * Olcek, true);
		Alan(Yer, Boyut, TEXT("HaritaDugmesi"));
	}
#endif

	// Üst orta: kapı açıldı, yolda...
	SeyahatBildirimi(*Seyahat, 0.12f, Olcek);
}

float ANewrozHUD::SatirYuksekligi(UFont* Yazi, float Olcek) const
{
	float W = 0.f, H = 0.f;
	Canvas->TextSize(Yazi, TEXT("ĞÜgy"), W, H, Olcek, Olcek);
	return H + 2.f;
}

TArray<FString> ANewrozHUD::Sar(const FString& Metin, UFont* Yazi, float Olcek, float Genislik) const
{
	TArray<FString> Satirlar;
	TArray<FString> Kelimeler;
	Metin.ParseIntoArrayWS(Kelimeler);
	FString Satir;
	for (const FString& K : Kelimeler)
	{
		const FString Aday = Satir.IsEmpty() ? K : Satir + TEXT(" ") + K;
		float W = 0.f, H = 0.f;
		Canvas->TextSize(Yazi, Aday, W, H, Olcek, Olcek);
		if (W > Genislik && !Satir.IsEmpty())
		{
			Satirlar.Add(Satir);
			Satir = K;
		}
		else
		{
			Satir = Aday;
		}
	}
	if (!Satir.IsEmpty()) Satirlar.Add(Satir);
	return Satirlar;
}

void ANewrozHUD::GoreviCiz(float Olcek)
{
	const UGorevYoneticisi* Gorevler = GetGameInstance() ? GetGameInstance()->GetSubsystem<UGorevYoneticisi>() : nullptr;
	if (!Gorevler || Gorevler->Sayi() == 0) return;

	const float G = Canvas->ClipX;
	const float Y = Canvas->ClipY;
	UFont* Kucuk = GEngine->GetSmallFont();
	const FLinearColor Altin(1.f, 0.78f, 0.3f);

	// Görev kutusu (sağ üst)
	const float Kenar = 20.f * Olcek;
	const float Ic = 14.f * Olcek;
	const float Genislik = 430.f * Olcek;
	const float X = G - Kenar - Genislik;
	const float Ust = Kenar;
	// Motorun büyük yazı tipi küçük görünüyor; hepsi küçük yazı tipinin büyütülmüşüyle
	const float BaslikOlcek = 1.6f * Olcek;
	const float YaziOlcek = 1.3f * Olcek;
	const float BaslikSatiri = SatirYuksekligi(Kucuk, BaslikOlcek);
	const float YaziSatiri = SatirYuksekligi(Kucuk, YaziOlcek);

	const FGorevSatiri* Gorev = Gorevler->Guncel();
	FString Ust1, Baslik, Aciklama, Alt;
	if (Gorev)
	{
		Ust1 = FString::Printf(TEXT("GÖREV %d/%d  ·  %s"), Gorevler->Sira() + 1, Gorevler->Sayi(), *Gorev->YerAdi.ToString());
		Baslik = Gorev->Baslik.ToString();
		Aciklama = Gorev->Aciklama.ToString();

		// Hedefin uzaklığı ve ne yapılacağı
		bool bIcinde = false;
		for (TActorIterator<AGorevHedefi> It(GetWorld()); It; ++It) bIcinde |= It->KawaIcinde();
		const APawn* Kawa = GetOwningPawn();
		const float Uzaklik = Kawa ? FMath::Max(0.f, FVector::Dist2D(Kawa->GetActorLocation(), Gorev->Hedef) - Gorev->Yaricap) / 100.f : 0.f;
		if (bIcinde)
		{
			Alt = Gorev->Kosul == EGorevKosulu::AtesiYak ? TEXT("Buradasın: Newroz ateşini yak (E)") : TEXT("Buradasın");
		}
		else
		{
			Alt = FString::Printf(TEXT("Hedefe %.0f m"), Uzaklik);
			HedefIsareti(Gorev->Hedef, Gorev->YerAdi.ToString(), Olcek);
		}
	}
	else
	{
		Ust1 = FString::Printf(TEXT("GÖREVLER %d/%d"), Gorevler->Sayi(), Gorevler->Sayi());
		Baslik = TEXT("Bütün görevler bitti");
		Aciklama = TEXT("Newroz pîroz be! Sur İçi'nde dolaşmaya devam edebilirsin.");
	}

	const TArray<FString> BaslikSatirlari = Sar(Baslik, Kucuk, BaslikOlcek, Genislik - 2.f * Ic);
	const TArray<FString> AciklamaSatirlari = Sar(Aciklama, Kucuk, YaziOlcek, Genislik - 2.f * Ic);
	const float Yukseklik = Ic * 2.f + YaziSatiri + 6.f * Olcek + BaslikSatirlari.Num() * BaslikSatiri
		+ 4.f * Olcek + AciklamaSatirlari.Num() * YaziSatiri + (Alt.IsEmpty() ? 0.f : 8.f * Olcek + YaziSatiri) + YaziSatiri;
	Kutu(X, Ust, Genislik, Yukseklik, FLinearColor(0.f, 0.f, 0.f, 0.45f));
	Kutu(X, Ust, 4.f * Olcek, Yukseklik, Altin);
	AddHitBox(FVector2D(X, Ust), FVector2D(Genislik, Yukseklik), TEXT("Gorevler"), true);

	float Satir = Ust + Ic;
	Yaz(Ust1, X + Ic, Satir, Altin, Kucuk, YaziOlcek, false);
	Satir += YaziSatiri + 6.f * Olcek;
	for (const FString& S : BaslikSatirlari)
	{
		Yaz(S, X + Ic, Satir, FLinearColor::White, Kucuk, BaslikOlcek, false);
		Satir += BaslikSatiri;
	}
	Satir += 4.f * Olcek;
	for (const FString& S : AciklamaSatirlari)
	{
		Yaz(S, X + Ic, Satir, FLinearColor(0.85f, 0.85f, 0.85f), Kucuk, YaziOlcek, false);
		Satir += YaziSatiri;
	}
	if (!Alt.IsEmpty())
	{
		Satir += 8.f * Olcek;
		Yaz(Alt, X + Ic, Satir, Altin, Kucuk, YaziOlcek, false);
		Satir += YaziSatiri;
	}
	Yaz(TEXT("J: bütün görevler"), X + Ic, Satir, FLinearColor(1.f, 1.f, 1.f, 0.5f), Kucuk, YaziOlcek * 0.9f, false);

	// Görev bitince ortada mesaj (6 sn, sonra 1 sn'de söner)
	const double Yas = Gorevler->BildirimYasi();
	if (Yas < 7.0 && !Gorevler->Bildirim().IsEmpty())
	{
		const float Saydamlik = Yas < 6.0 ? 1.f : static_cast<float>(7.0 - Yas);
		const float UstOlcek = 1.4f * Olcek;
		const float MesajOlcek = 1.8f * Olcek;
		const float MesajSatiri = SatirYuksekligi(Kucuk, MesajOlcek);
		// Ortada, sağ üstteki görev kutusuna değmeyecek genişlikte
		const float MesajGenisligi = FMath::Min(G * 0.56f, G - 2.f * (Genislik + 2.f * Kenar));
		const float MesajX = (G - MesajGenisligi) * 0.5f;
		const TArray<FString> Mesaj = Sar(Gorevler->Bildirim().ToString(), Kucuk, MesajOlcek, MesajGenisligi - 2.f * Ic);
		const float MesajY = Y * 0.16f;
		const float UstSatir = SatirYuksekligi(Kucuk, UstOlcek) + 8.f * Olcek;
		Kutu(MesajX, MesajY - Ic, MesajGenisligi, UstSatir + Mesaj.Num() * MesajSatiri + 2.f * Ic, FLinearColor(0.f, 0.f, 0.f, 0.5f * Saydamlik));
		Yaz(Gorevler->BildirimBasligi().ToString(), G * 0.5f, MesajY, Altin.CopyWithNewOpacity(Saydamlik), Kucuk, UstOlcek, true);
		float MY = MesajY + UstSatir;
		for (const FString& S : Mesaj)
		{
			Yaz(S, G * 0.5f, MY, FLinearColor(1.f, 1.f, 1.f, Saydamlik), Kucuk, MesajOlcek, true);
			MY += MesajSatiri;
		}
	}

	if (Gorevler->ListeAcik())
	{
		GorevListesi(Olcek);
	}
}

void ANewrozHUD::HedefIsareti(const FVector& Yer, const FString& Ad, float Olcek)
{
	if (!PlayerOwner) return;
	FVector Goz;
	FRotator Bakis;
	PlayerOwner->GetPlayerViewPoint(Goz, Bakis);

	// İşaret hedefin biraz üstünde; Kawa'nın göz hizasına yakın tutulur ki yokuşta yere gömülmesin
	const FVector Nokta(Yer.X, Yer.Y, FMath::Max(Yer.Z, Goz.Z - 300.f) + 300.f);
	const FVector Yon = Nokta - Goz;
	const bool bOnde = FVector::DotProduct(Bakis.Vector(), Yon) > 0.f;

	const float G = Canvas->ClipX;
	const float Y = Canvas->ClipY;
	const float Kenar = 40.f * Olcek;
	FVector2D Ekran;
	if (bOnde)
	{
		const FVector P = Canvas->Project(Nokta);
		Ekran = FVector2D(P.X, P.Y);
	}
	else
	{
		// Arkadaysa ekranın alt kenarında, hedefin yanında olduğu tarafa
		const float Sag = FVector::DotProduct(FRotationMatrix(Bakis).GetUnitAxis(EAxis::Y), Yon);
		Ekran = FVector2D(Sag >= 0.f ? G - Kenar : Kenar, Y * 0.7f);
	}
	Ekran.X = FMath::Clamp(Ekran.X, Kenar, G - Kenar);
	Ekran.Y = FMath::Clamp(Ekran.Y, Kenar + 60.f * Olcek, Y - Kenar - 40.f * Olcek);

	const float Boy = 16.f * Olcek;
	FCanvasTileItem Elmas(Ekran - FVector2D(Boy * 0.5f), FVector2D(Boy), FLinearColor(1.f, 0.78f, 0.3f, 0.9f));
	Elmas.Rotation = FRotator(0.f, 45.f, 0.f);
	Elmas.PivotPoint = FVector2D(0.5f, 0.5f);
	Elmas.BlendMode = SE_BLEND_Translucent;
	Canvas->DrawItem(Elmas);

	// Yazı ekrandan taşmasın: ortası kenara yaklaşınca içeri kaydır
	const APawn* Kawa = GetOwningPawn();
	const float Metre = Kawa ? FVector::Dist2D(Kawa->GetActorLocation(), Yer) / 100.f : 0.f;
	const FString Yazi = FString::Printf(TEXT("%s · %.0f m"), *Ad, Metre);
	UFont* Kucuk = GEngine->GetSmallFont();
	const float YaziOlcek = 1.3f * Olcek;
	float YW = 0.f, YH = 0.f;
	Canvas->TextSize(Kucuk, Yazi, YW, YH, YaziOlcek, YaziOlcek);
	const float YaziX = FMath::Clamp(Ekran.X, 10.f + YW * 0.5f, G - 10.f - YW * 0.5f);
	Yaz(Yazi, YaziX, Ekran.Y + Boy, FLinearColor(1.f, 0.9f, 0.6f, 0.95f), Kucuk, YaziOlcek, true);
}

void ANewrozHUD::GorevListesi(float Olcek)
{
	const UGorevYoneticisi* Gorevler = GetGameInstance()->GetSubsystem<UGorevYoneticisi>();
	const float G = Canvas->ClipX;
	const float Y = Canvas->ClipY;
	UFont* Kucuk = GEngine->GetSmallFont();
	const FLinearColor Altin(1.f, 0.78f, 0.3f);

	const float Genislik = 760.f * Olcek;
	const float SatirOlcek = 1.45f * Olcek;
	const float Satir = SatirYuksekligi(Kucuk, SatirOlcek) + 10.f * Olcek;
	const float Yukseklik = 130.f * Olcek + Gorevler->Sayi() * Satir;
	const float X = (G - Genislik) * 0.5f;
	const float Ust = (Y - Yukseklik) * 0.5f;
	Kutu(X, Ust, Genislik, Yukseklik, FLinearColor(0.f, 0.f, 0.f, 0.75f));
	Kutu(X, Ust, Genislik, 4.f * Olcek, Altin);
	Yaz(TEXT("GÖREVLER"), G * 0.5f, Ust + 20.f * Olcek, Altin, Kucuk, 1.8f * Olcek, true);

	float SY = Ust + 70.f * Olcek;
	for (int32 i = 0; i < Gorevler->Sayi(); ++i)
	{
		const FGorevSatiri* S = Gorevler->Satir(i);
		if (!S) continue;
		const bool bBitti = i < Gorevler->Sira();
		const bool bSirada = i == Gorevler->Sira();
		const FLinearColor Renk = bBitti ? FLinearColor(0.55f, 0.75f, 0.5f) : bSirada ? Altin : FLinearColor(1.f, 1.f, 1.f, 0.55f);
		Yaz(FString::Printf(TEXT("%d."), i + 1), X + 24.f * Olcek, SY, Renk, Kucuk, SatirOlcek, false);
		Yaz(S->Baslik.ToString(), X + 60.f * Olcek, SY, Renk, Kucuk, SatirOlcek, false);
		if (bBitti) Yaz(TEXT("bitti"), X + Genislik - 70.f * Olcek, SY, Renk, Kucuk, SatirOlcek, false);
		SY += Satir;
	}
	Yaz(TEXT("J: kapat"), G * 0.5f, Ust + Yukseklik - 40.f * Olcek, FLinearColor(1.f, 1.f, 1.f, 0.6f), Kucuk, 1.3f * Olcek, true);
}

void ANewrozHUD::NotifyHitBoxClick(FName BoxName)
{
	Super::NotifyHitBoxClick(BoxName);
	// Arayüz gizliyken (açılış filmi) eski düğme alanları duruyor; görünmeyen düğme çalışmasın
	if (!bShowHUD) return;
	if (BoxName == TEXT("Gorevler"))
	{
		if (UGorevYoneticisi* Gorevler = GetGameInstance() ? GetGameInstance()->GetSubsystem<UGorevYoneticisi>() : nullptr)
		{
			Gorevler->ListeyiAcKapat();
		}
		return;
	}
	if (BoxName == TEXT("EtkilesimDugmesi"))
	{
		if (AKawaCharacter* Kawa = Cast<AKawaCharacter>(GetOwningPawn()))
		{
			Kawa->Etkiles();
		}
		return;
	}

	UHizliSeyahat* Seyahat = GetWorld()->GetSubsystem<UHizliSeyahat>();
	if (!Seyahat) return;

	const FString Ad = BoxName.ToString();
	if (Ad == TEXT("HaritaDugmesi") || Ad == TEXT("HaritaKapat"))
	{
		Seyahat->HaritaAcKapat();
	}
	else if (Ad.StartsWith(TEXT("Durak_")))
	{
		Seyahat->Git(FCString::Atoi(*Ad.RightChop(6)));
	}
}

void ANewrozHUD::SeyahatBildirimi(const UHizliSeyahat& Seyahat, float YOrani, float Olcek)
{
	if (Seyahat.BildirimAlfa() <= 0.f) return;
	Yaz(Seyahat.Bildirim().ToString(), Canvas->ClipX * 0.5f, Canvas->ClipY * YOrani, FLinearColor(1.f, 0.82f, 0.3f, Seyahat.BildirimAlfa()), GEngine->GetSmallFont(), 1.7f * Olcek, true);
}

void ANewrozHUD::Alan(const FVector2D& Yer, const FVector2D& Boyut, FName Ad)
{
	Tiklanabilir.Emplace(FBox2D(Yer, Yer + Boyut), Ad);
	// Fare Tikla() ile, dokunma HUD tıklama kutusuyla gelir (fare için tıklama olayları kapalı)
	AddHitBox(Yer, Boyut, Ad, true);
}

bool ANewrozHUD::Tikla(const FVector2D& Konum)
{
	for (const TPair<FBox2D, FName>& A : Tiklanabilir)
	{
		if (A.Key.IsInside(Konum))
		{
			NotifyHitBoxClick(A.Value);
			return true;
		}
	}
	return false;
}

void ANewrozHUD::HaritayiCiz(UHizliSeyahat& Seyahat, float Olcek)
{
	const float G = Canvas->ClipX;
	const float Y = Canvas->ClipY;
	UFont* Yazi = GEngine->GetSmallFont();

	// Arka plan
	FCanvasTileItem Perde(FVector2D::ZeroVector, FVector2D(G, Y), FLinearColor(0.02f, 0.015f, 0.01f, 0.82f));
	Perde.BlendMode = SE_BLEND_Translucent;
	Canvas->DrawItem(Perde);

	// Harita kutusu: solda kare. Web sürümündeki gibi x doğuya, z güneye: Dağ Kapı yukarıda (kuzey),
	// Mardin Kapı aşağıda, Urfa Kapı solda, Yeni Kapı sağda.
	const float Kenar = FMath::Min(Y * 0.8f, G * 0.52f);
	const FVector2D Sol(G * 0.06f, (Y - Kenar) * 0.5f);

	FBox2D Sinir(ForceInit);
	for (const FVector2D& P : Seyahat.SurCizgisi()) Sinir += P;
	const FVector2D Orta = Sinir.GetCenter();
	const float Yaricap = FMath::Max(Sinir.GetExtent().X, Sinir.GetExtent().Y) * 1.25f;
	auto Ekrana = [&](const FVector2D& P)
	{
		return Sol + (FVector2D(0.5f) + (P - Orta) / (2.f * Yaricap)) * Kenar;
	};
	auto Icinde = [&](const FVector2D& P) { return FMath::Abs(P.X - Orta.X) < Yaricap && FMath::Abs(P.Y - Orta.Y) < Yaricap; };

	Kutu(Sol.X, Sol.Y, Kenar, Kenar, FLinearColor(0.32f, 0.26f, 0.18f, 0.55f));

	auto Cokgen = [&](const TArray<FVector2D>& Noktalar, const FLinearColor& Renk, float Kalinlik, bool bKapali)
	{
		const int32 Son = bKapali ? Noktalar.Num() : Noktalar.Num() - 1;
		for (int32 i = 0; i < Son; ++i)
		{
			const FVector2D& A = Noktalar[i];
			const FVector2D& B = Noktalar[(i + 1) % Noktalar.Num()];
			if (!Icinde(A) || !Icinde(B)) continue;
			FCanvasLineItem Cizgi(Ekrana(A), Ekrana(B));
			Cizgi.LineThickness = Kalinlik;
			Cizgi.SetColor(Renk);
			Canvas->DrawItem(Cizgi);
		}
	};
	Cokgen(Seyahat.DicleCizgisi(), FLinearColor(0.2f, 0.5f, 0.75f), 5.f * Olcek, false);
	Cokgen(Seyahat.SurCizgisi(), FLinearColor(0.08f, 0.07f, 0.06f), 6.f * Olcek, true);
	Cokgen(Seyahat.IckaleCizgisi(), FLinearColor(0.12f, 0.1f, 0.08f), 3.f * Olcek, true);

	// Gezilmemiş yerler karanlık; kapılar gidilecek yer olarak üstte görünür kalır
	if (const UHaritaKesfi* Kesif = GetWorld()->GetSubsystem<UHaritaKesfi>())
	{
		const FBox2D Cerceve(Sol, Sol + FVector2D(Kenar));
		for (int32 Z = 0; Z < UHaritaKesfi::KenarSayisi; ++Z)
		{
			for (int32 X = 0; X < UHaritaKesfi::KenarSayisi; ++X)
			{
				if (Kesif->Acik(X, Z)) continue;
				// Yan yana karanlık hücreler tek şerit çizilir
				const int32 Bas = X;
				while (X + 1 < UHaritaKesfi::KenarSayisi && !Kesif->Acik(X + 1, Z)) ++X;
				FVector2D Ust = FVector2D::Max(Ekrana(UHaritaKesfi::Kose(Bas, Z)), Cerceve.Min);
				FVector2D Alt = FVector2D::Min(Ekrana(UHaritaKesfi::Kose(X + 1, Z + 1)), Cerceve.Max);
				// Şeritlerin arasında açık ya da çift koyu çizgi kalmasın diye tam piksele oturur
				Ust = FVector2D(FMath::RoundToDouble(Ust.X), FMath::RoundToDouble(Ust.Y));
				Alt = FVector2D(FMath::RoundToDouble(Alt.X), FMath::RoundToDouble(Alt.Y));
				if (Alt.X > Ust.X && Alt.Y > Ust.Y) Kutu(Ust.X, Ust.Y, Alt.X - Ust.X, Alt.Y - Ust.Y, FLinearColor(0.01f, 0.008f, 0.006f, 0.82f));
			}
		}
	}

	// Kapılar
	const TArray<FSeyahatDuragi>& Duraklar = Seyahat.Duraklar();
	for (int32 i = 0; i < Duraklar.Num(); ++i)
	{
		const FSeyahatDuragi& D = Duraklar[i];
		const FVector2D P = Ekrana(D.Konum);
		const bool bSecili = i == Seyahat.Secili();
		const float R = (bSecili ? 15.f : 11.f) * Olcek;
		if (bSecili)
		{
			FCanvasNGonItem Halka(P, FVector2D(R + 5.f * Olcek), 24, FLinearColor::White);
			Canvas->DrawItem(Halka);
		}
		FCanvasNGonItem Nokta(P, FVector2D(R), 24, D.bAcik ? FLinearColor(1.f, 0.62f, 0.15f) : FLinearColor(0.35f, 0.35f, 0.35f));
		Canvas->DrawItem(Nokta);
		Yaz(D.Ad.ToString(), P.X, P.Y + R + 4.f * Olcek, D.bAcik ? FLinearColor::White : FLinearColor(0.6f, 0.6f, 0.6f), Yazi, 1.25f * Olcek, true);
		Alan(P - FVector2D(R + 6.f * Olcek), FVector2D(2.f * (R + 6.f * Olcek)), FName(*FString::Printf(TEXT("Durak_%d"), i)));
	}

	// Kawa: baktığı yöne ok
	if (const APawn* Kawa = GetOwningPawn())
	{
		const FVector Yer = Kawa->GetActorLocation() / 100.f;
		const FVector2D P = Ekrana(FVector2D(Yer.X, Yer.Y));
		const float Aci = FMath::DegreesToRadians(Kawa->GetActorRotation().Yaw);
		const FVector2D Ileri(FMath::Cos(Aci), FMath::Sin(Aci));   // Unreal X → ekran sağ, Y → ekran aşağı
		const FVector2D Yan(-Ileri.Y, Ileri.X);
		const float B = 14.f * Olcek;
		FCanvasTriangleItem Ok(P + Ileri * B, P - Ileri * B * 0.6f + Yan * B * 0.7f, P - Ileri * B * 0.6f - Yan * B * 0.7f, GWhiteTexture);
		Ok.SetColor(FLinearColor(0.95f, 0.2f, 0.1f));
		Canvas->DrawItem(Ok);
	}

	// Sağda liste
	const float X = Sol.X + Kenar + 50.f * Olcek;
	float Satir = Sol.Y;
	Yaz(TEXT("Hızlı seyahat"), X, Satir, FLinearColor(1.f, 0.82f, 0.3f), Yazi, 2.2f * Olcek, false);
	Satir += 60.f * Olcek;
	Yaz(TEXT("Harita gezdikçe, kapılar yanına gidince açılır."), X, Satir, FLinearColor(1.f, 1.f, 1.f, 0.7f), Yazi, 1.3f * Olcek, false);
	Satir += 50.f * Olcek;
	const float SatirBoyu = 52.f * Olcek;
	for (int32 i = 0; i < Duraklar.Num(); ++i)
	{
		const FSeyahatDuragi& D = Duraklar[i];
		const bool bSecili = i == Seyahat.Secili();
		if (bSecili)
		{
			FCanvasTileItem Isik(FVector2D(X - 14.f * Olcek, Satir - 6.f * Olcek), FVector2D(G - X - 40.f * Olcek, SatirBoyu - 6.f * Olcek), FLinearColor(1.f, 0.62f, 0.15f, 0.22f));
			Isik.BlendMode = SE_BLEND_Translucent;
			Canvas->DrawItem(Isik);
		}
		const FLinearColor Renk = D.bAcik ? (bSecili ? FLinearColor(1.f, 0.82f, 0.3f) : FLinearColor::White) : FLinearColor(0.55f, 0.55f, 0.55f);
		Yaz(FString::Printf(TEXT("%s  %s"), bSecili ? TEXT("›") : TEXT(" "), *D.Ad.ToString()), X, Satir, Renk, Yazi, 1.6f * Olcek, false);
		Yaz(D.bAcik ? TEXT("açık") : TEXT("kilitli"), G - 118.f * Olcek, Satir + 4.f * Olcek, Renk, Yazi, 1.3f * Olcek, false);
		Alan(FVector2D(X - 14.f * Olcek, Satir - 6.f * Olcek), FVector2D(G - X - 40.f * Olcek, SatirBoyu - 6.f * Olcek),
			FName(*FString::Printf(TEXT("Durak_%d"), i)));
		Satir += SatirBoyu;
	}
	Satir += 20.f * Olcek;
#if PLATFORM_ANDROID || PLATFORM_IOS
	const TCHAR* Ipucu = TEXT("Gitmek için bir kapıya dokun");
#else
	const TCHAR* Ipucu = TEXT("W/S seç · E git · M kapat · tıkla: git");
#endif
	Yaz(Ipucu, X, Satir, FLinearColor(1.f, 1.f, 1.f, 0.7f), Yazi, 1.3f * Olcek, false);
	const FVector2D KapatBoyut(140.f * Olcek, 50.f * Olcek);
	const FVector2D KapatYer(X, Satir + 50.f * Olcek);
	FCanvasTileItem Kapat(KapatYer, KapatBoyut, FLinearColor(0.f, 0.f, 0.f, 0.5f));
	Kapat.BlendMode = SE_BLEND_Translucent;
	Canvas->DrawItem(Kapat);
	Yaz(TEXT("Kapat"), KapatYer.X + KapatBoyut.X * 0.5f, KapatYer.Y + 10.f * Olcek, FLinearColor::White, Yazi, 1.5f * Olcek, true);
	Alan(KapatYer, KapatBoyut, TEXT("HaritaKapat"));
}

void ANewrozHUD::FotoPaneli(float Olcek)
{
	const float G = Canvas->ClipX;
	const float Y = Canvas->ClipY;
	UFont* Kucuk = GEngine->GetSmallFont();
	const FLinearColor Kehribar(1.f, 0.7f, 0.3f);
	const FLinearColor Soluk(1.f, 1.f, 1.f, 0.85f);

	// Çekim karesinde hiçbir şey çizilmez; yoksa panel ve yazılar da fotoğrafa girer
	if (Foto->Cekiliyor()) return;

	// Çekimden hemen sonra kısa bir beyaz parlama
	if (Foto->Flas() > 0.f)
	{
		Kutu(0.f, 0.f, G, Y, FLinearColor(1.f, 1.f, 1.f, 0.6f * Foto->Flas()));
	}

	if (Foto->PanelGorunur())
	{
		auto AcikKapali = [](bool b) { return b ? TEXT("Açık") : TEXT("Kapalı"); };
		const FString Odak = Foto->OdakAcik()
			? FString::Printf(TEXT("Açık · %.1f m"), Foto->OdakUzakligi() / 100.f).Replace(TEXT("."), TEXT(","))
			: FString(TEXT("Kapalı"));
		const FString Pozlama = FString::Printf(TEXT("%+.2f"), Foto->Pozlama()).Replace(TEXT("."), TEXT(","));

		// Ayar, değer, tuş
		const TArray<TTuple<FString, FString, FString>> Satirlar = {
			{ TEXT("Görüş açısı"), FString::Printf(TEXT("%d°"), FMath::RoundToInt(Foto->GorusAcisi())), TEXT("Tekerlek") },
			{ TEXT("Pozlama"), Pozlama, TEXT("1 / 2") },
			{ TEXT("Yatırma"), FString::Printf(TEXT("%d°"), FMath::RoundToInt(Foto->Yatirma())), TEXT("Z / C") },
			{ TEXT("Filtre"), AFotografModu::FiltreAdi(Foto->Filtre()).ToString(), TEXT("F") },
			{ TEXT("Alan derinliği"), Odak, TEXT("O") },
			{ TEXT("Vinyet"), AcikKapali(Foto->VinyetAcik()), TEXT("V") },
			{ TEXT("Kawa"), Foto->KawaGizli() ? TEXT("Gizli") : TEXT("Görünür"), TEXT("K") },
			{ TEXT("Zaman"), Foto->ZamanAkiyor() ? TEXT("Akıyor") : TEXT("Durdu"), TEXT("T") },
		};

		const float Satir = 30.f * Olcek;
		const float Gen = 430.f * Olcek;
		const float X = G - Gen - 24.f * Olcek;
		float Ust = 24.f * Olcek;
		Kutu(X, Ust, Gen, Satir * (Satirlar.Num() + 4.6f), FLinearColor(0.f, 0.f, 0.f, 0.55f));

		const float Ic = X + 18.f * Olcek;
		Ust += 12.f * Olcek;
		Yaz(TEXT("FOTOĞRAF MODU"), Ic, Ust, Kehribar, Kucuk, 1.6f * Olcek, false);
		Ust += Satir * 1.4f;
		for (const TTuple<FString, FString, FString>& S : Satirlar)
		{
			Yaz(S.Get<0>(), Ic, Ust, Soluk, Kucuk, 1.25f * Olcek, false);
			Yaz(S.Get<1>(), Ic + 190.f * Olcek, Ust, FLinearColor::White, Kucuk, 1.25f * Olcek, false);
			Yaz(S.Get<2>(), Ic + 330.f * Olcek, Ust, Kehribar, Kucuk, 1.25f * Olcek, false);
			Ust += Satir;
		}
		Ust += Satir * 0.3f;
		Yaz(TEXT("WASD + fare: gez · E/Q: yukarı/aşağı · Shift: hızlı"), Ic, Ust, Soluk, Kucuk, 1.05f * Olcek, false);
		Ust += Satir * 0.8f;
		Yaz(TEXT("R: sıfırla · H: paneli gizle"), Ic, Ust, Soluk, Kucuk, 1.05f * Olcek, false);

		Yaz(TEXT("Boşluk: fotoğraf çek   ·   P / Esc: çık"), G * 0.5f, Y - 60.f * Olcek, FLinearColor::White, Kucuk, 1.6f * Olcek, true);
	}

	// Kayıt bildirimi (panel gizliyken de görünür; çekime girmez)
	if (!Foto->Mesaj().IsEmpty() && Foto->MesajYasi() < 5.f)
	{
		const float Saydam = FMath::Clamp(5.f - Foto->MesajYasi(), 0.f, 1.f);
		Yaz(Foto->Mesaj().ToString(), G * 0.5f, 28.f * Olcek, FLinearColor(1.f, 0.85f, 0.4f, Saydam), Kucuk, 1.3f * Olcek, true);
	}
}

