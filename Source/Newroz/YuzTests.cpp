#if WITH_DEV_AUTOMATION_TESTS

#include "Yuz.h"

#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "HalkKarakteri.h"
#include "Kiyafet.h"
#include "Misc/AutomationTest.h"

namespace YuzTest
{
	constexpr EAutomationTestFlags Bayraklar = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter;
	constexpr EYas Yaslar[] = { EYas::Cocuk, EYas::Genc, EYas::Olgun, EYas::Yasli };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FYuzSecimTest, "Newroz.Yuz.Secim", YuzTest::Bayraklar)

bool FYuzSecimTest::RunTest(const FString&)
{
	const TArray<FString> Modeller = Yuz::Modeller();
	TestTrue(TEXT("liste okundu"), Modeller.Num() >= 15);
	for (const FString& Ad : Modeller)
	{
		const USkeletalMesh* Model = LoadObject<USkeletalMesh>(nullptr, *Yuz::ModelYolu(Ad));
		if (!TestNotNull(Ad + TEXT(": model"), Model)) continue;
		TestTrue(Ad + TEXT(": uzak için LOD"), Model->GetLODNum() > 1);
		for (const FSkeletalMaterial& M : Model->GetMaterials()) TestNotNull(Ad + TEXT(": malzeme"), M.MaterialInterface.Get());
	}

	TSet<FString> Gorunusler;
	TMap<EYas, int32> Yetiskinler;
	for (int32 i = 0; i < 300; ++i)
	{
		const FRandomStream R(i);
		++Yetiskinler.FindOrAdd(Yuz::RastgeleYas(R));
		for (const EYas Yas : YuzTest::Yaslar)
		{
			const bool bKadin = i % 2 == 1;
			const FYuzSecimi S = Yuz::Rastgele(bKadin, Yas, R);
			TestFalse(TEXT("her yaşın yüzü var"), S.Yuz.IsEmpty());
			TestTrue(TEXT("kadında ve çocukta sakal yok"), S.Sakal.IsEmpty() || (!bKadin && Yas != EYas::Cocuk));
			TestTrue(TEXT("çocuk herkesten kısa"), (Yas == EYas::Cocuk) == (S.Boy < 0.85f));
			Gorunusler.Add(S.Yuz + S.Sakal + S.Ten.ToString() + S.Sac.ToString());
			// Çocuk takı takmaz, elinde bir şey taşımaz
			if (Yas != EYas::Cocuk) continue;
			for (const FKiyafetSecimi& K : Kiyafet::RastgeleTakim(bKadin, R, Yas))
			{
				TestFalse(K.Parca + TEXT(": çocukta olmaz"), Kiyafet::Elde(K.Parca) || K.Parca == TEXT("heybe") || K.Parca == TEXT("gerdanlik"));
			}
		}
	}
	TestTrue(TEXT("en az 30 ayrı görünüş"), Gorunusler.Num() >= 30);
	TestFalse(TEXT("rastgele yaşta çocuk çıkmaz"), Yetiskinler.Contains(EYas::Cocuk));
	TestEqual(TEXT("genç, orta yaşlı ve yaşlı var"), Yetiskinler.Num(), 3);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FYuzBedenTest, "Newroz.Yuz.Beden", YuzTest::Bayraklar)

