#include "Yildizlar.h"

#include "Camera/PlayerCameraManager.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/DirectionalLight.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"

DEFINE_LOG_CATEGORY_STATIC(LogYildizlar, Log, All);

namespace YildizAyari
{
	// Kubbenin yarıçapı (cm); ufuktaki her şeyin arkasında kalır
	constexpr double Yaricap = 3000000.0;
	// Güneşin yüksekliğinin sinüsü: yıldızlar ilkinde belirmeye başlar, ikincisinde tam görünür
	constexpr double Belirme = -0.03;
	constexpr double Tam = -0.2;
}

UYildizlar::UYildizlar()
{
	static ConstructorHelpers::FObjectFinder<UStaticMesh> KureM(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> GokM(TEXT("/Game/Efektler/Gok/M_Yildizlar.M_Yildizlar"));
	Kure = KureM.Object;
	Gok = GokM.Object;
}

bool UYildizlar::DoesSupportWorldType(const EWorldType::Type Tur) const
{
	return Tur == EWorldType::Game || Tur == EWorldType::PIE;
}

void UYildizlar::OnWorldBeginPlay(UWorld& Dunya)
{
	Super::OnWorldBeginPlay(Dunya);
	for (TActorIterator<ADirectionalLight> It(&Dunya); It; ++It)
	{
		UDirectionalLightComponent* Isik = Cast<UDirectionalLightComponent>(It->GetLightComponent());
		if (Isik && Isik->IsUsedAsAtmosphereSunLight() && Isik->GetAtmosphereSunLightIndex() == 0)
		{
			Gunes = Isik;
			break;
		}
	}
	if (!Gunes.IsValid() || !Kure || !Gok)
	{
		UE_LOG(LogYildizlar, Warning, TEXT("Yıldızlar kurulamadı (güneş %d, malzeme %d)"), Gunes.IsValid(), Gok != nullptr);
		return;
	}

	FActorSpawnParameters P;
	P.ObjectFlags |= RF_Transient;
	AActor* Sahip = Dunya.SpawnActor<AActor>(P);
	Kubbe = NewObject<UStaticMeshComponent>(Sahip);
	Sahip->SetRootComponent(Kubbe);
	Kubbe->SetMobility(EComponentMobility::Movable);
	Kubbe->SetStaticMesh(Kure);
	Malzeme = UMaterialInstanceDynamic::Create(Gok, this);
	Kubbe->SetMaterial(0, Malzeme);
	Kubbe->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Kubbe->SetCastShadow(false);
	Kubbe->bAffectDistanceFieldLighting = false;
	Kubbe->bAffectDynamicIndirectLighting = false;
	// Öbür saydamların (duman, kıvılcım, yağmur) arkasında çizilsin
	Kubbe->SetTranslucentSortPriority(-1000);
	// Motorun küresi 50 cm yarıçaplı
	Kubbe->SetWorldScale3D(FVector(YildizAyari::Yaricap / 50.0));
	Kubbe->SetVisibility(false);
	Kubbe->RegisterComponent();
}

void UYildizlar::Tick(float Gecen)
{
	Super::Tick(Gecen);
	if (!Gunes.IsValid() || !Kubbe || !Malzeme) return;

	// Işık güneşten yere bakar; yükseklik onun tersi
	const double Yukseklik = -Gunes->GetForwardVector().Z;
	GeceDegeri = FMath::SmoothStep(0.0, 1.0, (YildizAyari::Belirme - Yukseklik) / (YildizAyari::Belirme - YildizAyari::Tam));
	const bool bGorunsun = GeceDegeri > 0.f;
	if (Kubbe->IsVisible() != bGorunsun) Kubbe->SetVisibility(bGorunsun);
	if (!bGorunsun) return;

	Malzeme->SetScalarParameterValue(TEXT("Gece"), GeceDegeri);
	const APlayerController* Oyuncu = GetWorld()->GetFirstPlayerController();
	if (Oyuncu && Oyuncu->PlayerCameraManager) Kubbe->SetWorldLocation(Oyuncu->PlayerCameraManager->GetCameraLocation());
}
