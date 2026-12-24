#include "Pigeons.h"

#include "Components/InstancedStaticMeshComponent.h"
#include "Dom/JsonObject.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInterface.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "UObject/ConstructorHelpers.h"

DEFINE_LOG_CATEGORY_STATIC(LogPigeons, Log, All);

namespace
{
	constexpr int32 BirdsPerFlock = 8;
	/** Lengths in centimetres, times in seconds. */
	constexpr double FlockRadius = 380.0;
	constexpr double AlarmDistance = 650.0;
	constexpr double CalmDistance = 1400.0;
	constexpr double MinAloft = 9.0;
	constexpr double RiseTime = 2.4;
	constexpr double LandTime = 3.2;
	constexpr double OrbitRadius = 900.0;
	constexpr double OrbitHeight = 1100.0;
	constexpr double OrbitSpeed = 0.85;
	constexpr double WalkSpeed = 35.0;
	/** Flocks this far from the player stand still: nobody can tell at that distance. */
	constexpr double SleepDistance = 15000.0;

	/** Plumage, linear: blue-grey for most, then white, dark and brown. */
	const FLinearColor Plumage[] = {
		{0.16f, 0.18f, 0.21f}, {0.16f, 0.18f, 0.21f}, {0.13f, 0.15f, 0.19f}, {0.55f, 0.55f, 0.53f}, {0.05f, 0.05f, 0.06f}, {0.2f, 0.13f, 0.09f},
	};

	FVector PlanToWorld(const FVector2D& Metres)
	{
		return FVector(Metres.X, Metres.Y, 0) * 100.0;
	}

	FVector2D PlanPoint(const FJsonObject& Object)
	{
		return FVector2D(Object.GetNumberField(TEXT("x")), Object.GetNumberField(TEXT("z")));
	}

	double Ease(double T)
	{
		T = FMath::Clamp(T, 0.0, 1.0);
		return T * T * (3 - 2 * T);
	}
}