bool FYuzBedenTest::RunTest(const FString&)
{
	UWorld* Dunya = UWorld::CreateWorld(EWorldType::Game, false);
	GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(Dunya);
	for (const bool bKadin : { false, true })
	{
		double CocukBasi = 0.0, GencBasi = 0.0, GencSirti = 0.0, YasliSirti = 0.0;
		for (const EYas Yas : YuzTest::Yaslar)
		{
			AHalkKarakteri* Kisi = Dunya->SpawnActorDeferred<AHalkKarakteri>(AHalkKarakteri::StaticClass(), FTransform::Identity);
			Kisi->bKadin = bKadin;
			Kisi->Kit = bKadin ? TEXT("/Game/Karakterler/HalkKadin/halk_kadin") : TEXT("/Game/Karakterler/HalkErkek/halk_erkek");
			Kisi->Yas = Yas;
			Kisi->FinishSpawning(FTransform::Identity);
			const FRandomStream R(3);
			const FYuzSecimi Yuzu = Yuz::Rastgele(bKadin, Yas, R);
			TestTrue(TEXT("giyindi"), Kiyafet::Giydir(*Kisi, bKadin, Kiyafet::RastgeleTakim(bKadin, R, Yas), R, &Yuzu));

			int32 YuzSayisi = 0, EskiYuz = 0;
			TArray<USkeletalMeshComponent*> Parcalar;
			Kisi->GetComponents(Parcalar);
			for (const USkeletalMeshComponent* B : Parcalar)
			{
				const USkeletalMesh* M = B->GetSkeletalMeshAsset();
				if (!M) continue;
				YuzSayisi += M->GetName().StartsWith(TEXT("yuz_"));
				EskiYuz += M->GetName() == TEXT("Skin") || M->GetName() == TEXT("Eyes") || M->GetName() == TEXT("Brows");
			}
			TestEqual(TEXT("tek yüz"), YuzSayisi, 1);
			TestEqual(TEXT("hazır yüz kalmadı"), EskiYuz, 0);

			// Yalnız kıyafeti değişen kişi yüzünü korur
			TestTrue(TEXT("yeniden giyindi"), Kiyafet::Giydir(*Kisi, bKadin, Kiyafet::RastgeleTakim(bKadin, R, Yas), R));
			auto Takili = [Kisi](const FString& Ad)
			{
				TArray<USkeletalMeshComponent*> P;
				Kisi->GetComponents(P);
				return P.ContainsByPredicate([&Ad](const USkeletalMeshComponent* B) { return B->GetSkeletalMeshAsset() && B->GetSkeletalMeshAsset()->GetName() == Ad; });
			};
			TestTrue(TEXT("yüzü aynı"), Takili(Yuzu.Yuz));
			if (!Yuzu.Sakal.IsEmpty()) TestTrue(TEXT("sakalı aynı"), Takili(FString::Printf(TEXT("sakal_%s_%s"), *Yuzu.Yuz.RightChop(6), *Yuzu.Sakal)));

			USkeletalMeshComponent& Govde = *Kisi->GetMesh();
			auto Yer = [&Govde](const TCHAR* Kemik)
			{
				const int32 i = UBeden::Kemik(Govde.GetSkeletalMeshAsset()->GetRefSkeleton(), Kemik);
				return i == INDEX_NONE ? FTransform::Identity : Govde.GetComponentSpaceTransforms()[i];
			};
			Govde.PlayAnimation(Kisi->Anim(TEXT("Idle_Loop")), true);
			Govde.SetPosition(0.f, false);
			Govde.RefreshBoneTransforms();
			const FVector Ilk = Yer(TEXT("Head")).GetLocation();
			const double Bas = Yer(TEXT("Head")).GetScale3D().X;
			for (int32 i = 0; i < 5; ++i) Govde.RefreshBoneTransforms();
			TestTrue(TEXT("duruş kareler boyunca birikmez"), Ilk.Equals(Yer(TEXT("Head")).GetLocation(), 0.5) && FMath::IsNearlyEqual(Bas, Yer(TEXT("Head")).GetScale3D().X, 0.001));
			const double Sirt = Ilk.Y - Yer(TEXT("pelvis")).GetLocation().Y;
			if (Yas == EYas::Cocuk) CocukBasi = Bas;
			if (Yas == EYas::Genc) { GencBasi = Bas; GencSirti = Sirt; }
			if (Yas == EYas::Yasli) YasliSirti = Sirt;
			Kisi->Destroy();
		}
		TestTrue(TEXT("çocuğun başı bedenine göre büyük"), CocukBasi > GencBasi * 1.1);
		TestTrue(TEXT("yaşlının başı öne gelir"), YasliSirti > GencSirti + 2.0);
	}
	GEngine->DestroyWorldContext(Dunya);
	Dunya->DestroyWorld(false);
	return true;
}

#endif
