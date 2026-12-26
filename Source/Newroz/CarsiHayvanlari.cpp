#include "CarsiHayvanlari.h"

#include "Algo/Count.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Dom/JsonObject.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "EsekliSatici.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Materials/MaterialInterface.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

DEFINE_LOG_CATEGORY_STATIC(LogHayvan, Log, All);

namespace
{
	// Uzunluklar cm, süreler saniye
	constexpr int32 DamKedisi = 12;
	constexpr int32 SokakKedisi = 14;
	constexpr double KediArasi = 1100.0;
	constexpr double YolaUzaklik = 3500.0;
	constexpr double UrkmeUzakligi = 330.0;
	constexpr double FarkEtmeUzakligi = 900.0;
	constexpr double GuvenliUzaklik = 1000.0;
	constexpr double KacmaHizi = 560.0;
	constexpr double GezinmeHizi = 75.0;
	constexpr double SicramaSuresi = 0.55;
	constexpr double EnYuksekSicrama = 260.0;
	/** Bundan uzaktaki kediler kımıldamaz; o uzaklıkta fark edilmez. */
	constexpr double UykuUzakligi = 9000.0;
	/** Bundan uzakta kedi birkaç piksel kalır, hiç çizilmez. */
	constexpr double CizimUzakligi = 12000.0;

	constexpr double KareBoyu = 1000.0;

	const FCollisionObjectQueryParams Duragan(ECC_WorldStatic);

	/** Kedinin tüyü ve gözü; boş yol modelin kendi malzemesidir (turuncu tüy, yeşil göz). */
	struct FKediRengi { const TCHAR* Tuy; const TCHAR* Goz; };
#define KEDI_RENGI(Ad) TEXT("/Game/Hayvanlar/Kedi/Renkler/" Ad "." Ad)
	const FKediRengi Renkler[] = {
		{ nullptr, nullptr },
		{ KEDI_RENGI("MI_Kedi_Gri"), nullptr },
		{ KEDI_RENGI("MI_Kedi_Kara"), KEDI_RENGI("MI_Kedi_GozKehribar") },
		{ KEDI_RENGI("MI_Kedi_Sari"), nullptr },
		{ KEDI_RENGI("MI_Kedi_Gri"), KEDI_RENGI("MI_Kedi_GozKehribar") },
	};
#undef KEDI_RENGI

	FVector2D PlanNoktasi(const FJsonObject& Nesne)
	{
		return FVector2D(Nesne.GetNumberField(TEXT("x")), Nesne.GetNumberField(TEXT("z"))) * 100.0;
	}

	double AciFarki(double Aci, double Hedef)
	{
		return FMath::UnwindRadians(Hedef - Aci);
	}

	FIntPoint KareyeCevir(const FVector2D& Yer)
	{
		return FIntPoint(FMath::FloorToInt32(Yer.X / KareBoyu), FMath::FloorToInt32(Yer.Y / KareBoyu));
	}

	FVector2D Yone(double Aci)
	{
		return FVector2D(FMath::Cos(Aci), FMath::Sin(Aci));
	}
}

bool UCarsiHayvanlari::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

bool UCarsiHayvanlari::PlaniOku()
{
	FString Metin;
	TSharedPtr<FJsonObject> Plan;
	if (!FFileHelper::LoadFileToString(Metin, *(FPaths::ProjectDir() / TEXT("Veri/harita.json")))
		|| !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Metin), Plan) || !Plan.IsValid())
	{
		return false;
	}
	const TArray<TSharedPtr<FJsonValue>>* Liste = nullptr;
	if (!Plan->TryGetArrayField(TEXT("yollar"), Liste)) return false;
	for (const TSharedPtr<FJsonValue>& Deger : *Liste)
	{
		const TSharedPtr<FJsonObject>* Yol = nullptr;
		const TSharedPtr<FJsonObject>* Bas = nullptr;
		const TSharedPtr<FJsonObject>* Son = nullptr;
		double Genislik = 0;
		if (Deger->TryGetObject(Yol) && (*Yol)->TryGetObjectField(TEXT("from"), Bas) && (*Yol)->TryGetObjectField(TEXT("to"), Son)
			&& (*Yol)->TryGetNumberField(TEXT("width"), Genislik))
		{
			Yollar.Add({ PlanNoktasi(**Bas), PlanNoktasi(**Son), Genislik * 100.0 });
		}
	}
	const TSharedPtr<FJsonObject>* Yerler = nullptr;
	const TSharedPtr<FJsonObject>* Kavsak = nullptr;
	if (Plan->TryGetObjectField(TEXT("yerler"), Yerler) && (*Yerler)->TryGetObjectField(TEXT("dortYol"), Kavsak)) DortYol = PlanNoktasi(**Kavsak);
	return !Yollar.IsEmpty();
}

