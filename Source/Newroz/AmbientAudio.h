#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "AmbientAudio.generated.h"

class UAudioComponent;
class USoundBase;

/**
 * The world's own sounds: the player's footsteps, sharp on the stone inside the walls and dull on
 * the earth outside, over a bed of wind. The sounds are synthesised by Araclar/build_audio.py.
 * A subsystem rather than a part of the character, so any pawn the player controls is heard.
 */
UCLASS()
class NEWROZ_API UAmbientAudio : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void OnWorldBeginPlay(UWorld& World) override;
	virtual void Tick(float DeltaSeconds) override;
	virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(UAmbientAudio, STATGROUP_Tickables); }

protected:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

private:
	UPROPERTY()
	TArray<TObjectPtr<USoundBase>> Stone;

	UPROPERTY()
	TArray<TObjectPtr<USoundBase>> Earth;

	UPROPERTY()
	TObjectPtr<UAudioComponent> Wind;

	/** Outer wall in world centimetres; empty when the map has no walls, and then all ground is stone. */
	TArray<FVector2D> Walls;

	/** Ground covered since the last step, in centimetres. */
	double Covered = 0.0;

	FVector2D LastPlace = FVector2D::ZeroVector;

	int32 LastVariation = INDEX_NONE;
};
