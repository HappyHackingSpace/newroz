#include "SurYolu.h"

#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/CollisionProfile.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Materials/MaterialInterface.h"
#include "SurWalls.h"
#include "UObject/ConstructorHelpers.h"

DEFINE_LOG_CATEGORY_STATIC(LogSurYolu, Log, All);

namespace
{
	// Surların ölçüleri SurPlan.h'deki SurWall'dan gelir; buradakiler yalnız yolun kendi ölçüleri (m).
	// Yanal ölçü sur ortasından, sur içine doğru artı.

	// Yürüyüş yolu: dıştaki korkuluğun iç yüzünden (2,5 cm payla) surun iç kenarına kadar
	constexpr double YolDis = -(SurWall::Thickness / 2.0 - SurWall::ParapetInset - SurWall::ParapetThickness / 2.0) + 0.025;
	constexpr double YolIc = SurWall::Thickness / 2.0;

	// Kulelerin tepesi surdan yüksek ve mazgallı: yol basamakla mazgalların üstüne çıkıp aşar
	constexpr double Riht = 0.3;
	constexpr double Genislik = 0.4;
	constexpr double MazgalPayi = SurWall::MerlonHeight + 0.05;
	// Kule mazgallarının iç yüzü kule kenarından bu kadar içeride, dış yüzü (köşeleri için 4,5 cm payla) bu kadar dışarıda
	constexpr double MazgalIc = SurWall::TowerMerlonInset + SurWall::ParapetThickness / 2.0;
	constexpr double MazgalDis = SurWall::ParapetThickness / 2.0 - SurWall::TowerMerlonInset + 0.045;

	// Korkuluklar ve dışarı atlamayı önleyen görünmez engel (Kawa 1,4 m zıplıyor)
	constexpr double KorkulukKalinligi = 0.5;
	constexpr double KorkulukBoyu = 1.1;
	constexpr double KuleKorkulukBoyu = 0.9;
	constexpr double EngelKalinligi = 0.3;
	// Mazgalların üstündeki yol kule tepesinden 1,1 m yukarıda: oradan zıplayınca da engelin üstüne konulmasın
	constexpr double EngelBoyu = 4.5;

	// Yerden sur üstüne çıkan merdiven: 30 cm rıht, 45 cm basamak, 2,4 m sahanlık. Sura bitişik ve geniş:
	// ara kuleler surdan içeri 1 m taşıyor, yanlarından geçecek yer kalsın.
	constexpr double MerdivenGenis = 0.45;
	constexpr double Sahanlik = 2.4;
	constexpr double MerdivenIc = YolIc + 0.05;
	constexpr double MerdivenEni = 3.25;
	constexpr double MerdivenYanal = MerdivenIc + MerdivenEni / 2.0;

	/** Bir sur kenarının üstündeki kule: yeri kenar boyunca (S) ve yanal (D). */
	struct FKule
	{
		double S, D, R, H;
	};

	/** Yolun en az bu yükseklikte olması gereken aralık. */
	struct FAralik
	{
		double Bas, Son, Yukseklik;
	};

	/** A köşesinden B köşesine giden sur kenarı. */
	struct FKenar
	{
		FVector2D A, W, Ic;
		double Boy = 0, Yaw = 0;

		FVector2D Nokta(double S, double D) const { return A + W * S + Ic * D; }
	};
}

ASurYolu::ASurYolu()
{
	PrimaryActorTick.bCanEverTick = false;

	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Kok"));
	RootComponent->SetMobility(EComponentMobility::Static);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> Kup(TEXT("/Engine/BasicShapes/Cube.Cube"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> Bazalt(TEXT("/Game/Malzemeler/Yapi/MI_CutBasalt.MI_CutBasalt"));

	Basamaklar = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Basamaklar"));
	Korkuluklar = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Korkuluklar"));
	Engeller = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Engeller"));
	for (UInstancedStaticMeshComponent* Parca : { Basamaklar.Get(), Korkuluklar.Get(), Engeller.Get() })
	{
		Parca->SetupAttachment(RootComponent);
		Parca->SetMobility(EComponentMobility::Static);
		Parca->SetStaticMesh(Kup.Object);
		Parca->SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);
	}
	Basamaklar->SetMaterial(0, Bazalt.Object);
	Korkuluklar->SetMaterial(0, Bazalt.Object);
	// Korkuluğun üstüne basılıp aşılmasın
	Korkuluklar->CanCharacterStepUpOn = ECB_No;

	// Yalnız karakteri durdurur; kamera, ışın ve gölge için yoktur
	Engeller->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Engeller->SetCollisionResponseToAllChannels(ECR_Ignore);
	Engeller->SetCollisionResponseToChannel(ECC_Pawn, ECR_Block);
	Engeller->CanCharacterStepUpOn = ECB_No;
	Engeller->SetVisibility(false);
	Engeller->SetHiddenInGame(true);
	Engeller->SetCastShadow(false);
}

void ASurYolu::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	Kur();
}

