#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "PlaceCards.generated.h"

class SWidget;

/** What the card of one place says; all of it comes from Veri/hikaye.json → yerler. */
struct FPlaceCard
{
	FString Name;
	FString Text;
	FString Year;
	FString Builder;
	FString Source;
	FVector2D Where = FVector2D::ZeroVector;
	double Radius = 0.0;
};

/**
 * The history corner (#50): while Kawa stands at a place whose history is on record, a hint offers its card,
 * and B (D-pad left on a gamepad, a tap on phones) opens it: when it was built, by whom, a short text and the source.
 * Places without a source get no card, so nothing unverified is shown as history; what the game
 * makes up about a place goes in its `kurgu` field, which the card leaves out.
 */
UCLASS()
class NEWROZ_API UPlaceCards : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void OnWorldBeginPlay(UWorld& World) override;
	virtual void Deinitialize() override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(UPlaceCards, STATGROUP_Tickables); }

	/** The place Kawa stands at, when it has a card. */
	const FPlaceCard* Here() const { return Places.IsValidIndex(Current) ? &Places[Current] : nullptr; }
	bool IsOpen() const { return bOpen && Here(); }
	void Toggle() { bOpen = !bOpen && Here(); }
	int32 Num() const { return Places.Num(); }

	/** The card whose ground covers the point (in centimetres); the tightest fit wins where places nest. */
	int32 At(const FVector& Point) const;

protected:
	virtual bool DoesSupportWorldType(const EWorldType::Type Type) const override;

private:
	TArray<FPlaceCard> Places;
	int32 Current = INDEX_NONE;
	bool bOpen = false;
	bool bHidden = false;
	TSharedPtr<SWidget> Widget;

	void Load();
	TSharedRef<SWidget> Build();
};
