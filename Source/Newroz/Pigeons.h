#pragma once

#include "CoreMinimal.h"
#include "BirdDrawer.h"
#include "Subsystems/WorldSubsystem.h"
#include "Pigeons.generated.h"

/**
 * Flocks of pigeons at the crossroads and along the streets of the plan. They peck and wander,
 * take off together when the player walks into them, circle overhead and land again once the
 * street is clear. FBirdDrawer draws all flocks together, one instanced mesh for the birds on the
 * ground and one for those in the air; nothing is placed in the map.
 */
UCLASS()
class NEWROZ_API UPigeons : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void OnWorldBeginPlay(UWorld& World) override;
	virtual void Tick(float DeltaSeconds) override;
	virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(UPigeons, STATGROUP_Tickables); }

protected:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

private:
	enum class EMood : uint8
	{
		Ground,
		Rising,
		Circling,
		Landing,
	};

	struct FBird
	{
		FVector Place = FVector::ZeroVector;
		double Heading = 0;
		/** Ground spot it walks to or lands on. */
		FVector2D Spot = FVector2D::ZeroVector;
		/** Seconds it stays where it is, pecking, before it picks another spot. */
		double Wait = 0;
		/** Where its rise or its landing began. */
		FVector From = FVector::ZeroVector;
		/** Its seat in the circling flock: along the orbit (radians), outward and upward (cm). */
		double Along = 0;
		double Out = 0;
		double Up = 0;
		/** Seconds it lags behind the flock, so they do not move as one. */
		double Delay = 0;
		double Phase = 0;
		/** Where its legs are in their stride (radians), and how it leans in the air (degrees). */
		double Stride = 0;
		double Climb = 0;
		double Bank = 0;
	};

	struct FFlock
	{
		FVector Centre = FVector::ZeroVector;
		EMood Mood = EMood::Ground;
		double Clock = 0;
		double Turn = 0;
		TArray<FBird> Birds;
	};

	void AddFlock(UWorld& World, const FVector2D& PlanMetres);
	void Move(FFlock& Flock, FBird& Bird, double DeltaSeconds);
	void Pose(const FFlock& Flock, const FBird& Bird, int32 Index);
	/** Leans the bird into its flight path; Step is how far it came this frame. */
	void Lean(const FFlock& Flock, FBird& Bird, const FVector& Step, double DeltaSeconds) const;
	FVector Seat(const FFlock& Flock, const FBird& Bird) const;
	FVector2D SpotNear(const FFlock& Flock);

	TArray<FFlock> Flocks;
	FRandomStream Random{1453};

	UPROPERTY()
	FBirdDrawer Drawer;
};
