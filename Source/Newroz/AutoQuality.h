#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "AutoQuality.generated.h"

/**
 * What the player's machine has been told so far, kept with the other user settings so a slow
 * machine does not stutter through the same steps on every launch.
 */
UCLASS(config = GameUserSettings)
class NEWROZ_API UAutoQualitySettings : public UObject
{
	GENERATED_BODY()

public:
	/** Off once the player picks a quality level by hand; a settings screen can turn it back on. */
	UPROPERTY(config)
	bool bAuto = true;

	/**
	 * The scalability levels found on the first run, group by group: the engine's defaults on a
	 * computer, the device profile's on a phone. Nobody chose them.
	 */
	UPROPERTY(config)
	FString Start;

	/** The levels as this last set them. Empty until the first step down. */
	UPROPERTY(config)
	FString Seen;

	/** The overall level this lowered to, or -1 before the first step. */
	UPROPERTY(config)
	int32 Level = INDEX_NONE;
};

/**
 * Steps the overall scalability level down when the game stays slow, so a weak computer or phone
 * ends up playable without the player finding the settings. It only ever lowers: raising again
 * would bounce between two levels on a machine that sits at the limit.
 */
UCLASS()
class NEWROZ_API UAutoQuality : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void OnWorldBeginPlay(UWorld& World) override;
	virtual void Tick(float DeltaSeconds) override;
	virtual bool IsTickableWhenPaused() const override { return false; }
	virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(UAutoQuality, STATGROUP_Tickables); }

protected:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

private:
	/** Seconds still to wait before measuring. */
	float Settling = 0.f;

	/** The window being measured: its seconds and its frames. */
	float Measured = 0.f;
	int32 Frames = 0;

	/** Long frames let off as hitches in the window being measured. */
	int32 Excused = 0;

	/** Whether the levels are still the ones nobody chose or the ones this set; stands down if not. */
	bool StillOurs(UAutoQualitySettings& Auto) const;
	void Lower(UAutoQualitySettings& Auto, int32 Level) const;
};
