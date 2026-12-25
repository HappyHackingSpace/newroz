#pragma once

#include "CoreMinimal.h"
#include "Etkilesimli.h"
#include "GameFramework/Actor.h"
#include "Subsystems/WorldSubsystem.h"
#include "Tavla.h"
#include "TavlaTable.generated.h"

class AKitKarakter;
class APlayerController;
class SWidget;
class UCameraComponent;
class UMaterialInstanceDynamic;
class UMaterialInterface;
class UStaticMesh;
class UStaticMeshComponent;

/**
 * A tavla table with a townsperson waiting at it (#107). Sitting down (E) starts a game against
 * them, or picks up the one left unfinished; the rules are FTavlaGame's. The board is played with
 * the mouse or a finger (a checker, then where it goes) or with the keys (choose a move, play it).
 */
UCLASS(NotPlaceable)
class NEWROZ_API ATavlaTable : public AActor, public IEtkilesimli
{
	GENERATED_BODY()

public:
	ATavlaTable();

	virtual void Tick(float DeltaSeconds) override;
	virtual FText EtkilesimYazisi() const override;
	virtual void Etkiles(AKawaCharacter* Kawa) override;
	virtual bool EtkilesimeAcik() const override { return !Playing(); }

	/** The one who plays the other side; set before the table is finished spawning. */
	FString RivalName;

	bool Playing() const { return Sitter.IsValid(); }
	const FTavlaGame* Game() const { return Match.Get(); }
	const AKitKarakter* Rival() const { return Opponent; }
	void Leave();

	/** A press on a point, FTavlaBoard::Bar or FTavlaBoard::Home in the player's count, or on nothing (INDEX_NONE). */
	void Press(int32 Place);
	/** The key that rolls, plays the chosen move and starts the next game. */
	void Confirm();
	/** Moves the choice on to the next or the last of the moves allowed. */
	void Cycle(int32 By);
	/** The move the keys would play now, if it is the player's to make. */
	const FTavlaStep* Chosen() const { return Allowed.IsValidIndex(Cursor) ? &Allowed[Cursor] : nullptr; }

	/**
	 * What a press on Place means while Among[Index] is chosen: true to play the step Index then names, otherwise
	 * Index may have moved to a step of the checker pressed. bByHand says whether the player picked the checker, or
	 * it is only the one offered first: a point where the offered step ends and another begins picks that other.
	 * A picked checker goes wherever either die takes it.
	 */
	static bool Answer(const TArray<FTavlaStep>& Among, int32& Index, bool& bByHand, int32 Place);

	/** Where the Index-th checker of Side lies on Place (in Side's own count), in the table's own space. */
	static FVector Slot(ETavlaSide Side, int32 Place, int32 Index);
	/** The place under a spot on the board (across, away from the player), in the player's count; INDEX_NONE off the board. */
	static int32 Pick(const FVector2D& Spot);

	FText Status() const;
	FText DiceLine() const;
	FText Hint() const;
	FText Score(ETavlaSide Side) const;
	/** What the one across the table has just said, while it is still worth showing. */
	FText Speech() const;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

private:
	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UCameraComponent> Camera;

	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Light;

	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Dark;

	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Points;

	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Dice;

	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Pips;

	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Marks;

	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Felt;

	UPROPERTY()
	TObjectPtr<UMaterialInterface> Paint;

	UPROPERTY()
	TArray<TObjectPtr<UMaterialInstanceDynamic>> Paints;

	UPROPERTY()
	TObjectPtr<AKitKarakter> Opponent;

	TUniquePtr<FTavlaGame> Match;
	TWeakObjectPtr<AKawaCharacter> Sitter;
	/** The controller that sat down, kept apart from the pawn so that everything is given back even if the pawn is gone. */
	TWeakObjectPtr<APlayerController> Guest;
	TSharedPtr<SWidget> Widget;
	TArray<FTavlaStep> Allowed;
	FTavlaTurn Plan;
	int32 Cursor = 0;
	bool bPicked = false;
	ETavlaSide Thrower = ETavlaSide::Player;
	float Wait = 0.f;
	float Seated = 0.f;
	float SaidFor = 0.f;
	FText Said;
	bool bPhoto = false;
	bool bFinger = false;
	bool bCursorWas = false;
	bool bHudWas = true;

	/** The checker on its way from one place to the next. */
	struct FFlight
	{
		ETavlaSide Side = ETavlaSide::Player;
		FVector From = FVector::ZeroVector;
		FVector To = FVector::ZeroVector;
		float Done = 1.f;
	};
	FFlight Flight;

	UStaticMeshComponent* Part(const TCHAR* Name, UStaticMesh* Mesh, const FVector& Place, const FVector& Size, UMaterialInterface* Look = nullptr);
	UMaterialInstanceDynamic* Colour(const FLinearColor& Tint, float Roughness);
	TSharedRef<SWidget> Build();
	FText RivalText() const { return FText::FromString(RivalName); }
	bool Mine() const { return Match && Match->Turn() == ETavlaSide::Player; }
	void Take(const FTavlaStep& Step);
	void Say(const FText& Words, float Seconds);
	/** The game's own panels (quest, keys, markers) step aside while the board has the screen. */
	void ShowHud(bool bShow);
	/** The board is played with a pointer: shows the cursor and lets it reach the game; off gives the mouse back to the camera. */
	void Point(bool bOn);
	void Throw();
	void Refresh();
	void Lay();
	void Rivals(float DeltaSeconds);
	/** The place under the mouse or the finger that has just gone down; false if neither has. */
	bool Pressed(APlayerController* Player, int32& Place);
};

/** Sets the tavla tables out where Veri/harita.json says ("tavla"), each on open ground near its spot. */
UCLASS()
class NEWROZ_API UTavlaTables : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual bool DoesSupportWorldType(const EWorldType::Type Type) const override;
	virtual void OnWorldBeginPlay(UWorld& World) override;

	const TArray<TObjectPtr<ATavlaTable>>& Tables() const { return Set; }

private:
	UPROPERTY()
	TArray<TObjectPtr<ATavlaTable>> Set;
};
