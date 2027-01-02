#if WITH_DEV_AUTOMATION_TESTS

#include "EldekiEsya.h"

#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "HalkKarakteri.h"
#include "Kiyafet.h"
#include "Misc/AutomationTest.h"

namespace EldekiTest
{
	constexpr EAutomationTestFlags Bayraklar = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter;

	/** Boş dünyada elinde bu eşya olan biri. */
	struct FSahne
	{
		UWorld* Dunya = UWorld::CreateWorld(EWorldType::Game, false);
		AHalkKarakteri* Kisi = nullptr;
		UEldekiEsya* Esya = nullptr;
		UStaticMeshComponent* Model = nullptr;

		explicit FSahne(const TCHAR* Ad)
		{
			GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(Dunya);
			Kisi = Dunya->SpawnActor<AHalkKarakteri>();
			if (!Kisi) return;
			Kiyafet::Giydir(*Kisi, false, { { TEXT("sapik"), 0 }, { TEXT("salvar"), 0 }, { Ad, 0 } }, FRandomStream(1));
			Esya = Kisi->FindComponentByClass<UEldekiEsya>();
			Model = Kisi->FindComponentByClass<UStaticMeshComponent>();
		}

		~FSahne()
		{
			GEngine->DestroyWorldContext(Dunya);
			Dunya->DestroyWorld(false);
		}

		/** Bu hareketin bir karesi; Hiz kişinin kendi önüne doğru (cm/sn). */
		void Kare(float Sure, float Hiz)
		{
			Dunya->TimeSeconds += Sure;
			USkeletalMeshComponent& Govde = *Kisi->GetMesh();
			// Model +Y'ye bakar
			Kisi->AddActorWorldOffset(Govde.GetComponentTransform().TransformVectorNoScale(FVector(0, Hiz * Sure, 0)));
			Govde.TickAnimation(Sure, false);
			Govde.RefreshBoneTransforms();
		}
	};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEldekiDegnekTest, "Newroz.Kiyafet.Degnek", EldekiTest::Bayraklar)

bool FEldekiDegnekTest::RunTest(const FString&)
{
	for (const TCHAR* Ad : { TEXT("baston"), TEXT("coban_degnegi") })
	{
		EldekiTest::FSahne S(Ad);
		if (!TestTrue(FString(Ad) + TEXT(": elde"), S.Esya && S.Model)) continue;
		for (const TCHAR* Hareket : { TEXT("Idle_Loop"), TEXT("Walk_Loop") })
		{
			const bool bYuru = FCString::Strcmp(Hareket, TEXT("Walk_Loop")) == 0;
			S.Kisi->Dongu(Hareket);
			for (int32 i = 0; i < 90; ++i) S.Kare(1.f / 60.f, bYuru ? 140.f : 0.f);

			float EnUzak = 0.f, EnKisa = MAX_flt, EnUzun = 0.f, Kayma = 0.f;
			int32 Yerde = 0;
			FVector Onceki = S.Esya->Uc();
			for (int32 i = 0; i < 240; ++i)
			{
				S.Kare(1.f / 60.f, bYuru ? 140.f : 0.f);
				const FVector Uc = S.Esya->Uc();
				const FVector ModelUcu = S.Model->GetComponentLocation();
				const FVector El = S.Kisi->GetMesh()->GetBoneLocation(TEXT("hand_r"));
				// El değneğin doğrusuna ne kadar yakın
				const FVector Yon = S.Model->GetComponentTransform().GetUnitAxis(EAxis::Z);
				EnUzak = FMath::Max(EnUzak, float(FMath::PointDistToLine(El, Yon, ModelUcu)));
				const float Boy = float(FVector::DotProduct(El - ModelUcu, Yon));
				EnKisa = FMath::Min(EnKisa, Boy);
				EnUzun = FMath::Max(EnUzun, Boy);
				const float Fark = float(FVector::Dist(Uc, Onceki));
				if (Fark < 0.01f) ++Yerde;
				else if (!bYuru) Kayma += Fark;
				Onceki = Uc;
			}
			const FString Yer = FString::Printf(TEXT("%s, %s: "), Ad, Hareket);
			TestTrue(Yer + FString::Printf(TEXT("el sapta (%.1f cm)"), EnUzak), EnUzak < 13.f);
			TestTrue(Yer + FString::Printf(TEXT("el sapta kaymıyor (%.1f cm)"), EnUzun - EnKisa), EnUzun - EnKisa < 4.f);
			if (bYuru) TestTrue(Yer + FString::Printf(TEXT("uç adım boyunca yerde (240 karede %d)"), Yerde), Yerde > 60 && Yerde < 180);
			else TestTrue(Yer + FString::Printf(TEXT("duranın değneği kımıldamaz (%.2f cm)"), Kayma), Kayma < 0.1f);
		}
		S.Kisi->Dongu(TEXT("Dance_Loop"));
		S.Kare(1.f / 60.f, 0.f);
		TestFalse(FString(Ad) + TEXT(": halayda elde değil"), S.Esya->Gorunur());
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FEldekiTespihTest, "Newroz.Kiyafet.Tespih", EldekiTest::Bayraklar)

bool FEldekiTespihTest::RunTest(const FString&)
{
	EldekiTest::FSahne S(TEXT("tespih"));
	if (!TestTrue(TEXT("elde"), S.Esya && S.Model)) return false;
	float EnUzak = 0.f;
	for (const TCHAR* Hareket : { TEXT("Idle_Loop"), TEXT("Walk_Loop"), TEXT("Idle_Talking_Loop") })
	{
		S.Kisi->Dongu(Hareket);
		for (int32 i = 0; i < 300; ++i)
		{
			S.Kare(1.f / 60.f, FCString::Strcmp(Hareket, TEXT("Walk_Loop")) == 0 ? 140.f : 0.f);
			// İmame elden ipin yarısından uzağa gidemez
			EnUzak = FMath::Max(EnUzak, float(FVector::Dist(S.Model->GetComponentLocation(), S.Kisi->GetMesh()->GetBoneLocation(TEXT("index_02_l")))));
		}
	}
	TestTrue(FString::Printf(TEXT("ip kopmuyor (%.1f cm)"), EnUzak), EnUzak < 26.f);
	return true;
}

#endif