void UCarsiHayvanlari::OnWorldBeginPlay(UWorld& World)
{
	Super::OnWorldBeginPlay(World);
	const double Baslangic = FPlatformTime::Seconds();
	if (!PlaniOku())
	{
		UE_LOG(LogHayvan, Warning, TEXT("Veri/harita.json okunamadı ya da yol yok; çarşıda hayvan olmayacak"));
		return;
	}
	SusleriTopla();
	Tutan = World.SpawnActor<AActor>();
	USceneComponent* Kok = NewObject<USceneComponent>(Tutan);
	Tutan->SetRootComponent(Kok);
	Kok->RegisterComponent();
	const double Once = FPlatformTime::Seconds();
	KedileriKoy();
	const double Sonra = FPlatformTime::Seconds();
	SaticilariKoy();
	const int32 Damda = Algo::CountIf(Kediler, [](const FKedi& Kedi) { return Kedi.bDamda; });
	UE_LOG(LogHayvan, Log, TEXT("%d kedi (%d damda), %d eşekli satıcı; %d süs kutusu; hazırlık %.0f, kediler %.0f, satıcılar %.0f ms"), Kediler.Num(), Damda, Saticilar.Num(), Suslar.Num(),
		(Once - Baslangic) * 1000, (Sonra - Once) * 1000, (FPlatformTime::Seconds() - Sonra) * 1000);
}

bool UCarsiHayvanlari::Zemin(const FVector2D& Yer, double Ust, double Alt, FHitResult& Vurus) const
{
	if (!GetWorld()->LineTraceSingleByObjectType(Vurus, FVector(Yer, Ust), FVector(Yer, Alt), Duragan) || Vurus.bStartPenetrating) return false;
	if (const TArray<int32>* Kare = SusKareleri.Find(KareyeCevir(Yer)))
	{
		for (const int32 Sira : *Kare)
		{
			const FVector Yerel = Suslar[Sira].InverseTransformPosition(Vurus.ImpactPoint);
			const FVector Olcek = Suslar[Sira].GetScale3D();
			// Zeminin üstüne oturan, basılacak genişlikte levha
			if (FMath::Abs(Yerel.X) > 50 || FMath::Abs(Yerel.Y) > 50 || Olcek.X < 1 || Olcek.Y < 1 || Olcek.Z > 0.8) continue;
			const double Orta = Suslar[Sira].GetLocation().Z;
			const double UstYuz = Orta + Olcek.Z * 50, AltYuz = Orta - Olcek.Z * 50;
			if (UstYuz > Vurus.ImpactPoint.Z && UstYuz <= Ust && AltYuz < Vurus.ImpactPoint.Z + 15) Vurus.ImpactPoint.Z = UstYuz;
		}
	}
	return true;
}

void UCarsiHayvanlari::SusleriTopla()
{
	for (TActorIterator<AActor> It(GetWorld()); It; ++It)
	{
		TInlineComponentArray<UInstancedStaticMeshComponent*> Bilesenler(*It);
		for (const UInstancedStaticMeshComponent* Bilesen : Bilesenler)
		{
			const UStaticMesh* Sekil = Bilesen->GetStaticMesh();
			if (!Sekil || Sekil->GetPathName() != TEXT("/Engine/BasicShapes/Cube.Cube") || !Bilesen->IsVisible() || Bilesen->IsCollisionEnabled()) continue;
			for (int32 I = 0; I < Bilesen->GetInstanceCount(); ++I)
			{
				FTransform Kutu;
				Bilesen->GetInstanceTransform(I, Kutu, true);
				// Yan yatmış ya da kediye engel olmayacak kadar küçük olanlar sayılmaz
				if (Kutu.GetUnitAxis(EAxis::Z).Z < 0.99 || Kutu.GetScale3D().GetAbsMax() < 0.6 || Kutu.GetScale3D().GetAbsMin() < 0.01) continue;
				const int32 Sira = Suslar.Add(Kutu);
				const FBox Sinir = FBox(FVector(-50), FVector(50)).TransformBy(Kutu);
				const FIntPoint Ilk = KareyeCevir(FVector2D(Sinir.Min)), Son = KareyeCevir(FVector2D(Sinir.Max));
				for (int32 X = Ilk.X; X <= Son.X; ++X)
				{
					for (int32 Y = Ilk.Y; Y <= Son.Y; ++Y) SusKareleri.FindOrAdd(FIntPoint(X, Y)).Add(Sira);
				}
			}
		}
	}
}

bool UCarsiHayvanlari::SusunIcinde(const FVector& Nokta) const
{
	const TArray<int32>* Kare = SusKareleri.Find(KareyeCevir(FVector2D(Nokta)));
	return Kare && Kare->ContainsByPredicate([&](int32 Sira) { return Suslar[Sira].InverseTransformPosition(Nokta).GetAbsMax() < 50; });
}

