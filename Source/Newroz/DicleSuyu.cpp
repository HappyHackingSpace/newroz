#include "DicleSuyu.h"

#include "BahceArazi.h"
#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Dom/JsonObject.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Materials/MaterialInterface.h"
#include "PlanData.h"
#include "ProceduralMeshComponent.h"
#include "UObject/ConstructorHelpers.h"

DEFINE_LOG_CATEGORY_STATIC(LogDicle, Log, All);

namespace DicleSu
{
	/** Arazinin dışında yatağın ortası bu kadar derin (arazi.json'daki yatakla aynı), metre. */
	constexpr double EnDerin = 3.5;
	/** Nehrin kesiti: ortadan yana, yarı genişliğin kaçta kaçı. Kıyıda sık ki derinlik su çizgisine otursun. */
	constexpr double Kesit[] = { -1.0, -0.93, -0.86, -0.79, -0.7, -0.5, -0.2, 0.2, 0.5, 0.7, 0.79, 0.86, 0.93, 1.0 };
	constexpr double Adim = 6.0;
	constexpr double KiyiAdimi = 1.0;
	/** On Gözlü Köprü'nün yerinde (harita.json → kopruZ) kıyı boş kalır, metre. */
	constexpr double KopruPayi = 16.0;

	/** Batı kıyısında çakıl bundan geniş açılmaz: gerisinden patika geçiyor (dicleKiyisi.json → patikalar), metre. */
	constexpr double BatiEni = 5.0;

	struct FYuzey
	{
		TArray<FVector> Kose, Normal;
		TArray<int32> Ucgen;
		TArray<FVector2D> UV;
		TArray<FColor> Renk;
		TArray<FProcMeshTangent> Teget;

		/** Son iki sırayı üçgenlerle bağlar; yüz hep yukarı bakar. */
		void Bagla(int32 En)
		{
			const int32 K = Kose.Num() - En;
			for (int32 I = 1; I < En; ++I)
			{
				const int32 A = K - En + I - 1, B = A + 1, C = K + I - 1, D = C + 1;
				const double Yon = FVector2D::CrossProduct(FVector2D(Kose[B] - Kose[A]), FVector2D(Kose[C] - Kose[A]));
				if (Yon > 0.0) Ucgen.Append({ A, C, B, B, C, D });
				else Ucgen.Append({ A, B, C, B, D, C });
			}
		}

		void Yukle(UProceduralMeshComponent& Parca, int32 Bolum, UMaterialInterface* Malzeme)
		{
			Parca.CreateMeshSection(Bolum, Kose, Ucgen, Normal, UV, Renk, Teget, false);
			Parca.SetMaterial(Bolum, Malzeme);
		}
	};

	TArray<FVector2D> YoluOku(const FJsonObject& Plan)
	{
		TArray<FVector2D> Yol;
		const TArray<TSharedPtr<FJsonValue>>* Noktalar = nullptr;
		if (!Plan.TryGetArrayField(TEXT("dicle"), Noktalar)) return Yol;
		for (const TSharedPtr<FJsonValue>& Deger : *Noktalar)
		{
			const TSharedPtr<FJsonObject>* Nokta = nullptr;
			if (!Deger->TryGetObject(Nokta)) continue;
			const FVector2D P((*Nokta)->GetNumberField(TEXT("x")), (*Nokta)->GetNumberField(TEXT("z")));
			// Aralar doldurulur ki derinlik yatağı izlesin
			if (!Yol.IsEmpty())
			{
				const FVector2D Once = Yol.Last();
				const int32 Ara = FMath::CeilToInt32(FVector2D::Distance(Once, P) / Adim);
				for (int32 I = 1; I < Ara; ++I) Yol.Add(FMath::Lerp(Once, P, double(I) / Ara));
			}
			Yol.Add(P);
		}
		return Yol;
	}

	/** Taşsız ve kamışsız kalan yerler: değirmen ile pınar, iskele, kayıklar ve kelekler (dicleKiyisi.json). */
	TArray<FBox2D> Yapilar()
	{
		TArray<FBox2D> Liste;
		const TSharedPtr<FJsonObject> Kiyi = PlanData::Read(TEXT("dicleKiyisi.json"));
		const TArray<TSharedPtr<FJsonValue>>* Kutular = nullptr;
		if (!Kiyi) return Liste;
		for (const TCHAR* Alan : { TEXT("modeller"), TEXT("yuzenler") })
		{
			if (!Kiyi->TryGetArrayField(Alan, Kutular)) continue;
			for (const TSharedPtr<FJsonValue>& Deger : *Kutular)
			{
				const TSharedPtr<FJsonObject>* K = nullptr;
				if (!Deger->TryGetObject(K)) continue;
				const FVector2D Yer((*K)->GetNumberField(TEXT("x")), (*K)->GetNumberField(TEXT("z")));
				Liste.Add(FBox2D(Yer - 9.0, Yer + 9.0));
			}
		}
		if (!Kiyi->TryGetArrayField(TEXT("otsuz"), Kutular)) return Liste;
		for (const TSharedPtr<FJsonValue>& Deger : *Kutular)
		{
			const TSharedPtr<FJsonObject>* K = nullptr;
			if (!Deger->TryGetObject(K)) continue;
			Liste.Add(FBox2D(FVector2D((*K)->GetNumberField(TEXT("x0")), (*K)->GetNumberField(TEXT("z0"))),
				FVector2D((*K)->GetNumberField(TEXT("x1")), (*K)->GetNumberField(TEXT("z1")))).ExpandBy(3.0));
		}
		return Liste;
	}

