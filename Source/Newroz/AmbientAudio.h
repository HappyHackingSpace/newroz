#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "AmbientAudio.generated.h"

class ANewrozAtesi;
class UAudioComponent;
class USoundAttenuation;
class USoundBase;

/**
 * The world's own sounds: the player's footsteps, sharp on the stone inside the walls and dull on
 * the earth outside, over a bed of wind, and the places that can be heard before they are seen:
 * lit Newroz fires, the smith's hammer at the Demirhane, the murmur of people nearby and the Dicle.
 * The sounds are synthesised by Araclar/build_audio.py.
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

	/** Silences the smith heard from the Demirhane while the player works the anvil there. */
	void HushSmith(bool bHush) { bSmithHushed = bHush; }

protected:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

private:
	UPROPERTY()
	TArray<TObjectPtr<USoundBase>> Stone;

	UPROPERTY()
	TArray<TObjectPtr<USoundBase>> Earth;

	UPROPERTY()
	TObjectPtr<UAudioComponent> Wind;

	UPROPERTY()
	TObjectPtr<USoundBase> FireSound;

	UPROPERTY()
	TObjectPtr<USoundBase> HammerSound;

	/** One voice each, moved to where its sound comes from: the nearest stretch of river, the people around. */
	UPROPERTY()
	TObjectPtr<UAudioComponent> Water;

	UPROPERTY()
	TObjectPtr<UAudioComponent> Crowd;

	UPROPERTY()
	TMap<TObjectPtr<ANewrozAtesi>, TObjectPtr<UAudioComponent>> Fires;

	UPROPERTY()
	TObjectPtr<USoundAttenuation> Near;

	UPROPERTY()
	TObjectPtr<USoundAttenuation> Far;

	/** The Dicle's course at water level and the smithy, in world centimetres. */
	TArray<FVector> River;
	TOptional<FVector> Smithy;

	/** Seconds until the places are looked at again, and until the next hammer blow. */
	float PlacesIn = 0.f;
	/** How much of the world outside is heard: less inside a room. */
	float Outside = 1.f;
	float HammerIn = 0.f;
	int32 Blow = 0;
	bool bSmithHushed = false;

	void LoadPlaces();
	void UpdatePlaces(const FVector& Listener, float DeltaSeconds);
	USoundAttenuation* Falloff(float Inner, float Distance);

	/** Outer wall in world centimetres; empty when the map has no walls, and then all ground is stone. */
	TArray<FVector2D> Walls;

	/** Ground covered since the last step, in centimetres. */
	double Covered = 0.0;

	FVector2D LastPlace = FVector2D::ZeroVector;

	int32 LastVariation = INDEX_NONE;
};
