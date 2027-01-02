#include "UzakDaglar.h"

#include "Engine/World.h"
#include "Materials/MaterialInterface.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "ProceduralMeshComponent.h"
#include "UObject/ConstructorHelpers.h"

DEFINE_LOG_CATEGORY_STATIC(LogUzakDaglar, Log, All);

namespace Ufuk
{
	// Metre. Halka oynanan arazinin altında başlar ki kenarı görünmesin
	constexpr double Ic = 1700.0;
	constexpr double Dis = 14000.0;
	constexpr double Taban = -45.0;
	constexpr int32 Dilim = 480;
	constexpr int32 Halka = 60;
	// Veri/ufuk.r16'in ölçüsü: yön x uzaklık (Araclar/ufuk_verisi.py)
	constexpr int32 VeriYon = 720;
	constexpr int32 VeriHalka = 96;

	// Diyarbakır çevresinin gerçek yükseklik verisi, metre; okunamazsa boş kalır
	const TArray<int16>& Arazi()
	{
		static const TArray<int16> Veri = []
		{
			TArray<uint8> Ham;
			TArray<int16> Sonuc;
			if (FFileHelper::LoadFileToArray(Ham, *(FPaths::ProjectDir() / TEXT("Veri/ufuk.r16"))) && Ham.Num() == VeriYon * VeriHalka * int32(sizeof(int16)))
			{
				Sonuc.SetNumUninitialized(VeriYon * VeriHalka);
				FMemory::Memcpy(Sonuc.GetData(), Ham.GetData(), Ham.Num());
			}
			return Sonuc;
		}();
		return Veri;
	}

	// Uzaklığın ağdaki yeri: 0 iç kenar, 1 dış kenar; halkalar uzaklaştıkça seyrekleşir
	double Oran(double Uzaklik)
	{
		return FMath::Clamp(FMath::Loge(FMath::Max(Uzaklik, Ic) / Ic) / FMath::Loge(Dis / Ic), 0.0, 1.0);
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
	const TArray<int16>& Arazi = Ufuk::Arazi();
	if (Arazi.IsEmpty())
	{
		return Ufuk::Taban;
	}
	const double Yon = FMath::Frac(Aci / UE_DOUBLE_TWO_PI) * Ufuk::VeriYon;
	const double Halka = Ufuk::Oran(Uzaklik) * (Ufuk::VeriHalka - 1);
	const int32 Y = FMath::FloorToInt32(Yon), H = FMath::Min(FMath::FloorToInt32(Halka), Ufuk::VeriHalka - 2);
	const auto Deger = [&Arazi](int32 Sira, int32 Sutun) { return double(Arazi[Sira * Ufuk::VeriYon + Sutun % Ufuk::VeriYon]); };
	return FMath::BiLerp(Deger(H, Y), Deger(H, Y + 1), Deger(H + 1, Y), Deger(H + 1, Y + 1), Yon - Y, Halka - H);
}

void UUzakDaglar::OnWorldBeginPlay(UWorld& Dunya)
{
	Super::OnWorldBeginPlay(Dunya);
	if (!Malzeme)
	{
		UE_LOG(LogUzakDaglar, Warning, TEXT("M_UzakDag bulunamadı, ufuk boş kalıyor"));
		return;
	}
	if (Ufuk::Arazi().IsEmpty())
	{
		UE_LOG(LogUzakDaglar, Warning, TEXT("Veri/ufuk.r16 okunamadı, ufukta dağ yok"));
	}

	TArray<FVector> Koseler;
	TArray<FVector> Normaller;
	TArray<FVector2D> Dokular;
	TArray<int32> Ucgenler;
	const int32 Sira = Ufuk::Dilim + 1;
	for (int32 H = 0; H <= Ufuk::Halka; ++H)
	{
		const double R = Ufuk::Ic * FMath::Pow(Ufuk::Dis / Ufuk::Ic, double(H) / Ufuk::Halka);
		for (int32 D = 0; D < Sira; ++D)
		{
			// Son dilim ilkinin üstüne oturur; dikiş yeri görünmesin diye aynı açıdan hesaplanır
			// Yüzeyin ayrıntısı dokudadır: U yön, V uzaklık
			Dokular.Add(FVector2D(double(D) / Ufuk::Dilim, double(H) / Ufuk::Halka));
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
	Ag->CreateMeshSection(0, Koseler, Ucgenler, Normaller, Dokular, {}, {}, false);
	Ag->SetMaterial(0, Malzeme);
	UE_LOG(LogUzakDaglar, Log, TEXT("Ufka %d köşeli ova ve dağlar kondu"), Koseler.Num());
}
