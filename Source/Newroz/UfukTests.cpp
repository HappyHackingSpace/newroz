#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "UzakDaglar.h"

/** Ufuktaki dağlar: veri okunuyor, dağlar gerçek yönünde duruyor, oynanan araziye taşmıyor. */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FUfukTest, "Newroz.Ufuk.Daglar", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FUfukTest::RunTest(const FString&)
{
	// Bir yöndeki en yüksek yer (m); derece: 0 doğu, 90 güney, 180 batı, 270 kuzey
	const auto Doruk = [](double Derece)
	{
		double Sonuc = -MAX_dbl;
		for (double R = 1700.0; R <= 14000.0; R += 50.0)
		{
			Sonuc = FMath::Max(Sonuc, UUzakDaglar::Yukseklik(FMath::DegreesToRadians(Derece), R));
		}
		return Sonuc;
	};
	const double Karacadag = Doruk(150.0);
	TestTrue(TEXT("Karacadağ güneybatıda yükseliyor"), Karacadag > 600.0);
	TestTrue(TEXT("Toroslar kuzeyde yükseliyor"), Doruk(270.0) > 300.0);
	TestTrue(TEXT("güneydoğu ovası Karacadağ'dan çok alçak"), Doruk(45.0) < Karacadag / 3.0);

	double EnUzun = 0.0;
	for (int32 Derece = 0; Derece < 360; ++Derece)
	{
		const double Aci = FMath::DegreesToRadians(double(Derece));
		// İç kenar oynanan arazinin altında başlar, yoksa dikişi görünür
		if (UUzakDaglar::Yukseklik(Aci, 1700.0) > -40.0)
		{
			AddError(FString::Printf(TEXT("%d derecede dağların iç kenarı yüzeye çıkıyor"), Derece));
		}
		EnUzun = FMath::Max(EnUzun, Doruk(Derece));
	}
	TestTrue(TEXT("hiçbir doruk bulutlara girmiyor"), EnUzun < 1600.0);
	// Tam tur aynı yere gelir, eksi açı da (Sîmir'in yönü -pi ile pi arasında)
	TestEqual(TEXT("dikişte yükseklik aynı"), UUzakDaglar::Yukseklik(-0.5, 6000.0), UUzakDaglar::Yukseklik(UE_DOUBLE_TWO_PI - 0.5, 6000.0), 0.01);
	return true;
}

#endif