void UCarsiHayvanlari::KedileriKoy()
{
	const auto Uygun = [&](const FVector& Yer)
	{
		return !Kediler.ContainsByPredicate([&](const FKedi& Kedi) { return FVector::Dist2D(Kedi.Yer, Yer) < KediArasi; });
	};
	const auto Duz = [&](const FVector& Yer)
	{
		for (int32 I = 0; I < 4; ++I)
		{
			FHitResult Kenar;
			if (!Zemin(FVector2D(Yer) + Yone(I * UE_DOUBLE_HALF_PI) * 28.0, Yer.Z + 40, Yer.Z - 40, Kenar) || FMath::Abs(Kenar.ImpactPoint.Z - Yer.Z) > 9
				|| SusunIcinde(Kenar.ImpactPoint + FVector(0, 0, 12))) return false;
		}
		return !SusunIcinde(Yer + FVector(0, 0, 12));
	};
	double ToplamYol = 0;
	for (const FYol& Yol : Yollar) ToplamYol += FVector2D::Distance(Yol.Bas, Yol.Son);

	int32 Dam = 0, Sokak = 0;
	for (int32 Deneme = 0; Deneme < 700 && (Dam < DamKedisi || Sokak < SokakKedisi); ++Deneme)
	{
		// Yolların boyuna göre eşit dağılan, yolun bir yanına düşen rastgele nokta
		double Boyunca = Rastgele.FRandRange(0.0, ToplamYol);
		const FYol* Yol = &Yollar.Last();
		for (const FYol& Aday : Yollar)
		{
			const double Boy = FVector2D::Distance(Aday.Bas, Aday.Son);
			if (Boyunca <= Boy) { Yol = &Aday; break; }
			Boyunca -= Boy;
		}
		const FVector2D Ileri = (Yol->Son - Yol->Bas).GetSafeNormal();
		const FVector2D Yana = FVector2D(-Ileri.Y, Ileri.X) * (Rastgele.FRand() < 0.5 ? -1.0 : 1.0);
		const FVector2D Yolda = Yol->Bas + Ileri * FMath::Clamp(Boyunca, 0.0, FVector2D::Distance(Yol->Bas, Yol->Son));
		const FVector2D Nokta = Yolda + Yana * (Yol->Genislik / 2 + Rastgele.FRandRange(60.0, YolaUzaklik));

		FHitResult Sokaktaki, Vurus;
		if (!Zemin(Yolda, 5000, -5000, Sokaktaki) || !Zemin(Nokta, Sokaktaki.ImpactPoint.Z + 1500, Sokaktaki.ImpactPoint.Z - 600, Vurus) || Vurus.ImpactNormal.Z < 0.96) continue;
		const FVector Yer = Vurus.ImpactPoint;
		const double Yukseklik = Yer.Z - Sokaktaki.ImpactPoint.Z;
		if (Yukseklik > 230 && Yukseklik < 900)
		{
			if (Dam >= DamKedisi) continue;
			// Sokaktan görünsün diye damın yola bakan kenarına kadar yürü; silmeye ya da saçağa inme
			FVector Kenar = Yer;
			for (int32 Adim = 0; Adim < 40; ++Adim)
			{
				FVector Sonraki;
				if (!Basabilir(Kenar, FVector2D(Kenar) - Yana * 25.0, Sonraki) || FMath::Abs(Sonraki.Z - Yer.Z) > 5 || !Duz(Sonraki)) break;
				Kenar = Sonraki;
			}
			if (!Duz(Kenar) || !Uygun(Kenar)) continue;
			double Yon = FMath::Atan2(Yana.X, -Yana.Y) + Rastgele.FRandRange(-0.4, 0.4);
			if (!SigdigiYon(Kenar, Yon)) continue;
			KediEkle(Kenar, Yon, true);
			++Dam;
		}
		else if (FMath::Abs(Yukseklik) < 200 && Sokak < SokakKedisi)
		{
			// En yakın duvarın dibi
			double EnYakin = 700;
			FHitResult Duvar;
			for (int32 I = 0; I < 12; ++I)
			{
				FHitResult Aday;
				const FVector Bas = Yer + FVector(0, 0, 30);
				if (GetWorld()->LineTraceSingleByObjectType(Aday, Bas, Bas + FVector(Yone(I * UE_DOUBLE_PI / 6), 0) * EnYakin, Duragan)
					&& !Aday.bStartPenetrating && FMath::Abs(Aday.ImpactNormal.Z) < 0.3)
				{
					EnYakin = Aday.Distance;
					Duvar = Aday;
				}
			}
			if (!Duvar.bBlockingHit) continue;
			const FVector2D Disa = FVector2D(Duvar.ImpactNormal).GetSafeNormal();
			FHitResult Dip;
			if (!Zemin(FVector2D(Duvar.ImpactPoint) + Disa * 34.0, Yer.Z + 60, Yer.Z - 60, Dip) || !Duz(Dip.ImpactPoint) || !Uygun(Dip.ImpactPoint)) continue;
			// Duvar boyunca uzanır
			double Yon = FMath::Atan2(Disa.X, -Disa.Y) + (Rastgele.FRand() < 0.5 ? UE_DOUBLE_PI : 0.0) + Rastgele.FRandRange(-0.25, 0.25);
			if (!SigdigiYon(Dip.ImpactPoint, Yon)) continue;
			KediEkle(Dip.ImpactPoint, Yon, false);
			++Sokak;
		}
	}
}

bool UCarsiHayvanlari::SigdigiYon(const FVector& Yer, double& Yon) const
{
	const FVector Orta = Yer + FVector(0, 0, 13);
	const auto Bos = [&](double Aci, double Uzaklik)
	{
		FHitResult Vurus;
		const FVector Uc = Orta + FVector(Yone(Aci) * Uzaklik, 0);
		return !GetWorld()->SweepSingleByObjectType(Vurus, Orta, Uc, FQuat::Identity, Duragan, FCollisionShape::MakeSphere(7.f))
			&& !SusunIcinde(Uc) && !SusunIcinde((Orta + Uc) / 2);
	};
	for (const double Sapma : { 0.0, 0.4, -0.4, 0.8, -0.8, 1.2, -1.2, UE_DOUBLE_PI })
	{
		if (Bos(Yon + Sapma, 32) && Bos(Yon + Sapma + UE_DOUBLE_PI, 40))
		{
			Yon += Sapma;
			return true;
		}
	}
	return false;
}

