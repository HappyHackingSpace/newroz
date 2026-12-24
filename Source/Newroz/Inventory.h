#pragma once

#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Subsystems/WorldSubsystem.h"
#include "Inventory.generated.h"

class SBox;
class SWidget;
struct FGorevSatiri;

/** One kind of thing Kawa can carry, as Veri/esyalar.json lists it. */
struct FItemKind
{
	FName Id;
	FString Name;
	FString About;
	/** Place of the quest that hands it over (hikaye.json → yerler); none for things that are made or found. */
	FName Quest;
};

/** What Kawa carries, apart from quest rewards (Saved/SaveGames/Envanter.sav). */
UCLASS()
class NEWROZ_API UInventorySave : public USaveGame
{
	GENERATED_BODY()

public:
	UPROPERTY()
	TMap<FName, int32> Counts;
};

/**
 * What Kawa carries (#29). Things that are made or found are counted and saved. A quest's reward is
 * not stored at all: Kawa has it exactly when that quest is finished, so restarting the quests or
 * loading a save from before the inventory existed can never leave the two out of step.
 * Starting the quests over empties the rest as well.
 * Reached from anywhere with GetGameInstance()->GetSubsystem<UInventory>().
 */
UCLASS()
class NEWROZ_API UInventory : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	static constexpr const TCHAR* Slot = TEXT("Envanter");

	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	/** Adds to a kind the data file lists; anything else is refused, so a typo cannot create an item. */
	bool Add(FName Id, int32 Count = 1);
	/** Takes Count away if Kawa has that many; quest rewards cannot be taken. */
	bool Remove(FName Id, int32 Count = 1);
	int32 Count(FName Id) const;
	bool Has(FName Id) const { return Count(Id) > 0; }

	/** Every kind, in the order of the data file, which is the order the screen shows them in. */
	const TArray<FItemKind>& Kinds() const { return All; }
	const FItemKind* Kind(FName Id) const;

	/** The last thing Kawa got and how many seconds ago, for the notice on screen. */
	const FString& Newest() const { return NewestName; }
	double NewestAge() const { return FPlatformTime::Seconds() - NewestAt; }

	/** Differs whenever what Kawa carries may have changed. */
	int32 Revision() const;

private:
	TArray<FItemKind> All;
	TMap<FName, int32> Counts;
	FString NewestName;
	double NewestAt = -1000.0;
	int32 Changes = 0;
	FDelegateHandle QuestHook;
	FDelegateHandle RestartHook;

	void LoadKinds();
	void Save() const;
	void Announce(const FItemKind& Item);
	void QuestDone(const FGorevSatiri& Quest);
	void StartOver();
};

/** The inventory on screen: I (right shoulder on a gamepad, the bag button on phones) opens the grid. */
UCLASS()
class NEWROZ_API UInventoryScreen : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void OnWorldBeginPlay(UWorld& World) override;
	virtual void Deinitialize() override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(UInventoryScreen, STATGROUP_Tickables); }

	bool IsOpen() const { return bOpen; }
	void Toggle() { bOpen = !bOpen; }

protected:
	virtual bool DoesSupportWorldType(const EWorldType::Type Type) const override;

private:
	TSharedPtr<SWidget> Widget;
	TSharedPtr<SBox> Grid;
	int32 Shown = INDEX_NONE;
	bool bOpen = false;
	bool bHidden = false;

	UInventory* Bag() const;
	TSharedRef<SWidget> Build();
	void Fill();
};
