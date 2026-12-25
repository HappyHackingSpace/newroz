#include "AmbientAudio.h"

#include "Components/AudioComponent.h"
#include "Dom/JsonObject.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "HalkKarakteri.h"
#include "Kismet/GameplayStatics.h"
#include "KitKarakter.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "NewrozAtesi.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundBase.h"
#include "SurWalls.h"

DEFINE_LOG_CATEGORY_STATIC(LogAmbientAudio, Log, All);

namespace
{
	constexpr int32 Variations = 4;
	constexpr float WindVolume = 0.22f;
	// A step every 0.9 m at a slow walk, 1.25 m at the jog and 1.85 m at the sprint
	constexpr double StrideBase = 60.0;
	constexpr double StridePerSpeed = 0.19;
	constexpr double SlowestStep = 60.0;
	constexpr double JogSpeed = 340.0;
	constexpr double SprintSpeed = 650.0;

	// The web version's reach for the crowd: people within 28 m count, three or four close by are a full murmur
	constexpr double CrowdReach = 2800.0;
	constexpr double FullCrowd = 3.5;
	constexpr float CrowdVolume = 0.5f;
	constexpr float WaterVolume = 0.6f;
	constexpr float FireVolume = 0.55f;
	constexpr float HammerVolume = 0.5f;
	constexpr float PlacesEvery = 0.25f;
	// Three blows and a breath, the rhythm of a smith drawing out iron
	constexpr float BlowGap = 0.55f;
	constexpr float BlowRest = 2.4f;
	// The smithy, the crowd and the river carry this far: full within the first, gone past the sum
	constexpr float FarInner = 1500.f;
	constexpr float FarReach = 9000.f;

	TSharedPtr<FJsonObject> ReadData(const TCHAR* File)
	{
		FString Text;
		TSharedPtr<FJsonObject> Root;
		if (!FFileHelper::LoadFileToString(Text, *(FPaths::ProjectDir() / TEXT("Veri") / File)) ||
			!FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), Root))
		{
			return nullptr;
		}
		return Root;
	}

	/** A point of the plan, whose x and z are metres on the ground, at Height metres. */
	FVector PlanPoint(const FJsonObject& Point, double Height)
	{
		return FSurPlan::ToWorld(FVector2D(Point.GetNumberField(TEXT("x")), Point.GetNumberField(TEXT("z"))), Height);
	}

	bool Inside(const FVector2D& P, const TArray<FVector2D>& Polygon)
	{
		bool bInside = false;
		for (int32 I = 0, J = Polygon.Num() - 1; I < Polygon.Num(); J = I++)
		{
			const FVector2D& A = Polygon[I];
			const FVector2D& B = Polygon[J];
			if ((A.Y > P.Y) != (B.Y > P.Y) && P.X < (B.X - A.X) * (P.Y - A.Y) / (B.Y - A.Y) + A.X)
			{
				bInside = !bInside;
			}
		}
		return bInside;
	}
}

