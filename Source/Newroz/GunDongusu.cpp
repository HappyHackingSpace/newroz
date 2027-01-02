#include "GunDongusu.h"

#include "Components/DirectionalLightComponent.h"
#include "Components/SkyLightComponent.h"
#include "Dom/JsonObject.h"
#include "Engine/DirectionalLight.h"
#include "Engine/PostProcessVolume.h"
#include "Engine/SkyLight.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "HAL/IConsoleManager.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "SokakFeneri.h"

DEFINE_LOG_CATEGORY_STATIC(LogGunDongusu, Log, All);

namespace
{
	/** -1: ayardaki değer. Oyunda newroz.GunUzunlugu ile değiştirilir. */
	TAutoConsoleVariable<float> CVarGunUzunlugu(TEXT("newroz.GunUzunlugu"), -1.f,
		TEXT("Bir oyun gününün gerçek dakika cinsinden uzunluğu (0: saat durur, -1: DefaultGame.ini'deki değer)"));

	/** Son savaş gece başlarsa gün bu saate doğar. */
	constexpr float SabahSaati = 8.f;

	/** Veri klasöründeki bir JSON dosyasını okur. */
	TSharedPtr<FJsonObject> JsonOku(const TCHAR* Dosya)
	{
		FString Metin;
		TSharedPtr<FJsonObject> Kok;
		if (FFileHelper::LoadFileToString(Metin, *(FPaths::ProjectDir() / TEXT("Veri") / Dosya)))
		{
			FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Metin), Kok);
		}
		return Kok;
	}

	/** Web sürümünün koordinatından Unreal'a (haritayi_kur.py ile aynı): X = x, Y = z, metre → cm. */
	FVector Konum(const TSharedPtr<FJsonObject>& P)
	{
		return P.IsValid() ? FVector(P->GetNumberField(TEXT("x")) * 100.0, P->GetNumberField(TEXT("z")) * 100.0, 0.0) : FVector::ZeroVector;
	}
}

bool UGunDongusu::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

TStatId UGunDongusu::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UGunDongusu, STATGROUP_Tickables);
}

void UGunDongusu::OnWorldBeginPlay(UWorld& Dunya)
{
	Super::OnWorldBeginPlay(Dunya);
	IsiklariBul(Dunya);
	if (!Gunes.IsValid())
	{
		UE_LOG(LogGunDongusu, Log, TEXT("Haritada güneş yok, gece–gündüz döngüsü kapalı"));
		return;
	}
	FenerleriKoy(Dunya);
	SaatDegeri = FMath::Fmod(BaslangicSaati + 24.f, 24.f);
	bHazir = true;
	Uygula();
}

void UGunDongusu::IsiklariBul(UWorld& Dunya)
{
	// Güneş: atmosferin güneşi olan ilk yönlü ışık (haritada "Gunes")
	for (TActorIterator<ADirectionalLight> It(&Dunya); It; ++It)
	{
		UDirectionalLightComponent* Isik = Cast<UDirectionalLightComponent>(It->GetLightComponent());
		if (Isik && Isik->IsUsedAsAtmosphereSunLight() && Isik->GetAtmosphereSunLightIndex() == 0)
		{
			Gunes = Isik;
			break;
		}
	}
	if (!Gunes.IsValid()) return;

	// Haritada güneş sabit (Stationary) konmuş olabilir; dönebilmesi için hareketli olmalı
	Gunes->SetMobility(EComponentMobility::Movable);
	// Alacakaranlıkta güneş ve ay birlikte görünür; ileri gölgelendirmede güneş öncelikli olsun
	Gunes->SetForwardShadingPriority(1);
	GunesSiddeti = Gunes->Intensity;

	if (TActorIterator<ASkyLight> It(&Dunya); It)
	{
		GokIsigi = *It;
		GokIsigiSiddeti = It->GetLightComponent()->Intensity;
		// Telefonun çiziminde yansıyan ışık (Lumen) yok; gölgede kalan bazalt simsiyah çıkmasın (#171)
		if (Dunya.GetFeatureLevel() <= ERHIFeatureLevel::ES3_1) GokIsigiSiddeti *= 3.f;
	}
#if PLATFORM_ANDROID || PLATFORM_IOS
	// Telefonda gökyüzü sürekli yakalanmasın; Tick'te birkaç saniyede bir yenilenir
	if (GokIsigi.IsValid()) GokIsigi->GetLightComponent()->SetRealTimeCapture(false);
#endif

	// Ay: atmosferin ikinci ışığı, gece güneşin karşısından soluk mavi
	FActorSpawnParameters P;
	P.ObjectFlags |= RF_Transient;
	if (ADirectionalLight* AyIsigi = Dunya.SpawnActor<ADirectionalLight>(P))
	{
		UDirectionalLightComponent* A = Cast<UDirectionalLightComponent>(AyIsigi->GetLightComponent());
		A->SetMobility(EComponentMobility::Movable);
		A->SetAtmosphereSunLight(true);
		A->SetAtmosphereSunLightIndex(1);
		A->SetForwardShadingPriority(0);
		// Alacakaranlıkta güneşle birlikte iki gölge düşmesin; ay ışığı zaten çok soluk
		A->SetCastShadows(false);
		A->SetLightColor(FLinearColor(0.55f, 0.65f, 1.f));
		A->SetIntensity(0.f);
		A->SetVisibility(false);
		Ay = A;
	}

	if (APostProcessVolume* Hacim = Dunya.SpawnActor<APostProcessVolume>(P))
	{
		Hacim->bUnbound = true;
		Hacim->Priority = -1.f;
		Hacim->Settings.bOverride_AutoExposureBias = true;
		Hacim->Settings.AutoExposureBias = 0.f;
		GecePozlamasi = Hacim;
	}
}

