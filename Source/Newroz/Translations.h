#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Translations.generated.h"

/**
 * The game's languages: Kurmancî first, Turkish and English beside it. Texts are written in Turkish in the
 * code (NSLOCTEXT), and their Kurmancî and English lines come from Veri/ceviriler.json, a text file a
 * translator can edit without the editor. A text with no line in the chosen language shows in Turkish.
 */
UCLASS()
class NEWROZ_API UTranslations : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;

	/** The languages a player can choose, Kurmancî first. */
	static TConstArrayView<FString> Languages();
	FString Language() const;
	/** Switches at once and keeps the choice for the next start. False if it is none of Languages(). */
	bool SetLanguage(const FString& Code);
	/** How many texts have a line in this language; every text has its Turkish one. */
	int32 Translated(const FString& Code) const { return Counts.FindRef(Code); }
	int32 Texts() const { return Total; }

private:
	TMap<FString, int32> Counts;
	int32 Total = 0;
};
