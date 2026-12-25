#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "TouchLook.generated.h"

/**
 * Turns the camera on a phone: a finger dragged anywhere on the screen that is not a control turns
 * the view with it, as far as it travels. The stick and the buttons are the engine's own touch
 * interface (Araclar/build_touch.py); a second stick for the camera would only turn at a set speed.
 * A subsystem rather than a part of the character, so it needs nothing from the pawn.
 */
UCLASS()
class NEWROZ_API UTouchLook : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void Tick(float DeltaSeconds) override;
	virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(UTouchLook, STATGROUP_Tickables); }

protected:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

private:
	/** The finger turning the camera, and where it was a frame ago. */
	int32 Finger = INDEX_NONE;
	FVector2D Last = FVector2D::ZeroVector;

	/** Which fingers were down a frame ago: only one that lands in the open takes the camera. */
	uint32 Down = 0;
};
