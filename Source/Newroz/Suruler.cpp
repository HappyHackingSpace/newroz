#include "Suruler.h"

#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "PlanData.h"

DEFINE_LOG_CATEGORY_STATIC(LogSuruler, Log, All);

namespace SuruAyari
{
	const TCHAR* const Modeller[] = { TEXT("SM_Koyun"), TEXT("SM_Koc"), TEXT("SM_Kuzu"), TEXT("SM_Keci") };
	/** Malzemenin beklediği sayılar: yürüyüş evresi, yürüme ve otlama payı, ağır evre, boya (Araclar/koy_kur.py). */
	constexpr int32 Sayilar = 7;
	/** Sürü bu uzaklığa dek her karede, sonra saniyede dört kez, en sonunda hiç yürütülmez (metre). */
	constexpr double Yakin = 90.0;
	constexpr double Orta = 320.0;
	constexpr double Gorunur = 650.0;
	/** Kawa bu kadar yaklaşınca hayvan kaçar (metre). */
	constexpr double Urkme = 3.6;
	constexpr double DonusHizi = 2.4;

	FLinearColor Boya(FSuruDavranisi::ETur Tur, FRandomStream& Sans)
	{
		const float Zar = Sans.FRand(), Ton = Sans.FRandRange(0.85f, 1.08f);
		if (Tur != FSuruDavranisi::ETur::Keci)
		{
			// Yün kirli beyaz; on koyundan biri boz ya da kara
			if (Zar < 0.05f) return FLinearColor(0.10f, 0.075f, 0.06f) * Ton;
			if (Zar < 0.11f) return FLinearColor(0.42f, 0.33f, 0.25f) * Ton;
			return FLinearColor(0.80f, 0.73f, 0.60f) * Ton;
		}
		// Kıl keçisi çoğunlukla kara
		if (Zar < 0.66f) return FLinearColor(0.035f, 0.030f, 0.028f) * Ton;
		if (Zar < 0.86f) return FLinearColor(0.17f, 0.085f, 0.045f) * Ton;
		return FLinearColor(0.62f, 0.56f, 0.48f) * Ton;
	}
}

void FSuruDavranisi::Kur(const FKoyPlani::FSuru& Plan, int32 Tohum, double Pay)
{
	Sans.Initialize(Tohum);
	Duraklar = Plan.Duraklar;
	Yaricap = Plan.Yaricap;
	Durak = 0;
	Merkez = Duraklar.IsEmpty() ? FVector2D::ZeroVector : Duraklar[0];
	DurakSuresi = Sans.FRandRange(30.f, 70.f);
	Hayvanlar.Reset();
	const auto Ekle = [&](ETur Tur, int32 Sayi)
	{
		const int32 Kalan = Sayi > 0 ? FMath::Max(1, FMath::RoundToInt32(Sayi * Pay)) : 0;
		for (int32 I = 0; I < Kalan; ++I)
		{
			FHayvan& H = Hayvanlar.AddDefaulted_GetRef();
			H.Tur = Tur;
			H.Boy = Sans.FRandRange(0.9f, 1.07f);
			H.Aci = Sans.FRandRange(-UE_PI, UE_PI);
			H.Agir = Sans.FRand();
			H.Adim = Sans.FRand();
			H.Sure = Sans.FRandRange(1.f, 14.f);
			H.Boya = SuruAyari::Boya(Tur, Sans);
		}
	};
	// Kuzular sona gelir: analarının sırası belli olsun
	Ekle(ETur::Koyun, Plan.Koyun);
	const int32 Analar = Hayvanlar.Num();
	Ekle(ETur::Koc, Plan.Koc);
	Ekle(ETur::Keci, Plan.Keci);
	const int32 Buyukler = Hayvanlar.Num();
	Ekle(ETur::Kuzu, Plan.Kuzu);
	for (int32 I = 0; I < Hayvanlar.Num(); ++I)
	{
		FHayvan& H = Hayvanlar[I];
		if (I >= Buyukler && Analar > 0) H.Ana = (I - Buyukler) % Analar;
		// Ayçiçeği dizilimi: sıkışmadan, eşit dağılırlar
		const double R = Yaricap * FMath::Sqrt((I + 0.5) / Hayvanlar.Num()), A = I * 2.39996 + Sans.FRandRange(-0.3f, 0.3f);
		H.Yer = Merkez + FVector2D(FMath::Cos(A), FMath::Sin(A)) * R;
		H.Hedef = H.Yer;
	}
}