void ASurYolu::BeginPlay()
{
	Super::BeginPlay();
	if (Basamaklar->GetInstanceCount() == 0)
	{
		Kur();
	}
}

void ASurYolu::Kutu(UInstancedStaticMeshComponent* Hangi, const FVector2D& Merkez, double YawDerece, double Boy, double En, double Taban, double Ust)
{
	// Küp 1 m: ölçek metre cinsinden boyut; harita düzlemi (x, z) → Unreal (X, Y)
	const FVector Yer(Merkez.X * 100.0, Merkez.Y * 100.0, (Taban + Ust) * 50.0);
	Hangi->AddInstance(FTransform(FRotator(0.0, YawDerece, 0.0), Yer, FVector(Boy, En, Ust - Taban)), /*bWorldSpace=*/true);
}

void ASurYolu::Kur()
{
	Basamaklar->ClearInstances();
	Korkuluklar->ClearInstances();
	Engeller->ClearInstances();
	MerdivenBaslari.Reset();
	KapiUstleri.Reset();

	// Plan, surları kuran aktörden okunur: yol her zaman haritadaki gerçek suru izler
	TActorIterator<ASurWalls> Surlar(GetWorld());
	if (!Surlar || Surlar->Plan.OuterWall.Num() < 3)
	{
		UE_LOG(LogSurYolu, Warning, TEXT("Haritada sur (ASurWalls) yok; sur yolu kurulmadı"));
		return;
	}
	const FSurPlan& Plan = Surlar->Plan;
	const int32 N = Plan.OuterWall.Num();
	const FVector2D Merkez = Plan.Centre();

	auto KoseYaricapi = [&Plan](int32 i) { return Plan.MajorTowers.Contains(i) ? SurWall::MajorTowerRadius : SurWall::CornerTowerRadius; };
	auto KoseYuksekligi = [&Plan](int32 i) { return Plan.MajorTowers.Contains(i) ? SurWall::MajorTowerHeight : SurWall::CornerTowerHeight; };

	auto KenarAl = [&Plan, &Merkez, N](int32 e)
	{
		FKenar K;
		K.A = Plan.OuterWall[e];
		const FVector2D Fark = Plan.OuterWall[(e + 1) % N] - K.A;
		K.Boy = Fark.Size();
		K.W = Fark / K.Boy;
		K.Ic = FVector2D(-K.W.Y, K.W.X);
		if (FVector2D::DotProduct(Merkez - K.A, K.Ic) < 0.0) K.Ic = -K.Ic;
		K.Yaw = FMath::RadiansToDegrees(FMath::Atan2(K.W.Y, K.W.X));
		return K;
	};

	// Kule tepesinin çevresi: mazgal aralarını kapatan alçak korkuluk, dışa bakan yarıda bir de engel.
	// Yolun mazgalları aştığı yönlerde (Gelisler) engel yok; korkuluk orada basamağın altında kalır.
	auto KuleCevresi = [this](const FVector2D& T, double R, double H, TConstArrayView<TPair<FVector2D, FVector2D>> Gelisler, double YolKayma)
	{
		// Halkayı kısa düz parçalara böler: Is(birim yön, yaw, parça boyu)
		auto Halka = [](double Yaricap, double EnUzun, TFunctionRef<void(const FVector2D&, double, double)> Is)
		{
			const int32 Parca = FMath::CeilToInt32(UE_DOUBLE_TWO_PI * Yaricap / EnUzun);
			for (int32 j = 0; j < Parca; ++j)
			{
				const double Aci = (j + 0.5) * UE_DOUBLE_TWO_PI / Parca;
				Is(FVector2D(FMath::Cos(Aci), FMath::Sin(Aci)), FMath::RadiansToDegrees(Aci) + 90.0, UE_DOUBLE_TWO_PI * Yaricap / Parca * 1.05);
			}
		};
		Halka(R, 1.3, [&](const FVector2D& Yon, double Yaw, double Boy)
		{
			Kutu(Korkuluklar, T + Yon * (R - SurWall::TowerMerlonInset), Yaw, Boy, KorkulukKalinligi, H, H + KuleKorkulukBoyu);
		});
		// Engel daha kısa parçalarla: yolun açıklığı ile kenarın engeli arasında geçilecek boşluk kalmasın
		const double EngelYaricapi = R - MazgalIc - EngelKalinligi / 2.0;
		Halka(EngelYaricapi, 0.5, [&](const FVector2D& Yon, double Yaw, double Boy)
		{
			const FVector2D Yer = Yon * EngelYaricapi;
			// Dışarısı, sur kenarlarından en az birinin dış yanı. Şehrin ortasına göre bakılmaz: kenarlar ona dik değil.
			bool bSurIci = true;
			for (const TPair<FVector2D, FVector2D>& G : Gelisler)
			{
				bSurIci &= FVector2D::DotProduct(Yon, G.Value) > 0.1;
				const double Yanal = FVector2D::DotProduct(Yer, G.Value) + YolKayma;
				if (FVector2D::DotProduct(Yer, G.Key) > 0.0 && Yanal > YolDis - EngelKalinligi / 2.0 && Yanal < YolIc + 0.3) return;
			}
			if (!bSurIci) Kutu(Engeller, T + Yer, Yaw, Boy, EngelKalinligi, H, H + EngelBoyu);
		});
	};

	// Her kenarın kuleleri, yolun yüksekliği ve merdiven konabilecek düz yerler
	struct FDuzYer { int32 Kenar; double S; int32 Yon; };
	TArray<FDuzYer> DuzYerler;

	for (int32 e = 0; e < N; ++e)
	{
		const FKenar K = KenarAl(e);
		const int32 b = (e + 1) % N;
		const bool bKapi = Plan.GateEdges.Contains(e);
		const double Orta = K.Boy / 2.0;
		// Her kapının genişliği, yüksekliği ve burçları ayrı
		const FSurGateLayout Kapi = bKapi ? Plan.GateLayout(e) : FSurGateLayout();

		TArray<FKule> Kuleler;
		TArray<FAralik> Asilacak;
		// Yolun mazgal halkasını kestiği aralık(lar). bIceIn: kule tepesine inilir, yoksa üstü boydan boya geçilir
		auto KuleEkle = [&Kuleler, &Asilacak](const FKule& Kule, bool bIceIn)
		{
			Kuleler.Add(Kule);
			const double Yakin = FMath::Clamp(Kule.D, YolDis, YolIc) - Kule.D;
			const double Uzak = FMath::Max(FMath::Abs(YolDis - Kule.D), FMath::Abs(YolIc - Kule.D));
			const double Dis = FMath::Sqrt(FMath::Max(0.0, FMath::Square(Kule.R + MazgalDis) - FMath::Square(Yakin)));
			const double Ic = FMath::Sqrt(FMath::Max(0.0, FMath::Square(Kule.R - MazgalIc) - FMath::Square(Uzak))) - 0.05;
			const double Ust = Kule.H + MazgalPayi;
			if (bIceIn)
			{
				Asilacak.Add({ Kule.S - Dis, Kule.S - Ic, Ust });
				Asilacak.Add({ Kule.S + Ic, Kule.S + Dis, Ust });
			}
			else
			{
				Asilacak.Add({ Kule.S - Dis, Kule.S + Dis, Ust });
			}
		};

		KuleEkle({ 0.0, 0.0, KoseYaricapi(e), KoseYuksekligi(e) }, true);
		KuleEkle({ K.Boy, 0.0, KoseYaricapi(b), KoseYuksekligi(b) }, true);
		if (bKapi)
		{
			for (const double Yan : { -1.0, 1.0 })
			{
				const FKule Kule{ Orta + Yan * Kapi.Bastion, -Kapi.Build.BastionOffset, Kapi.Build.BastionRadius, Kapi.Build.BastionHeight };
				KuleEkle(Kule, true);
				KuleCevresi(K.Nokta(Kule.S, Kule.D), Kule.R, Kule.H, { { K.W, K.Ic }, { -K.W, K.Ic } }, Kule.D);
			}
			// Kapı bloğunun üstü düz ve korkuluksuz: iki kulenin arasında dış kenarına korkuluk, kulelerin içine 40 cm girer
			const double DisYanal = -(SurWall::Thickness + SurWall::GatehouseExtraDepth) / 2.0 + KorkulukKalinligi / 2.0 + 0.02;
			const double Kiris = FMath::Sqrt(FMath::Max(0.0, FMath::Square(Kapi.Build.BastionRadius) - FMath::Square(DisYanal + Kapi.Build.BastionOffset)));
			const double Yarim = Kapi.Bastion - Kiris + 0.4;
			Kutu(Korkuluklar, K.Nokta(Orta, DisYanal), K.Yaw, 2.0 * Yarim, KorkulukKalinligi, Kapi.Build.Height, Kapi.Build.Height + KorkulukBoyu);
			// Yandaki basamaklardan da atlanmasın: engel kule tepesine kadar
			Kutu(Engeller, K.Nokta(Orta, DisYanal + KorkulukKalinligi / 2.0), K.Yaw, 2.0 * Yarim, EngelKalinligi, Kapi.Build.Height, Kapi.Build.BastionHeight + MazgalPayi + EngelBoyu);
		}
		else
		{
			const int32 Ara = FMath::FloorToInt32(K.Boy / SurWall::MidTowerSpacing);
			for (int32 k = 1; k <= Ara; ++k)
			{
				const FKule Kule{ K.Boy * k / (Ara + 1), -SurWall::MidTowerOffset, SurWall::MidTowerRadius, SurWall::MidTowerHeight };
				KuleEkle(Kule, false);
				KuleCevresi(K.Nokta(Kule.S, Kule.D), Kule.R, Kule.H, { { K.W, K.Ic }, { -K.W, K.Ic } }, Kule.D);
				// Köprüden kule tepesine inen iki basamak
				for (int32 i = 1; i <= 2; ++i)
				{
					Kutu(Basamaklar, K.Nokta(Kule.S, YolDis - Genislik * i / 2.0), K.Yaw, 1.8, Genislik * i, Kule.H, Kule.H + MazgalPayi * (3 - i) / 3.0);
				}
			}
		}

		auto KuleTepesi = [&Kuleler](double S, double D) -> const FKule*
		{
			return Kuleler.FindByPredicate([S, D](const FKule& Kule) { return FMath::Square(S - Kule.S) + FMath::Square(D - Kule.D) < FMath::Square(Kule.R - MazgalIc); });
		};
		auto KapiUstu = [&](double S) { return bKapi && FMath::Abs(S - Orta) < Kapi.Block / 2.0; };

		// Yol 40 cm'lik dilimler halinde: her dilim, aşılacak yerlere basamak basamak yaklaşacak kadar yüksek
		const int32 Dilim = FMath::CeilToInt32(K.Boy / Genislik);
		const double DilimBoyu = K.Boy / Dilim;
		const double DilimEgimi = Riht / DilimBoyu;
		TArray<double> Yukseklik;
		Yukseklik.SetNum(Dilim);
		TBitArray<> Zeminde(false, Dilim);
		for (int32 i = 0; i < Dilim; ++i)
		{
			const double S = (i + 0.5) * DilimBoyu;
			double Zemin = SurWall::Height;
			if (KapiUstu(S)) Zemin = Kapi.Build.Height;
			if (const FKule* Kule = KuleTepesi(S, (YolDis + YolIc) / 2.0)) Zemin = FMath::Max(Zemin, Kule->H);
			double Y = Zemin;
			for (const FAralik& A : Asilacak)
			{
				const double Uzaklik = FMath::Max3(A.Bas - (S + DilimBoyu / 2.0), S - DilimBoyu / 2.0 - A.Son, 0.0);
				Y = FMath::Max(Y, A.Yukseklik - DilimEgimi * Uzaklik);
			}
			Yukseklik[i] = Y;
			Zeminde[i] = Y < Zemin + 0.01;
		}
		if (bKapi)
		{
			// Köşe burcu ile kapı burcunun ortası
			const double S = (KoseYaricapi(e) + Orta - Kapi.Bastion - Kapi.Build.BastionRadius) / 2.0;
			const FVector2D Onu = K.Nokta(S, (YolDis + YolIc) / 2.0);
			const double Y = Yukseklik[FMath::Clamp(FMath::FloorToInt32(S / DilimBoyu), 0, Dilim - 1)];
			KapiUstleri.Add(FTransform(FRotator(0.0, K.Yaw, 0.0), FVector(Onu.X * 100.0, Onu.Y * 100.0, (Y + 1.5) * 100.0)));
		}

		// Aynı yükseklikteki komşu dilimler tek kutu
		for (int32 i = 0; i < Dilim;)
		{
			int32 Son = i + 1;
			auto Disi = [&](int32 k) { const double S = (k + 0.5) * DilimBoyu; return KapiUstu(S) || KuleTepesi(S, YolDis - KorkulukKalinligi / 2.0) != nullptr; };
			while (Son < Dilim && Zeminde[Son] == Zeminde[i] && Disi(Son) == Disi(i) && FMath::IsNearlyEqual(Yukseklik[Son], Yukseklik[i], 0.001)) ++Son;
			const double S0 = i * DilimBoyu, S1 = Son * DilimBoyu;
			const double Y = Yukseklik[i];
			if (!Zeminde[i])
			{
				Kutu(Basamaklar, K.Nokta((S0 + S1) / 2.0, (YolDis + YolIc) / 2.0), K.Yaw, S1 - S0, YolIc - YolDis, SurWall::Height, Y);
			}
			if (!Disi(i))
			{
				// Basamaklar surun kendi korkuluğunu aşıyor: dış kenara basamakla yükselen korkuluk
				if (!Zeminde[i])
				{
					Kutu(Korkuluklar, K.Nokta((S0 + S1) / 2.0, YolDis - KorkulukKalinligi / 2.0), K.Yaw, S1 - S0, KorkulukKalinligi, SurWall::Height, Y + KorkulukBoyu);
				}
				Kutu(Engeller, K.Nokta((S0 + S1) / 2.0, YolDis - EngelKalinligi / 2.0), K.Yaw, S1 - S0, EngelKalinligi, SurWall::Height, Y + EngelBoyu);
			}

			// Sahanlık sığan düz sur üstü: merdiven iki yöne de inebilir
			if (Zeminde[i] && !Disi(i) && Y < SurWall::Height + 0.01 && S1 - S0 > Sahanlik + 0.4)
			{
				DuzYerler.Add({ e, S0 + 0.2, 1 });
				DuzYerler.Add({ e, S1 - 0.2 - Sahanlik, 1 });
				DuzYerler.Add({ e, S0 + 0.2 + Sahanlik, -1 });
				DuzYerler.Add({ e, S1 - 0.2, -1 });
			}
			i = Son;
		}
	}

	for (int32 t = 0; t < N; ++t)
	{
		const FKenar Giden = KenarAl(t), Gelen = KenarAl((t + N - 1) % N);
		KuleCevresi(Plan.OuterWall[t], KoseYaricapi(t), KoseYuksekligi(t), { { Giden.W, Giden.Ic }, { -Gelen.W, Gelen.Ic } }, 0.0);
	}

	// Seçili burçlara en yakın düz sur üstüne yerden merdiven
	const int32 BasamakSayisi = FMath::RoundToInt32(SurWall::Height / Riht);
	const double MerdivenBoyu = Sahanlik + BasamakSayisi * MerdivenGenis;
	TArray<FVector2D> Konanlar;
	for (const int32 t : MerdivenliBurclar)
	{
		if (!Plan.OuterWall.IsValidIndex(t)) continue;
		const FDuzYer* EnIyi = nullptr;
		double EnYakin = UE_DOUBLE_BIG_NUMBER;
		for (const FDuzYer& D : DuzYerler)
		{
			const FKenar K = KenarAl(D.Kenar);
			const double Alt = D.S + D.Yon * MerdivenBoyu;
			const double Bas = FMath::Min(D.S, Alt), Son = FMath::Max(D.S, Alt);
			// Kulelerin dibi gövdelerinden geniş; merdivenin ayağında yürüyecek yer kalsın
			if (Bas < KoseYaricapi(D.Kenar) * SurWall::TowerFootScale + 2.0 || Son > K.Boy - KoseYaricapi((D.Kenar + 1) % N) * SurWall::TowerFootScale - 2.0) continue;
			if (Plan.GateEdges.Contains(D.Kenar))
			{
				const FSurGateLayout Kapi = Plan.GateLayout(D.Kenar);
				const double KapiYani = Kapi.Bastion + Kapi.Build.BastionRadius * SurWall::TowerFootScale + 2.0;
				if (Son > K.Boy / 2.0 - KapiYani && Bas < K.Boy / 2.0 + KapiYani) continue;
			}
			const FVector2D Yer = K.Nokta((Bas + Son) / 2.0, 0.0);
			if (Konanlar.ContainsByPredicate([&](const FVector2D& O) { return FVector2D::Distance(O, Yer) < 2.0 * MerdivenBoyu; })) continue;
			const double Uzaklik = FVector2D::Distance(K.Nokta(D.S, 0.0), Plan.OuterWall[t]);
			if (Uzaklik < EnYakin)
			{
				EnYakin = Uzaklik;
				EnIyi = &D;
			}
		}
		if (!EnIyi)
		{
			UE_LOG(LogSurYolu, Warning, TEXT("%d. burcun yakınına merdiven sığmadı"), t);
			continue;
		}
		const FKenar K = KenarAl(EnIyi->Kenar);
		const double Ust = EnIyi->S, Yon = EnIyi->Yon;
		for (int32 k = 1; k <= BasamakSayisi; ++k)
		{
			// Her basamak sahanlığa kadar dolu bir blok; üst üste binerek merdiven olur
			const double Boy = Sahanlik + (BasamakSayisi - k) * MerdivenGenis;
			Kutu(Basamaklar, K.Nokta(Ust + Yon * Boy / 2.0, MerdivenYanal), K.Yaw, Boy, MerdivenEni, 0.0, k * SurWall::Height / BasamakSayisi);
		}
		// Sahanlığın öbür ucu boşluk: düz yürüyen aşağı düşmesin, sur üstüne dönsün
		Kutu(Korkuluklar, K.Nokta(Ust + Yon * KorkulukKalinligi / 2.0, MerdivenYanal), K.Yaw, KorkulukKalinligi, MerdivenEni, SurWall::Height, SurWall::Height + KorkulukBoyu);
		const FVector2D Ayak = K.Nokta(Ust + Yon * (MerdivenBoyu + 1.5), MerdivenYanal + 0.6);
		MerdivenBaslari.Add(FTransform(FRotator(0.0, Yon > 0.0 ? K.Yaw + 180.0 : K.Yaw, 0.0), FVector(Ayak.X * 100.0, Ayak.Y * 100.0, 100.0)));
		Konanlar.Add(K.Nokta(Ust + Yon * MerdivenBoyu / 2.0, 0.0));
		UE_LOG(LogSurYolu, Log, TEXT("%d. burcun merdiveni: %d. kenar, burca %.0f m"), t, EnIyi->Kenar, EnYakin);
	}

	UE_LOG(LogSurYolu, Log, TEXT("Sur yolu kuruldu: %d merdiven, %d basamak, %d korkuluk, %d engel parçası"),
		MerdivenBaslari.Num(), Basamaklar->GetInstanceCount(), Korkuluklar->GetInstanceCount(), Engeller->GetInstanceCount());
}

bool USurYoluKurucu::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void USurYoluKurucu::OnWorldBeginPlay(UWorld& Dunya)
{
	Super::OnWorldBeginPlay(Dunya);
	if (!Dunya.GetMapName().Contains(TEXT("SurIci")))
	{
		return;
	}
	if (TActorIterator<ASurYolu>(&Dunya))
	{
		return;   // haritaya elle konmuş
	}
	FActorSpawnParameters P;
	P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	P.ObjectFlags |= RF_Transient;
	Dunya.SpawnActor<ASurYolu>(ASurYolu::StaticClass(), FTransform::Identity, P);
}