void UCarsiHayvanlari::KediEkle(const FVector& Yer, double Yon, bool bDamda)
{
	UHayvanGovdesi* Govde = NewObject<UHayvanGovdesi>(Tutan);
	if (!Govde->Kur(EHayvanTuru::Kedi))
	{
		UE_LOG(LogHayvan, Warning, TEXT("Kedinin modeli yüklenemedi"));
		return;
	}
	const FKediRengi& Renk = Renkler[Rastgele.RandRange(0, UE_ARRAY_COUNT(Renkler) - 1)];
	if (Renk.Tuy) Govde->SetMaterialByName(TEXT("KediTuy"), LoadObject<UMaterialInterface>(nullptr, Renk.Tuy));
	if (Renk.Goz) Govde->SetMaterialByName(TEXT("KediGoz"), LoadObject<UMaterialInterface>(nullptr, Renk.Goz));
	Govde->SetCullDistance(CizimUzakligi);
	Govde->SetupAttachment(Tutan->GetRootComponent());
	Govde->RegisterComponent();
	Govdeler.Add(Govde);

	FKedi& Kedi = Kediler.AddDefaulted_GetRef();
	Kedi.Yer = Kedi.Yuva = Yer;
	Kedi.Yon = Kedi.YuvaYonu = Yon;
	Kedi.bDamda = bDamda;
	Kedi.Hal = Rastgele.FRand() < 0.65 ? EKediHali::Yat : EKediHali::Otur;
	Kedi.Sure = Rastgele.FRandRange(8.0, 40.0);
	Kedi.Zaman = Rastgele.FRandRange(0.0, 60.0);
	Durusla(Kedi, nullptr, 1000.0);
	Yerlestir(Kediler.Num() - 1);
}

void UCarsiHayvanlari::Yerlestir(int32 Sira)
{
	const FKedi& Kedi = Kediler[Sira];
	Govdeler[Sira]->SetWorldLocationAndRotation(Kedi.Yer, FRotator(0, FMath::RadiansToDegrees(Kedi.Yon), 0));
	Govdeler[Sira]->Durusla(Kedi.Durus);
}

void UCarsiHayvanlari::SaticilariKoy()
{
	// Dört Yol'dan geçen iki uzun cadde; satıcı kavşağın iki yanında gidip gelir, dönüşte karşı kaldırımdan yürür
	for (const FYol& Yol : Yollar)
	{
		const double Boy = FVector2D::Distance(Yol.Bas, Yol.Son);
		if (Boy < 20000) continue;
		const FVector2D Ileri = (Yol.Son - Yol.Bas).GetSafeNormal();
		const FVector2D Yana = FVector2D(-Ileri.Y, Ileri.X) * Yol.Genislik * 0.24;
		const double Kavsak = FMath::Clamp(FVector2D::DotProduct(DortYol - Yol.Bas, Ileri), 0.0, Boy);
		const double Ilk = FMath::Max(1500.0, Kavsak - 5500), Son = FMath::Min(Boy - 1500.0, Kavsak + 5500);
		TArray<FVector2D> Duraklar;
		for (int32 I = 0; I <= 4; ++I) Duraklar.Add(Yol.Bas + Ileri * FMath::Lerp(Ilk, Son, I / 4.0) + Yana);
		for (int32 I = 4; I >= 0; --I) Duraklar.Add(Yol.Bas + Ileri * FMath::Lerp(Ilk, Son, I / 4.0) - Yana);

		FHitResult Yer;
		if (!Zemin(Duraklar[0], 5000, -5000, Yer)) continue;
		const FTransform Baslangic(FVector(Ileri, 0).Rotation(), Yer.ImpactPoint + FVector(0, 0, 95));
		AEsekliSatici* Satici = GetWorld()->SpawnActorDeferred<AEsekliSatici>(AEsekliSatici::StaticClass(), Baslangic, nullptr, nullptr,
			ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn);
		if (!Satici) continue;
		Satici->Yol = MoveTemp(Duraklar);
		Satici->FinishSpawning(Baslangic);
		Saticilar.Add(Satici);
	}
}

void UCarsiHayvanlari::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const APlayerController* Oyuncu = GetWorld()->GetFirstPlayerController();
	const APawn* Kawa = Oyuncu ? Oyuncu->GetPawn() : nullptr;
	const FVector Ayak = Kawa ? Kawa->GetActorLocation() - FVector(0, 0, Kawa->GetSimpleCollisionHalfHeight()) : FVector::ZeroVector;
	FVector Bakan = Ayak;
	FRotator Donus;
	// Fotoğraf modunda ve ara sahnede kamera Kawa'dan uzakta olabilir
	if (Oyuncu) Oyuncu->GetPlayerViewPoint(Bakan, Donus);

	for (int32 I = 0; I < Kediler.Num(); ++I)
	{
		FKedi& Kedi = Kediler[I];
		if (FMath::Min(FVector::Dist2D(Kedi.Yer, Bakan), FVector::Dist2D(Kedi.Yer, Ayak)) > UykuUzakligi) continue;
		KediyiYurut(Kedi, Kawa ? &Ayak : nullptr, DeltaSeconds);
		Yerlestir(I);
	}
}

bool UCarsiHayvanlari::Basabilir(const FVector& Yer, const FVector2D& Sonraki, FVector& Yeni) const
{
	FHitResult Vurus;
	const FVector Bas = Yer + FVector(0, 0, 32);
	if (GetWorld()->SweepSingleByObjectType(Vurus, Bas, FVector(Sonraki, Bas.Z), FQuat::Identity, Duragan, FCollisionShape::MakeSphere(12.f))) return false;
	if (!Zemin(Sonraki, Yer.Z + 45, Yer.Z - 60, Vurus) || Vurus.ImpactNormal.Z < 0.7) return false;
	Yeni = Vurus.ImpactPoint;
	// Çarpışması olmayan korkuluğun içinden de geçmez
	return !SusunIcinde(Yeni + FVector(0, 0, 14)) && !SusunIcinde((Yeni + Yer) / 2 + FVector(0, 0, 14));
}

