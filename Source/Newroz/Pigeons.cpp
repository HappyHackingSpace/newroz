#include "Pigeons.h"

#include "Components/SceneComponent.h"
#include "Dom/JsonObject.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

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

	/** Ground covered by one step of each leg. */
	constexpr double StrideLength = 15.0;
	/** From the feet of a standing bird to the middle of its body, where a flying one is measured from. */
	constexpr double BodyHeight = 12.5;

	/** Plumage, linear, and how much of it covers the blue-grey of the texture: most keep that, then dark, white and brown. */
	const struct { FLinearColor Color; float Share; } Plumage[] = {
		{{1, 1, 1}, 0}, {{1, 1, 1}, 0}, {{1, 1, 1}, 0}, {{0.075f, 0.08f, 0.095f}, 0.8f}, {{0.62f, 0.61f, 0.58f}, 0.9f}, {{0.25f, 0.13f, 0.085f}, 0.8f},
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
	const int32 Birds = Flocks.Num() * BirdsPerFlock;
	if (!Drawer.Setup(*Holder, TEXT("Guvercin"), Birds))
	{
		Flocks.Empty();
		return;
	}
	int32 Index = 0;
	for (const FFlock& Flock : Flocks)
	{
		for (const FBird& Bird : Flock.Birds)
		{
			const auto& Coat = Plumage[Random.RandRange(0, UE_ARRAY_COUNT(Plumage) - 1)];
			Drawer.Paint(Index, Bird.Phase / UE_DOUBLE_TWO_PI, Coat.Color, Coat.Share);
			Pose(Flock, Bird, Index++);
		}
	}
	Drawer.Flush();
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
	if (Flocks.IsEmpty())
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
		for (FBird& Bird : Flock.Birds)
		{
			Move(Flock, Bird, DeltaSeconds);
			Pose(Flock, Bird, Index++);
		}
	}
	Drawer.Flush();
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
			// The raised foot comes down
			Bird.Stride = FMath::FInterpConstantTo(Bird.Stride, FMath::RoundToDouble(Bird.Stride / UE_DOUBLE_PI) * UE_DOUBLE_PI, DeltaSeconds, 9.0);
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
	if (Flock.Mood == EMood::Ground)
	{
		Bird.Stride += Step.Size() / StrideLength * UE_DOUBLE_PI;
	}
	else
	{
		Lean(Flock, Bird, Bird.Place - Before, DeltaSeconds);
	}
}

void UPigeons::Lean(const FFlock& Flock, FBird& Bird, const FVector& Step, double DeltaSeconds) const
{
	// Climbing it points up its path; coming down it holds its body up and brakes with its wings
	double Climb = FMath::RadiansToDegrees(FMath::Atan2(Step.Z, FMath::Max(Step.Size2D(), 0.1))) * 0.6;
	if (Flock.Mood == EMood::Landing)
	{
		Climb = 30.0 * Ease((Flock.Clock - Bird.Delay) / LandTime * 2.0 - 1.0);
	}
	// The bank that holds a bird on the orbit: its pull over gravity
	const double Circle = Flock.Mood == EMood::Circling ? FMath::RadiansToDegrees(FMath::Atan(FMath::Square(OrbitSpeed) * OrbitRadius / 981.0)) : 0.0;
	Bird.Climb = FMath::FInterpTo(Bird.Climb, FMath::Clamp(Climb, -35.0, 50.0), DeltaSeconds, 4.0);
	Bird.Bank = FMath::FInterpTo(Bird.Bank, Circle, DeltaSeconds, 2.0);
}

void UPigeons::Pose(const FFlock& Flock, const FBird& Bird, int32 Index)
{
	FBirdPose Pose;
	Pose.bAloft = Bird.Place.Z > Flock.Centre.Z + 3.0;
	const double Yaw = FMath::RadiansToDegrees(Bird.Heading);
	if (Pose.bAloft)
	{
		Pose.Where = FTransform(FRotator(Bird.Climb, Yaw, Bird.Bank), Bird.Place + FVector(0, 0, BodyHeight));
		// Hard beats on the way up and to brake; round the circle it rests its wings now and then
		Pose.Effort = Flock.Mood == EMood::Circling ? Ease(0.5 + 1.6 * (FMath::Sin(Bird.Phase * 0.9 + Bird.Along * 6.0) + 0.55)) : 1.3;
	}
	else
	{
		Pose.Where = FTransform(FRotator(0, Yaw, 0), Bird.Place);
		// A standing bird dips its head to the ground a few times, then looks around
		const bool bPecking = Bird.Wait > 0 && FMath::Fmod(Bird.Phase, 3.2) < 1.6;
		Pose.Effort = bPecking ? FMath::Abs(FMath::Sin(Bird.Phase * 7.0)) : 0.0;
		Pose.Stride = Bird.Stride;
		// The nod of a walking pigeon: the head goes ahead and waits for the body, once a step
		Pose.Reach = Bird.Wait > 0 ? 0.0 : 1.3 * FMath::Sin(Bird.Stride * 2.0);
	}
	Drawer.Set(Index, Pose);
}