UPigeons::UPigeons()
{
	static ConstructorHelpers::FObjectFinder<UStaticMesh> SphereMesh(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> ConeMesh(TEXT("/Engine/BasicShapes/Cone.Cone"));
	Sphere = SphereMesh.Object;
	Cone = ConeMesh.Object;
}

bool UPigeons::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UPigeons::OnWorldBeginPlay(UWorld& World)
{
	Super::OnWorldBeginPlay(World);
	FString Text;
	TSharedPtr<FJsonObject> Plan;
	if (!FFileHelper::LoadFileToString(Text, *(FPaths::ProjectDir() / TEXT("Veri/harita.json")))
		|| !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), Plan) || !Plan.IsValid())
	{
		UE_LOG(LogPigeons, Warning, TEXT("Veri/harita.json could not be read; no pigeons"));
		return;
	}
	// Loaded here and not in the constructor: what a class default holds cannot be rebuilt by
	// Araclar/build_feather.py in the same editor session. Config/DefaultGame.ini has the folder cooked.
	Feather = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Hayvanlar/M_Feather.M_Feather"));
	if (!Sphere || !Cone || !Feather)
	{
		UE_LOG(LogPigeons, Warning, TEXT("A pigeon mesh or the feather material is missing; no pigeons"));
		return;
	}

	// The streets are the one place the plan keeps clear of buildings
	const TSharedPtr<FJsonObject>* Places = nullptr;
	const TSharedPtr<FJsonObject>* Crossroads = nullptr;
	if (Plan->TryGetObjectField(TEXT("yerler"), Places) && (*Places)->TryGetObjectField(TEXT("dortYol"), Crossroads))
	{
		AddFlock(World, PlanPoint(**Crossroads) + FVector2D(-3, 2));
	}
	const TArray<TSharedPtr<FJsonValue>>* Roads = nullptr;
	if (Plan->TryGetArrayField(TEXT("yollar"), Roads))
	{
		for (const TSharedPtr<FJsonValue>& Value : *Roads)
		{
			const TSharedPtr<FJsonObject>& Road = Value->AsObject();
			const FVector2D From = PlanPoint(*Road->GetObjectField(TEXT("from")));
			const FVector2D To = PlanPoint(*Road->GetObjectField(TEXT("to")));
			const FVector2D Side = FVector2D(-(To - From).Y, (To - From).X).GetSafeNormal() * Road->GetNumberField(TEXT("width")) * 0.2;
			// A long street gets a flock toward each end, a short one a single flock
			if (FVector2D::Distance(From, To) > 200)
			{
				AddFlock(World, FMath::Lerp(From, To, 0.25) + Side);
				AddFlock(World, FMath::Lerp(From, To, 0.78) - Side);
			}
			else
			{
				AddFlock(World, FMath::Lerp(From, To, 0.5) + Side);
			}
		}
	}
	if (Flocks.IsEmpty())
	{
		return;
	}

	AActor* Holder = World.SpawnActor<AActor>();
	USceneComponent* Root = NewObject<USceneComponent>(Holder);
	Holder->SetRootComponent(Root);
	Root->RegisterComponent();
	const auto Shapes = [&](UStaticMesh* Mesh, bool bShadow)
	{
		auto* Component = NewObject<UInstancedStaticMeshComponent>(Holder);
		Component->SetStaticMesh(Mesh);
		Component->SetMaterial(0, Feather);
		Component->SetMobility(EComponentMobility::Movable);
		Component->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Component->SetCastShadow(bShadow);
		Component->SetNumCustomDataFloats(3);
		Component->SetupAttachment(Root);
		Component->RegisterComponent();
		return Component;
	};
	Rounds = Shapes(Sphere, true);
	// Wings and tail are too thin for a shadow anyone would miss
	Flats = Shapes(Cone, false);

	const int32 Birds = Flocks.Num() * BirdsPerFlock;
	RoundFrames.Init(FTransform::Identity, Birds * 2);
	FlatFrames.Init(FTransform::Identity, Birds * 3);
	Rounds->AddInstances(RoundFrames, false, true);
	Flats->AddInstances(FlatFrames, false, true);
	const auto Paint = [](UInstancedStaticMeshComponent& Component, int32 Instance, const FLinearColor& Color)
	{
		Component.SetCustomDataValue(Instance, 0, Color.R);
		Component.SetCustomDataValue(Instance, 1, Color.G);
		Component.SetCustomDataValue(Instance, 2, Color.B);
	};
	int32 Index = 0;
	for (const FFlock& Flock : Flocks)
	{
		for (const FBird& Bird : Flock.Birds)
		{
			const FLinearColor Color = Plumage[Random.RandRange(0, UE_ARRAY_COUNT(Plumage) - 1)];
			Paint(*Rounds, Index * 2, Color);
			Paint(*Rounds, Index * 2 + 1, Color * 0.7f);
			Paint(*Flats, Index * 3, Color * 0.8f);
			Paint(*Flats, Index * 3 + 1, Color * 0.8f);
			Paint(*Flats, Index * 3 + 2, Color * 0.55f);
			Pose(Flock, Bird, Index++);
		}
	}
	Rounds->BatchUpdateInstancesTransforms(0, RoundFrames, true, false, true);
	Flats->BatchUpdateInstancesTransforms(0, FlatFrames, true, false, true);
	UE_LOG(LogPigeons, Log, TEXT("%d pigeons in %d flocks"), Birds, Flocks.Num());
}

void UPigeons::AddFlock(UWorld& World, const FVector2D& PlanMetres)
{
	FFlock& Flock = Flocks.AddDefaulted_GetRef();
	Flock.Centre = PlanToWorld(PlanMetres);
	// Stand on whatever the street is made of here: a plane today, a landscape tomorrow
	FHitResult Ground;
	if (World.LineTraceSingleByChannel(Ground, Flock.Centre + FVector(0, 0, 3000), Flock.Centre - FVector(0, 0, 3000), ECC_WorldStatic))
	{
		Flock.Centre.Z = Ground.ImpactPoint.Z;
	}
	Flock.Turn = Random.FRandRange(0.0, UE_DOUBLE_TWO_PI);
	for (int32 I = 0; I < BirdsPerFlock; ++I)
	{
		FBird& Bird = Flock.Birds.AddDefaulted_GetRef();
		Bird.Spot = SpotNear(Flock);
		Bird.Place = FVector(Bird.Spot, Flock.Centre.Z);
		Bird.Heading = Random.FRandRange(0.0, UE_DOUBLE_TWO_PI);
		Bird.Wait = Random.FRandRange(0.5, 4.0);
		Bird.Along = Random.FRandRange(-0.55, 0.55);
		Bird.Out = Random.FRandRange(-180.0, 180.0);
		Bird.Up = Random.FRandRange(-120.0, 160.0);
		Bird.Delay = Random.FRandRange(0.0, 0.6);
		Bird.Phase = Random.FRandRange(0.0, UE_DOUBLE_TWO_PI);
	}
}

