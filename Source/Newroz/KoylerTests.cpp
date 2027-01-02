#if WITH_DEV_AUTOMATION_TESTS

#include "BahceArazi.h"
#include "Engine/StaticMesh.h"
#include "Koyler.h"
#include "Misc/AutomationTest.h"
#include "PlanData.h"
#include "Suruler.h"

namespace KoyTesti
{
	constexpr EAutomationTestFlags Bayrak = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter;

	double Hatta(const FVector2D& Yer, const TArray<FVector2D>& Hat)
	{
		double Uzak = TNumericLimits<double>::Max();
		for (int32 I = 0; I + 1 < Hat.Num(); ++I) Uzak = FMath::Min(Uzak, FVector2D::Distance(Yer, FMath::ClosestPointOnSegment2D(Yer, Hat[I], Hat[I + 1])));
		return Uzak;
	}
}

// Sur dışında en az üç köy var; evler birbirine, yola, nehre ve sura girmiyor, düz yerde duruyor, modelleri yerinde
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FKoylerYerTest, "Newroz.SurDisi.Koyler", KoyTesti::Bayrak)
bool FKoylerYerTest::RunTest(const FString&)
{
	FKoyPlani Plan;
	FBahceArazi Arazi;
	const TSharedPtr<FJsonObject> Harita = PlanData::Read(TEXT("harita.json"));
	if (!TestTrue(TEXT("koyler.json okunuyor"), Plan.Oku()) || !TestTrue(TEXT("arazi okunuyor"), Harita && Arazi.Yukle(*Harita))) return false;
	int32 Koy = 0, Oba = 0;
	TSet<FString> Modeller;
	for (const FKoyPlani::FYerlesim& Yer : Plan.Yerlesimler)
	{
		++(Yer.bOba ? Oba : Koy);
		TestTrue(Yer.Ad + TEXT(": ev sayısı"), Yer.Evler.Num() >= (Yer.bOba ? 3 : 6));
		TestTrue(Yer.Ad + TEXT(": yolu var"), Yer.Yol.Num() >= 2);
		for (int32 I = 0; I < Yer.Evler.Num(); ++I)
		{
			const FKoyPlani::FYer& Ev = Yer.Evler[I];
			const FString Ad = FString::Printf(TEXT("%s, %s (%.0f, %.0f)"), *Yer.Ad, *Ev.Model, Ev.Metre.X, Ev.Metre.Y);
			Modeller.Add(Ev.Model);
			TestTrue(Ad + TEXT(": köyün içinde"), FVector2D::Distance(Ev.Metre, Yer.Merkez) < Yer.Yaricap);
			TestTrue(Ad + TEXT(": yolun dışında"), KoyTesti::Hatta(Ev.Metre, Yer.Yol) > FKoyPlani::Kaplar(Ev.Model) + FKoyPlani::YolGenisligi * 0.5 - 0.5);
			TestTrue(Ad + TEXT(": surdan uzak"), Arazi.Sura(Ev.Metre) > 60.0);
			TestTrue(Ad + TEXT(": nehirden uzak"), FMath::Abs(Ev.Metre.X - Arazi.NehirX(Ev.Metre.Y)) > 100.0);
			// Duvarlar yerin yarım metre altına iner; yer bundan çok düşerse evin altı görünür
			const double Orta = Arazi.Yukseklik(Ev.Metre);
			for (int32 K = 0; K < 8; ++K)
			{
				const double A = K * UE_PI / 4.0;
				TestTrue(Ad + TEXT(": zemini düz"), Arazi.Yukseklik(Ev.Metre + FVector2D(FMath::Cos(A), FMath::Sin(A)) * 5.0) > Orta - 0.48);
			}
			for (int32 J = 0; J < I; ++J)
			{
				TestTrue(Ad + TEXT(": komşusuna girmiyor"), FVector2D::Distance(Ev.Metre, Yer.Evler[J].Metre) > FKoyPlani::Kaplar(Ev.Model) + FKoyPlani::Kaplar(Yer.Evler[J].Model));
			}
			for (const FKoyPlani::FAgac& Agac : Yer.Agaclar) TestTrue(Ad + TEXT(": içinden ağaç çıkmıyor"), FVector2D::Distance(Ev.Metre, Agac.Metre) > FKoyPlani::Kaplar(Ev.Model));
		}
	}
	TestTrue(TEXT("en az üç köy"), Koy >= 3);
	TestTrue(TEXT("en az iki oba"), Oba >= 2);
	for (const FString& Ad : Modeller)
	{
		TestNotNull(Ad, LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/Modeller/Koy/SM_%s.SM_%s"), *Ad, *Ad)));
	}
	return true;
}

// Sürü on dakika otlar: dağılmaz, üst üste binmez, ayağı kaymaz; Kawa aralarına girince açılır
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSurulerTest, "Newroz.SurDisi.Suru", KoyTesti::Bayrak)
bool FSurulerTest::RunTest(const FString&)
{
	FKoyPlani Plan;
	if (!TestTrue(TEXT("koyler.json okunuyor"), Plan.Oku()) || !TestTrue(TEXT("sürü var"), !Plan.Suruler.IsEmpty())) return false;
	for (int32 S = 0; S < Plan.Suruler.Num(); ++S)
	{
		const FKoyPlani::FSuru& Kayit = Plan.Suruler[S];
		FSuruDavranisi Suru;
		Suru.Kur(Kayit, 105 + S, 1.0);
		TestEqual(Kayit.Ne + TEXT(": sayısı"), Suru.Hayvanlar.Num(), Kayit.Koyun + Kayit.Koc + Kayit.Kuzu + Kayit.Keci);
		constexpr double Kare = 1.0 / 30.0;
		double EnUzak = 0.0, EnYakin = TNumericLimits<double>::Max(), Kayma = 0.0, Otlayan = 0.0;
		int32 Yuruyen = 0;
		for (int32 K = 0; K < 30 * 600; ++K)
		{
			TArray<FSuruDavranisi::FHayvan> Once;
			if (K % 30 == 0) Once = Suru.Hayvanlar;
			Suru.Ilerle(Kare, nullptr);
			if (K % 30 != 0) continue;
			for (int32 I = 0; I < Suru.Hayvanlar.Num(); ++I)
			{
				const FSuruDavranisi::FHayvan& H = Suru.Hayvanlar[I];
				EnUzak = FMath::Max(EnUzak, FVector2D::Distance(H.Yer, Suru.Merkez));
				Otlayan += H.Otlayan / Suru.Hayvanlar.Num() / 600.0;
				Yuruyen += H.Yuruyen > 0.5;
				// Adımın evresi gidilen yolla birlikte ilerler
				const double Adim = FMath::Frac(H.Adim - Once[I].Adim + 1.0) * FSuruDavranisi::CevrimYolu(H.Tur) * H.Boy;
				Kayma = FMath::Max(Kayma, FMath::Abs(FVector2D::DotProduct(H.Yer - Once[I].Yer, FVector2D(FMath::Cos(H.Aci), FMath::Sin(H.Aci))) - Adim));
				for (int32 J = 0; K > 300 && J < I; ++J) EnYakin = FMath::Min(EnYakin, FVector2D::Distance(H.Yer, Suru.Hayvanlar[J].Yer));
			}
		}
		AddInfo(FString::Printf(TEXT("%s: en uzak %.1f m, en yakın %.2f m, kayma %.3f m, otlayan %.2f"), *Kayit.Ne, EnUzak, EnYakin, Kayma, Otlayan));
		TestTrue(Kayit.Ne + TEXT(": dağılmıyor"), EnUzak < Kayit.Yaricap * 1.6 + 6.0);
		TestTrue(Kayit.Ne + TEXT(": üst üste binmiyor"), EnYakin > 0.35);
		TestTrue(Kayit.Ne + TEXT(": ayağı kaymıyor"), Kayma < 0.02);
		TestTrue(Kayit.Ne + TEXT(": çoğu otluyor"), Otlayan > 0.5);
		TestTrue(Kayit.Ne + TEXT(": gezinen var"), Yuruyen > 0);

		const FVector2D Kawa = Suru.Merkez;
		for (int32 K = 0; K < 30 * 8; ++K) Suru.Ilerle(Kare, &Kawa);
		for (const FSuruDavranisi::FHayvan& H : Suru.Hayvanlar) TestTrue(Kayit.Ne + TEXT(": Kawa'dan kaçıyor"), FVector2D::Distance(H.Yer, Kawa) > 2.0);
	}
	return true;
}

#endif