bool UAmbientAudio::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UAmbientAudio::OnWorldBeginPlay(UWorld& World)
{
	Super::OnWorldBeginPlay(World);
	for (int32 I = 0; I < Variations; ++I)
	{
		// Missing sounds leave the game silent rather than failing: the script may not have been run yet
		if (USoundBase* Sound = LoadObject<USoundBase>(nullptr, *FString::Printf(TEXT("/Game/Sesler/S_StepStone_%d.S_StepStone_%d"), I, I)))
		{
			Stone.Add(Sound);
		}
		if (USoundBase* Sound = LoadObject<USoundBase>(nullptr, *FString::Printf(TEXT("/Game/Sesler/S_StepEarth_%d.S_StepEarth_%d"), I, I)))
		{
			Earth.Add(Sound);
		}
	}
	if (TActorIterator<ASurWalls> It(&World); It)
	{
		for (const FVector2D& Corner : It->Plan.OuterWall)
		{
			Walls.Add(FVector2D(It->GetActorTransform().TransformPosition(FSurPlan::ToWorld(Corner))));
		}
	}
	if (USoundBase* Sound = LoadObject<USoundBase>(nullptr, TEXT("/Game/Sesler/S_Wind.S_Wind")))
	{
		Wind = UGameplayStatics::SpawnSound2D(&World, Sound, WindVolume, 1.f, 0.f, nullptr, false, false);
	}
	LoadPlaces();
	FireSound = LoadObject<USoundBase>(nullptr, TEXT("/Game/Sesler/S_Fire.S_Fire"));
	HammerSound = LoadObject<USoundBase>(nullptr, TEXT("/Game/Sesler/S_Hammer.S_Hammer"));
	Near = Falloff(300.f, 2200.f);
	Far = Falloff(FarInner, FarReach);
	// Both start silent and far away; UpdatePlaces brings them to where they belong
	if (USoundBase* Sound = River.IsEmpty() ? nullptr : LoadObject<USoundBase>(nullptr, TEXT("/Game/Sesler/S_Water.S_Water")))
	{
		Water = UGameplayStatics::SpawnSoundAtLocation(&World, Sound, River[0], FRotator::ZeroRotator, WaterVolume, 1.f, 0.f, Far, nullptr, false);
	}
	if (USoundBase* Sound = LoadObject<USoundBase>(nullptr, TEXT("/Game/Sesler/S_Crowd.S_Crowd")))
	{
		Crowd = UGameplayStatics::SpawnSoundAtLocation(&World, Sound, FVector::ZeroVector, FRotator::ZeroRotator, 1.f, 1.f, 0.f, Near, nullptr, false);
		if (Crowd)
		{
			Crowd->SetVolumeMultiplier(0.f);
		}
	}
	UE_LOG(LogAmbientAudio, Log, TEXT("%d stone and %d earth steps loaded, wind %s, %d wall corners, %d river points, smithy %s"),
		Stone.Num(), Earth.Num(), Wind ? TEXT("playing") : TEXT("missing"), Walls.Num(), River.Num(), Smithy ? TEXT("found") : TEXT("missing"));
}

USoundAttenuation* UAmbientAudio::Falloff(float Inner, float Distance)
{
	USoundAttenuation* Settings = NewObject<USoundAttenuation>(this);
	Settings->Attenuation.AttenuationShapeExtents = FVector(Inner);
	Settings->Attenuation.FalloffDistance = Distance;
	return Settings;
}

void UAmbientAudio::LoadPlaces()
{
	if (const TSharedPtr<FJsonObject> Plan = ReadData(TEXT("harita.json")))
	{
		const TArray<TSharedPtr<FJsonValue>>* Course = nullptr;
		double Level = 0.0;
		Plan->TryGetNumberField(TEXT("suSeviyesi"), Level);
		if (Plan->TryGetArrayField(TEXT("dicle"), Course))
		{
			for (const TSharedPtr<FJsonValue>& Point : *Course)
			{
				River.Add(PlanPoint(*Point->AsObject(), Level));
			}
		}
		const TSharedPtr<FJsonObject>* Places = nullptr;
		const TSharedPtr<FJsonObject>* Forge = nullptr;
		if (Plan->TryGetObjectField(TEXT("yerler"), Places) && (*Places)->TryGetObjectField(TEXT("demirhane"), Forge))
		{
			Smithy = PlanPoint(**Forge, 1.0);
		}
	}
}

void UAmbientAudio::UpdatePlaces(const FVector& Listener, float DeltaSeconds)
{
	UWorld* World = GetWorld();
	HammerIn -= DeltaSeconds;
	if (Smithy && HammerSound && HammerIn <= 0.f)
	{
		Blow = (Blow + 1) % 3;
		HammerIn = Blow == 0 ? BlowRest : BlowGap;
		// A one-shot out of earshot would only take a voice
		if (FVector::DistSquared(Listener, *Smithy) < FMath::Square(FarInner + FarReach))
		{
			UGameplayStatics::PlaySoundAtLocation(World, HammerSound, *Smithy, HammerVolume, FMath::FRandRange(0.94f, 1.06f), 0.f, Far);
		}
	}

	PlacesIn -= DeltaSeconds;
	if (PlacesIn > 0.f)
	{
		return;
	}
	PlacesIn = PlacesEvery;

	if (Water)
	{
		// The river is long and the voice is one: it sits on the stretch nearest the listener
		FVector Nearest = River[0];
		double Best = TNumericLimits<double>::Max();
		for (int32 I = 0; I + 1 < River.Num(); ++I)
		{
			const FVector Point = FMath::ClosestPointOnSegment(Listener, River[I], River[I + 1]);
			const double Distance = FVector::DistSquared(Listener, Point);
			if (Distance < Best)
			{
				Best = Distance;
				Nearest = Point;
			}
		}
		Water->SetWorldLocation(Nearest);
	}

	if (Crowd)
	{
		// The murmur comes from the people around, weighted by how near each one is
		double Weight = 0.0;
		FVector Centre = FVector::ZeroVector;
		for (TActorIterator<AHalkKarakteri> It(World); It; ++It)
		{
			const double Distance = FVector::Dist(Listener, It->GetActorLocation());
			if (Distance < CrowdReach)
			{
				const double W = 1.0 - Distance / CrowdReach;
				Weight += W;
				Centre += It->GetActorLocation() * W;
			}
		}
		Crowd->SetVolumeMultiplier(CrowdVolume * FMath::Min(1.0, Weight / FullCrowd));
		if (Weight > 0.0)
		{
			Crowd->SetWorldLocation(Centre / Weight);
		}
	}

	if (FireSound)
	{
		for (TActorIterator<ANewrozAtesi> It(World); It; ++It)
		{
			if (It->bYanik && !Fires.Contains(*It))
			{
				Fires.Add(*It, UGameplayStatics::SpawnSoundAttached(FireSound, It->GetRootComponent(), NAME_None, FVector::ZeroVector,
					EAttachLocation::KeepRelativeOffset, true, FireVolume, FMath::FRandRange(0.92f, 1.08f), FMath::FRandRange(0.f, 3.f), Near, nullptr, false));
				UE_LOG(LogAmbientAudio, Verbose, TEXT("Fire heard at %s"), *It->GetActorLocation().ToCompactString());
			}
		}
	}
}