bool UCarsiHayvanlari::YonSec(FKedi& Kedi, const FVector2D& Istenen) const
{
	double EnIyi = 0;
	for (int32 I = 0; I < 16; ++I)
	{
		const double Aci = I * UE_DOUBLE_PI / 8;
		FVector Yer = Kedi.Yer;
		double Acik = 0;
		for (; Acik < 300; Acik += 50)
		{
			FVector Sonraki;
			if (!Basabilir(Yer, FVector2D(Yer) + Yone(Aci) * 50.0, Sonraki)) break;
			Yer = Sonraki;
		}
		if (Acik < 50) continue;
		// Önü açık, istenen yöne ve şimdi baktığı yöne yakın olan
		const double Puan = 1 + Acik * (1.0 + FVector2D::DotProduct(Yone(Aci), Istenen)) + 60 * (1 + FMath::Cos(AciFarki(Kedi.Yon, Aci)));
		if (Puan > EnIyi)
		{
			EnIyi = Puan;
			Kedi.Hedef = FVector2D(Yer);
		}
	}
	return EnIyi > 0;
}

void UCarsiHayvanlari::YuvayaYonel(FKedi& Kedi) const
{
	FVector Yer = Kedi.Yer;
	const FVector2D Yuva(Kedi.Yuva);
	for (int32 Adim = 0; Adim < 80; ++Adim)
	{
		const FVector2D Kalan = Yuva - FVector2D(Yer);
		if (Kalan.Size() < 50)
		{
			Kedi.Hedef = Yuva;
			return;
		}
		FVector Sonraki;
		if (!Basabilir(Yer, FVector2D(Yer) + Kalan.GetSafeNormal() * 50.0, Sonraki)) break;
		Yer = Sonraki;
	}
	++Kedi.Arayis;
	YonSec(Kedi, (Yuva - FVector2D(Kedi.Yer)).GetSafeNormal());
}

bool UCarsiHayvanlari::SicrayacakYerBul(FKedi& Kedi, const FVector& Kacilan)
{
	const double Uzaga = FMath::Atan2(Kedi.Yer.Y - Kacilan.Y, Kedi.Yer.X - Kacilan.X);
	for (const double Sapma : { 0.0, 0.5, -0.5, 1.0, -1.0 })
	{
		const FVector2D Yon = Yone(Uzaga + Sapma);
		FHitResult Duvar, Ust;
		const FVector Bas = Kedi.Yer + FVector(0, 0, 25);
		if (!GetWorld()->LineTraceSingleByObjectType(Duvar, Bas, Bas + FVector(Yon, 0) * 160.0, Duragan) || Duvar.bStartPenetrating) continue;
		const FVector2D Konacak = FVector2D(Duvar.ImpactPoint) + Yon * 40.0;
		if (!Zemin(Konacak, Kedi.Yer.Z + EnYuksekSicrama + 40, Kedi.Yer.Z + 45, Ust) || Ust.ImpactNormal.Z < 0.9 || Ust.ImpactPoint.Z > Kedi.Yer.Z + EnYuksekSicrama) continue;
		// Tepesi kapalıysa ya da konacağı yere sığmıyorsa sıçramaz
		FHitResult Engel;
		const FVector Tepe(Kedi.Yer.X, Kedi.Yer.Y, Ust.ImpactPoint.Z + 45);
		if (GetWorld()->LineTraceSingleByObjectType(Engel, Bas, Tepe, Duragan)
			|| GetWorld()->SweepSingleByObjectType(Engel, Tepe, Ust.ImpactPoint + FVector(0, 0, 45), FQuat::Identity, Duragan, FCollisionShape::MakeSphere(15.f))) continue;
		Kedi.SicrayisBasi = Kedi.Yer;
		Kedi.SicrayisSonu = Ust.ImpactPoint;
		return true;
	}
	return false;
}