FVector2D UPigeons::SpotNear(const FFlock& Flock)
{
	const double Angle = Random.FRandRange(0.0, UE_DOUBLE_TWO_PI);
	const double Reach = FlockRadius * FMath::Sqrt(Random.FRand());
	return FVector2D(Flock.Centre) + FVector2D(FMath::Cos(Angle), FMath::Sin(Angle)) * Reach;
}

FVector UPigeons::Seat(const FFlock& Flock, const FBird& Bird) const
{
	const double Angle = Flock.Turn + Bird.Along;
	const double Radius = OrbitRadius + Bird.Out;
	return Flock.Centre + FVector(FMath::Cos(Angle) * Radius, FMath::Sin(Angle) * Radius,
		OrbitHeight + Bird.Up + 70.0 * FMath::Sin(Angle * 3 + Bird.Phase));
}

void UPigeons::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (Flocks.IsEmpty() || !Rounds || !Flats)
	{
		return;
	}
	const APlayerController* Player = GetWorld()->GetFirstPlayerController();
	const APawn* Pawn = Player ? Player->GetPawn() : nullptr;
	if (!Pawn)
	{
		return;
	}
	const FVector2D Walker(Pawn->GetActorLocation());
	int32 Index = 0;
	bool bMoved = false;
	for (FFlock& Flock : Flocks)
	{
		const int32 FlockIndex = &Flock - Flocks.GetData();
		const double Distance = FVector2D::Distance(Walker, FVector2D(Flock.Centre));
		Flock.Clock += DeltaSeconds;
		switch (Flock.Mood)
		{
		case EMood::Ground:
			if (Distance < AlarmDistance)
			{
				Flock.Mood = EMood::Rising;
				Flock.Clock = 0;
				for (FBird& Bird : Flock.Birds)
				{
					Bird.From = Bird.Place;
				}
				UE_LOG(LogPigeons, Verbose, TEXT("flock %d takes off"), FlockIndex);
			}
			break;
		case EMood::Rising:
			if (Flock.Clock > RiseTime + 0.6)
			{
				Flock.Mood = EMood::Circling;
				Flock.Clock = 0;
			}
			break;
		case EMood::Circling:
			if (Flock.Clock > MinAloft && Distance > CalmDistance)
			{
				Flock.Mood = EMood::Landing;
				Flock.Clock = 0;
				for (FBird& Bird : Flock.Birds)
				{
					Bird.From = Bird.Place;
					Bird.Spot = SpotNear(Flock);
				}
				UE_LOG(LogPigeons, Verbose, TEXT("flock %d comes down"), FlockIndex);
			}
			break;
		case EMood::Landing:
			if (Flock.Clock > LandTime + 0.6)
			{
				Flock.Mood = EMood::Ground;
				UE_LOG(LogPigeons, Verbose, TEXT("flock %d is back on the ground"), FlockIndex);
			}
			break;
		}
		if (Flock.Mood == EMood::Ground && Distance > SleepDistance)
		{
			Index += Flock.Birds.Num();
			continue;
		}
		if (Flock.Mood != EMood::Ground)
		{
			Flock.Turn += OrbitSpeed * DeltaSeconds;
		}
		bMoved = true;
		for (FBird& Bird : Flock.Birds)
		{
			Move(Flock, Bird, DeltaSeconds);
			Pose(Flock, Bird, Index++);
		}
	}
	if (bMoved)
	{
		// Not marking the render state dirty: the instance data goes to the renderer on its own,
		// and the mark would rebuild both components' scene proxies every frame
		Rounds->BatchUpdateInstancesTransforms(0, RoundFrames, true, false, true);
		Flats->BatchUpdateInstancesTransforms(0, FlatFrames, true, false, true);
	}
}

