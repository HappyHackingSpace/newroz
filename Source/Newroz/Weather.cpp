#include "Weather.h"

#include "Camera/PlayerCameraManager.h"
#include "Components/AudioComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/ExponentialHeightFog.h"
#include "Engine/PostProcessVolume.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/GameUserSettings.h"
#include "GameFramework/PlayerController.h"
#include "GunDongusu.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInterface.h"
#include "Sound/SoundBase.h"

DEFINE_LOG_CATEGORY_STATIC(LogWeather, Log, All);

// Named, not anonymous: file-local names of different files must not meet when the module is compiled as one unit
namespace Sky
{
	// Fog each weather adds to the map's own, and the colour it pulls the fog towards
	constexpr float RainFog = 0.06f;
	constexpr float MistFog = 0.11f;
	constexpr float DustFog = 0.08f;
	// The colours below are lit by day; at full night this much of them is left, or the air would glow in the dark
	constexpr float NightFog = 0.04f;
	// On a clear day haze veils what is far off, not the wall across the street; bad weather brings it up to the eye. In cm
	constexpr float ClearStart = 4000.f;
	const FLinearColor RainColour(0.40f, 0.44f, 0.50f);
	const FLinearColor MistColour(0.72f, 0.77f, 0.82f);
	const FLinearColor DustColour(0.80f, 0.56f, 0.28f);
	// What each does to the picture: (red, green, blue gain, saturation)
	const FVector4 RainGrade(0.66, 0.71, 0.78, 0.72);
	const FVector4 MistGrade(0.90, 0.93, 0.96, 0.70);
	const FVector4 DustGrade(0.98, 0.84, 0.62, 0.80);

	// The box of rain that follows the camera (cm), the speed of a drop and how far the wind carries it per metre fallen
	constexpr double BoxWide = 1800.0;
	constexpr double BoxTall = 1100.0;
	constexpr double FallSpeed = 950.0;
	constexpr double StreakLong = 55.0;
	constexpr double TooClose = 260.0;
	const FVector2D Slant(0.16, 0.07);
	// Streaks at full rain for effects quality 0 (low, phones) to 4
	const int32 DropsByQuality[] = {200, 450, 800, 1200, 1200};

	// Out of ten: mostly clear, as a spring day in the city is, with rain the usual change
	const EWeather Odds[] = {EWeather::Clear, EWeather::Clear, EWeather::Clear, EWeather::Clear, EWeather::Clear,
		EWeather::Rain, EWeather::Rain, EWeather::Rain, EWeather::Mist, EWeather::Dust};

	FAutoConsoleCommandWithWorldAndArgs SetWeather(TEXT("newroz.Hava"), TEXT("Havayı değiştirir: acik | yagmur | sis | toz"),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			UWeather* Weather = World ? World->GetSubsystem<UWeather>() : nullptr;
			if (!Weather || Args.IsEmpty())
			{
				return;
			}
			for (const EWeather Kind : {EWeather::Clear, EWeather::Rain, EWeather::Mist, EWeather::Dust})
			{
				if (Args[0].Equals(UWeather::Name(Kind), ESearchCase::IgnoreCase))
				{
					Weather->Set(Kind);
				}
			}
		}));
}

const TCHAR* UWeather::Name(EWeather Kind)
{
	return Kind == EWeather::Rain ? TEXT("yagmur") : Kind == EWeather::Mist ? TEXT("sis") : Kind == EWeather::Dust ? TEXT("toz") : TEXT("acik");
}

bool UWeather::DoesSupportWorldType(const EWorldType::Type Type) const
{
	return Type == EWorldType::Game || Type == EWorldType::PIE;
}

