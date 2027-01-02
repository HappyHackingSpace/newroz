#include "BahceArazi.h"
#include "DicleSuyu.h"
#include "Misc/AutomationTest.h"
#include "PlanData.h"

#if WITH_DEV_AUTOMATION_TESTS

/** Dicle yatağına oturuyor mu: ortası derin, iki kenarı karada, akışı boyunca kesintisiz. */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDicleYatagiTest, "Newroz.Dicle.Yatak", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FDicleYatagiTest::RunTest(const FString&)
{
	const TSharedPtr<FJsonObject> Plan = PlanData::Read(TEXT("harita.json"));
	FBahceArazi Arazi;
	double Su = 0.0;
	if (!TestTrue(TEXT("Plan ve arazi okunuyor"), Plan && Arazi.Yukle(*Plan) && Plan->TryGetNumberField(TEXT("suSeviyesi"), Su))) return false;
	// Haritadaki taslak şeritlerin genişliğinin yarısı (haritayi_kur.py)
	constexpr double Yari = 30.0;
	int32 Sig = 0, Tasan = 0;
	for (double Z = -Arazi.Yari() + 8.0; Z < Arazi.Yari() - 8.0; Z += 4.0)
	{
		const double X = Arazi.NehirX(Z);
		if (UDicleSuyu::Derinlik(Arazi, FVector2D(X, Z), 0.0, Yari, Su) < 2.5) ++Sig;
		for (const double Yana : { -Yari, Yari })
		{
			if (UDicleSuyu::Derinlik(Arazi, FVector2D(X + Yana, Z), Yana, Yari, Su) >= 0.0) ++Tasan;
		}
	}
	TestEqual(TEXT("Ortası sığ kalan yer"), Sig, 0);
	TestEqual(TEXT("Suyun kenarı karaya varmadan biten yer"), Tasan, 0);
	// Arazinin ötesinde yatak sürer: ortası derin, kenarı sıfır
	const FVector2D Otede(0.0, Arazi.Yari() + 500.0);
	TestTrue(TEXT("Arazinin ötesinde ortası derin"), UDicleSuyu::Derinlik(Arazi, Otede, 0.0, Yari, Su) > 2.5);
	TestEqual(TEXT("Arazinin ötesinde kenarı kıyı"), UDicleSuyu::Derinlik(Arazi, Otede, Yari, Yari, Su), 0.0);
	return true;
}

#endif
