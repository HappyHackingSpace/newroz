#if WITH_DEV_AUTOMATION_TESTS

#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "Engine/StaticMesh.h"
#include "Misc/AutomationTest.h"
#include "PlanData.h"

// Adlı: başka dosyadaki adlarla karışmasın
namespace GunlukHayatTest
{
	constexpr EAutomationTestFlags Flags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FGunlukHayatVeriTest, "Newroz.GunlukHayat.Veri", GunlukHayatTest::Flags)

/** hayat.json: herkes var olan bir yere, saat sırasıyla gider; aynı yeri aynı saatte iki kişi istemez; gece herkes evinde. */
bool FGunlukHayatVeriTest::RunTest(const FString&)
{
	const TSharedPtr<FJsonObject> Veri = PlanData::Read(TEXT("hayat.json"));
	if (!TestTrue(TEXT("hayat.json okunur"), Veri.IsValid())) return false;

	auto EsyaVar = [this](const FString& Ad)
	{
		TestNotNull(FString::Printf(TEXT("%s modeli"), *Ad), LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/Modeller/Hayat/%s.%s"), *Ad, *Ad)));
	};
	TSet<FString> Yerler = { TEXT("ev") };
	TSet<FString> Duraklar;
	for (const auto& M : Veri->GetObjectField(TEXT("mekanlar"))->Values) Yerler.Add(FString(M.Key));
	for (const TSharedPtr<FJsonValue>& S : Veri->GetArrayField(TEXT("sahneler")))
	{
		const TArray<TSharedPtr<FJsonValue>>* Esyalar = nullptr;
		if (S->AsObject()->TryGetArrayField(TEXT("esyalar"), Esyalar))
		{
			for (const TSharedPtr<FJsonValue>& E : *Esyalar) EsyaVar(E->AsObject()->GetStringField(TEXT("ad")));
		}
		for (const TSharedPtr<FJsonValue>& D : S->AsObject()->GetArrayField(TEXT("duraklar")))
		{
			Duraklar.Add(S->AsObject()->GetStringField(TEXT("ad")) + TEXT(".") + D->AsObject()->GetStringField(TEXT("ad")));
			if (D->AsObject()->TryGetArrayField(TEXT("esyalar"), Esyalar))
			{
				for (const TSharedPtr<FJsonValue>& E : *Esyalar) EsyaVar(E->AsString());
			}
		}
	}
	Yerler.Append(Duraklar);

	/** Durak başına kimin hangi saatler arasında orada olduğu. */
	struct FKalis { FString Kim; double Bas; double Son; };
	TMap<FString, TArray<FKalis>> Dolu;
	auto Denetle = [&](const FString& Kim, const TArray<TSharedPtr<FJsonValue>>& Program)
	{
		double Once = -1.0;
		for (int32 i = 0; i < Program.Num(); ++i)
		{
			const TArray<TSharedPtr<FJsonValue>>& S = Program[i]->AsArray();
			const double Saat = S[0]->AsNumber();
			const FString Ne = S[1]->AsString();
			TestTrue(FString::Printf(TEXT("%s: %s diye bir yer var"), *Kim, *Ne), Yerler.Contains(Ne));
			TestTrue(FString::Printf(TEXT("%s: saatler sıralı"), *Kim), Saat > Once && Saat < 24.0);
			Once = Saat;
			if (!Duraklar.Contains(Ne)) continue;
			const double Son = Program.IsValidIndex(i + 1) ? Program[i + 1]->AsArray()[0]->AsNumber() : 24.0;
			for (const FKalis& K : Dolu.FindOrAdd(Ne))
			{
				TestFalse(FString::Printf(TEXT("%s: %s ile %s aynı saatte"), *Ne, *Kim, *K.Kim), Saat < K.Son && Son > K.Bas);
			}
			Dolu[Ne].Add({ Kim, Saat, Son });
		}
		TestEqual(FString::Printf(TEXT("%s gece evinde"), *Kim), Program.Last()->AsArray()[1]->AsString(), FString(TEXT("ev")));
	};
	for (const auto& P : Veri->GetObjectField(TEXT("programlar"))->Values) Denetle(FString(P.Key), P.Value->AsArray());
	for (const TSharedPtr<FJsonValue>& K : Veri->GetArrayField(TEXT("kisiler"))) Denetle(K->AsObject()->GetStringField(TEXT("ad")), K->AsObject()->GetArrayField(TEXT("program")));
	for (const TSharedPtr<FJsonValue>& C : Veri->GetArrayField(TEXT("halk"))) TestTrue(C->AsString(), Veri->GetObjectField(TEXT("programlar"))->HasField(C->AsString()));
	return true;
}

#endif