void UWeather::OnWorldBeginPlay(UWorld& World)
{
	Super::OnWorldBeginPlay(World);
	if (TActorIterator<AExponentialHeightFog> It(&World); It)
	{
		Fog = It->GetComponent();
		ClearDensity = Fog->FogDensity;
		ClearFog = Fog->FogInscatteringLuminance;
		// Sun and lamps light the haze itself. Phones have no volumetric fog, and low effects quality turns it off with r.VolumetricFog
		Fog->SetVolumetricFog(World.GetFeatureLevel() >= ERHIFeatureLevel::SM5);
		Fog->SetVolumetricFogScatteringDistribution(0.6f);
		Fog->SetVolumetricFogDistance(9000.f);
	}

	// Lowest priority: anything else that grades the picture (a night exposure, photo mode) has the last word
	APostProcessVolume* Volume = World.SpawnActor<APostProcessVolume>();
	Volume->bUnbound = true;
	Volume->Priority = -10.f;
	Volume->BlendWeight = 0.f;
	Volume->Settings.bOverride_ColorGain = true;
	Volume->Settings.bOverride_ColorSaturation = true;
	Grade = Volume;

	const int32 Quality = FMath::Clamp(GEngine && GEngine->GetGameUserSettings() ? GEngine->GetGameUserSettings()->GetVisualEffectQuality() : 1, 0, 4);
	UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
	UMaterialInterface* Water = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Efektler/Hava/M_Rain.M_Rain"));
	AActor* Holder = World.SpawnActor<AActor>();
	if (Cube && Water && Holder)
	{
		Drops = NewObject<UInstancedStaticMeshComponent>(Holder);
		Drops->SetStaticMesh(Cube);
		Drops->SetMaterial(0, Water);
		Drops->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Drops->SetCastShadow(false);
		Drops->SetMobility(EComponentMobility::Movable);
		Holder->SetRootComponent(Drops);
		Drops->RegisterComponent();
		FRandomStream Scatter(38);
		for (int32 I = 0; I < Sky::DropsByQuality[Quality]; ++I)
		{
			Seeds.Add(FVector(Scatter.FRandRange(0.f, Sky::BoxWide), Scatter.FRandRange(0.f, Sky::BoxWide), Scatter.FRandRange(0.f, Sky::BoxTall)));
		}
		Places.Init(FTransform(FQuat::Identity, FVector::ZeroVector, FVector::ZeroVector), Seeds.Num());
		Drops->AddInstances(Places, false, true);
	}
	if (USoundBase* Sound = LoadObject<USoundBase>(nullptr, TEXT("/Game/Sesler/S_Rain.S_Rain")))
	{
		RainSound = UGameplayStatics::CreateSound2D(&World, Sound, 1.f, 1.f, 0.f, nullptr, false, false);
	}

	// A different day each time the game starts, but one that can be replayed from its seed in the log
	Chance.Initialize(int32(FDateTime::UtcNow().GetTicks() & 0x7fffffff));
	NextChange = ChangeMinutes * 60.0 * Chance.FRandRange(0.5f, 1.0f);
	UE_LOG(LogWeather, Log, TEXT("Weather starts clear (seed %d, fog %s, %d streaks at full rain)"), Chance.GetInitialSeed(), Fog.IsValid() ? TEXT("found") : TEXT("missing"), Seeds.Num());
}

void UWeather::Set(EWeather Next)
{
	if (Next != Target)
	{
		UE_LOG(LogWeather, Log, TEXT("Weather turns from %s to %s"), Name(Target), Name(Next));
	}
	Target = Next;
	NextChange = Clock + ChangeMinutes * 60.0 * Chance.FRandRange(0.6f, 1.4f);
}

void UWeather::Timetable()
{
	if (ChangeMinutes <= 0.f || Clock < NextChange)
	{
		return;
	}
	// Never straight from one bad weather into another: it clears first, as it does outside
	Set(Target != EWeather::Clear ? EWeather::Clear : Sky::Odds[Chance.RandRange(0, UE_ARRAY_COUNT(Sky::Odds) - 1)]);
}