void UGunDongusu::FenerleriKoy(UWorld& Dunya)
{
	// Haritaya elle konmuş fener varsa onları kullan
	for (TActorIterator<ASokakFeneri> It(&Dunya); It; ++It)
	{
		Fenerler.Add(*It);
	}
	if (Fenerler.Num() > 0) return;

	TArray<FVector> Yerler;
	const TSharedPtr<FJsonObject> Harita = JsonOku(TEXT("harita.json"));
	const TSharedPtr<FJsonObject> Hikaye = JsonOku(TEXT("hikaye.json"));
	if (!Harita.IsValid() || !Hikaye.IsValid())
	{
		UE_LOG(LogGunDongusu, Warning, TEXT("Veri/harita.json ya da hikaye.json okunamadı, fener konmadı"));
		return;
	}

	// Kapılar: kapının 6 m içine, şehrin ortasına (Dört Yol) doğru; direk geçişin ortasında durmasın diye 4 m yana
	const TSharedPtr<FJsonObject>* HaritaYerleri = nullptr;
	const TSharedPtr<FJsonObject>* DortYol = nullptr;
	const FVector Orta = Harita->TryGetObjectField(TEXT("yerler"), HaritaYerleri) && (*HaritaYerleri)->TryGetObjectField(TEXT("dortYol"), DortYol)
		? Konum(*DortYol) : FVector::ZeroVector;
	auto KapiyaKoy = [&Yerler, &Orta](const FVector& Kapi)
	{
		const FVector Iceri = (Orta - Kapi).GetSafeNormal2D();
		Yerler.Add(Kapi + Iceri * 600.f + FVector(-Iceri.Y, Iceri.X, 0.f) * 400.f);
	};
	const TArray<TSharedPtr<FJsonValue>>* Kapilar = nullptr;
	if (Harita->TryGetArrayField(TEXT("kapilar"), Kapilar))
	{
		for (const TSharedPtr<FJsonValue>& K : *Kapilar)
		{
			const TSharedPtr<FJsonObject>* Kapi = nullptr;
			const TSharedPtr<FJsonObject>* Yer = nullptr;
			if (K->TryGetObject(Kapi) && (*Kapi)->TryGetObjectField(TEXT("konum"), Yer)) KapiyaKoy(Konum(*Yer));
		}
	}
	const TSharedPtr<FJsonObject>* IckaleKapisi = nullptr;
	if (Harita->TryGetObjectField(TEXT("ickaleKapisi"), IckaleKapisi)) KapiyaKoy(Konum(*IckaleKapisi));

	// Önemli yerler: turuncu direğin 2 m yanına. Kapıdaki fenerin birkaç metre yanına ikinci bir fener konmasın.
	const int32 KapiFeneri = Yerler.Num();
	const TArray<TSharedPtr<FJsonValue>>* Yerler2 = nullptr;
	if (Hikaye->TryGetArrayField(TEXT("yerler"), Yerler2))
	{
		for (const TSharedPtr<FJsonValue>& Y : *Yerler2)
		{
			const TSharedPtr<FJsonObject>* Yer = nullptr;
			const TSharedPtr<FJsonObject>* Pos = nullptr;
			if (!Y->TryGetObject(Yer) || !(*Yer)->TryGetObjectField(TEXT("pos"), Pos)) continue;
			// pos.y yerin yüksekliği (İçkale şehirden 6 m yukarıda, sur dışı bahçeler aşağıda)
			const FVector Aday = Konum(*Pos) + FVector(200.f, 0.f, (*Pos)->GetNumberField(TEXT("y")) * 100.0);
			bool bYakinda = false;
			for (int32 i = 0; i < KapiFeneri; ++i) bYakinda |= FVector::Dist2D(Yerler[i], Aday) < 1500.f;
			if (!bYakinda) Yerler.Add(Aday);
		}
	}

	// Sokak hizasında zemin ara: yer sur ya da burç altında kalıyorsa şehrin ortasına doğru 2 m'lik adımlarla kaydır
	auto ZeminBul = [&Dunya, &Orta](const FVector& Yer, FVector& Sonuc)
	{
		const FVector Yon = (Orta - Yer).GetSafeNormal2D();
		for (int32 Adim = 0; Adim <= 10; ++Adim)
		{
			const FVector Aday = Yer + Yon * (200.f * Adim);
			FHitResult Zemin;
			if (!Dunya.LineTraceSingleByChannel(Zemin, Aday + FVector(0.f, 0.f, 5000.f), Aday - FVector(0.f, 0.f, 5000.f), ECC_Pawn)) continue;
			// Çatı, sur ya da burç üstü ya da höyüğün dibi değil, beklenen yükseklikte düz sokak olsun.
			// Şehirden aşağıdaki yerlerde (bahçeler) arazi düzken zemin 0'da: ikisi arası da kabul.
			if (Zemin.ImpactPoint.Z < Yer.Z - 250.f || Zemin.ImpactPoint.Z > FMath::Max(0.0, Yer.Z) + 250.f || Zemin.ImpactNormal.Z < 0.8f) continue;
			Sonuc = Zemin.ImpactPoint;
			return true;
		}
		return false;
	};

	int32 Atlanan = 0;
	for (const FVector& Yer : Yerler)
	{
		FVector Zemin;
		if (!ZeminBul(Yer, Zemin))
		{
			UE_LOG(LogGunDongusu, Log, TEXT("Fener konmadı, sokak hizasında zemin yok: (%.0f, %.0f) m"), Yer.X / 100.f, Yer.Y / 100.f);
			++Atlanan;
			continue;
		}
		if (ASokakFeneri* F = Dunya.SpawnActorDeferred<ASokakFeneri>(ASokakFeneri::StaticClass(), FTransform(Zemin), nullptr, nullptr,
			ESpawnActorCollisionHandlingMethod::AlwaysSpawn))
		{
			F->bZemineOtur = false;
			F->FinishSpawning(FTransform(Zemin));
			Fenerler.Add(F);
		}
	}
	UE_LOG(LogGunDongusu, Log, TEXT("%d sokak feneri kondu (%d yerde sokak hizasında zemin bulunamadı)"), Fenerler.Num(), Atlanan);
}

