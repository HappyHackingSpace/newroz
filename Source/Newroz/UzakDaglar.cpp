#include "UzakDaglar.h"

#include "Engine/World.h"
#include "Materials/MaterialInterface.h"
#include "ProceduralMeshComponent.h"
#include "UObject/ConstructorHelpers.h"

DEFINE_LOG_CATEGORY_STATIC(LogUzakDaglar, Log, All);

namespace Ufuk
{
	// Metre. Halka oynanan arazinin altında başlar ki kenarı görünmesin
	constexpr double Ic = 1700.0;
	constexpr double Dis = 14000.0;
	constexpr double Taban = -45.0;
	constexpr int32 Dilim = 288;
	constexpr int32 Halka = 40;

	// Yönün bir dağ sırasına yakınlığı: 1 tam o yönde, 0 Genis radyan uzakta
	double Yakin(double Aci, double Merkez, double Genis)
	{
		const double Fark = FMath::Abs(FMath::FindDeltaAngleRadians(Aci, Merkez));
		return FMath::SmoothStep(0.0, 1.0, 1.0 - Fark / Genis);
	}

	double Gurultu(const FVector2D& Yer, double Boy)
	{
		double Toplam = 0.0, Guc = 0.5;
		FVector2D N = Yer / Boy;
		for (int32 K = 0; K < 4; ++K, Guc *= 0.5, N = N * 2.03 + FVector2D(17.3, 5.1)) Toplam += Guc * FMath::PerlinNoise2D(N);
		return Toplam;
	}
}

UUzakDaglar::UUzakDaglar()
{
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> Dag(TEXT("/Game/Efektler/Ufuk/M_UzakDag.M_UzakDag"));
	Malzeme = Dag.Object;
}

bool UUzakDaglar::DoesSupportWorldType(const EWorldType::Type Tur) const
{
	return Tur == EWorldType::Game || Tur == EWorldType::PIE;
}

double UUzakDaglar::Yukseklik(double Aci, double Uzaklik)
{
	const FVector2D Yer = FVector2D(FMath::Cos(Aci), FMath::Sin(Aci)) * Uzaklik;
	// Ova haritanın kenarından sonra yavaşça yükselir, hafif dalgalıdır
	const double Cikis = FMath::SmoothStep(2000.0, 4200.0, Uzaklik);
	double Z = Ufuk::Taban + Cikis * (35.0 + 45.0 * Ufuk::Gurultu(Yer, 1600.0));

	// Toroslar: kuzeyde (−90°) sivri ve yüksek bir sıra
	const double Toros = Ufuk::Yakin(Aci, -UE_HALF_PI, 1.45) * FMath::SmoothStep(6500.0, 11500.0, Uzaklik);
	const double Sirt = 1.0 - FMath::Abs(Ufuk::Gurultu(Yer + FVector2D(900.0, 0.0), 3800.0)) * 2.4;
	Z += Toros * (520.0 + 1250.0 * FMath::Max(0.0, Sirt) * FMath::Max(0.0, Sirt));

	// Karacadağ: güneybatıda (yaklaşık 145°) tek, geniş, yayvan bir yanardağ kalkanı
	const FVector2D Tepe = FVector2D(FMath::Cos(2.55), FMath::Sin(2.55)) * 11500.0;
	const double Pay = FMath::Max(0.0, 1.0 - FVector2D::Distance(Yer, Tepe) / 6200.0);
	Z += 1050.0 * Pay * Pay * (3.0 - 2.0 * Pay) + 160.0 * Pay * Ufuk::Gurultu(Yer, 1100.0);
	return Z;
}

void UUzakDaglar::OnWorldBeginPlay(UWorld& Dunya)
{
	Super::OnWorldBeginPlay(Dunya);
	if (!Malzeme)
	{
		UE_LOG(LogUzakDaglar, Warning, TEXT("M_UzakDag bulunamadı, ufuk boş kalıyor"));
		return;
	}

	TArray<FVector> Koseler;
	TArray<FVector> Normaller;
	TArray<int32> Ucgenler;
	const int32 Sira = Ufuk::Dilim + 1;
	for (int32 H = 0; H <= Ufuk::Halka; ++H)
	{
		// Halkalar uzaklaştıkça seyrekleşir
		const double R = Ufuk::Ic * FMath::Pow(Ufuk::Dis / Ufuk::Ic, double(H) / Ufuk::Halka);
		for (int32 D = 0; D < Sira; ++D)
		{
			// Son dilim ilkinin üstüne oturur; dikiş yeri görünmesin diye aynı açıdan hesaplanır
			const double Aci = UE_DOUBLE_TWO_PI * (D % Ufuk::Dilim) / Ufuk::Dilim;
			const double Adim = R * 0.02;
			const FVector2D Yon(FMath::Cos(Aci), FMath::Sin(Aci));
			Koseler.Add(FVector(Yon * R, Yukseklik(Aci, R)) * 100.0);
			const double Uzaga = (Yukseklik(Aci, R + Adim) - Yukseklik(Aci, R - Adim)) / (2.0 * Adim);
			const double Yana = (Yukseklik(Aci + 0.02, R) - Yukseklik(Aci - 0.02, R)) / (0.04 * R);
			const FVector2D Egim = Yon * Uzaga + FVector2D(-Yon.Y, Yon.X) * Yana;
			Normaller.Add(FVector(-Egim, 1.0).GetSafeNormal());
			if (H > 0 && D > 0)
			{
				const int32 K = H * Sira + D;
				Ucgenler.Append({ K - Sira - 1, K - Sira, K - 1, K - Sira, K, K - 1 });
			}
		}
	}

	FActorSpawnParameters P;
	P.ObjectFlags |= RF_Transient;
	AActor* Daglar = Dunya.SpawnActor<AActor>(P);
	UProceduralMeshComponent* Ag = NewObject<UProceduralMeshComponent>(Daglar);
	Daglar->SetRootComponent(Ag);
	Ag->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Ag->SetCastShadow(false);
	Ag->bAffectDistanceFieldLighting = false;
	Ag->bAffectDynamicIndirectLighting = false;
	Ag->RegisterComponent();
	Ag->CreateMeshSection(0, Koseler, Ucgenler, Normaller, {}, {}, {}, false);
	Ag->SetMaterial(0, Malzeme);
	UE_LOG(LogUzakDaglar, Log, TEXT("Ufka %d köşeli ova ve dağlar kondu"), Koseler.Num());
}
