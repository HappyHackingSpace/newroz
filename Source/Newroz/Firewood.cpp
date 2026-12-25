#include "Firewood.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Inventory.h"
#include "KawaCharacter.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInterface.h"
#include "NewrozAtesi.h"
#include "PlanData.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"

DEFINE_LOG_CATEGORY_STATIC(LogFirewood, Log, All);

// Named, not anonymous: file-local names of different files must not meet when the module is compiled as one unit
namespace Woodland
{
	// Metres from the middle of the gardens: far enough apart to be a walk, near enough to be found
	constexpr double Nearest = 10.0;
	constexpr double Farthest = 48.0;
	constexpr double Apart = 12.0;
	// The plan's fire stands on the tower; a fire this close to that spot on the ground is that fire
	constexpr double FireReach = 3000.0;
	constexpr int32 Seed = 3232;
	// A gathered pile grows back only this far from Kawa (cm)
	constexpr double RegrowAway = 3000.0;

	// Length, lean and place of each log, in centimetres and degrees: three on the ground and two across them
	struct FLog { FVector Place; double Yaw; double Length; };
	const FLog Logs[] = {
		{FVector(0, -16, 9), 0, 95}, {FVector(4, 0, 9), 4, 105}, {FVector(-3, 16, 9), -5, 90},
		{FVector(0, -8, 25), 88, 80}, {FVector(6, 9, 25), 95, 70},
	};
}

AWoodPile::AWoodPile()
{
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cylinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
	int32 Index = 0;
	for (const Woodland::FLog& Log : Woodland::Logs)
	{
		UStaticMeshComponent* Part = CreateDefaultSubobject<UStaticMeshComponent>(*FString::Printf(TEXT("Log%d"), Index++));
		Part->SetupAttachment(RootComponent);
		Part->SetStaticMesh(Cylinder.Object);
		// The cylinder stands on end; pitched over it lies along X, then turns to its place in the pile
		Part->SetRelativeLocationAndRotation(Log.Place, FRotator(90, Log.Yaw, 0));
		Part->SetRelativeScale3D(FVector(0.16, 0.16, Log.Length / 100.0));
	}
}

