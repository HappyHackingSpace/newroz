#pragma once

#include "CoreMinimal.h"
#include "Etkilesimli.h"
#include "GameFramework/Actor.h"
#include "Subsystems/WorldSubsystem.h"
#include "Firewood.generated.h"

class AKawaCharacter;
class ANewrozAtesi;

/** A pile of cut wood in the Hevsel gardens; E puts it in the inventory and the pile is gone. */
UCLASS()
class NEWROZ_API AWoodPile : public AActor, public IEtkilesimli
{
	GENERATED_BODY()

public:
	AWoodPile();

	virtual FText EtkilesimYazisi() const override;
	virtual void Etkiles(AKawaCharacter* Kawa) override;
	virtual bool EtkilesimeAcik() const override { return !bTaken; }

	/** Gathered piles are kept, hidden: the wood grows back here once what was taken has been used. */
	void SetTaken(bool bNow);

protected:
	virtual void BeginPlay() override;

private:
	bool bTaken = false;
};

/**
 * Wood for the Newroz fire (#32): piles are set out in the Hevsel gardens when the map starts, and
 * the great fire at Keçi Burcu cannot be lit until Kawa has brought enough of them.
 * The piles are placed from the plan at runtime, so the map itself does not change.
 */
UCLASS()
class NEWROZ_API UFirewood : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	/** Pieces the great fire takes. */
	static constexpr int32 Needed = 5;
	static constexpr int32 Piles = 8;
	static inline const FName Item = TEXT("odun");

	virtual void OnWorldBeginPlay(UWorld& World) override;

	/**
	 * Asked by a fire about to be lit. The great fire takes its wood from Kawa and answers true, or
	 * tells him how much is missing and answers false; every other fire lights as it is.
	 */
	bool Feed(const ANewrozAtesi& Fire, AKawaCharacter* Kawa) const;

	int32 PilesOut() const { return Placed; }

	/** Seconds between two looks at whether a gathered pile can grow back. */
	static constexpr float RegrowEvery = 10.f;

protected:
	virtual bool DoesSupportWorldType(const EWorldType::Type Type) const override;

private:
	TOptional<FVector> GreatFire;
	int32 Placed = 0;
	FTimerHandle Regrowth;

	void Regrow();
};
