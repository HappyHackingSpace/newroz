#include "SokakFeneri.h"

#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	constexpr float DirekBoyu = 260.f; // cm
}

ASokakFeneri::ASokakFeneri()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 0.05f;
	// Gündüz sönükken titreme hesabına gerek yok; SetGuc yakınca açar
	PrimaryActorTick.bStartWithTickEnabled = false;

	static ConstructorHelpers::FObjectFinder<UStaticMesh> Silindir(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Kup(TEXT("/Engine/BasicShapes/Cube.Cube"));
	// Ateşin odun malzemesi: Renk ana renk, Kor turuncu parıltı (Araclar/ates_malzeme.py)
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> Malzeme(TEXT("/Game/Efektler/Ates/M_Odun.M_Odun"));

	USceneComponent* Kok = CreateDefaultSubobject<USceneComponent>(TEXT("Kok"));
	RootComponent = Kok;

	Direk = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Direk"));
	Direk->SetupAttachment(Kok);
	Direk->SetStaticMesh(Silindir.Object);
	Direk->SetMaterial(0, Malzeme.Object);
	Direk->SetRelativeLocation(FVector(0.f, 0.f, DirekBoyu * 0.5f));
	Direk->SetRelativeScale3D(FVector(0.12f, 0.12f, DirekBoyu / 100.f));
	Direk->SetCollisionProfileName(TEXT("BlockAllDynamic"));
	Direk->SetCanEverAffectNavigation(false);

	Kafes = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Kafes"));
	Kafes->SetupAttachment(Kok);
	Kafes->SetStaticMesh(Kup.Object);
	Kafes->SetMaterial(0, Malzeme.Object);
	Kafes->SetRelativeLocation(FVector(0.f, 0.f, DirekBoyu + 15.f));
	Kafes->SetRelativeScale3D(FVector(0.28f, 0.28f, 0.34f));
	Kafes->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Kafes->SetCastShadow(false);

	Isik = CreateDefaultSubobject<UPointLightComponent>(TEXT("Isik"));
	Isik->SetupAttachment(Kok);
	Isik->SetRelativeLocation(FVector(0.f, 0.f, DirekBoyu + 15.f));
	Isik->SetIntensityUnits(ELightUnits::Candelas);
	Isik->SetIntensity(0.f);
	Isik->SetLightColor(FLinearColor(1.f, 0.62f, 0.3f));
	Isik->SetAttenuationRadius(1000.f);
	Isik->SetSourceRadius(12.f);
	// Telefonda gölgeli nokta ışıkları pahalı; fenerin gölgesi yok
	Isik->SetCastShadows(false);
	Isik->SetVisibility(false);
}

void ASokakFeneri::BeginPlay()
{
	Super::BeginPlay();
	Zaman = FMath::FRandRange(0.f, 30.f);

	if (bZemineOtur)
	{
		// Bulunduğu yerin hemen üstünden bakılır: üstteki sur ya da çatıya çıkmasın
		const FVector Yer = GetActorLocation();
		FCollisionQueryParams Ayar(SCENE_QUERY_STAT(FenerZemini), false, this);
		FHitResult Zemin;
		if (GetWorld()->LineTraceSingleByObjectType(Zemin, Yer + FVector(0.f, 0.f, 100.f), Yer - FVector(0.f, 0.f, 5000.f),
			FCollisionObjectQueryParams(ECC_WorldStatic), Ayar))
		{
			SetActorLocation(Zemin.ImpactPoint);
		}
	}

	if (UMaterialInstanceDynamic* DirekRengi = Direk->CreateDynamicMaterialInstance(0))
	{
		DirekRengi->SetVectorParameterValue(TEXT("Renk"), FLinearColor(0.025f, 0.02f, 0.016f));
	}
	KafesRengi = Kafes->CreateDynamicMaterialInstance(0);
	if (KafesRengi) KafesRengi->SetVectorParameterValue(TEXT("Renk"), FLinearColor(0.12f, 0.08f, 0.04f));
	Parlat(1.f);
}

void ASokakFeneri::SetGuc(float YeniGuc)
{
	YeniGuc = FMath::Clamp(YeniGuc, 0.f, 1.f);
	if (FMath::IsNearlyEqual(YeniGuc, Guc, 0.005f)) return;
	Guc = YeniGuc;
	Isik->SetVisibility(Guc > 0.01f);
	SetActorTickEnabled(Guc > 0.01f);
	Parlat(1.f);
}

void ASokakFeneri::Parlat(float Titreme)
{
	Isik->SetIntensity(IsikSiddeti * Guc * Titreme);
	if (KafesRengi) KafesRengi->SetScalarParameterValue(TEXT("Kor"), 3.f * Guc * Titreme);
}

void ASokakFeneri::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (Guc <= 0.01f) return;

	// Alev hafifçe titresin
	Zaman += DeltaSeconds;
	const float Titreme = 0.9f + 0.06f * FMath::Sin(Zaman * 9.f) + 0.04f * FMath::Sin(Zaman * 23.f + 1.3f);
	Parlat(Titreme);
}
