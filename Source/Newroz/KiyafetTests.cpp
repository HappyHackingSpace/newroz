#if WITH_DEV_AUTOMATION_TESTS

#include "Kiyafet.h"

#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Misc/AutomationTest.h"
#include "ReferenceSkeleton.h"

namespace KiyafetTest
{
	constexpr EAutomationTestFlags Bayraklar = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter;
	const TCHAR* const Kitler[] = { TEXT("/Game/Karakterler/HalkErkek/halk_erkek/SkeletalMeshes/Male_Peasant_Body.Male_Peasant_Body"),
		TEXT("/Game/Karakterler/HalkKadin/halk_kadin/SkeletalMeshes/Female_Peasant_Body.Female_Peasant_Body") };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FKiyafetKatalogTest, "Newroz.Kiyafet.Katalog", KiyafetTest::Bayraklar)

bool FKiyafetKatalogTest::RunTest(const FString&)
{
	const TArray<FString> Parcalar = Kiyafet::Parcalar();
	TestTrue(TEXT("en az 15 parça"), Parcalar.Num() >= 15);
	for (const FString& Ad : Parcalar)
	{
		TestTrue(Ad + TEXT(": birden çok renk"), Kiyafet::RenkSayisi(Ad) > 1);
		if (Kiyafet::Elde(Ad))
		{
			TestNotNull(Ad + TEXT(": model"), LoadObject<UStaticMesh>(nullptr, *Kiyafet::ModelYolu(Ad)));
			continue;
		}
		const USkeletalMesh* Model = LoadObject<USkeletalMesh>(nullptr, *Kiyafet::ModelYolu(Ad));
		if (!TestNotNull(Ad + TEXT(": model"), Model)) continue;
		TestTrue(Ad + TEXT(": uzak için LOD"), Model->GetLODNum() > 1);
		// Yabancı adlı kemik oynamaz: kol ve bacak duruş pozunda donar
		int32 Yabanci[2] = {};
		for (int32 c = 0; c < 2; ++c)
		{
			const USkeletalMesh* Kit = LoadObject<USkeletalMesh>(nullptr, KiyafetTest::Kitler[c]);
			for (int32 i = 0; Kit && i < Model->GetRefSkeleton().GetNum(); ++i)
			{
				Yabanci[c] += Kit->GetRefSkeleton().FindBoneIndex(Model->GetRefSkeleton().GetBoneName(i)) == INDEX_NONE;
			}
			Yabanci[c] += !Kit || Model->GetSkeleton() != Kit->GetSkeleton();
		}
		TestTrue(Ad + TEXT(": kemikleri halkınkiyle aynı"), Yabanci[0] == 0 || Yabanci[1] == 0);
		for (const FSkeletalMaterial& M : Model->GetMaterials()) TestNotNull(Ad + TEXT(": malzeme"), M.MaterialInterface.Get());
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FKiyafetTakimTest, "Newroz.Kiyafet.Takim", KiyafetTest::Bayraklar)

bool FKiyafetTakimTest::RunTest(const FString&)
{
	for (int32 c = 0; c < 2; ++c)
	{
		const USkeletalMesh* Kit = LoadObject<USkeletalMesh>(nullptr, KiyafetTest::Kitler[c]);
		TSet<FString> Ayri;
		for (int32 i = 0; i < 200; ++i)
		{
			const TArray<FKiyafetSecimi> Secim = Kiyafet::RastgeleTakim(c == 1, FRandomStream(i));
			FString Imza;
			bool bCizme = false, bUzunSalvar = false, bYazma = false, bYazmaTakisi = false;
			for (const FKiyafetSecimi& S : Secim)
			{
				TestTrue(S.Parca + TEXT(": rengi katalogda"), S.Renk >= 0 && S.Renk < Kiyafet::RenkSayisi(S.Parca));
				bCizme |= S.Parca == TEXT("cizme_erkek");
				bUzunSalvar |= S.Parca == TEXT("salvar");
				bYazma |= S.Parca == TEXT("yazma");
				bYazmaTakisi |= S.Parca == TEXT("kupe") || S.Parca == TEXT("alin_altini");
				Imza += FString::Printf(TEXT("%s%d "), *S.Parca, S.Renk);
			}
			TestTrue(TEXT("üst, kuşak, başlık ve ayakkabı var"), Secim.Num() >= 4);
			TestFalse(TEXT("çizmeyle uzun paça giyilmez"), bCizme && bUzunSalvar);
			TestTrue(TEXT("küpe ve alın altını yalnız yazmayla"), bYazma || !bYazmaTakisi);
			// Ana parça halkın hareketlerini oynatabilmeli
			const USkeletalMesh* Ana = Secim.IsEmpty() ? nullptr : LoadObject<USkeletalMesh>(nullptr, *Kiyafet::ModelYolu(Secim[0].Parca));
			TestTrue(TEXT("ana parça halkın iskeletinde"), Ana && Kit && Ana->GetSkeleton() == Kit->GetSkeleton());
			Ayri.Add(Imza);
		}
		TestTrue(TEXT("200 kişinin çoğu birbirinden farklı"), Ayri.Num() > 150);
	}
	return true;
}

#endif
