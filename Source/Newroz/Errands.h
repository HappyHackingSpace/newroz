#pragma once

#include "CoreMinimal.h"
#include "Etkilesimli.h"
#include "GameFramework/Actor.h"
#include "GameFramework/SaveGame.h"
#include "Subsystems/WorldSubsystem.h"
#include "Errands.generated.h"

class AHalkKarakteri;
class AKawaCharacter;
class SWidget;
class UTextRenderComponent;

enum class EErrandStage : uint8 { None, Offered, Active, Return };

/** One template of Veri/yanGorevler.json. */
struct FErrandKind
{
	FName Id;
	/** haber: go to a place. kayip: find what was dropped near a place and bring it back. yardim: bring Count of Item. */
	FName Type;
	FString Title;
	FString Ask;
	FString Done;
	TArray<FName> Places;
	FName Item;
	int32 Count = 1;
};

/** A place of the story data: where it is, what it is called and how far its walls reach (cm). */
struct FErrandPlace
{
	FVector At;
	FString Name;
	float Radius = 0.f;
};

/** How many errands Kawa has run for the town (Saved/SaveGames/YanGorevler.sav). */
UCLASS()
class NEWROZ_API UErrandSave : public USaveGame
{
	GENERATED_BODY()

public:
	UPROPERTY()
	int32 Standing = 0;
};

/** What somebody dropped: it lies near a place until Kawa picks it up. */
UCLASS()
class NEWROZ_API AErrandItem : public AActor, public IEtkilesimli
{
	GENERATED_BODY()

public:
	AErrandItem();

	virtual FText EtkilesimYazisi() const override;
	virtual void Etkiles(AKawaCharacter* Kawa) override;

	FName Item;
};

/**
 * Small things the townspeople ask of Kawa (#108). One of them at a time has something to ask,
 * shown by a mark over their head; talking to them takes it on. The asks are made from the
 * templates in Veri/yanGorevler.json, never the same template twice running: carry word to a
 * place, find what they dropped, bring them firewood. Each one done adds to Kawa's standing.
 */
UCLASS()
class NEWROZ_API UErrands : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	static constexpr const TCHAR* Slot = TEXT("YanGorevler");
	/** Seconds after the map starts before the first ask, and between one errand and the next ask. */
	static constexpr float FirstAfter = 20.f;
	static constexpr float Between = 60.f;
	/** Only someone this near Kawa (cm) is given something to ask. */
	static constexpr float AskWithin = 6000.f;
	/** Kawa has brought word once he is this near the edge of the place (cm). */
	static constexpr float Arrived = 800.f;

	virtual void OnWorldBeginPlay(UWorld& World) override;
	virtual void Deinitialize() override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(UErrands, STATGROUP_Tickables); }

	/** Kawa talks to Person. True when it was about an errand, so the usual greeting is skipped. */
	bool Talk(AHalkKarakteri& Person, AKawaCharacter& Kawa);

	EErrandStage Stage() const { return Now; }
	const FErrandKind* Kind() const { return Kinds.IsValidIndex(Current) ? &Kinds[Current] : nullptr; }
	AHalkKarakteri* Giver() const;
	AErrandItem* Dropped() const { return Lost.Get(); }
	FVector Place() const { return Where; }
	int32 Standing() const { return Rank; }

protected:
	virtual bool DoesSupportWorldType(const EWorldType::Type Type) const override;

private:
	TArray<FErrandKind> Kinds;
	TMap<FName, FErrandPlace> Places;
	TSharedPtr<SWidget> Widget;
	TWeakObjectPtr<AHalkKarakteri> Asker;
	TWeakObjectPtr<UTextRenderComponent> Mark;
	TWeakObjectPtr<AErrandItem> Lost;
	FDelegateHandle RestartHook;
	EErrandStage Now = EErrandStage::None;
	int32 Current = INDEX_NONE;
	int32 Last = INDEX_NONE;
	FVector Where = FVector::ZeroVector;
	FString WhereName;
	float WhereRadius = 0.f;
	TWeakObjectPtr<AHalkKarakteri> LastAsker;
	FString Line;
	float Wait = FirstAfter;
	double FinishedAt = -1000.0;
	FString FinishedLine;
	int32 Rank = 0;
	bool bHidden = false;

	void Offer(AKawaCharacter& Kawa);
	/** False when the errand had to be withdrawn (nowhere to put the lost thing). */
	bool Begin(AKawaCharacter& Kawa);
	void Finish(AKawaCharacter& Kawa);
	void Drop();
	void StartOver();
	void ShowMark();
	/** Which sign the mark shows now, so that it is only set again when it changes. */
	int32 ShownAsk = INDEX_NONE;
	FString Guide(const AKawaCharacter& Kawa) const;
	TSharedRef<SWidget> Build();
};
