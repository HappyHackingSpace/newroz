#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "Weather.generated.h"

class APostProcessVolume;
class UAudioComponent;
class UExponentialHeightFogComponent;
class UInstancedStaticMeshComponent;

enum class EWeather : uint8 { Clear, Rain, Mist, Dust };

/**
 * Spring weather over the city (#38): it clears, rains, mists over or blows dust, and turns from
 * one to the next slowly enough that nobody sees it switch. It thickens and colours the map's
 * height fog, grades the picture, and in rain draws streaks around the camera and plays the rain.
 * It never touches the sun or the sky light, so a day-night cycle can own those.
 *
 * Config/DefaultGame.ini → [/Script/Newroz.Weather], or in game: newroz.Hava acik|yagmur|sis|toz
 */
UCLASS(Config = Game)
class NEWROZ_API UWeather : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	/** Minutes one kind of weather lasts on average; 0 keeps the weather as it is. */
	UPROPERTY(Config)
	float ChangeMinutes = 6.f;

	/** Seconds a change takes from one weather to the next. */
	UPROPERTY(Config)
	float TurnSeconds = 25.f;

	virtual void OnWorldBeginPlay(UWorld& World) override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(UWeather, STATGROUP_Tickables); }

	/** The weather it is turning to, or already is. */
	EWeather Now() const { return Target; }
	/** Turns to this weather from now; the timetable carries on after it. */
	void Set(EWeather Next);
	/** How much of each is in the air, 0 to 1. */
	float Rainfall() const { return Rain; }
	float Mistiness() const { return Mist; }
	float Dustiness() const { return Dust; }
	/** Streaks drawn at full rain, by effects quality. */
	int32 MostDrops() const { return Seeds.Num(); }

	static const TCHAR* Name(EWeather Kind);

protected:
	virtual bool DoesSupportWorldType(const EWorldType::Type Type) const override;

private:
	TWeakObjectPtr<UExponentialHeightFogComponent> Fog;
	TWeakObjectPtr<APostProcessVolume> Grade;
	UPROPERTY(Transient) TObjectPtr<UInstancedStaticMeshComponent> Drops;
	UPROPERTY(Transient) TObjectPtr<UAudioComponent> RainSound;
	/** Where each streak sits in the box that follows the camera, and how far through its fall it starts. */
	TArray<FVector> Seeds;
	TArray<FTransform> Places;
	FRandomStream Chance;
	FLinearColor ClearFog = FLinearColor::Black;
	float ClearDensity = 0.02f;
	double Clock = 0.0;
	double NextChange = 0.0;
	EWeather Target = EWeather::Clear;
	float Rain = 0.f;
	float Mist = 0.f;
	float Dust = 0.f;
	int32 Shown = 0;

	void Timetable();
	void Air();
	void Fall();
};
