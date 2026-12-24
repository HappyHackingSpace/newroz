#include "NewrozHUD.h"

#include "Basarimlar.h"
#include "CanvasItem.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "EngineUtils.h"
#include "Etkilesimli.h"
#include "FotografModu.h"
#include "GorevHedefi.h"
#include "GorevYoneticisi.h"
#include "KawaCharacter.h"

void ANewrozHUD::Yaz(const FString& Metin, float X, float Y, const FLinearColor& Renk, UFont* Yazi, float Olcek, bool bOrtala)
{
	FCanvasTextItem Oge(FVector2D(X, Y), FText::FromString(Metin), Yazi, Renk);
	Oge.Scale = FVector2D(Olcek);
	Oge.bCentreX = bOrtala;
	Oge.EnableShadow(FLinearColor(0.f, 0.f, 0.f, 0.8f * Renk.A));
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

	// Tuşlar (sol üst)
	Yaz(TEXT("WASD yürü · Shift koş · Boşluk zıpla · Q yuvarlan · Sol tık çekiç · H halay · E etkileşim · J görevler"),
		20.f * Olcek, 16.f * Olcek, FLinearColor(1.f, 1.f, 1.f, 0.75f), Kucuk, 1.2f * Olcek, false);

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
	BasarimiCiz(Olcek);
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
	// Başarım listesi uzun: görev kutusu ve mesajıyla üst üste binmesin
	if (!Gorevler || Gorevler->Sayi() == 0 || Gorevler->BasarimListesiAcik()) return;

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
	Yaz(TEXT("J: görevler ve başarımlar"), X + Ic, Satir, FLinearColor(1.f, 1.f, 1.f, 0.5f), Kucuk, YaziOlcek * 0.9f, false);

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
#if PLATFORM_ANDROID || PLATFORM_IOS
	const TCHAR* Ipucu = TEXT("Dokun: başarımlar");
#else
	const TCHAR* Ipucu = TEXT("J: başarımlar");
#endif
	Yaz(Ipucu, G * 0.5f, Ust + Yukseklik - 40.f * Olcek, FLinearColor(1.f, 1.f, 1.f, 0.6f), Kucuk, 1.3f * Olcek, true);
	// Listenin kendisine dokununca da geçilir
	AddHitBox(FVector2D(X, Ust), FVector2D(Genislik, Yukseklik), TEXT("Gorevler"), true);
}

void ANewrozHUD::BasarimiCiz(float Olcek)
{
	UBasarimlar* Basarimlar = GetGameInstance() ? GetGameInstance()->GetSubsystem<UBasarimlar>() : nullptr;
	const UGorevYoneticisi* Gorevler = GetGameInstance() ? GetGameInstance()->GetSubsystem<UGorevYoneticisi>() : nullptr;
	// Liste açıkken bildirim bekler; dar ekranda üst üste binmesinler
	if (Gorevler && Gorevler->BasarimListesiAcik())
	{
		BasarimListesi(Olcek);
		return;
	}
	if (Gorevler && Gorevler->ListeAcik()) return;
	const FBasarim* B = Basarimlar ? Basarimlar->Bildirim() : nullptr;
	if (!B) return;

	// Belirir, durur, son saniyede söner
	const float Yas = Basarimlar->BildirimYasi();
	const float Saydamlik = FMath::Clamp(FMath::Min(Yas / 0.3f, UBasarimlar::BildirimBoyu - Yas), 0.f, 1.f);
	UFont* Kucuk = GEngine->GetSmallFont();
	const FLinearColor Altin(1.f, 0.78f, 0.3f, Saydamlik);

	// Sol üstte; ortadaki görev mesajına ve sağdaki görev kutusuna değmez. Üstünde tuşlar, saat (#155)
	// ve telefonda düğmeler (#152, #157) için yer kalır
	const float X = 20.f * Olcek;
	const float Ust = 140.f * Olcek;
	const float Ic = 14.f * Olcek;
	const float Genislik = 400.f * Olcek;
	const float AdOlcek = 1.6f * Olcek;
	const float YaziOlcek = 1.3f * Olcek;
	const float AdSatiri = SatirYuksekligi(Kucuk, AdOlcek);
	const float YaziSatiri = SatirYuksekligi(Kucuk, YaziOlcek);
	const TArray<FString> Aciklama = Sar(B->Aciklama.ToString(), Kucuk, YaziOlcek, Genislik - 2.f * Ic);
	const float Yukseklik = 2.f * Ic + YaziSatiri + AdSatiri + Aciklama.Num() * YaziSatiri;
	Kutu(X, Ust, Genislik, Yukseklik, FLinearColor(0.f, 0.f, 0.f, 0.55f * Saydamlik));
	Kutu(X, Ust, 4.f * Olcek, Yukseklik, Altin);

	float Satir = Ust + Ic;
	Yaz(FString::Printf(TEXT("BAŞARIM  ·  %d/%d"), Basarimlar->KazanilanSayisi(), Basarimlar->Hepsi().Num()), X + Ic, Satir, Altin, Kucuk, YaziOlcek, false);
	Satir += YaziSatiri;
	Yaz(B->Ad.ToString(), X + Ic, Satir, FLinearColor(1.f, 1.f, 1.f, Saydamlik), Kucuk, AdOlcek, false);
	Satir += AdSatiri;
	for (const FString& S : Aciklama)
	{
		Yaz(S, X + Ic, Satir, FLinearColor(0.85f, 0.85f, 0.85f, Saydamlik), Kucuk, YaziOlcek, false);
		Satir += YaziSatiri;
	}
	Basarimlar->BildirimCizildi(GetWorld()->GetDeltaSeconds());
}