void UCarsiHayvanlari::KediyiYurut(FKedi& Kedi, const FVector* Kacilan, double DeltaSeconds)
{
	Kedi.Zaman += DeltaSeconds;
	Kedi.Sure -= DeltaSeconds;
	Kedi.Karar -= DeltaSeconds;
	const double Uzaklik = Kacilan ? FVector::Dist2D(*Kacilan, Kedi.Yer) : UE_BIG_NUMBER;
	// Damdaki kedi sokaktan geçene aldırmaz
	const bool bAyniKatta = Kacilan && FMath::Abs(Kacilan->Z - Kedi.Yer.Z) < 170;
	const auto Gec = [&](EKediHali Yeni, double Sure)
	{
		Kedi.Hal = Yeni;
		Kedi.Sure = Sure;
		Kedi.Karar = 0;
	};
	if (bAyniKatta && Uzaklik < UrkmeUzakligi && Kedi.Hal != EKediHali::Kac && Kedi.Hal != EKediHali::Sicra)
	{
		UE_LOG(LogHayvan, Verbose, TEXT("kedi %d kaçıyor"), static_cast<int32>(&Kedi - Kediler.GetData()));
		Gec(EKediHali::Kac, 2.0);
		Kedi.Arayis = 0;
	}

	double HedefHiz = 0;
	switch (Kedi.Hal)
	{
	case EKediHali::Yat:
	case EKediHali::Otur:
		if (Kedi.Sure > 0) break;
		if (FVector::Dist(Kedi.Yer, Kedi.Yuva) > 60)
		{
			// Kawa hâlâ ortalıktaysa yuvaya dönmez
			if (Kacilan && FMath::Min(Uzaklik, FVector::Dist2D(*Kacilan, Kedi.Yuva)) < GuvenliUzaklik) Kedi.Sure = 3;
			else
			{
				// Yolunu bir türlü bulamıyorsa bulunduğu yeri benimser
				if (Kedi.Arayis >= 12)
				{
					Kedi.Yuva = Kedi.Yer;
					Kedi.YuvaYonu = Kedi.Yon;
					Kedi.Arayis = 0;
				}
				YuvayaYonel(Kedi);
				Gec(EKediHali::Gezin, 30);
			}
		}
		else if (Rastgele.FRand() < 0.35)
		{
			Kedi.Hedef = FVector2D(Kedi.Yer) + Yone(Rastgele.FRandRange(0.0, UE_DOUBLE_TWO_PI)) * Rastgele.FRandRange(150.0, 400.0);
			Gec(EKediHali::Gezin, 8);
		}
		else Gec(Kedi.Hal == EKediHali::Yat ? EKediHali::Otur : EKediHali::Yat, Rastgele.FRandRange(12.0, 45.0));
		break;
	case EKediHali::Gezin:
		HedefHiz = GezinmeHizi;
		if (FVector2D::Distance(Kedi.Hedef, FVector2D(Kedi.Yer)) < 12 || Kedi.Sure <= 0)
		{
			const bool bYuvada = FVector::Dist(Kedi.Yer, Kedi.Yuva) < 60;
			if (bYuvada) Kedi.Arayis = 0;
			// Köşeyi dolanırken oturup kalmaz, bir bakınıp yola devam eder
			Gec(EKediHali::Otur, Kedi.Arayis > 0 ? 0.4 : Rastgele.FRandRange(4.0, 12.0));
			HedefHiz = 0;
		}
		break;
	case EKediHali::Kac:
		HedefHiz = KacmaHizi;
		if (bAyniKatta && Uzaklik < GuvenliUzaklik * 0.65) Kedi.Sure = FMath::Max(Kedi.Sure, 0.6);
		if (Kedi.Sure <= 0 || !Kacilan)
		{
			Gec(EKediHali::Otur, Rastgele.FRandRange(6.0, 12.0));
			HedefHiz = 0;
		}
		else if (Kedi.Karar <= 0)
		{
			Kedi.Karar = 0.3;
			if (Uzaklik < 450 && SicrayacakYerBul(Kedi, *Kacilan))
			{
				Gec(EKediHali::Sicra, SicramaSuresi);
				break;
			}
			YonSec(Kedi, FVector2D(Kedi.Yer - *Kacilan).GetSafeNormal());
		}
		break;
	case EKediHali::Sicra:
	{
		const double Oran = FMath::Clamp(1 - Kedi.Sure / SicramaSuresi, 0.0, 1.0);
		const double Yukari = Kedi.SicrayisSonu.Z - Kedi.SicrayisBasi.Z;
		Kedi.Yer = FMath::Lerp(Kedi.SicrayisBasi, Kedi.SicrayisSonu, FMath::SmoothStep(0.25, 1.0, Oran));
		// Önce yükselir, duvarın üstünü aşınca içeri kayar
		Kedi.Yer.Z = Kedi.SicrayisBasi.Z + Yukari * FMath::Sin(FMath::Min(1.0, Oran * 1.35) * UE_DOUBLE_HALF_PI) + 28 * FMath::Sin(Oran * UE_DOUBLE_PI);
		const FVector2D Ileri(Kedi.SicrayisSonu - Kedi.SicrayisBasi);
		Kedi.Yon += AciFarki(Kedi.Yon, FMath::Atan2(Ileri.Y, Ileri.X)) * FMath::Min(1.0, DeltaSeconds * 18);
		if (Oran >= 1)
		{
			Kedi.Yer = Kedi.Yuva = Kedi.SicrayisSonu;
			Kedi.YuvaYonu = Kedi.Yon;
			Kedi.bDamda = true;
			Gec(EKediHali::Otur, Rastgele.FRandRange(8.0, 20.0));
		}
		break;
	}
	}

	Kedi.Hiz = FMath::FInterpTo(Kedi.Hiz, HedefHiz, DeltaSeconds, HedefHiz > Kedi.Hiz ? 9.0 : 14.0);
	if (HedefHiz > 0)
	{
		const FVector2D Fark = Kedi.Hedef - FVector2D(Kedi.Yer);
		const double Sapma = AciFarki(Kedi.Yon, FMath::Atan2(Fark.Y, Fark.X));
		const double Donme = Kedi.Hal == EKediHali::Kac ? 14.0 : 4.0;
		Kedi.Yon += FMath::Clamp(Sapma, -Donme * DeltaSeconds, Donme * DeltaSeconds);
		// Dönmeden koşmaz: yan yan kaymasın
		const double Adim = FMath::Min(Fark.Size(), Kedi.Hiz * DeltaSeconds * FMath::Max(0.0, FMath::Cos(Sapma)));
		FVector Yeni;
		if (Adim > 0 && Basabilir(Kedi.Yer, FVector2D(Kedi.Yer) + Fark.GetSafeNormal() * Adim, Yeni))
		{
			Yeni.Z = FMath::FInterpTo(Kedi.Yer.Z, Yeni.Z, DeltaSeconds, 18.0);
			Kedi.Evre = FMath::Frac(Kedi.Evre + Adim / (Kedi.Hiz > 200 ? 105.0 : 30.0));
			Kedi.Yer = Yeni;
		}
		else if (Adim > 0)
		{
			if (Kedi.Hal == EKediHali::Gezin) Gec(EKediHali::Otur, Rastgele.FRandRange(4.0, 12.0));
			else Kedi.Karar = 0;
		}
	}
	else if (Kedi.Hal != EKediHali::Sicra && FVector::Dist(Kedi.Yer, Kedi.Yuva) < 60)
	{
		Kedi.Yon += AciFarki(Kedi.Yon, Kedi.YuvaYonu) * FMath::Min(1.0, DeltaSeconds * 2);
	}
	Durusla(Kedi, bAyniKatta && Uzaklik < FarkEtmeUzakligi ? Kacilan : nullptr, DeltaSeconds);
}

