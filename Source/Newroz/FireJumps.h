#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "FireJumps.generated.h"

class AKawaCharacter;
class ANewrozAtesi;
class SWidget;

/**
 * Jumping over the Newroz fire (#204): a row of small fires near Dört Yol. Taking off on one side of a
 * fire and landing on the other counts; jumps that follow each other build a streak. Landing in the fire
 * singes Kawa and ends it.
 *
 * The fires are set out at runtime on the first clear stretch of ground around the crossroads, so the map
 * file is not touched and the row finds its own place when the city around it changes.
 */
UCLASS()
class NEWROZ_API UFireJumps : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	static constexpr int32 Row = 3;

	virtual void OnWorldBeginPlay(UWorld& World) override;
	virtual void Deinitialize() override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(UFireJumps, STATGROUP_Tickables); }

	int32 FiresOut() const { return Fires.Num(); }
	int32 Streak() const { return Run; }
	int32 Best() const { return Top; }
	int32 Singes() const { return Burns; }
	const ANewrozAtesi* Fire(int32 Index) const { return Fires.IsValidIndex(Index) ? Fires[Index].Get() : nullptr; }

protected:
	virtual bool DoesSupportWorldType(const EWorldType::Type Type) const override;

private:
	TArray<TWeakObjectPtr<ANewrozAtesi>> Fires;
	/** The fire Kawa has been above since he last left the ground. */
	TWeakObjectPtr<ANewrozAtesi> Over;
	FVector TookOff = FVector::ZeroVector;
	bool bInAir = false;
	/** In the air because the fire threw him: that flight is not a jump. */
	bool bThrown = false;
	int32 Run = 0;
	int32 Top = 0;
	int32 Burns = 0;
	/** Seconds since the last clean jump, and how long the banner still shows. */
	float Since = 0.f;
	float Shown = 0.f;
	bool bHidden = false;
	FText Banner;
	TSharedPtr<SWidget> Widget;

	bool SetOut(UWorld& World);
	void Landed(AKawaCharacter& Kawa);
	void Say(const FText& What);
	TSharedRef<SWidget> Build();
};
