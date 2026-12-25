#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "PadHints.generated.h"

/**
 * Which device the player is using right now, so the hints on screen name its buttons (#54).
 * The last key pressed decides: a pad button or a pushed stick turns the hints to the pad's names
 * (Xbox letters: A, B, X, Y), a keyboard key, the mouse or a touch turns them back.
 */
UCLASS()
class NEWROZ_API UPadHints : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(UPadHints, STATGROUP_Tickables); }

	bool OnPad() const { return bPad; }

	/** The hint for the device in use. Safe with no world or no subsystem: the keyboard's hint. */
	static const TCHAR* Pick(const UObject* WorldContext, const TCHAR* Keyboard, const TCHAR* Pad);

protected:
	virtual bool DoesSupportWorldType(const EWorldType::Type Type) const override;

private:
	bool bPad = false;
};
