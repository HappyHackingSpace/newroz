#include "DicleSuyu.h"

#include "Components/StaticMeshComponent.h"
#include "Dom/JsonObject.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Materials/MaterialInterface.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "ProceduralMeshComponent.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "UObject/ConstructorHelpers.h"

DEFINE_LOG_CATEGORY_STATIC(LogDicle, Log, All);

namespace DicleSu
{
	TArray<FVector2D> YoluOku()
	{
		TArray<FVector2D> Yol;
		FString Metin;
		TSharedPtr<FJsonObject> Plan;
		const TArray<TSharedPtr<FJsonValue>>* Noktalar = nullptr;
		if (!FFileHelper::LoadFileToString(Metin, *(FPaths::ProjectDir() / TEXT("Veri/harita.json")))
			|| !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Metin), Plan) || !Plan.IsValid()
			|| !Plan->TryGetArrayField(TEXT("dicle"), Noktalar))
		{
			return Yol;
		}
		for (const TSharedPtr<FJsonValue>& Deger : *Noktalar)
		{
			const TSharedPtr<FJsonObject>* Nokta = nullptr;
			// Plan metre, Unreal santimetre; planın z'si Unreal'ın Y'si
			if (Deger->TryGetObject(Nokta))
			{
				Yol.Add(FVector2D((*Nokta)->GetNumberField(TEXT("x")), (*Nokta)->GetNumberField(TEXT("z"))) * 100.0);
			}
		}
		return Yol;
	}
}

UDicleSuyu::UDicleSuyu()
{
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> Malzeme(TEXT("/Game/Efektler/Su/M_Dicle.M_Dicle"));
	Su = Malzeme.Object;
}

bool UDicleSuyu::DoesSupportWorldType(const EWorldType::Type Tur) const
{
	return Tur == EWorldType::Game || Tur == EWorldType::PIE;
}

void UDicleSuyu::OnWorldBeginPlay(UWorld& Dunya)
{
	Super::OnWorldBeginPlay(Dunya);
	const TArray<FVector2D> Yol = DicleSu::YoluOku();

	// Taslak şeritler kendi malzemelerinden (MI_Su) tanınır
	TArray<UStaticMeshComponent*> Seritler;
	double Yukseklik = 0.0;
	double Genislik = 0.0;
	for (TActorIterator<AActor> It(&Dunya); It; ++It)
	{
		TInlineComponentArray<UStaticMeshComponent*> Parcalar(*It);
		for (UStaticMeshComponent* Parca : Parcalar)
		{
			const UMaterialInterface* Malzeme = Parca->GetNumMaterials() > 0 ? Parca->GetMaterial(0) : nullptr;
			if (!Malzeme || Malzeme->GetFName() != TEXT("MI_Su")) continue;
			Seritler.Add(Parca);
			const FVector Boyut = Parca->GetComponentScale().GetAbs() * 100.0;
			Yukseklik = Parca->Bounds.Origin.Z + Parca->Bounds.BoxExtent.Z;
			// En ince kenar kalınlık, en uzunu parçanın boyu, ortancası nehrin genişliği
			Genislik = FMath::Max(Genislik, Boyut.X + Boyut.Y + Boyut.Z - Boyut.GetMax() - Boyut.GetMin());
		}
	}
	if (!Su || Yol.Num() < 2 || Seritler.IsEmpty())
	{
		UE_LOG(LogDicle, Warning, TEXT("Dicle çizilemedi (malzeme %s, %d nokta, %d şerit); taslak şeritler kalıyor"),
			Su ? TEXT("var") : TEXT("yok"), Yol.Num(), Seritler.Num());
		return;
	}

	TArray<FVector> Koseler;
	TArray<int32> Ucgenler;
	TArray<FVector> Normaller;
	TArray<FVector2D> UV;
	TArray<FColor> Renkler;
	TArray<FProcMeshTangent> Tegetler;
	double Akis = 0.0;
	for (int32 I = 0; I < Yol.Num(); ++I)
	{
		const FVector2D Yon = (Yol[FMath::Min(I + 1, Yol.Num() - 1)] - Yol[FMath::Max(I - 1, 0)]).GetSafeNormal();
		const FVector2D Yan(-Yon.Y, Yon.X);
		if (I > 0) Akis += FVector2D::Distance(Yol[I - 1], Yol[I]);
		for (const double Kenar : { -1.0, 1.0 })
		{
			Koseler.Add(FVector(Yol[I] + Yan * Kenar * Genislik * 0.5, Yukseklik));
			Normaller.Add(FVector::UpVector);
			// UV metre cinsinden: U nehrin ortasından yana, V akış boyunca
			UV.Add(FVector2D(Kenar * Genislik * 0.005, Akis * 0.01));
			Tegetler.Add(FProcMeshTangent(FVector(Yan, 0.0), false));
		}
		if (I > 0)
		{
			const int32 K = I * 2;
			Ucgenler.Append({ K - 2, K - 1, K, K - 1, K + 1, K });
		}
	}

	FActorSpawnParameters P;
	P.ObjectFlags |= RF_Transient;
	AActor* Nehir = Dunya.SpawnActor<AActor>(P);
	UProceduralMeshComponent* Yuzey = NewObject<UProceduralMeshComponent>(Nehir);
	Nehir->SetRootComponent(Yuzey);
	Yuzey->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Yuzey->SetCastShadow(false);
	Yuzey->RegisterComponent();
	Yuzey->CreateMeshSection(0, Koseler, Ucgenler, Normaller, UV, Renkler, Tegetler, false);
	Yuzey->SetMaterial(0, Su);
	for (UStaticMeshComponent* Serit : Seritler) Serit->SetHiddenInGame(true);
	UE_LOG(LogDicle, Log, TEXT("Dicle %.0f m boyunca akıyor, %.0f m geniş, %d taslak şerit gizlendi"), Akis * 0.01, Genislik * 0.01, Seritler.Num());
}