void UPigeons::Move(FFlock& Flock, FBird& Bird, double DeltaSeconds)
{
	Bird.Phase += DeltaSeconds;
	const FVector Before = Bird.Place;
	switch (Flock.Mood)
	{
	case EMood::Ground:
		if (Bird.Wait > 0)
		{
			Bird.Wait -= DeltaSeconds;
			return;
		}
		{
			const FVector2D Ahead = Bird.Spot - FVector2D(Bird.Place);
			const double Left = Ahead.Size();
			if (Left < 4.0)
			{
				Bird.Wait = Random.FRandRange(1.5, 5.0);
				Bird.Spot = SpotNear(Flock);
				return;
			}
			Bird.Place += FVector(Ahead / Left * FMath::Min(Left, WalkSpeed * DeltaSeconds), 0);
		}
		break;
	case EMood::Rising:
		Bird.Place = FMath::Lerp(Bird.From, Seat(Flock, Bird), Ease((Flock.Clock - Bird.Delay) / RiseTime));
		break;
	case EMood::Circling:
		Bird.Place = Seat(Flock, Bird);
		break;
	case EMood::Landing:
		Bird.Place = FMath::Lerp(Bird.From, FVector(Bird.Spot, Flock.Centre.Z), Ease((Flock.Clock - Bird.Delay) / LandTime));
		break;
	}
	const FVector2D Step(Bird.Place - Before);
	if (Step.SizeSquared() > 1e-4)
	{
		Bird.Heading = FMath::Atan2(Step.Y, Step.X);
	}
}

void UPigeons::Pose(const FFlock& Flock, const FBird& Bird, int32 Index)
{
	const FTransform Frame(FRotator(0, FMath::RadiansToDegrees(Bird.Heading), 0), Bird.Place);
	const bool bAloft = Bird.Place.Z > Flock.Centre.Z + 3.0;
	// A standing bird dips its head to the ground a few times, then looks around
	const bool bPecking = !bAloft && Bird.Wait > 0 && FMath::Fmod(Bird.Phase, 3.2) < 1.6;
	const double Dip = bPecking ? FMath::Abs(FMath::Sin(Bird.Phase * 7.0)) : 0.0;
	const FVector Head = bAloft ? FVector(18, 0, 13) : FMath::Lerp(FVector(12, 0, 21), FVector(17, 0, 5), Dip);

	RoundFrames[Index * 2] = FTransform(FQuat::Identity, FVector(0, 0, 11), FVector(0.3, 0.15, 0.16)) * Frame;
	RoundFrames[Index * 2 + 1] = FTransform(FQuat::Identity, Head, FVector(0.085)) * Frame;
	// Wings and tail are flattened cones: the cone's axis (its Z) runs from the wide root to the tip.
	// The tail fans out backward, a folded wing points backward along the body.
	FlatFrames[Index * 3 + 2] = FTransform(FRotator(-90, 0, 0), FVector(-21, 0, 11), FVector(0.015, 0.1, 0.14)) * Frame;
	for (const int32 Side : {-1, 1})
	{
		FTransform Wing(FRotator(90, 0, 0), FVector(-4, Side * 7.5, 12), FVector(0.09, 0.03, 0.24));
		if (bAloft)
		{
			// Turned about the shoulder: the same turn places the wing and tilts it, so it cannot tear off
			const FQuat Beat(FVector::XAxisVector, Side * FMath::DegreesToRadians(55.0) * FMath::Sin(Bird.Phase * 30.0));
			const FQuat Outward = FQuat::FindBetweenNormals(FVector::ZAxisVector, FVector(0, Side, 0));
			Wing = FTransform(Beat * Outward, FVector(2, Side * 6, 14) + Beat.RotateVector(FVector(0, Side * 15, 0)), FVector(0.17, 0.012, 0.3));
		}
		FlatFrames[Index * 3 + (Side < 0 ? 0 : 1)] = Wing * Frame;
	}
}