void UAmbientAudio::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	const UWorld* World = GetWorld();
	const APlayerController* Player = World ? World->GetFirstPlayerController() : nullptr;
	const ACharacter* Walker = Player ? Cast<ACharacter>(Player->GetPawn()) : nullptr;
	if (!Walker)
	{
		return;
	}
	UpdatePlaces(Walker->GetActorLocation(), DeltaSeconds);
	const AKitKarakter* Body = Cast<AKitKarakter>(Walker);
	// A roll slides along the ground at speed without a foot being put down
	if (!Walker->GetCharacterMovement()->IsMovingOnGround() || (Body && Body->Mesgul()))
	{
		return;
	}
	const double Speed = Walker->GetVelocity().Size2D();
	const double Stride = StrideBase + StridePerSpeed * Speed;
	if (Speed < SlowestStep)
	{
		// Standing still: the next step comes half a stride after setting off, not a full one
		Covered = Stride / 2;
		LastPlace = FVector2D(Walker->GetActorLocation());
		return;
	}
	// Ground actually covered: a walker pushing against a wall keeps its speed but goes nowhere
	const FVector2D Here(Walker->GetActorLocation());
	Covered += FMath::Min(FVector2D::Distance(Here, LastPlace), Speed * DeltaSeconds * 2);
	LastPlace = Here;
	if (Covered < Stride)
	{
		return;
	}
	// What was covered beyond the stride counts towards the next step, or the pace would depend on the frame rate
	Covered = FMath::Min(Covered - Stride, Stride / 2);

	const FVector Feet = Walker->GetActorLocation() - FVector(0, 0, Walker->GetSimpleCollisionHalfHeight());
	const bool bStone = Walls.IsEmpty() || Inside(FVector2D(Feet), Walls);
	UE_LOG(LogAmbientAudio, Verbose, TEXT("Step on %s at %.0f cm/s"), bStone ? TEXT("stone") : TEXT("earth"), Speed);
	const TArray<TObjectPtr<USoundBase>>& Sounds = bStone ? Stone : Earth;
	if (Sounds.IsEmpty())
	{
		return;
	}
	// Never the same variation twice in a row: a repeated sample is what makes steps sound mechanical
	int32 Variation = FMath::RandHelper(Sounds.Num());
	if (Variation == LastVariation)
	{
		Variation = (Variation + 1) % Sounds.Num();
	}
	LastVariation = Variation;
	// The web version's mix: a running step lands harder and a little brighter
	const float Run = FMath::GetMappedRangeValueClamped(FVector2D(JogSpeed, SprintSpeed), FVector2D(0.0, 1.0), Speed);
	const float Volume = (bStone ? 0.55f : 0.45f) * (0.85f + 0.45f * Run) * FMath::FRandRange(0.85f, 1.15f);
	const float Pitch = FMath::FRandRange(0.85f, 1.15f) + 0.12f * Run;
	UGameplayStatics::PlaySoundAtLocation(World, Sounds[Variation], Feet, Volume, Pitch);
}
