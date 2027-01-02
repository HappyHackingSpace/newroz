#if WITH_DEV_AUTOMATION_TESTS

#include "HAL/FileManager.h"
#include "Internationalization/Regex.h"
#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FLisansTest, "Newroz.Lisans", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** Atıf isteyen (CC BY) her varlığın bağlantısı oyunla dağıtılan lisans dosyasında, motorun yazısı hem orada hem jenerikte olmalı. */
bool FLisansTest::RunTest(const FString&)
{
	const FString Kok = FPaths::ConvertRelativePathToFull(FPaths::ProjectDir());
	FString Lisanslar, Jenerik;
	if (!TestTrue(TEXT("Veri/LISANSLAR.txt okunuyor"), FFileHelper::LoadFileToString(Lisanslar, *(Kok / TEXT("Veri/LISANSLAR.txt"))))
		|| !TestTrue(TEXT("Veri/sinema.json okunuyor"), FFileHelper::LoadFileToString(Jenerik, *(Kok / TEXT("Veri/sinema.json"))))) return false;

	for (const TCHAR* Yazi : { TEXT("Newroz uses the Unreal\u00AE Engine."), TEXT("Epic Games, Inc. All rights reserved.") })
	{
		TestTrue(FString::Printf(TEXT("Lisans dosyasında: %s"), Yazi), Lisanslar.Contains(Yazi));
		TestTrue(FString::Printf(TEXT("Jenerikte: %s"), Yazi), Jenerik.Contains(Yazi));
	}
	TestTrue(TEXT("Yazı tipinin lisansı tam"), Lisanslar.Contains(TEXT("SIL OPEN FONT LICENSE Version 1.1")));

	TArray<FString> Kaynaklar;
	IFileManager::Get().FindFilesRecursive(Kaynaklar, *(Kok / TEXT("Kaynaklar")), TEXT("KAYNAK.md"), true, false);
	int32 Atifli = 0;
	for (const FString& Dosya : Kaynaklar)
	{
		TArray<FString> Satirlar;
		FFileHelper::LoadFileToStringArray(Satirlar, *Dosya);
		for (const FString& Satir : Satirlar)
		{
			if (!Satir.StartsWith(TEXT("|")) || !Satir.Contains(TEXT("creativecommons.org/licenses/by/"))) continue;
			// Satırdaki ilk bağlantı varlığın kendi sayfası
			FRegexMatcher Bag(FRegexPattern(TEXT("\\]\\((https?://[^)]+)\\)")), Satir);
			if (!TestTrue(FString::Printf(TEXT("Bağlantısı var: %s"), *Satir), Bag.FindNext())) continue;
			++Atifli;
			TestTrue(FString::Printf(TEXT("Lisans dosyasında: %s"), *Bag.GetCaptureGroup(1)), Lisanslar.Contains(Bag.GetCaptureGroup(1)));
		}
	}
	TestTrue(TEXT("Atıf isteyen varlıklar bulundu"), Atifli > 0);
	return true;
}

#endif