void AWoodPile::BeginPlay()
{
	Super::BeginPlay();
	if (UMaterialInterface* Wood = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Malzemeler/MI_Wood.MI_Wood")))
	{
		for (UActorComponent* Part : GetComponents())
		{
			if (UStaticMeshComponent* Log = Cast<UStaticMeshComponent>(Part))
			{
				Log->SetMaterial(0, Wood);
			}
		}
	}
}

FText AWoodPile::EtkilesimYazisi() const
{
	return FText::FromString(TEXT("Odun topla"));
}

void AWoodPile::Etkiles(AKawaCharacter* Kawa)
{
	UInventory* Bag = GetGameInstance() ? GetGameInstance()->GetSubsystem<UInventory>() : nullptr;
	if (bTaken || !Bag || !Bag->Add(UFirewood::Item))
	{
		return;
	}
	SetTaken(true);
}

void AWoodPile::SetTaken(bool bNow)
{
	bTaken = bNow;
	SetActorHiddenInGame(bNow);
	SetActorEnableCollision(!bNow);
}

bool UFirewood::DoesSupportWorldType(const EWorldType::Type Type) const
{
	return Type == EWorldType::Game || Type == EWorldType::PIE;
}

void UFirewood::OnWorldBeginPlay(UWorld& World)
{
	Super::OnWorldBeginPlay(World);
	const TSharedPtr<FJsonObject> Plan = PlanData::Read(TEXT("harita.json"));
	const TSharedPtr<FJsonObject>* Places = nullptr;
	const TSharedPtr<FJsonObject>* Gardens = nullptr;
	const TSharedPtr<FJsonObject>* Tower = nullptr;
	if (!Plan || !Plan->TryGetObjectField(TEXT("yerler"), Places) || !(*Places)->TryGetObjectField(TEXT("hevsel"), Gardens))
	{
		UE_LOG(LogFirewood, Warning, TEXT("The plan has no Hevsel gardens (yerler.hevsel), so there is no wood to gather"));
		return;
	}
	if ((*Places)->TryGetObjectField(TEXT("keciBurcu"), Tower))
	{
		GreatFire = PlanData::Point(**Tower, 0.0);
	}
	double Water = -15.5;
	Plan->TryGetNumberField(TEXT("suSeviyesi"), Water);

	// Wood already carried came from these same piles, so a restart does not grow the gardens' supply:
	// that many piles start out gathered
	const UInventory* Bag = World.GetGameInstance() ? World.GetGameInstance()->GetSubsystem<UInventory>() : nullptr;
	const int32 Left = Piles - FMath::Min(Piles, Bag ? Bag->Count(Item) : 0);
	int32 Spots = 0;
	const FVector Middle = PlanData::Point(**Gardens, 0.0);
	FRandomStream Random(Woodland::Seed);
	TArray<FVector> Taken;
	// A fixed number of tries, so a map with no ground there ends with fewer piles instead of hanging
	for (int32 Try = 0; Try < 200 && Spots < Piles; ++Try)
	{
		const double Angle = Random.FRandRange(0.f, 2.f * UE_PI);
		const double Far = Random.FRandRange(Woodland::Nearest, Woodland::Farthest) * 100.0;
		const FVector Over = Middle + FVector(FMath::Cos(Angle) * Far, FMath::Sin(Angle) * Far, 5000.0);
		FHitResult Ground;
		const bool bCrowded = Taken.ContainsByPredicate([&Over](const FVector& Other) { return FVector::Dist2D(Over, Other) < Woodland::Apart * 100.0; });
		if (bCrowded || !World.LineTraceSingleByChannel(Ground, Over, Over - FVector(0, 0, 12000), ECC_WorldStatic) ||
			Ground.ImpactPoint.Z < (Water + 0.5) * 100.0 || Ground.ImpactNormal.Z < 0.85)
		{
			continue;
		}
		Taken.Add(Ground.ImpactPoint);
		AWoodPile* Pile = World.SpawnActor<AWoodPile>(AWoodPile::StaticClass(), Ground.ImpactPoint, FRotator(0, Random.FRandRange(0.f, 360.f), 0));
		if (Pile && ++Spots > Left)
		{
			Pile->SetTaken(true);
		}
	}
	Placed = FMath::Min(Spots, Left);
	// Wood given away on an errand or burnt in the great fire is gone from Kawa and from the gardens;
	// without regrowth the supply would run out and the great fire could never be fed again (#202)
	World.GetTimerManager().SetTimer(Regrowth, this, &UFirewood::Regrow, RegrowEvery, true);
	UE_LOG(LogFirewood, Log, TEXT("%d wood piles set out in Hevsel; the great fire takes %d"), Placed, Needed);
}

void UFirewood::Regrow()
{
	const UInventory* Bag = GetWorld()->GetGameInstance() ? GetWorld()->GetGameInstance()->GetSubsystem<UInventory>() : nullptr;
	const APawn* Kawa = UGameplayStatics::GetPlayerPawn(this, 0);
	int32 Out = 0;
	AWoodPile* Gone = nullptr;
	for (TActorIterator<AWoodPile> It(GetWorld()); It; ++It)
	{
		if (It->EtkilesimeAcik())
		{
			++Out;
		}
		// Not where Kawa would see it appear
		else if (!Kawa || FVector::Dist2D(It->GetActorLocation(), Kawa->GetActorLocation()) > Woodland::RegrowAway)
		{
			Gone = *It;
		}
	}
	Placed = Out;
	// One pile at a time, and only for wood that no longer exists anywhere: the total never passes Piles
	if (Gone && Out + (Bag ? Bag->Count(Item) : 0) < Piles)
	{
		Gone->SetTaken(false);
		++Placed;
	}
}

bool UFirewood::Feed(const ANewrozAtesi& Fire, AKawaCharacter* Kawa) const
{
	if (!GreatFire || FVector::Dist2D(Fire.GetActorLocation(), *GreatFire) > Woodland::FireReach)
	{
		return true;
	}
	UInventory* Bag = GetWorld()->GetGameInstance() ? GetWorld()->GetGameInstance()->GetSubsystem<UInventory>() : nullptr;
	// Without an inventory there is nothing to ask for, and the story must not get stuck on it
	if (!Bag || !Bag->Kind(Item))
	{
		return true;
	}
	const int32 Carried = Bag->Count(Item);
	if (Carried < Needed)
	{
		if (Kawa)
		{
			Kawa->Soyle(FText::FromString(TEXT("Kawa")), FText::FromString(FString::Printf(
				TEXT("Bu ateş için odun lazım: Hevsel’den %d odun daha topla (%d/%d)."), Needed - Carried, Carried, Needed)), 6.f);
		}
		return false;
	}
	return Bag->Remove(Item, Needed);
}