void FSuruDavranisi::YeniHedef(FHayvan& H)
{
	if (Hayvanlar.IsValidIndex(H.Ana))
	{
		const double A = Sans.FRandRange(-UE_PI, UE_PI);
		H.Hedef = Hayvanlar[H.Ana].Yer + FVector2D(FMath::Cos(A), FMath::Sin(A)) * Sans.FRandRange(1.0f, 2.2f);
		return;
	}
	// Çoğu birkaç adım ötedeki ota gider; sürüden kopan merkeze yönelir
	const double Uzak = FVector2D::Distance(H.Yer, Merkez);
	const double Yay = Uzak > Yaricap ? 0.5 : 2.6;
	const FVector2D Yon = Uzak > Yaricap ? (Merkez - H.Yer) / Uzak : FVector2D(FMath::Cos(H.Aci), FMath::Sin(H.Aci));
	H.Hedef = H.Yer + Yon.GetRotated(FMath::RadiansToDegrees(Sans.FRandRange(float(-Yay), float(Yay)) * 0.5)) * (Uzak > Yaricap ? FMath::Min(Uzak - Yaricap * 0.5, 9.0) : double(Sans.FRandRange(1.2f, 5.f)));
}

void FSuruDavranisi::Ilerle(double Gecen, const FVector2D* Kacilan)
{
	DurakSuresi -= Gecen;
	if (DurakSuresi <= 0.0 && Duraklar.Num() > 1)
	{
		// Merkez yeni durağa usul usul kayar, sürü arkasından otlayarak gider
		const FVector2D Kalan = Duraklar[(Durak + 1) % Duraklar.Num()] - Merkez;
		const double Yol = 0.13 * Gecen;
		if (Kalan.Size() <= Yol)
		{
			Durak = (Durak + 1) % Duraklar.Num();
			DurakSuresi = Sans.FRandRange(50.f, 110.f);
		}
		else Merkez += Kalan.GetSafeNormal() * Yol;
	}

	for (int32 I = 0; I < Hayvanlar.Num(); ++I)
	{
		FHayvan& H = Hayvanlar[I];
		H.Sure -= Gecen;
		const bool bYolda = H.Hal == EHal::Yuru || H.Hal == EHal::Kac;
		if (Kacilan && FVector2D::DistSquared(*Kacilan, H.Yer) < FMath::Square(SuruAyari::Urkme))
		{
			if (H.Hal != EHal::Kac || H.Sure < 0.5)
			{
				// Kawa tam üstündeyse baktığı yöne kaçar
				FVector2D Yon = (H.Yer - *Kacilan).GetSafeNormal();
				if (Yon.IsNearlyZero()) Yon = FVector2D(FMath::Cos(H.Aci), FMath::Sin(H.Aci));
				H.Hedef = H.Yer + Yon.GetRotated(Sans.FRandRange(-25.f, 25.f)) * Sans.FRandRange(5.f, 8.f);
				H.Hal = EHal::Kac;
				H.Sure = 4.0;
			}
		}
		else if (bYolda && (FVector2D::DistSquared(H.Hedef, H.Yer) < 0.09 || H.Sure <= 0.0))
		{
			H.Hal = H.Hal == EHal::Kac || Sans.FRand() < 0.15f ? EHal::Bak : EHal::Otla;
			H.Sure = H.Hal == EHal::Bak ? Sans.FRandRange(2.f, 6.f) : Sans.FRandRange(9.f, 30.f);
		}
		else if (!bYolda && H.Sure <= 0.0)
		{
			if (H.Hal == EHal::Otla && Sans.FRand() < 0.12f)
			{
				H.Hal = EHal::Bak;
				H.Sure = Sans.FRandRange(2.f, 5.f);
			}
			else
			{
				YeniHedef(H);
				H.Hal = EHal::Yuru;
				H.Sure = 22.0;
			}
		}

		FVector2D Istenen = FVector2D::ZeroVector;
		const bool bYuruyor = H.Hal == EHal::Yuru || H.Hal == EHal::Kac;
		if (bYuruyor) Istenen = (H.Hedef - H.Yer).GetSafeNormal();
		// Komşusuna sokulan kenara açılır
		FVector2D It = FVector2D::ZeroVector;
		for (int32 J = 0; J < Hayvanlar.Num(); ++J)
		{
			if (J == I) continue;
			const FVector2D Fark = H.Yer - Hayvanlar[J].Yer;
			const double Aralik = Govde(H.Tur) * H.Boy + Govde(Hayvanlar[J].Tur) * Hayvanlar[J].Boy, D2 = Fark.SizeSquared();
			if (D2 >= Aralik * Aralik) continue;
			const double D = FMath::Sqrt(D2);
			It += (D > 0.01 ? Fark / D : FVector2D(FMath::Cos(I * 2.4), FMath::Sin(I * 2.4))) * (1.0 - D / Aralik);
		}
		if (bYuruyor) Istenen = (Istenen + It * 1.6).GetSafeNormal();

		const double Cevrim = CevrimYolu(H.Tur) * H.Boy;
		double HedefHiz = bYuruyor ? Cevrim * (H.Hal == EHal::Kac ? 2.1 : 0.9) : 0.0;
		if (bYuruyor && !Istenen.IsNearlyZero())
		{
			const double Donus = FMath::FindDeltaAngleRadians(H.Aci, FMath::Atan2(Istenen.Y, Istenen.X));
			H.Aci = FMath::UnwindRadians(H.Aci + FMath::Clamp(Donus, -SuruAyari::DonusHizi * Gecen, SuruAyari::DonusHizi * Gecen));
			// Arkasına dönerken yavaşlar, yan yan kaymaz
			HedefHiz *= FMath::Clamp(FMath::Cos(Donus), 0.15, 1.0);
		}
		H.Hiz = FMath::FInterpTo(H.Hiz, HedefHiz, Gecen, 5.0);
		const double Yol = H.Hiz * Gecen;
		H.Yer += FVector2D(FMath::Cos(H.Aci), FMath::Sin(H.Aci)) * Yol + It * FMath::Min(0.35 * Gecen, 0.05);
		H.Adim = FMath::Frac(H.Adim + Yol / Cevrim);
		H.Agir = FMath::Frac(H.Agir + Gecen / 4.0);
		H.Yuruyen = FMath::FInterpTo(H.Yuruyen, FMath::Clamp(H.Hiz / (Cevrim * 0.5), 0.0, 1.0), Gecen, 7.0);
		// Baş otlamaya ağır iner, ürkünce çabuk kalkar
		H.Otlayan = FMath::Min(FMath::FInterpTo(H.Otlayan, H.Hal == EHal::Otla ? 1.0 : 0.0, Gecen, H.Hal == EHal::Kac ? 9.0 : 2.6), 1.0 - H.Yuruyen);
	}
}

