#include "Translations.h"

#include "Dom/JsonObject.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "Internationalization/Culture.h"
#include "Internationalization/Internationalization.h"
#include "Internationalization/PolyglotTextData.h"
#include "Internationalization/TextLocalizationManager.h"
#include "Misc/CommandLine.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

DEFINE_LOG_CATEGORY_STATIC(LogTranslations, Log, All);

// Named, not anonymous: file-local names of different files must not meet when the module is compiled as one unit
namespace Tongue
{
	// The language the texts are written in, in the code and in the data
	const TCHAR* const Written = TEXT("tr");
	const TCHAR* const Section = TEXT("Internationalization");
	const TCHAR* const Choice = TEXT("Culture");

	const FAutoConsoleCommandWithWorldAndArgs Switch(
		TEXT("newroz.Dil"),
		TEXT("Dili değiştirir: newroz.Dil ku | tr | en. Değer verilmezse şimdiki dili ve çeviri sayılarını yazar."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			UTranslations* All = World && World->GetGameInstance() ? World->GetGameInstance()->GetSubsystem<UTranslations>() : nullptr;
			if (!All)
			{
				return;
			}
			if (Args.Num() > 0 && !All->SetLanguage(Args[0]))
			{
				UE_LOG(LogTranslations, Warning, TEXT("'%s' is not one of the game's languages (%s)"), *Args[0], *FString::Join(UTranslations::Languages(), TEXT(", ")));
			}
			for (const FString& Code : UTranslations::Languages())
			{
				UE_LOG(LogTranslations, Display, TEXT("%s %s: %d of %d texts"), All->Language() == Code ? TEXT("*") : TEXT(" "), *Code, All->Translated(Code), All->Texts());
			}
		}));
}

TConstArrayView<FString> UTranslations::Languages()
{
	static const TArray<FString> Offered = {TEXT("ku"), TEXT("tr"), TEXT("en")};
	return Offered;
}

void UTranslations::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	FString Text;
	TSharedPtr<FJsonObject> Root;
	const TArray<TSharedPtr<FJsonValue>>* Lines = nullptr;
	if (!FFileHelper::LoadFileToString(Text, *(FPaths::ProjectDir() / TEXT("Veri") / TEXT("ceviriler.json"))) ||
		!FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), Root) || !Root->TryGetArrayField(TEXT("metinler"), Lines))
	{
		UE_LOG(LogTranslations, Warning, TEXT("Veri/ceviriler.json could not be read, so every text stays Turkish"));
		return;
	}
	TArray<FPolyglotTextData> Known;
	Known.Reserve(Lines->Num());
	for (const TSharedPtr<FJsonValue>& One : *Lines)
	{
		const FJsonObject& Line = *One->AsObject();
		FPolyglotTextData Entry(ELocalizedTextSourceCategory::Game, Line.GetStringField(TEXT("alan")), Line.GetStringField(TEXT("anahtar")), Line.GetStringField(Tongue::Written), Tongue::Written);
		for (const FString& Code : Languages())
		{
			FString Said;
			if (Code != Tongue::Written && Line.TryGetStringField(Code, Said) && !Said.IsEmpty())
			{
				Entry.AddLocalizedString(Code, Said);
				++Counts.FindOrAdd(Code);
			}
		}
		FText Why;
		if (Entry.IsValid(&Why))
		{
			Known.Add(MoveTemp(Entry));
		}
		else
		{
			UE_LOG(LogTranslations, Warning, TEXT("Veri/ceviriler.json: %s/%s is left out: %s"), *Entry.GetNamespace(), *Entry.GetKey(), *Why.ToString());
		}
	}
	Total = Known.Num();
	Counts.Add(Tongue::Written, Total);
	FTextLocalizationManager::Get().RegisterPolyglotTextData(Known);

	// The engine settles the language before these lines exist and may have fallen back, so the choice is applied again here
	FString Wanted;
	if (!FParse::Value(FCommandLine::Get(), TEXT("culture="), Wanted) && !GConfig->GetString(Tongue::Section, Tongue::Choice, Wanted, GGameUserSettingsIni))
	{
		GConfig->GetString(Tongue::Section, Tongue::Choice, Wanted, GGameIni);
	}
	if (Languages().Contains(Wanted) && Language() != Wanted)
	{
		FInternationalization::Get().SetCurrentCulture(Wanted);
	}
	UE_LOG(LogTranslations, Log, TEXT("%d texts; language %s (ku %d, en %d)"), Total, *Language(), Translated(TEXT("ku")), Translated(TEXT("en")));
}

FString UTranslations::Language() const
{
	return FInternationalization::Get().GetCurrentLanguage()->GetTwoLetterISOLanguageName();
}

bool UTranslations::SetLanguage(const FString& Code)
{
	if (!Languages().Contains(Code) || !FInternationalization::Get().SetCurrentCulture(Code))
	{
		return false;
	}
	GConfig->SetString(Tongue::Section, Tongue::Choice, *Code, GGameUserSettingsIni);
	GConfig->Flush(false, GGameUserSettingsIni);
	UE_LOG(LogTranslations, Log, TEXT("Language is now %s"), *Code);
	return true;
}