	UProceduralMeshComponent* Parca(AActor& Sahip)
	{
		UProceduralMeshComponent* P = NewObject<UProceduralMeshComponent>(&Sahip);
		P->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		P->SetCastShadow(false);
		if (Sahip.GetRootComponent()) P->SetupAttachment(Sahip.GetRootComponent());
		else Sahip.SetRootComponent(P);
		P->RegisterComponent();
		return P;
	}
}

UDicleSuyu::UDicleSuyu()
{
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> Yuzey(TEXT("/Game/Efektler/Su/M_Nehir.M_Nehir"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> Kiyi(TEXT("/Game/Efektler/Su/M_NehirKiyi.M_NehirKiyi"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Kaya1(TEXT("/Game/Modeller/Doga/Bahce/SM_Kaya1.SM_Kaya1"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Kaya2(TEXT("/Game/Modeller/Doga/Bahce/SM_Kaya2.SM_Kaya2"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Kamis(TEXT("/Game/Modeller/Doga/Bahce/SM_Kamis.SM_Kamis"));
	Su = Yuzey.Object;
	Cakil = Kiyi.Object;
	Kenardakiler = { Kaya1.Object, Kaya2.Object, Kamis.Object };
}

bool UDicleSuyu::DoesSupportWorldType(const EWorldType::Type Tur) const
{
	return Tur == EWorldType::Game || Tur == EWorldType::PIE;
}

double UDicleSuyu::Derinlik(const FBahceArazi& Arazi, const FVector2D& Metre, double Yana, double YariGenislik, double SuMetre)
{
	if (Metre.GetAbsMax() < Arazi.Yari()) return SuMetre - Arazi.Yukseklik(Metre);
	return DicleSu::EnDerin * (1.0 - FMath::Square(Yana / YariGenislik));
}

void UDicleSuyu::OnWorldBeginPlay(UWorld& Dunya)
{
	Super::OnWorldBeginPlay(Dunya);
	const TSharedPtr<FJsonObject> Plan = PlanData::Read(TEXT("harita.json"));
	const TArray<FVector2D> Yol = Plan ? DicleSu::YoluOku(*Plan) : TArray<FVector2D>();
	FBahceArazi Arazi;
	const bool bArazi = Plan && Arazi.Yukle(*Plan);

	// Taslak şeritler kendi malzemelerinden (MI_Su) tanınır
	TArray<UStaticMeshComponent*> Seritler;
	double Yukseklik = 0.0;
	double Genislik = 0.0;
	for (TActorIterator<AActor> It(&Dunya); It; ++It)
	{
		TInlineComponentArray<UStaticMeshComponent*> Parcalar(*It);
		for (UStaticMeshComponent* Parca : Parcalar)
		{
			const UMaterialInterface* Malzeme = Parca->GetNumMaterials() > 0 ? Parca->GetMaterial(0) : nullptr;
			if (!Malzeme || Malzeme->GetFName() != TEXT("MI_Su")) continue;
			Seritler.Add(Parca);
			const FVector Boyut = Parca->GetComponentScale().GetAbs() * 100.0;
			Yukseklik = Parca->Bounds.Origin.Z + Parca->Bounds.BoxExtent.Z;
			// En ince kenar kalınlık, en uzunu parçanın boyu, ortancası nehrin genişliği
			Genislik = FMath::Max(Genislik, Boyut.X + Boyut.Y + Boyut.Z - Boyut.GetMax() - Boyut.GetMin());
		}
	}
	if (!Su || !bArazi || Yol.Num() < 2 || Seritler.IsEmpty())
	{
		UE_LOG(LogDicle, Warning, TEXT("Dicle çizilemedi (malzeme %s, arazi %s, %d nokta, %d şerit); taslak şeritler kalıyor"),
			Su ? TEXT("var") : TEXT("yok"), bArazi ? TEXT("var") : TEXT("yok"), Yol.Num(), Seritler.Num());
		return;
	}

	const double Yari = Genislik * 0.005;
	const double SuMetre = Yukseklik * 0.01;
	DicleSu::FYuzey Yuzey;
	double Akis = 0.0;
	for (int32 I = 0; I < Yol.Num(); ++I)
	{
		const FVector2D Yon = (Yol[FMath::Min(I + 1, Yol.Num() - 1)] - Yol[FMath::Max(I - 1, 0)]).GetSafeNormal();
		const FVector2D Yan(-Yon.Y, Yon.X);
		if (I > 0) Akis += FVector2D::Distance(Yol[I - 1], Yol[I]);
		for (const double Pay : DicleSu::Kesit)
		{
			const FVector2D Metre = Yol[I] + Yan * Pay * Yari;
			Yuzey.Kose.Add(FVector(Metre * 100.0, Yukseklik));
			Yuzey.Normal.Add(FVector::UpVector);
			// UV metre cinsinden: U nehrin ortasından yana, V akış boyunca
			Yuzey.UV.Add(FVector2D(Pay * Yari, Akis));
			// Malzeme derinliği buradan okur: R = (metre + 1) / 5
			Yuzey.Renk.Add(FColor(uint8(FMath::Clamp((Derinlik(Arazi, Metre, Pay * Yari, Yari, SuMetre) + 1.0) * 51.0, 0.0, 255.0)), 0, 0));
			Yuzey.Teget.Add(FProcMeshTangent(FVector(Yan, 0.0), true));
		}
		if (I > 0) Yuzey.Bagla(UE_ARRAY_COUNT(DicleSu::Kesit));
	}

	FActorSpawnParameters P;
	P.ObjectFlags |= RF_Transient;
	AActor* Nehir = Dunya.SpawnActor<AActor>(P);
	Yuzey.Yukle(*DicleSu::Parca(*Nehir), 0, Su);
	double Kopru = TNumericLimits<double>::Max();
	Plan->TryGetNumberField(TEXT("kopruZ"), Kopru);
	KiyiKur(*Nehir, Arazi, Yari, SuMetre, Kopru);
	for (UStaticMeshComponent* Serit : Seritler) Serit->SetHiddenInGame(true);
	UE_LOG(LogDicle, Log, TEXT("Dicle %.0f m boyunca akıyor, %.0f m geniş, %d taslak şerit gizlendi"), Akis, Genislik * 0.01, Seritler.Num());
}

void UDicleSuyu::KiyiKur(AActor& Nehir, const FBahceArazi& Arazi, double YariGenislik, double SuMetre, double Kopru) const
{
	const TArray<FBox2D> Yapilar = DicleSu::Yapilar();
	FRandomStream Sans(136);
	TArray<FTransform> Yerler[3];
	// Kıyı 250 metrelik bölümlere ayrılır: görüş dışında kalan hiç çizilmez
	constexpr int32 Bolum = 250;
	const int32 Adet = FMath::FloorToInt32((Arazi.Yari() - 4.0) * 2.0 / DicleSu::KiyiAdimi);
	for (const double Taraf : { -1.0, 1.0 })
	{
		DicleSu::FYuzey Yuzey;
		const auto Bitir = [&]()
		{
			if (Yuzey.Ucgen.IsEmpty() || !Cakil) return;
			Yuzey.Yukle(*DicleSu::Parca(Nehir), 0, Cakil);
		};
		for (int32 I = 0; I <= Adet; ++I)
		{
			const double Z = -Arazi.Yari() + 4.0 + I * DicleSu::KiyiAdimi;
			const double Orta = Arazi.NehirX(Z);
			const FVector2D Yan = FVector2D(1.0, -(Arazi.NehirX(Z + 4.0) - Arazi.NehirX(Z - 4.0)) / 8.0).GetSafeNormal() * Taraf;
			const auto Yer = [&](double Uzak) { return FVector2D(Orta, Z) + Yan * Uzak; };
			double Cizgi = YariGenislik * 0.5;
			while (Cizgi < YariGenislik + 20.0 && Arazi.Yukseklik(Yer(Cizgi)) < SuMetre) Cizgi += 0.25;

			// Yer yer birkaç metreye açılan çakıl yığınları, arada dar bir kenar
			const double Acik = FMath::Max(0.0, FMath::PerlinNoise1D(Z * 0.011 + Taraf * 31.7) + 0.15);
			const double En = FMath::Min(1.6 + 1.2 * FMath::PerlinNoise1D(Z * 0.07 + Taraf * 9.1) + 9.0 * Acik, Taraf < 0.0 ? DicleSu::BatiEni : 12.0);
			// Arazinin kırıkları arasından çıkmaması için sık
			constexpr double Paylar[] = { 0.0, 0.1, 0.2, 0.3, 0.4, 0.5, 0.6, 0.7, 0.8, 0.9, 1.0 };
			constexpr int32 KiyiEni = UE_ARRAY_COUNT(Paylar) + 1;
			for (int32 K = 0; K < KiyiEni; ++K)
			{
				// İlk köşe suyun altında: su çizgisinde aralık kalmasın
				const double Uzak = K == 0 ? -1.2 : Paylar[K - 1] * En;
				const FVector2D Metre = Yer(Cizgi + Uzak);
				const double Boy = Arazi.Yukseklik(Metre);
				Yuzey.Kose.Add(FVector(Metre, Boy + 0.05) * 100.0);
				Yuzey.Normal.Add(Arazi.Normal(Metre));
				Yuzey.UV.Add(Metre);
				const double Kenar = K == 0 ? 1.0 : 1.0 - FMath::Square(Paylar[K - 1]);
				const double Islak = 1.0 - (Boy - SuMetre) / 0.32;
				Yuzey.Renk.Add(FColor(uint8(Kenar * 255.0), uint8(FMath::Clamp(Islak, 0.0, 1.0) * 255.0), 0));
				Yuzey.Teget.Add(FProcMeshTangent(FVector::XAxisVector, true));
			}
			if (Yuzey.Kose.Num() > KiyiEni) Yuzey.Bagla(KiyiEni);
			if (I > 0 && I % Bolum == 0)
			{
				Bitir();
				// Son kesit yeni bölümde yinelenir ki arada boşluk kalmasın
				DicleSu::FYuzey Yeni;
				Yeni.Kose.Append(Yuzey.Kose.GetData() + Yuzey.Kose.Num() - KiyiEni, KiyiEni);
				Yeni.Normal.Append(Yuzey.Normal.GetData() + Yuzey.Normal.Num() - KiyiEni, KiyiEni);
				Yeni.UV.Append(Yuzey.UV.GetData() + Yuzey.UV.Num() - KiyiEni, KiyiEni);
				Yeni.Renk.Append(Yuzey.Renk.GetData() + Yuzey.Renk.Num() - KiyiEni, KiyiEni);
				Yeni.Teget.Append(Yuzey.Teget.GetData() + Yuzey.Teget.Num() - KiyiEni, KiyiEni);
				Yuzey = MoveTemp(Yeni);
			}

			if (FMath::Abs(Z - Kopru) < DicleSu::KopruPayi) continue;
			const auto Dik = [&](int32 Tur, double Uzak, double Boy, double Gomulu)
			{
				const FVector2D Metre = Yer(Cizgi + Uzak) + FVector2D(0.0, Sans.FRandRange(-1.f, 1.f));
				if (Yapilar.ContainsByPredicate([&](const FBox2D& Kutu) { return Kutu.IsInside(Metre); })) return;
				Yerler[Tur].Add(FTransform(FRotator(0.0, Sans.FRandRange(0.f, 360.f), 0.0),
					FVector(Metre, FMath::Max(Arazi.Yukseklik(Metre), SuMetre - 0.5) - Gomulu) * 100.0, FVector(Boy)));
			};
			// Çakılın açıldığı yerde taş, kapandığı yerde kamış
			if (Sans.FRand() < 0.05f + 0.25f * float(Acik)) Dik(Sans.RandRange(0, 1), Sans.FRandRange(-2.2f, float(En) * 0.7f), Sans.FRandRange(0.12f, 0.45f), 0.05);
			if (Acik <= 0.0 && FMath::PerlinNoise1D(Z * 0.045 + Taraf * 3.3) > 0.05)
			{
				for (int32 K = 0; K < 2; ++K) Dik(2, Sans.FRandRange(-1.3f, 0.9f), Sans.FRandRange(0.6f, 1.1f), 0.0);
			}
		}
		Bitir();
	}
	for (int32 Tur = 0; Tur < 3; ++Tur)
	{
		if (!Kenardakiler[Tur] || Yerler[Tur].IsEmpty()) continue;
		UHierarchicalInstancedStaticMeshComponent* H = NewObject<UHierarchicalInstancedStaticMeshComponent>(&Nehir);
		H->SetStaticMesh(Kenardakiler[Tur]);
		H->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		H->SetCastShadow(Tur < 2);
		H->SetCullDistances(0, Tur < 2 ? 30000 : 20000);
		H->SetupAttachment(Nehir.GetRootComponent());
		H->RegisterComponent();
		H->AddInstances(Yerler[Tur], false);
	}
	UE_LOG(LogDicle, Log, TEXT("Kıyıda %d taş, %d kamış öbeği"), Yerler[0].Num() + Yerler[1].Num(), Yerler[2].Num());
}