void ANewrozHUD::BasarimListesi(float Olcek)
{
	const UBasarimlar* Basarimlar = GetGameInstance()->GetSubsystem<UBasarimlar>();
	if (!Basarimlar) return;
	const float G = Canvas->ClipX;
	const float Y = Canvas->ClipY;
	UFont* Kucuk = GEngine->GetSmallFont();
	const FLinearColor Altin(1.f, 0.78f, 0.3f);

	const float Genislik = 760.f * Olcek;
	const float AdOlcek = 1.45f * Olcek;
	const float YaziOlcek = 1.2f * Olcek;
	const float AdSatiri = SatirYuksekligi(Kucuk, AdOlcek);
	const float Satir = AdSatiri + SatirYuksekligi(Kucuk, YaziOlcek) + 14.f * Olcek;
	const float Yukseklik = 130.f * Olcek + Basarimlar->Hepsi().Num() * Satir;
	const float X = (G - Genislik) * 0.5f;
	const float Ust = (Y - Yukseklik) * 0.5f;
	Kutu(X, Ust, Genislik, Yukseklik, FLinearColor(0.f, 0.f, 0.f, 0.85f));
	Kutu(X, Ust, Genislik, 4.f * Olcek, Altin);
	Yaz(FString::Printf(TEXT("BAŞARIMLAR  %d/%d"), Basarimlar->KazanilanSayisi(), Basarimlar->Hepsi().Num()), G * 0.5f, Ust + 20.f * Olcek, Altin, Kucuk, 1.8f * Olcek, true);

	float SY = Ust + 70.f * Olcek;
	for (const FBasarim& B : Basarimlar->Hepsi())
	{
		const bool bKazanildi = Basarimlar->Kazanildi(B.Id);
		int32 Var = 0, Gereken = 0;
		Basarimlar->Ilerleme(B, Var, Gereken);
		const FLinearColor Renk = bKazanildi ? Altin : FLinearColor(1.f, 1.f, 1.f, 0.7f);
		const FString Durum = bKazanildi ? FString(TEXT("kazanıldı")) : FString::Printf(TEXT("%d/%d"), Var, Gereken);
		float W = 0.f, H = 0.f;
		Canvas->TextSize(Kucuk, Durum, W, H, AdOlcek, AdOlcek);
		Yaz(B.Ad.ToString(), X + 24.f * Olcek, SY, Renk, Kucuk, AdOlcek, false);
		Yaz(Durum, X + Genislik - 24.f * Olcek - W, SY, Renk, Kucuk, AdOlcek, false);
		Yaz(B.Aciklama.ToString(), X + 24.f * Olcek, SY + AdSatiri, FLinearColor(1.f, 1.f, 1.f, 0.55f), Kucuk, YaziOlcek, false);
		SY += Satir;
	}
#if PLATFORM_ANDROID || PLATFORM_IOS
	const TCHAR* Ipucu = TEXT("Dokun: kapat");
#else
	const TCHAR* Ipucu = TEXT("J: kapat");
#endif
	Yaz(Ipucu, G * 0.5f, Ust + Yukseklik - 40.f * Olcek, FLinearColor(1.f, 1.f, 1.f, 0.6f), Kucuk, 1.3f * Olcek, true);
	AddHitBox(FVector2D(X, Ust), FVector2D(Genislik, Yukseklik), TEXT("Gorevler"), true);
}

void ANewrozHUD::NotifyHitBoxClick(FName BoxName)
{
	Super::NotifyHitBoxClick(BoxName);
	if (BoxName == TEXT("Gorevler"))
	{
		if (UGorevYoneticisi* Gorevler = GetGameInstance() ? GetGameInstance()->GetSubsystem<UGorevYoneticisi>() : nullptr)
		{
			Gorevler->ListeyiAcKapat();
		}
	}
	else if (BoxName == TEXT("EtkilesimDugmesi"))
	{
		if (AKawaCharacter* Kawa = Cast<AKawaCharacter>(GetOwningPawn()))
		{
			Kawa->Etkiles();
		}
	}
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