void UCarsiHayvanlari::Durusla(FKedi& Kedi, const FVector* Bakilan, double DeltaSeconds) const
{
	const double T = Kedi.Zaman;
	const double Nefes = FMath::Sin(T * 2.4);
	FHayvanDurusu D;
	double Gecis = 5;
	const auto Ayaklar = [&](double On, double OnYana, double Arka, double ArkaYana)
	{
		for (int32 I = 0; I < 4; ++I) D.Ayak[I] = FVector(I < 2 ? On : Arka, (I % 2 == 0 ? -1 : 1) * (I < 2 ? OnYana : ArkaYana), 0);
	};
	const bool bKalkti = Kedi.Hal == EKediHali::Gezin || Kedi.Hal == EKediHali::Kac;
	if (Kedi.Hal == EKediHali::Yat)
	{
		D.Kalca = FVector(-11, 0, 8.6 + 0.15 * Nefes);
		D.Omuz = FVector(12, 0, 9.6 + 0.2 * Nefes);
		D.Kambur = 6;
		Ayaklar(21, 3.2, -8, 5);
		D.OnBilek = 74;
		D.ArkaBilek = 82;
		// Uyuklarken başı ön ayaklarına iner; biri yaklaşınca kaldırıp bakar
		const bool bUyuyor = !Bakilan && FMath::Sin(T * 0.21) > -0.2;
		D.Bas = bUyuyor ? FVector(19, 0, 9.5) : FVector(16, 0, 18);
		D.BasEgim = bUyuyor ? -14 : 0;
		D.Goz = bUyuyor ? 0 : 1;
		D.KuyrukKalkik = -20;
		D.KuyrukYana = 95 + 8 * FMath::Sin(T * 0.9);
		Gecis = 3.5;
	}
	else if (Kedi.Hal == EKediHali::Otur)
	{
		D.Kalca = FVector(-8, 0, 8.2);
		D.Omuz = FVector(7, 0, 23 + 0.15 * Nefes);
		D.Kambur = 14;
		Ayaklar(10.5, 2.4, -2, 5);
		D.ArkaBilek = 80;
		D.Bas = FVector(11, 0, 34);
		D.KuyrukKalkik = -25;
		D.KuyrukYana = 55 + 16 * FMath::Sin(T * 1.4);
		Gecis = 4.5;
	}
	else if (Kedi.Hal == EKediHali::Sicra)
	{
		const bool bCikiyor = Kedi.Sure > SicramaSuresi * 0.4;
		D.Kalca = FVector(-12, 0, bCikiyor ? 14 : 24);
		D.Omuz = FVector(11, 0, bCikiyor ? 26 : 18);
		Ayaklar(bCikiyor ? 30 : 18, 2.6, bCikiyor ? -28 : -10, 3);
		D.OnBilek = bCikiyor ? 125 : 0;
		for (int32 I = 0; I < 2; ++I) D.Ayak[I].Z = bCikiyor ? 19 : 2;
		D.Bas = FVector(20, 0, bCikiyor ? 32 : 24);
		D.BasEgim = bCikiyor ? 14 : -10;
		D.KuyrukKalkik = -10;
		Gecis = 18;
	}
	else if (Kedi.Hiz > 200)
	{
		// Dörtnal: arka ayaklar birlikte iter, ön ayaklar birlikte karşılar, sırt yaylanır
		const double Yay = FMath::Sin(Kedi.Evre * UE_DOUBLE_TWO_PI);
		D.Kalca = FVector(-10.5 + 1.2 * Yay, 0, 18 + Yay);
		D.Omuz = FVector(13.5 - 1.2 * Yay, 0, 19 - Yay);
		D.Kambur = 3 + 9 * Yay;
		const double Evreler[] = { 0.5, 0.6, 0.0, 0.08 };
		for (int32 I = 0; I < 4; ++I)
		{
			D.Ayak[I] = FHayvanDurusu::Adim(FVector(I < 2 ? 14 : -11, (I % 2 == 0 ? -1 : 1) * 2.4, 0), Kedi.Evre + Evreler[I], 105 * 0.2, 4.5, 0.2);
		}
		D.Bas = FVector(21.5, 0, 24 - 1.5 * Yay);
		D.KuyrukKalkik = 6 + 8 * Yay;
		Gecis = 30;
	}
	else
	{
		const double Yuruyus = bKalkti ? FMath::Clamp(Kedi.Hiz / 45, 0.0, 1.0) : 0.0;
		// Yürürken biraz alçalır ki bacakları adımın iki ucuna da yetişsin
		D.Kalca = FVector(-9.6, 0, 20.2 + (0.3 * FMath::Sin(Kedi.Evre * 2 * UE_DOUBLE_TWO_PI) - 1.1) * Yuruyus);
		D.Omuz = FVector(14.2, 0, 22.5 - 1.7 * Yuruyus);
		const double Evreler[] = { 0.75, 0.25, 0.0, 0.5 };
		for (int32 I = 0; I < 4; ++I)
		{
			// Evre bir turda 30 cm ilerler; ayak yerdeyken aynı hızla geriye gider, kaymaz
			const FVector Duran(I < 2 ? 14.6 : FMath::Lerp(-14.5, -12.0, Yuruyus), (I % 2 == 0 ? -1 : 1) * 2.4, 0);
			D.Ayak[I] = FMath::Lerp(Duran, FHayvanDurusu::Adim(Duran, Kedi.Evre + Evreler[I], 30 * 0.6, 3.6, 0.6), Yuruyus);
		}
		D.Bas = FVector(20.3, 0, 26.5);
		D.KuyrukKalkik = 40;
		D.KuyrukYana = 12 * FMath::Sin(T * 2);
		Gecis = 14;
	}

	if (Bakilan && Kedi.Hal != EKediHali::Kac && Kedi.Hal != EKediHali::Sicra)
	{
		const FVector Fark = *Bakilan + FVector(0, 0, 150) - (Kedi.Yer + FVector(0, 0, D.Bas.Z));
		D.BasYana = FMath::Clamp(FMath::RadiansToDegrees(AciFarki(Kedi.Yon, FMath::Atan2(Fark.Y, Fark.X))), -75.0, 75.0);
		D.BasEgim = FMath::Clamp(FMath::RadiansToDegrees(FMath::Atan2(Fark.Z, Fark.Size2D())), -10.0, 30.0);
	}
	else if (D.Goz > 0 && Kedi.Hal != EKediHali::Kac)
	{
		D.BasYana = 32 * FMath::Sin(T * 0.37) * FMath::Sin(T * 0.83);
	}
	// Ara sıra göz kırpar
	if (D.Goz > 0 && FMath::Frac(T * 0.19) < 0.025) D.Goz = 0.05;
	const double Once = Kedi.Durus.Goz;
	Kedi.Durus.Karistir(D, 1 - FMath::Exp(-Gecis * DeltaSeconds));
	Kedi.Durus.Goz = FMath::Lerp(Once, D.Goz, FMath::Min(1.0, DeltaSeconds * 16));
}

