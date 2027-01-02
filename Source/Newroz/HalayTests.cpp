#if WITH_DEV_AUTOMATION_TESTS

#include "Halay.h"
#include "HalayRound.h"
#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FHalayStepsTest, "Newroz.Halay.Steps", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FHalayStepsTest::RunTest(const FString&)
{
	constexpr double Fine = 0.01;
	double Slip = 0.0, Reach = 0.0;
	int32 Floating = 0;
	for (double Beat = 0.0; Beat < 16.0; Beat += Fine)
	{
		const HalayAdimi::FAdim A = HalayAdimi::Hesapla(Beat, 1.0), B = HalayAdimi::Hesapla(Beat + Fine, 1.0);
		for (int32 Foot = 0; Foot < 2; ++Foot)
		{
			if (A.Kalk[Foot] <= 0.0 && B.Kalk[Foot] <= 0.0) Slip = FMath::Max(Slip, FMath::Abs(A.Yana[Foot] - B.Yana[Foot]) + FMath::Abs(A.One[Foot] - B.One[Foot]));
			Reach = FMath::Max(Reach, FMath::Abs(A.Yana[Foot] - A.Govde));
		}
		Floating += A.Kalk[0] > 0.5 && A.Kalk[1] > 0.5;
	}
	TestTrue(TEXT("a planted foot stays where it is"), Slip < 0.01);
	TestTrue(TEXT("no foot is left farther behind than a leg reaches"), Reach < 40.0);
	TestEqual(TEXT("moments with both feet in the air"), Floating, 0);
	// The foot that comes down on a stroke is the one the round asks for
	for (int32 Stroke = 1; Stroke <= 16; ++Stroke)
	{
		const HalayAdimi::FAdim Before = HalayAdimi::Hesapla(Stroke - 0.2, 1.0);
		const EHalayStep Step = UHalayRound::StepAt(Stroke);
		const int32 Foot = Before.Kalk[0] > Before.Kalk[1] ? 0 : 1;
		if (Step == EHalayStep::Stamp) TestTrue(FString::Printf(TEXT("stroke %d is a stamp, lifted higher than a step"), Stroke), Before.Kalk[Foot] > HalayAdimi::Hesapla(0.8, 1.0).Kalk[1]);
		else TestEqual(FString::Printf(TEXT("foot coming down on stroke %d"), Stroke), Foot, Step == EHalayStep::Left ? 0 : 1);
	}
	return true;
}

#endif