void UGunDongusu::SaatiAyarla(float YeniSaat)
{
	SaatDegeri = FMath::Fmod(FMath::Fmod(YeniSaat, 24.f) + 24.f, 24.f);
	if (bHazir && !bGunesBirakildi) Uygula();
}

void UGunDongusu::GunesiBirak(bool bBirak)
{
	if (!bHazir || bBirak == bGunesBirakildi) return;
	if (bBirak && GeceDegeri > 0.f) SaatiAyarla(SabahSaati);
	bGunesBirakildi = bBirak;
	if (!bBirak) Uygula();
}

void UGunDongusu::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	if (!bHazir || !Gunes.IsValid() || bGunesBirakildi) return;

	// Dünyanın zamanıyla akar: oyun durunca (fotoğraf modu, menü) saat de durur
	const float Ayar = CVarGunUzunlugu.GetValueOnGameThread();
	const float Dakika = Ayar >= 0.f ? Ayar : GunUzunluguDakika;
	if (Dakika > 0.f)
	{
		SaatDegeri = FMath::Fmod(SaatDegeri + DeltaTime * 24.f / (Dakika * 60.f), 24.f);
	}
	Uygula();

#if PLATFORM_ANDROID || PLATFORM_IOS
	YakalamaSayaci += DeltaTime;
	if (YakalamaSayaci > 3.f && GokIsigi.IsValid())
	{
		YakalamaSayaci = 0.f;
		GokIsigi->GetLightComponent()->RecaptureSky();
	}