bool USuruler::DoesSupportWorldType(const EWorldType::Type Tur) const
{
	return Tur == EWorldType::Game || Tur == EWorldType::PIE;
}

void USuruler::OnWorldBeginPlay(UWorld& Dunya)
{
	Super::OnWorldBeginPlay(Dunya);
	const TSharedPtr<FJsonObject> Plan = PlanData::Read(TEXT("harita.json"));
	FKoyPlani Koy;
	if (!Plan || !Koy.Oku() || !Arazi.Yukle(*Plan)) return;
	FActorSpawnParameters Ayar;
	Ayar.ObjectFlags |= RF_Transient;
	Tutucu = Dunya.SpawnActor<AActor>(Ayar);
	USceneComponent* Kok = NewObject<USceneComponent>(Tutucu);
	Tutucu->SetRootComponent(Kok);
	Kok->RegisterComponent();
	const bool bTelefon = Dunya.GetFeatureLevel() <= ERHIFeatureLevel::ES3_1;
	int32 Toplam = 0;
	for (int32 S = 0; S < Koy.Suruler.Num(); ++S)
	{
		FSuru& Suru = Suruler.AddDefaulted_GetRef();
		Suru.Davranis.Kur(Koy.Suruler[S], 105 + S, bTelefon ? 0.6 : 1.0);
		// Açılışta hepsi aynı anda otluyor olmasın
		for (int32 I = 0; I < 200; ++I) Suru.Davranis.Ilerle(0.1, nullptr);
		for (int32 T = 0; T < int32(FSuruDavranisi::ETur::Sayi); ++T)
		{
			Suru.Parca[T] = INDEX_NONE;
			TArray<float> Sayilar;
			int32 Kac = 0;
			for (const FSuruDavranisi::FHayvan& H : Suru.Davranis.Hayvanlar) Kac += int32(H.Tur) == T;
			UStaticMesh* Mesh = Kac > 0 ? LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/Hayvanlar/Suru/%s.%s"), SuruAyari::Modeller[T], SuruAyari::Modeller[T])) : nullptr;
			if (!Mesh) continue;
			UInstancedStaticMeshComponent* Parca = NewObject<UInstancedStaticMeshComponent>(Tutucu);
			Parca->SetStaticMesh(Mesh);
			Parca->SetMobility(EComponentMobility::Movable);
			Parca->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Parca->SetCanEverAffectNavigation(false);
			Parca->SetNumCustomDataFloats(SuruAyari::Sayilar);
			Parca->bAffectDistanceFieldLighting = false;
			Parca->SetCullDistances(FMath::RoundToInt32(SuruAyari::Gorunur * 90.0), FMath::RoundToInt32(SuruAyari::Gorunur * 100.0));
			Parca->SetupAttachment(Kok);
			Parca->RegisterComponent();
			TArray<FTransform> Bos;
			Bos.Init(FTransform::Identity, Kac);
			Parca->AddInstances(Bos, false, true);
			Suru.Parca[T] = Parcalar.Add(Parca);
			Toplam += Kac;
		}
		Yerlestir(Suru);
	}
	UE_LOG(LogSuruler, Log, TEXT("%d sürü, %d hayvan"), Suruler.Num(), Toplam);
}