void UWeather::Air()
{
	if (UExponentialHeightFogComponent* Haze = Fog.Get())
	{
		Haze->SetFogDensity(ClearDensity + Sky::RainFog * Rain + Sky::MistFog * Mist + Sky::DustFog * Dust);
		const float Clear = FMath::Max(0.f, 1.f - Rain - Mist - Dust);
		// Thin on a clear day, full in bad weather. It is never switched on or off with the weather: that shows as a jump
		Haze->SetVolumetricFogExtinctionScale(FMath::Lerp(1.f, 0.5f, Clear));
		const UGunDongusu* Day = GetWorld()->GetSubsystem<UGunDongusu>();
		const float Lit = Day ? FMath::Lerp(1.f, Sky::NightFog, Day->Gece()) : 1.f;
		Haze->SetFogInscatteringColor(ClearFog * Clear + (Sky::RainColour * Rain + Sky::MistColour * Mist + Sky::DustColour * Dust) * Lit);
		Haze->SetStartDistance(Sky::ClearStart * Clear);
	}
	if (APostProcessVolume* Volume = Grade.Get())
	{
		const float Any = FMath::Min(1.f, Rain + Mist + Dust);
		const FVector4 Look = Any > KINDA_SMALL_NUMBER ? (Sky::RainGrade * Rain + Sky::MistGrade * Mist + Sky::DustGrade * Dust) / (Rain + Mist + Dust) : FVector4(1, 1, 1, 1);
		Volume->Settings.ColorGain = FVector4(Look.X, Look.Y, Look.Z, 1.0);
		Volume->Settings.ColorSaturation = FVector4(Look.W, Look.W, Look.W, 1.0);
		Volume->BlendWeight = Any;
	}
	if (RainSound)
	{
		if (Rain > 0.01f && !RainSound->IsPlaying())
		{
			RainSound->Play();
		}
		else if (Rain <= 0.01f && RainSound->IsPlaying())
		{
			RainSound->Stop();
		}
		RainSound->SetVolumeMultiplier(FMath::Max(Rain, 0.001f));
	}
}

void UWeather::Fall()
{
	const APlayerController* Player = GetWorld()->GetFirstPlayerController();
	if (!Drops || !Player || !Player->PlayerCameraManager)
	{
		return;
	}
	// No rain in the temple room, which stands closed high above the city (#167)
	const bool bIndoors = Player->PlayerCameraManager->GetCameraLocation().Z > 20000.0;
	const int32 Wanted = bIndoors ? 0 : FMath::RoundToInt32(Seeds.Num() * Rain);
	if (Wanted == 0 && Shown == 0)
	{
		return;
	}
	const FVector Eye = Player->PlayerCameraManager->GetCameraLocation();
	const FVector Corner = Eye - FVector(Sky::BoxWide / 2, Sky::BoxWide / 2, Sky::BoxTall * 0.45);
	// Up along the path it came down: a drop moves by (Slant, -1), so its tail points to (-Slant, 1)
	const FQuat Lean = FRotationMatrix::MakeFromZ(FVector(-Sky::Slant.X, -Sky::Slant.Y, 1.0)).ToQuat();
	const FVector Thin(0.005, 0.005, Sky::StreakLong / 100.0);
	for (int32 I = 0; I < Seeds.Num(); ++I)
	{
		if (I >= Wanted)
		{
			Places[I].SetScale3D(FVector::ZeroVector);
			continue;
		}
		const double Fallen = FMath::Fmod(Seeds[I].Z + Clock * Sky::FallSpeed, Sky::BoxTall);
		// Each drop keeps its place in the world and is carried over to the far side when the camera leaves it behind
		const auto Wrap = [](double Value, double From, double Size) { return From + FMath::Fmod(FMath::Fmod(Value - From, Size) + Size, Size); };
		const FVector At(
			Wrap(Seeds[I].X + Fallen * Sky::Slant.X, Corner.X, Sky::BoxWide),
			Wrap(Seeds[I].Y + Fallen * Sky::Slant.Y, Corner.Y, Sky::BoxWide),
			Corner.Z + Sky::BoxTall - Fallen);
		// A streak right in front of the lens would be a white bar across the picture
		Places[I] = FTransform(Lean, At, FVector::DistSquared(At, Eye) < FMath::Square(Sky::TooClose) ? FVector::ZeroVector : Thin);
	}
	Drops->BatchUpdateInstancesTransforms(0, Places, true, true, true);
	Shown = Wanted;
}

void UWeather::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	Clock += DeltaTime;
	Timetable();
	const float Turn = DeltaTime / FMath::Max(TurnSeconds, 0.1f);
	Rain = FMath::FInterpConstantTo(Rain, Target == EWeather::Rain ? 1.f : 0.f, 1.f, Turn);
	Mist = FMath::FInterpConstantTo(Mist, Target == EWeather::Mist ? 1.f : 0.f, 1.f, Turn);
	Dust = FMath::FInterpConstantTo(Dust, Target == EWeather::Dust ? 1.f : 0.f, 1.f, Turn);
	Air();
	Fall();
}