#endif
}

void UGunDongusu::Uygula()
{
	// 06:00 doğar, 12:00 en yüksekte, 18:00 batar; güneş saatte 15° batıya döner
	const float Aci = (SaatDegeri - 6.f) / 24.f * 2.f * UE_PI;
	const float Yukseklik = EnYuksekGunes * FMath::Sin(Aci);
	const float Yon = 135.f + (SaatDegeri - 10.f) * 15.f;

	// Güneş ufkun 4° üstünden 8° altına inerken gece başlar
	GeceDegeri = 1.f - FMath::SmoothStep(-8.f, 4.f, Yukseklik);

	if (UDirectionalLightComponent* G = Gunes.Get())
	{
		G->GetOwner()->SetActorRotation(FRotator(-Yukseklik, Yon, 0.f));
		G->SetIntensity(GunesSiddeti * (1.f - GeceDegeri));
		G->SetVisibility(GeceDegeri < 0.999f);
	}
	if (UDirectionalLightComponent* A = Ay.Get())
	{
		// Ay gece boyunca gökte, güneşin karşı yanında; şafakta da batmamış olsun ki
		// güneş doğana kadar ortalık zifiri karanlık kalmasın
		A->GetOwner()->SetActorRotation(FRotator(-35.f, Yon + 180.f, 0.f));
		A->SetIntensity(1.5f * GeceDegeri);
		A->SetVisibility(GeceDegeri > 0.001f);
	}
	if (ASkyLight* Gok = GokIsigi.Get())
	{
		// Gündüz göğün ışığı gölgeye inene kadar toprağa, taşa çarpar; yalnız göğün mavisiyle dolmaz. Gece ay ışığı soğuk kalır
		Gok->GetLightComponent()->SetLightColor(FMath::Lerp(FLinearColor(1.f, 0.86f, 0.7f), FLinearColor::White, GeceDegeri));
		// Güneş alçaldıkça gölge uzar; sokak akşam ve sabah da seçilsin
		const float Alcak = 1.f - FMath::SmoothStep(4.f, 30.f, Yukseklik);
		// Koyu bazalt ay ışığını yutuyor; gölgedeki duvar ve merdiven gece de seçilsin
		Gok->GetLightComponent()->SetIntensity(GokIsigiSiddeti * FMath::Lerp(1.15f + 0.6f * Alcak, 2.5f, GeceDegeri));
	}

	if (APostProcessVolume* Hacim = GecePozlamasi.Get())
	{
		Hacim->Settings.AutoExposureBias = -1.5f * GeceDegeri;
	}

	// Fenerler gün batarken yanar, şafakta söner
	const float FenerGucu = FMath::SmoothStep(0.25f, 0.75f, GeceDegeri);
	for (const TWeakObjectPtr<ASokakFeneri>& F : Fenerler)
	{
		if (F.IsValid()) F->SetGuc(FenerGucu);
	}
}

FText UGunDongusu::VaktinAdi() const
{
	const float S = SaatDegeri;
	if (S >= 5.f && S < 7.f) return NSLOCTEXT("Gun", "Safak", "Şafak");
	if (S >= 7.f && S < 11.f) return NSLOCTEXT("Gun", "Sabah", "Sabah");
	if (S >= 11.f && S < 15.f) return NSLOCTEXT("Gun", "Ogle", "Öğle");
	if (S >= 15.f && S < 17.5f) return NSLOCTEXT("Gun", "Ikindi", "İkindi");
	if (S >= 17.5f && S < 20.f) return NSLOCTEXT("Gun", "Aksam", "Akşam");
	return NSLOCTEXT("Gun", "Gece", "Gece");
}