void USuruler::Yerlestir(FSuru& Suru)
{
	for (int32 T = 0; T < int32(FSuruDavranisi::ETur::Sayi); ++T)
	{
		if (!Parcalar.IsValidIndex(Suru.Parca[T])) continue;
		TArray<FTransform, TInlineAllocator<64>> Yerler;
		TArray<float, TInlineAllocator<64 * SuruAyari::Sayilar>> Sayilar;
		for (const FSuruDavranisi::FHayvan& H : Suru.Davranis.Hayvanlar)
		{
			if (int32(H.Tur) != T) continue;
			const FQuat Egim = FQuat::FindBetweenNormals(FVector::UpVector, Arazi.Normal(H.Yer));
			Yerler.Add(FTransform(Egim * FQuat(FVector::UpVector, H.Aci), FVector(H.Yer, Arazi.Yukseklik(H.Yer)) * 100.0, FVector(H.Boy)));
			Sayilar.Append({ float(H.Adim), float(H.Yuruyen), float(H.Otlayan), float(H.Agir), H.Boya.R, H.Boya.G, H.Boya.B });
		}
		UInstancedStaticMeshComponent* Parca = Parcalar[Suru.Parca[T]];
		Parca->SetCustomData(0, Yerler.Num() - 1, Sayilar, false);
		Parca->BatchUpdateInstancesTransforms(0, MakeArrayView(Yerler), true, true, false);
	}
}

void USuruler::Tick(float Gecen)
{
	Super::Tick(Gecen);
	const APlayerController* Oyuncu = GetWorld()->GetFirstPlayerController();
	if (!Oyuncu || Suruler.IsEmpty()) return;
	FVector Goz;
	FRotator Bakis;
	Oyuncu->GetPlayerViewPoint(Goz, Bakis);
	const APawn* Kawa = Oyuncu->GetPawn();
	const FVector2D KawaYeri = Kawa ? FVector2D(Kawa->GetActorLocation()) / 100.0 : FVector2D::ZeroVector;
	for (FSuru& Suru : Suruler)
	{
		const double Uzak = FVector2D::Distance(FVector2D(Goz) / 100.0, Suru.Davranis.Merkez) - Suru.Davranis.Yaricap;
		if (Uzak > SuruAyari::Orta) continue;
		Suru.Biriken += Gecen;
		if (Uzak > SuruAyari::Yakin && Suru.Biriken < 0.25) continue;
		// Uzun bir takılmada hayvan ileri fırlamasın
		const double Sure = FMath::Min(Suru.Biriken, 0.3);
		Suru.Biriken = 0.0;
		const bool bYakinda = Kawa && FVector2D::Distance(KawaYeri, Suru.Davranis.Merkez) < Suru.Davranis.Yaricap * 2.5 + 20.0;
		Suru.Davranis.Ilerle(Sure, bYakinda ? &KawaYeri : nullptr);
		Yerlestir(Suru);
	}
}