#if !UE_BUILD_SHIPPING
namespace
{
	// newroz.HayvanaGit <kedi|dam|esek> [n]: Kawa'yı n'inci sokak kedisinin, dam kedisinin ya da eşekli satıcının yanına koyar
	FAutoConsoleCommandWithWorldAndArgs KomutHayvan(TEXT("newroz.HayvanaGit"), TEXT("Kawa'yı bir hayvanın yanına koyar: kedi, dam ya da esek, sonra kaçıncısı"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Arg, UWorld* Dunya)
		{
			const UCarsiHayvanlari* Hayvanlar = Dunya ? Dunya->GetSubsystem<UCarsiHayvanlari>() : nullptr;
			const APlayerController* Oyuncu = Dunya ? Dunya->GetFirstPlayerController() : nullptr;
			APawn* Kawa = Oyuncu ? Oyuncu->GetPawn() : nullptr;
			if (!Hayvanlar || !Kawa) return;
			const FString Tur = Arg.Num() ? Arg[0] : TEXT("kedi");
			const int32 Sira = Arg.Num() > 1 ? FMath::Max(0, FCString::Atoi(*Arg[1])) : 0;
			TArray<FVector> Yerler;
			if (Tur == TEXT("esek"))
			{
				for (const TWeakObjectPtr<AEsekliSatici>& Satici : Hayvanlar->GetSaticilar()) if (Satici.IsValid()) Yerler.Add(Satici->EsekYeri().GetLocation());
			}
			else
			{
				for (const UCarsiHayvanlari::FKedi& Kedi : Hayvanlar->GetKediler()) if (Kedi.bDamda == (Tur == TEXT("dam"))) Yerler.Add(Kedi.Yer);
			}
			if (Yerler.IsEmpty()) return;
			const FVector Yer = Yerler[Sira % Yerler.Num()];
			// Çevresinde ayakta durulacak ilk yer
			for (const double Uzaklik : { 480.0, 380.0, 600.0 })
			{
				for (int32 I = 0; I < 12; ++I)
				{
					const FVector Aday = Yer + FVector(Yone(I * UE_DOUBLE_PI / 6) * Uzaklik, 95);
					FHitResult Vurus;
					if (Dunya->LineTraceTestByObjectType(Yer + FVector(0, 0, 60), Aday, Duragan)
						|| !Dunya->LineTraceSingleByObjectType(Vurus, Aday, Aday - FVector(0, 0, 200), Duragan)) continue;
					if (Kawa->TeleportTo(Aday, (Yer - Aday).GetSafeNormal2D().Rotation()))
					{
						if (AController* Denetim = Kawa->GetController()) Denetim->SetControlRotation((Yer - Aday).GetSafeNormal2D().Rotation() + FRotator(-15, 0, 0));
						return;
					}
				}
			}
		}));
}
#endif
