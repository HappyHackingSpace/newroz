#include "HevselBahceleri.h"

#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Firewood.h"
#include "HAL/IConsoleManager.h"
#include "Koyler.h"
#include "Materials/MaterialInterface.h"
#include "PlanData.h"
#include "ProceduralMeshComponent.h"

DEFINE_LOG_CATEGORY_STATIC(LogHevsel, Log, All);

namespace HevselBahce
{
	struct FModel
	{
		const TCHAR* Ad;
		/** Bundan ötede çizilmez (metre); 0: hep çizilir. */
		double Gorunur;
		bool bGolge;
		/** Gövdesi oyuncuyu durdurur. */
		bool bEngel;
	};

	// Sıra EBitki ile aynı
	const FModel Bitkiler[] = {
		{ TEXT("SM_Kavak1"), 0, true, true }, { TEXT("SM_Kavak2"), 0, true, true }, { TEXT("SM_Sogut"), 0, true, true },
		{ TEXT("SM_Meyve1"), 0, true, true }, { TEXT("SM_Meyve2"), 0, true, true }, { TEXT("SM_Dut"), 0, true, true },
		{ TEXT("SM_Mese"), 0, true, true }, { TEXT("SM_Alic"), 0, true, true },
		{ TEXT("SM_Cali"), 420, true, false }, { TEXT("SM_Geven"), 240, false, false }, { TEXT("SM_Kamis"), 200, false, false },
		{ TEXT("SM_UzunOt"), 80, false, false }, { TEXT("SM_Marul"), 80, false, false }, { TEXT("SM_Sogan"), 80, false, false },
		{ TEXT("SM_Yesillik"), 80, false, false }, { TEXT("SM_Kaya1"), 600, true, true }, { TEXT("SM_Kaya2"), 600, true, true },
	};

	// Sıra EOrtu ile aynı
	const TCHAR* const Ortuler[] = { TEXT("MI_BahceSurulu"), TEXT("MI_BahceSebze"), TEXT("MI_BahceEkin"), TEXT("MI_BahceCimen"),
		TEXT("MI_BahceTaslik"), TEXT("MI_BahceYol"), TEXT("MI_BahceArk"), TEXT("M_ArkSuyu") };

	/** sg.FoliageQuality 0-3: ağacın, sonra ot ile sebzenin kaçta kaçı dikilir. */
	constexpr double AgacPayi[] = { 0.22, 0.42, 0.8, 1.0 };
	constexpr double OtPayi[] = { 0.0, 0.25, 0.7, 1.0 };
	/** Örtüler bu genişlikte bölgelere toplanır (metre): görüş dışında kalan bölge hiç çizilmez. */
	constexpr double Bolge = 340.0;
	/** Vadi tabanının yüksekliği; bunun dışı yamaç ya da su. */
	constexpr double TabanAlt = -14.8;
	constexpr double TabanUst = -12.3;

	double Yumusat(double Bas, double Son, double Deger)
	{
		const double T = FMath::Clamp((Deger - Bas) / (Son - Bas), 0.0, 1.0);
		return T * T * (3.0 - 2.0 * T);
	}

	TArray<FVector2D> Noktalar(const FJsonObject& Kayit)
	{
		TArray<FVector2D> Liste;
		const TArray<TSharedPtr<FJsonValue>>* Degerler = nullptr;
		if (!Kayit.TryGetArrayField(TEXT("noktalar"), Degerler)) return Liste;
		for (const TSharedPtr<FJsonValue>& Deger : *Degerler)
		{
			const TArray<TSharedPtr<FJsonValue>>* Cift = nullptr;
			if (Deger->TryGetArray(Cift) && Cift->Num() == 2) Liste.Add(FVector2D((*Cift)[0]->AsNumber(), (*Cift)[1]->AsNumber()));
		}
		return Liste;
	}

	TArray<TSharedPtr<FJsonObject>> Kayitlar(const FJsonObject& Kok, const TCHAR* Alan)
	{
		TArray<TSharedPtr<FJsonObject>> Liste;
		const TArray<TSharedPtr<FJsonValue>>* Degerler = nullptr;
		if (!Kok.TryGetArrayField(Alan, Degerler)) return Liste;
		for (const TSharedPtr<FJsonValue>& Deger : *Degerler)
		{
			const TSharedPtr<FJsonObject>* Kayit = nullptr;
			if (Deger->TryGetObject(Kayit)) Liste.Add(*Kayit);
		}
		return Liste;
	}

	/** Köşelerden geçen eğri, yaklaşık Adim metrede bir nokta. */
	TArray<FVector2D> Egri(const TArray<FVector2D>& Kose, double Adim)
	{
		TArray<FVector2D> Yol;
		for (int32 I = 0; I + 1 < Kose.Num(); ++I)
		{
			const FVector2D& A = Kose[I];
			const FVector2D& B = Kose[I + 1];
			const FVector2D TA = (B - Kose[FMath::Max(I - 1, 0)]) * 0.5;
			const FVector2D TB = (Kose[FMath::Min(I + 2, Kose.Num() - 1)] - A) * 0.5;
			const int32 Parca = FMath::Max(1, FMath::RoundToInt32(FVector2D::Distance(A, B) / Adim));
			for (int32 K = 0; K < Parca; ++K) Yol.Add(FMath::CubicInterp(A, TA, B, TB, double(K) / Parca));
		}
		if (Kose.Num() > 1) Yol.Add(Kose.Last());
		return Yol;
	}
}

bool UHevselBahceleri::DoesSupportWorldType(const EWorldType::Type Tur) const
{
	return Tur == EWorldType::Game || Tur == EWorldType::PIE;
}

bool UHevselBahceleri::Dolu(const TBitArray<>& Harita, const FVector2D& Metre) const
{
	const int32 X = FMath::FloorToInt32(Metre.X + Kare / 2), Y = FMath::FloorToInt32(Metre.Y + Kare / 2);
	return X >= 0 && Y >= 0 && X < Kare && Y < Kare && Harita[Y * Kare + X];
}

bool UHevselBahceleri::Kapali(const FVector2D& Metre) const
{
	return bHazir && Dolu(Ekili, Metre);
}

void UHevselBahceleri::Isaretle(TBitArray<>& Harita, const FVector2D& Metre, double Yaricap)
{
	const FVector2D Orta = Metre + FVector2D(Kare / 2, Kare / 2);
	for (int32 Y = FMath::Max(0, FMath::FloorToInt32(Orta.Y - Yaricap)); Y <= FMath::Min(Kare - 1, FMath::FloorToInt32(Orta.Y + Yaricap)); ++Y)
	{
		for (int32 X = FMath::Max(0, FMath::FloorToInt32(Orta.X - Yaricap)); X <= FMath::Min(Kare - 1, FMath::FloorToInt32(Orta.X + Yaricap)); ++X)
		{
			if (FVector2D::DistSquared(Orta, FVector2D(X + 0.5, Y + 0.5)) <= FMath::Square(Yaricap)) Harita[Y * Kare + X] = true;
		}
	}
}

void UHevselBahceleri::HatIsaretle(TBitArray<>& Harita, const TArray<FVector2D>& Hat, double Yaricap)
{
	for (const FVector2D& Nokta : HevselBahce::Egri(Hat, FMath::Max(0.7, Yaricap * 0.5))) Isaretle(Harita, Nokta, Yaricap);
}

void UHevselBahceleri::OnWorldBeginPlay(UWorld& Dunya)
{
	Super::OnWorldBeginPlay(Dunya);
	const TSharedPtr<FJsonObject> Plan = PlanData::Read(TEXT("harita.json"));
	const TSharedPtr<FJsonObject> Bahce = PlanData::Read(TEXT("hevsel.json"));
	if (!Plan || !Bahce || !Arazi.Yukle(*Plan))
	{
		UE_LOG(LogHevsel, Warning, TEXT("Veri/hevsel.json, harita.json ya da arazi okunamadı; Hevsel boş kalıyor"));
		return;
	}
	for (const HevselBahce::FModel& Model : HevselBahce::Bitkiler)
	{
		UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/Modeller/Doga/Bahce/%s.%s"), Model.Ad, Model.Ad));
		if (!Mesh) UE_LOG(LogHevsel, Warning, TEXT("%s modeli yok"), Model.Ad);
		Modeller.Add(Mesh);
	}
	FActorSpawnParameters Ayar;
	Ayar.ObjectFlags |= RF_Transient;
	Tutucu = Dunya.SpawnActor<AActor>(Ayar);
	USceneComponent* Kok = NewObject<USceneComponent>(Tutucu);
	Kok->SetMobility(EComponentMobility::Static);
	Tutucu->SetRootComponent(Kok);
	Kok->RegisterComponent();
	SinirlariKur(*Bahce);
	bHazir = true;
}

void UHevselBahceleri::SinirlariKur(const FJsonObject& Bahce)
{
	Kare = FMath::RoundToInt32(Arazi.Yari() * 2);
	Yasak.Init(false, Kare * Kare);
	Ekili.Init(false, Kare * Kare);
	Dere.Init(false, Kare * Kare);
	Tohum = Bahce.GetIntegerField(TEXT("tohum"));
	const auto Cift = [&Bahce](const TCHAR* Alan)
	{
		const TArray<TSharedPtr<FJsonValue>>& Degerler = Bahce.GetArrayField(Alan);
		return Degerler.Num() == 2 ? FVector2D(Degerler[0]->AsNumber(), Degerler[1]->AsNumber()) : FVector2D::ZeroVector;
	};
	Kiyi = Cift(TEXT("kiyi"));
	Uc = Cift(TEXT("z"));
	for (const TSharedPtr<FJsonObject>& Yer : HevselBahce::Kayitlar(Bahce, TEXT("bos")))
	{
		Isaretle(Yasak, FVector2D(Yer->GetNumberField(TEXT("x")), Yer->GetNumberField(TEXT("z"))), Yer->GetNumberField(TEXT("r")));
	}
	for (const TSharedPtr<FJsonObject>& Yol : HevselBahce::Kayitlar(Bahce, TEXT("yollar")))
	{
		const double Genislik = Yol->GetNumberField(TEXT("genislik"));
		Yollar.Add(HevselBahce::Noktalar(*Yol));
		YolGenisligi.Add(Genislik);
		HatIsaretle(Yasak, Yollar.Last(), Genislik * 0.5 + 1.6);
		HatIsaretle(Ekili, Yollar.Last(), Genislik * 0.5 - 0.2);
	}
	// Köyler ve obalar (#105): yolları burada çizilir; içlerine tarla girmez, evin altında ot bitmez
	FKoyPlani Koy;
	Koy.Oku();
	for (const FKoyPlani::FYerlesim& Yer : Koy.Yerlesimler)
	{
		Yollar.Add(Yer.Yol);
		YolGenisligi.Add(FKoyPlani::YolGenisligi);
		HatIsaretle(Yasak, Yer.Yol, FKoyPlani::YolGenisligi * 0.5 + 1.6);
		HatIsaretle(Ekili, Yer.Yol, FKoyPlani::YolGenisligi * 0.5 - 0.2);
		Isaretle(Yasak, Yer.Merkez, Yer.Yaricap);
		for (const FKoyPlani::FYer& Ev : Yer.Evler) Isaretle(Ekili, Ev.Metre, FKoyPlani::Kaplar(Ev.Model) - 0.8);
		for (const FKoyPlani::FAgac& Agac : Yer.Agaclar)
		{
			const EBitki Tur = Agac.Tur == TEXT("kavak") ? EBitki::Kavak1 : Agac.Tur == TEXT("meyve") ? EBitki::Meyve1 : EBitki::Dut;
			KoyAgaclari.Emplace(Tur, FVector(Agac.Metre, Agac.Boy));
		}
	}
	// Otlakta ağaç ve taş olmaz: sürü içinden geçerdi
	for (const FKoyPlani::FSuru& Suru : Koy.Suruler)
	{
		for (int32 I = 0; I < Suru.Duraklar.Num(); ++I)
		{
			const FVector2D& A = Suru.Duraklar[I];
			const FVector2D& B = Suru.Duraklar[(I + 1) % Suru.Duraklar.Num()];
			const int32 Adim = FMath::Max(1, FMath::CeilToInt32(FVector2D::Distance(A, B) / 8.0));
			for (int32 K = 0; K < Adim; ++K) Isaretle(Yasak, FMath::Lerp(A, B, double(K) / Adim), Suru.Yaricap + 4.0);
		}
	}
	const TSharedPtr<FJsonObject>* Alcak = nullptr;
	if (Bahce.TryGetObjectField(TEXT("alcakUcus"), Alcak))
	{
		Ucus = HevselBahce::Noktalar(**Alcak);
		UcusYari = (*Alcak)->GetNumberField(TEXT("yariGenislik"));
		UcusBoyu = (*Alcak)->GetNumberField(TEXT("enYuksekAgac"));
	}
	// Dicle kıyısının patikaları, dereleri ve yapıları açık kalır; dosya yoksa kıyı zaten boştur
	if (const TSharedPtr<FJsonObject> Dicle = PlanData::Read(TEXT("dicleKiyisi.json")))
	{
		for (const TCHAR* Alan : { TEXT("patikalar"), TEXT("dereler") })
		{
			for (const TSharedPtr<FJsonObject>& Hat : HevselBahce::Kayitlar(*Dicle, Alan))
			{
				double Genislik = 2.0;
				Hat->TryGetNumberField(TEXT("genislik"), Genislik);
				HatIsaretle(Yasak, HevselBahce::Noktalar(*Hat), Genislik * 0.5 + 2.2);
				if (FCString::Strcmp(Alan, TEXT("dereler")) == 0) HatIsaretle(Dere, HevselBahce::Noktalar(*Hat), Genislik * 0.5 + 1.0);
			}
		}
		for (const TSharedPtr<FJsonObject>& Kutu : HevselBahce::Kayitlar(*Dicle, TEXT("otsuz")))
		{
			const double X1 = Kutu->GetNumberField(TEXT("x1")), Z1 = Kutu->GetNumberField(TEXT("z1"));
			for (double X = Kutu->GetNumberField(TEXT("x0")); X < X1 + 2.0; X += 2.0)
			{
				for (double Z = Kutu->GetNumberField(TEXT("z0")); Z < Z1 + 2.0; Z += 2.0) Isaretle(Yasak, FVector2D(FMath::Min(X, X1), FMath::Min(Z, Z1)), 5.0);
			}
		}
	}
}

UHevselBahceleri::FYuzey& UHevselBahceleri::Yuzey(EOrtu Ortu, const FVector2D& Metre)
{
	return Yuzeyler.FindOrAdd(FIntVector(int32(Ortu), FMath::FloorToInt32(Metre.X / HevselBahce::Bolge), FMath::FloorToInt32(Metre.Y / HevselBahce::Bolge)));
}

void UHevselBahceleri::Ser(EOrtu Ortu, FYer Yer, double En, double Boy, double Adim, double Ton, double Yukari, bool bYuvarlak)
{
	const int32 NX = FMath::Max(2, FMath::RoundToInt32(En / Adim)), NY = FMath::Max(2, FMath::RoundToInt32(Boy / Adim));
	FYuzey& Y = Yuzey(Ortu, Yer(0.5, 0.5));
	const int32 Bas = Y.Kose.Num();
	const FVector2D Yan = (Yer(1.0, 0.5) - Yer(0.0, 0.5)).GetSafeNormal();
	for (int32 J = 0; J <= NY; ++J)
	{
		for (int32 I = 0; I <= NX; ++I)
		{
			const double U = double(I) / NX, V = double(J) / NY;
			const FVector2D Metre = Yer(U, V);
			// Kenara uzaklık köşeye yazılır, malzeme oradan tırtıklı keser: bir metrede dolar
			double Kenar = FMath::Min(FMath::Min(U, 1.0 - U) * En, FMath::Min(V, 1.0 - V) * Boy) / FMath::Min(Adim, 2.0);
			if (bYuvarlak) Kenar = (1.0 - 2.0 * FVector2D::Distance(FVector2D(U, V), FVector2D(0.5, 0.5))) * 1.3 + 0.8 * FMath::PerlinNoise2D(Metre / 17.0);
			if (Dolu(Yasak, Metre)) Kenar = 0.0;
			Y.Kose.Add(FVector(Metre, Arazi.Yukseklik(Metre) + Yukari) * 100.0);
			Y.Normal.Add(Arazi.Normal(Metre));
			Y.UV.Add(FVector2D(U * En, V * Boy));
			Y.Renk.Add(FLinearColor(float(FMath::Clamp(Kenar, 0.0, 1.0)), float(Ton), 0.f));
			Y.Teget.Add(FVector(Yan, 0.0));
			if (I > 0 && J > 0)
			{
				const int32 K = Bas + J * (NX + 1) + I, S = NX + 1;
				if (Y.Renk[K].R + Y.Renk[K - 1].R + Y.Renk[K - S].R + Y.Renk[K - S - 1].R <= 0.f) continue;
				// Köşe sırası parselin yönüne göre değişir; üst yüz hep yukarı baksın
				const FVector2D A = FVector2D(Y.Kose[K - S - 1]), B = FVector2D(Y.Kose[K - S]), C = FVector2D(Y.Kose[K - 1]);
				if (FVector2D::CrossProduct(B - A, C - A) > 0) Y.Ucgen.Append({ K - S - 1, K - 1, K - S, K - S, K - 1, K });
				else Y.Ucgen.Append({ K - S - 1, K - S, K - 1, K - S, K, K - 1 });
			}
		}
	}
}

void UHevselBahceleri::Serit(EOrtu Ortu, const TArray<FVector2D>& Hat, TConstArrayView<FVector2D> Kesit)
{
	double Akis = 0.0;
	const int32 En = Kesit.Num();
	FYuzey* Y = nullptr;
	for (int32 I = 0; I < Hat.Num(); ++I)
	{
		const FVector2D Yon = (Hat[FMath::Min(I + 1, Hat.Num() - 1)] - Hat[FMath::Max(I - 1, 0)]).GetSafeNormal();
		const FVector2D Yan(-Yon.Y, Yon.X);
		if (I > 0) Akis += FVector2D::Distance(Hat[I - 1], Hat[I]);
		const bool bBol = I > 0 && &Yuzey(Ortu, Hat[I]) != &Yuzey(Ortu, Hat[I - 1]);
		// Bölge değişince son kesit yeni bölgede yinelenir ki arada boşluk kalmasın
		for (int32 Tur = bBol || I == 0 ? 0 : 1; Tur < 2; ++Tur)
		{
			const bool bDevam = Tur == 1 && I > 0;
			const FVector2D& Orta = Tur == 0 && I > 0 ? Hat[I - 1] : Hat[I];
			if (Tur == 0 && I == 0) continue;
			Y = &Yuzey(Ortu, Hat[I]);
			for (int32 J = 0; J < En; ++J)
			{
				const FVector2D Metre = Orta + Yan * Kesit[J].X * (1.0 + 0.16 * FMath::PerlinNoise1D(Akis * 0.21));
				const double Yari = FMath::Max(FMath::Abs(Kesit[0].X), 0.01);
				const double Egim = J == 0 ? (Kesit[1].Y - Kesit[0].Y) / (Kesit[1].X - Kesit[0].X)
					: J == En - 1 ? (Kesit[J].Y - Kesit[J - 1].Y) / (Kesit[J].X - Kesit[J - 1].X)
					: (Kesit[J + 1].Y - Kesit[J - 1].Y) / (Kesit[J + 1].X - Kesit[J - 1].X);
				const double Uclar = FMath::Clamp(FMath::Min(I, Hat.Num() - 1 - I) / 2.0, 0.0, 1.0);
				// Arkın suyu iki ucunda toprağa dalar, kesik bir levha gibi bitmez
				const double Yukari = Ortu == EOrtu::Su ? FMath::Lerp(-0.4, Kesit[J].Y, Uclar) : Kesit[J].Y;
				Y->Kose.Add(FVector(Metre, Arazi.Yukseklik(Metre) + Yukari) * 100.0);
				Y->Normal.Add((Arazi.Normal(Metre) - FVector(Yan * Egim, 0.0)).GetSafeNormal());
				Y->UV.Add(FVector2D(Kesit[J].X, Akis));
				const double Kenar = Ortu == EOrtu::Yol && Dolu(Dere, Metre) ? 0.0 : (1.0 - FMath::Square(Kesit[J].X / Yari)) * Uclar;
				Y->Renk.Add(FLinearColor(float(Kenar), 0.5f, 1.f));
				Y->Teget.Add(FVector(Yan, 0.0));
				if (bDevam && J > 0)
				{
					const int32 K = Y->Kose.Num() - 1;
					Y->Ucgen.Append({ K - En - 1, K - En, K - 1, K - En, K, K - 1 });
				}
			}
		}
	}
}

bool UHevselBahceleri::Dik(EBitki Bitki, const FVector2D& Metre, double Olcek, FRandomStream& Sans)
{
	const HevselBahce::FModel& Model = HevselBahce::Bitkiler[int32(Bitki)];
	const bool bAgac = Model.Gorunur <= 0.0;
	// Pay her kalitede aynı sayıyı çeker: seyrelen bahçede kalan ağaçlar yer değiştirmez
	const double Zar = Sans.FRand();
	const FRotator Donus(Sans.FRandRange(-2.f, 2.f), Sans.FRandRange(0.f, 360.f), Sans.FRandRange(-2.f, 2.f));
	if (Zar >= (bAgac ? HevselBahce::AgacPayi : HevselBahce::OtPayi)[Kalite] || Dolu(Yasak, Metre)) return false;
	UStaticMesh* Mesh = Modeller[int32(Bitki)];
	if (!Mesh) return false;
	const FVector Yer(Metre * 100.0, Arazi.Yukseklik(Metre) * 100.0);
	if (bAgac)
	{
		const double Tepe = Mesh->GetBoundingBox().Max.Z * 0.01 * Olcek;
		for (int32 I = 0; Tepe > UcusBoyu && I + 1 < Ucus.Num(); ++I)
		{
			if (FVector2D::Distance(Metre, FMath::ClosestPointOnSegment2D(Metre, Ucus[I], Ucus[I + 1])) < UcusYari) return false;
		}
		// Haritada orada başka bir şey duruyorsa (yapı, fener, kaya) ağaç onun içinden çıkmasın
		if (GetWorld()->OverlapBlockingTestByChannel(Yer + FVector(0, 0, 160), FQuat::Identity, ECC_Pawn, FCollisionShape::MakeSphere(70.f))) return false;
	}
	Dikilen[int32(Bitki)].Add(FTransform(Donus, Yer, FVector(Olcek)));
	return true;
}

void UHevselBahceleri::Sira(EBitki Bitki, const FVector2D& A, const FVector2D& B, double Aralik, FRandomStream& Sans)
{
	const double Boy = FVector2D::Distance(A, B);
	for (double Gidilen = Aralik * 0.5; Gidilen < Boy; Gidilen += Aralik * Sans.FRandRange(0.85f, 1.15f))
	{
		const FVector2D Yer = FMath::Lerp(A, B, Gidilen / Boy) + FVector2D(Sans.FRandRange(-0.35f, 0.35f), Sans.FRandRange(-0.35f, 0.35f));
		// Eksik ağaç, yaşlı ağaç, genç ağaç: sıra cetvelle dizilmiş durmasın
		if (Sans.FRand() < 0.1f) continue;
		EBitki Hangi = Bitki;
		if (Bitki == EBitki::Kavak1 && Sans.FRand() < 0.5f) Hangi = EBitki::Kavak2;
		if (Bitki == EBitki::Meyve1 && Sans.FRand() < 0.4f) Hangi = EBitki::Meyve2;
		Dik(Hangi, Yer, Sans.FRandRange(0.72f, 1.12f), Sans);
	}
}

void UHevselBahceleri::Bostan(FYer Yer, double En, double Boy, FRandomStream& Sans)
{
	// Parsel tahtalara bölünür; her tahtada tek ürün, sıralar nehre doğru uzanır
	const int32 Tahta = FMath::Max(1, FMath::RoundToInt32(Boy / Sans.FRandRange(5.5f, 8.f)));
	for (int32 T = 0; T < Tahta; ++T)
	{
		const double V0 = (T + 0.35 / (Boy / Tahta)) / Tahta, V1 = (T + 1.0 - 0.35 / (Boy / Tahta)) / Tahta;
		const auto Icinde = [&](double U, double V) { return Yer(U, FMath::Lerp(V0, V1, V)); };
		const double TBoy = (V1 - V0) * Boy;
		const float Zar = Sans.FRand();
		const EBitki Urun = Zar < 0.36f ? EBitki::Marul : Zar < 0.62f ? EBitki::Sogan : EBitki::Yesillik;
		const bool bBos = Zar > 0.9f;
		Ser(bBos ? EOrtu::Surulu : EOrtu::Sebze, Icinde, En, TBoy, 1.6, Sans.FRand(), 0.06);
		if (bBos) continue;
		// Sebze malzemesindeki sıra aralığıyla aynı (bahce_kur.py)
		constexpr double Aralik = 0.75;
		for (double Y = Aralik; Y < TBoy - 0.4; Y += Aralik)
		{
			for (double X = 0.9; X < En - 0.8; X += 1.02)
			{
				if (Sans.FRand() < 0.05f) continue;
				const FVector2D Metre = Icinde(X / En, Y / TBoy);
				const FVector2D Yon = Icinde(1.0, Y / TBoy) - Icinde(0.0, Y / TBoy);
				const double Olcek = Sans.FRandRange(0.8f, 1.15f);
				if (Sans.FRand() >= HevselBahce::OtPayi[Kalite] || Dolu(Yasak, Metre)) continue;
				const double Aci = FMath::RadiansToDegrees(FMath::Atan2(Yon.Y, Yon.X)) + (Sans.FRand() < 0.5f ? 180.0 : 0.0);
				Dikilen[int32(Urun)].Add(FTransform(FRotator(0, Aci, 0), FVector(Metre, Arazi.Yukseklik(Metre) + 0.05) * 100.0, FVector(1.0, 1.0, Olcek)));
			}
		}
	}
}

void UHevselBahceleri::Vadi(int32 Taraf, double Bas, double Son, bool bBostan, FRandomStream& Sans)
{
	// U nehirden uzağa, V güneye; Taraf 1 şehrin yakası, -1 karşı yaka
	const auto Nokta = [&](double Uzak, double Z) { return FVector2D(Arazi.NehirX(Z) - Taraf * Uzak, Z); };
	const auto Taban = [&](const FVector2D& Metre)
	{
		const double Y = Arazi.Yukseklik(Metre);
		return Y > HevselBahce::TabanAlt && Y < HevselBahce::TabanUst;
	};
	static const FVector2D ArkKesiti[] = { { -1.25, 0.0 }, { -0.85, 0.20 }, { -0.5, 0.17 }, { -0.36, 0.03 }, { 0.0, 0.02 }, { 0.36, 0.03 }, { 0.5, 0.17 }, { 0.85, 0.20 }, { 1.25, 0.0 } };
	static const FVector2D SuKesiti[] = { { -0.44, 0.11 }, { 0.44, 0.11 } };
	const auto ArkAc = [&](const TArray<FVector2D>& Hat)
	{
		// Yolun, patikanın ya da yapının geldiği yerde ark kesilir
		TArray<FVector2D> Parca;
		for (int32 I = 0; I <= Hat.Num(); ++I)
		{
			if (I < Hat.Num() && !Dolu(Yasak, Hat[I]) && Taban(Hat[I]))
			{
				Parca.Add(Hat[I]);
				continue;
			}
			if (Parca.Num() > 5)
			{
				Serit(EOrtu::Ark, Parca, ArkKesiti);
				Serit(EOrtu::Su, Parca, SuKesiti);
				for (const FVector2D& N : Parca)
				{
					Isaretle(Ekili, N, 1.0);
					const FVector2D Kiyida = N + FVector2D(Sans.FRandRange(-1.f, 1.f), Sans.FRandRange(-1.f, 1.f)).GetSafeNormal() * Sans.FRandRange(0.7f, 1.3f);
					const float Zar = Sans.FRand();
					if (Zar < 0.55f) Dik(EBitki::UzunOt, Kiyida, Sans.FRandRange(0.7f, 1.2f), Sans);
					else if (Zar < 0.62f) Dik(EBitki::Kamis, Kiyida, Sans.FRandRange(0.55f, 0.95f), Sans);
				}
			}
			Parca.Reset();
		}
	};

	for (double Z = Bas; Z < Son;)
	{
		const double Uzun = bBostan ? Sans.FRandRange(27.f, 42.f) : Sans.FRandRange(38.f, 66.f);
		// Bir öbek parselin huyu: üçte bire yakını kavaklık, gerisi bostan ve meyvelik
		const double Huy = FMath::PerlinNoise1D(Z * 0.013 + 5.3 * Taraf) + Sans.FRandRange(-0.25f, 0.25f);
		for (double Uzak = Kiyi.X; Uzak < Kiyi.Y - 9.0;)
		{
			const double En = bBostan ? Sans.FRandRange(15.f, 23.f) : Sans.FRandRange(22.f, 36.f);
			const double U0 = Uzak + 1.3, U1 = Uzak + En - 1.3, Z0 = Z + 1.7, Z1 = Z + Uzun - 1.7;
			Uzak += En;
			const auto Yer = [&](double U, double V) { return Nokta(FMath::Lerp(U0, U1, U), FMath::Lerp(Z0, Z1, V)); };
			const float Zar = Sans.FRand();
			// Yamaca çıkan ya da suya inen parsel kurulmaz
			if (!Taban(Yer(0, 0)) || !Taban(Yer(1, 0)) || !Taban(Yer(0, 1)) || !Taban(Yer(1, 1)) || !Taban(Yer(0.5, 0.5))) continue;
			const double PEn = U1 - U0, PBoy = Z1 - Z0;
			const auto Ek = [&] { for (double A = 0.5; A < PEn; A += 0.9) for (double B = 0.5; B < PBoy; B += 0.9) Isaretle(Ekili, Yer(A / PEn, B / PBoy), 0.75); };
			const auto Dolur = [&](EBitki Bitki, double Aralik)
			{
				for (double A = Aralik * 0.5; A < PEn; A += Aralik)
				{
					for (double B = Aralik * 0.5; B < PBoy; B += Aralik)
					{
						const FVector2D Kay(Sans.FRandRange(-0.13f, 0.13f) * Aralik, Sans.FRandRange(-0.13f, 0.13f) * Aralik);
						const EBitki Hangi = Bitki == EBitki::Kavak1 && Sans.FRand() < 0.5f ? EBitki::Kavak2 : Bitki == EBitki::Meyve1 && Sans.FRand() < 0.35f ? EBitki::Meyve2 : Bitki;
						if (Sans.FRand() < 0.07f) continue;
						Dik(Hangi, Yer(A / PEn, B / PBoy) + Kay, Sans.FRandRange(0.75f, 1.1f), Sans);
						if (Sans.FRand() < 0.6f) Dik(EBitki::UzunOt, Yer(A / PEn, B / PBoy) + Kay * 5.0, Sans.FRandRange(0.6f, 1.1f), Sans);
					}
				}
			};
			if (Huy + Zar * 0.5 < (bBostan ? 0.04 : 0.0))
			{
				Ser(EOrtu::Cimen, Yer, PEn, PBoy, 4.0, Sans.FRand(), 0.03);
				Dolur(EBitki::Kavak1, bBostan ? 3.9 : 4.6);
			}
			else if (Zar < (bBostan ? 0.24f : 0.16f))
			{
				Ser(EOrtu::Cimen, Yer, PEn, PBoy, 4.0, Sans.FRand(), 0.03);
				Dolur(Sans.FRand() < 0.78f ? EBitki::Meyve1 : EBitki::Dut, 5.6);
			}
			else if (!bBostan)
			{
				if (Zar < 0.72f) Ser(Zar < 0.55f ? EOrtu::Ekin : EOrtu::Surulu, Yer, PEn, PBoy, 3.0, Sans.FRand(), 0.05);
				if (Zar < 0.72f) Ek();
			}
			else if (Zar > 0.93f)
			{
				Ser(EOrtu::Surulu, Yer, PEn, PBoy, 2.5, Sans.FRand(), 0.05);
				Ek();
			}
			else
			{
				Bostan(Yer, PEn, PBoy, Sans);
				Ek();
			}
			// Parselleri kavak ve meyve sıraları ayırır
			const float Sinir = Sans.FRand();
			if (Sinir < 0.78f)
			{
				const EBitki Tur = Sinir < 0.34f ? EBitki::Kavak1 : Sinir < 0.62f ? EBitki::Meyve1 : Sinir < 0.7f ? EBitki::Dut : EBitki::Alic;
				Sira(Tur, Nokta(U1 + 1.3, Z0), Nokta(U1 + 1.3, Z1), Tur == EBitki::Kavak1 ? 2.8 : 5.4, Sans);
			}
		}
		if (bBostan)
		{
			TArray<FVector2D> Hat;
			for (double U = Kiyi.Y; U > Kiyi.X - 2.0; U -= 2.0) Hat.Add(Nokta(U, Z));
			ArkAc(Hat);
			if (Sans.FRand() < 0.6f) Sira(EBitki::Sogut, Nokta(Kiyi.X, Z + 1.6), Nokta(Kiyi.Y, Z + 1.6), Sans.FRandRange(15.f, 30.f), Sans);
		}
		Z += Uzun;
	}
	if (bBostan)
	{
		// Ana ark yamacın dibinden geçer, ara arkları besler
		TArray<FVector2D> Hat;
		for (double Z = Bas; Z < Son; Z += 2.0) Hat.Add(Nokta(Kiyi.Y + 1.0 + 1.5 * FMath::PerlinNoise1D(Z * 0.02), Z));
		ArkAc(Hat);
	}
}

void UHevselBahceleri::Kir(FRandomStream& Sans)
{
	const double Kenar = Arazi.Yari() - 12.0;
	// Yalnız sur dışı ve yayla: vadinin tabanı ile suyu bahçelerin işi
	const auto Uygun = [&](const FVector2D& Metre, double Surdan)
	{
		return FMath::Max(FMath::Abs(Metre.X), FMath::Abs(Metre.Y)) < Kenar && Arazi.Yukseklik(Metre) > HevselBahce::TabanUst + 0.7
			&& FMath::Abs(Metre.X - Arazi.NehirX(Metre.Y)) > 60.0 && Arazi.Sura(Metre) > Surdan;
	};

	for (int32 I = 0; I < Yollar.Num(); ++I)
	{
		const double Y = YolGenisligi[I] * 0.5;
		const FVector2D Kesit[] = { { -Y - 0.8, 0.05 }, { -Y * 0.62, 0.07 }, { -Y * 0.3, 0.05 }, { 0.0, 0.08 }, { Y * 0.3, 0.05 }, { Y * 0.62, 0.07 }, { Y + 0.8, 0.05 } };
		Serit(EOrtu::Yol, HevselBahce::Egri(Yollar[I], 2.0), Kesit);
	}

	// Tarlalar: kışlık buğday ve arpa mart sonunda diz boyu yeşil, nadaslar yeni sürülmüş
	constexpr double Tarla = 92.0;
	for (double X = -Kenar + 50.0; X < Kenar - 40.0; X += Tarla)
	{
		for (double Z = -Kenar + 50.0; Z < Kenar - 40.0; Z += Tarla)
		{
			const FVector2D Orta(X + Sans.FRandRange(-20.f, 20.f), Z + Sans.FRandRange(-20.f, 20.f));
			const double En = Sans.FRandRange(44.f, 88.f), Boy = Sans.FRandRange(30.f, 62.f), Ton = Sans.FRand();
			// Komşu tarlalar aynı yöne bakar, yön ovada yavaşça döner
			const double Aci = 2.4 * FMath::PerlinNoise2D(Orta / 420.0) + 0.12 * (Sans.FRand() - 0.5);
			const FVector2D E(FMath::Cos(Aci), FMath::Sin(Aci)), B(-E.Y, E.X);
			double Kay[4];
			for (double& K : Kay) K = Sans.FRandRange(-6.f, 6.f);
			const float Zar = Sans.FRand();
			const auto Yer = [&](double U, double V)
			{
				return Orta + E * ((U - 0.5) * En + FMath::Lerp(Kay[0], Kay[1], V)) + B * ((V - 0.5) * Boy + FMath::Lerp(Kay[2], Kay[3], U));
			};
			bool bDuz = true;
			for (const FVector2D& K : { Yer(0, 0), Yer(1, 0), Yer(0, 1), Yer(1, 1), Orta }) bDuz &= Uygun(K, 26.0) && Arazi.Normal(K).Z > 0.985;
			if (!bDuz || Zar > 0.62f) continue;
			const EOrtu Tur = Zar < 0.34f ? EOrtu::Ekin : Zar < 0.52f ? EOrtu::Surulu : EOrtu::Cimen;
			Ser(Tur, Yer, En, Boy, 4.0, Ton, 0.05);
			// Tarladan ayıklanan taş kenara yığılır, sınırda tek tük ağaç kalır
			for (int32 K = 0; K < 9; ++K)
			{
				const double T = Sans.FRand();
				const FVector2D Sinir = Sans.FRand() < 0.5f ? Yer(T, -0.02) : Yer(1.02, T);
				if (K < 7) Dik(Sans.FRand() < 0.5f ? EBitki::Kaya1 : EBitki::Kaya2, Sinir + FVector2D(Sans.FRandRange(-1.f, 1.f), Sans.FRandRange(-1.f, 1.f)), Sans.FRandRange(0.35f, 0.9f), Sans);
				else if (Sans.FRand() < 0.55f) Dik(Sans.FRand() < 0.5f ? EBitki::Meyve2 : EBitki::Alic, Sinir, Sans.FRandRange(0.7f, 1.1f), Sans);
			}
		}
	}

	const auto Rastgele = [&] { return FVector2D(Sans.FRandRange(-1.f, 1.f), Sans.FRandRange(-1.f, 1.f)) * Kenar; };
	// Renk lekeleri: taşlık bazalt sırtlar ve nemli çukurlardaki koyu çimen
	for (int32 I = 0; I < 640; ++I)
	{
		const FVector2D Orta = Rastgele();
		const double R = Sans.FRandRange(18.f, 64.f), Basik = Sans.FRandRange(0.5f, 1.f), Aci = Sans.FRand() * UE_PI, Ton = Sans.FRand();
		if (!Uygun(Orta, R + 14.0) || Dolu(Ekili, Orta)) continue;
		const FVector2D E(FMath::Cos(Aci), FMath::Sin(Aci)), B(-E.Y, E.X);
		const auto Yer = [&](double U, double V) { return Orta + E * (U - 0.5) * 2.0 * R + B * (V - 0.5) * 2.0 * R * Basik; };
		const bool bTaslik = I % 3 == 0 && Arazi.Yukseklik(Orta) + 3.0 * (Sans.FRand() - 0.5) > Arazi.Yukseklik(Orta + FVector2D(40, 0)) * 0.5 + Arazi.Yukseklik(Orta - FVector2D(40, 0)) * 0.5;
		Ser(bTaslik ? EOrtu::Taslik : EOrtu::Cimen, Yer, R * 2.0, R * 2.0 * Basik, 5.0, Ton, 0.04, true);
		for (int32 K = 0; bTaslik && K < int32(R * 0.75); ++K)
		{
			const double A = Sans.FRand() * UE_DOUBLE_TWO_PI, U = 0.5 * FMath::Sqrt(double(Sans.FRand())) * 0.85;
			const double Olcek = 0.35 + 1.5 * FMath::Pow(double(Sans.FRand()), 3.0);
			Dik(Sans.FRand() < 0.5f ? EBitki::Kaya1 : EBitki::Kaya2, Yer(0.5 + FMath::Cos(A) * U, 0.5 + FMath::Sin(A) * U), Olcek, Sans);
		}
	}
	// Ağaçlar öbek öbek, daha çok yamaçta: ova yüzyıllardır odun için seyreltilmiş
	for (int32 I = 0; I < 5200; ++I)
	{
		const FVector2D Yer = Rastgele();
		const double Olcek = Sans.FRandRange(0.6f, 1.15f), Zar = Sans.FRand();
		const float Tur = Sans.FRand();
		if (!Uygun(Yer, 18.0) || Dolu(Ekili, Yer)) continue;
		const double Egim = 1.0 - Arazi.Normal(Yer).Z;
		const double Sik = HevselBahce::Yumusat(0.02, 0.42, FMath::PerlinNoise2D(Yer / 130.0)) * 0.42 + FMath::Min(Egim * 1.6, 0.16) + 0.02;
		if (Zar < Sik) Dik(Tur < 0.6f ? EBitki::Mese : Tur < 0.86f ? EBitki::Alic : EBitki::Meyve2, Yer, Olcek, Sans);
	}
	for (int32 I = 0; I < 15000; ++I)
	{
		const FVector2D Yer = Rastgele();
		const double Olcek = Sans.FRandRange(0.7f, 1.7f), Zar = Sans.FRand();
		const float Tur = Sans.FRand();
		if (!Uygun(Yer, 9.0) || Dolu(Ekili, Yer)) continue;
		const double Egim = 1.0 - Arazi.Normal(Yer).Z;
		if (Zar < 0.25 + HevselBahce::Yumusat(-0.1, 0.4, FMath::PerlinNoise2D(Yer / 60.0)) * 0.6 + Egim)
		{
			Dik(Tur < 0.72f ? EBitki::Geven : Tur < 0.86f ? EBitki::Cali : EBitki::Kaya1, Yer, Tur < 0.86f ? Olcek : Olcek * 0.55, Sans);
		}
	}
	// Surlarla bahçeler arasındaki yamaç göze en yakın yer: çalı, kaya ve tek tük ağaç
	for (int32 I = 0; I < 2600; ++I)
	{
		const double Z = Sans.FRandRange(-420.f, 470.f);
		const FVector2D Yer(Arazi.NehirX(Z) - Sans.FRandRange(float(Kiyi.Y) + 3.f, 210.f), Z);
		const double Olcek = Sans.FRandRange(0.7f, 1.5f), Zar = Sans.FRand();
		const float Tur = Sans.FRand();
		const double Egim = 1.0 - Arazi.Normal(Yer).Z;
		if (Arazi.Sura(Yer) < 11.0 || Dolu(Ekili, Yer) || Zar > 0.22 + Egim * 9.0) continue;
		if (Tur < 0.06f) Dik(Tur < 0.03f ? EBitki::Alic : EBitki::Meyve2, Yer, Olcek * 0.75, Sans);
		else Dik(Tur < 0.46f ? EBitki::Geven : Tur < 0.66f ? EBitki::Cali : Tur < 0.85f ? EBitki::Kaya1 : EBitki::Kaya2, Yer, Tur < 0.66f ? Olcek : Olcek * 0.7, Sans);
	}
}

void UHevselBahceleri::Avlular(FRandomStream& Sans)
{
	// Haritadaki taç bir toptu; gövdesiyle birlikte kaldırılır, yerine aynı avluya sığan bir ağaç gelir
	if (AvluAgaclari.IsEmpty())
	{
		TArray<UInstancedStaticMeshComponent*> Govdeler;
		for (TActorIterator<AActor> It(GetWorld()); It; ++It)
		{
			TInlineComponentArray<UInstancedStaticMeshComponent*> Parcalar(*It);
			for (UInstancedStaticMeshComponent* Parca : Parcalar)
			{
				const UStaticMesh* Mesh = Parca->GetStaticMesh();
				const UMaterialInterface* Malzeme = Parca->GetNumMaterials() > 0 ? Parca->GetMaterial(0) : nullptr;
				if (!Mesh || !Malzeme) continue;
				if (Mesh->GetFName() == TEXT("Cylinder") && Malzeme->GetFName() == TEXT("MI_Wood")) Govdeler.Add(Parca);
				if (Mesh->GetFName() != TEXT("SM_Crown") || Malzeme->GetFName() != TEXT("MI_Leaf")) continue;
				for (int32 I = 0; I < Parca->GetInstanceCount(); ++I)
				{
					FTransform Yer;
					// Taç 4,4 metre enindeyken boyu 1 sayılır (SurCity.cpp)
					if (Parca->GetInstanceTransform(I, Yer, true)) AvluAgaclari.Add(FVector4(Yer.GetLocation(), Yer.GetScale3D().X / 4.4));
				}
				Parca->SetVisibility(false);
			}
		}
		for (UInstancedStaticMeshComponent* Parca : Govdeler)
		{
			TArray<int32> Kalkan;
			for (int32 I = 0; I < Parca->GetInstanceCount(); ++I)
			{
				FTransform Yer;
				if (!Parca->GetInstanceTransform(I, Yer, true)) continue;
				const FVector L = Yer.GetLocation();
				if (AvluAgaclari.ContainsByPredicate([&](const FVector4& A) { return FMath::Abs(A.X - L.X) < 5.0 && FMath::Abs(A.Y - L.Y) < 5.0 && L.Z < A.Z; })) Kalkan.Add(I);
			}
			if (!Kalkan.IsEmpty()) Parca->RemoveInstances(Kalkan);
		}
	}
	for (const FVector4& A : AvluAgaclari)
	{
		const float Zar = Sans.FRand();
		const EBitki Tur = Zar < 0.6f ? EBitki::Dut : Zar < 0.85f ? EBitki::Meyve1 : EBitki::Meyve2;
		const UStaticMesh* Mesh = Modeller[int32(Tur)];
		if (!Mesh) continue;
		// Taç avludan taşıp komşu duvara girmesin
		const FBox Kutu = Mesh->GetBoundingBox();
		const double En = 460.0 * A.W / FMath::Max(Kutu.GetSize().X, Kutu.GetSize().Y), Boy = 575.0 * A.W / Kutu.Max.Z;
		Dikilen[int32(Tur)].Add(FTransform(FRotator(0, Sans.FRandRange(0.f, 360.f), 0), FVector(A.X, A.Y, A.Z - 400.0 * A.W), FVector(En, En, Boy)));
	}
	// Köylerin ağaçları; açıklık sayıldıkları için Dik onları geri çevirirdi
	for (const TPair<EBitki, FVector>& Agac : KoyAgaclari)
	{
		const FVector2D Metre(Agac.Value);
		Dikilen[int32(Agac.Key)].Add(FTransform(FRotator(0, Sans.FRandRange(0.f, 360.f), 0), FVector(Metre, Arazi.Yukseklik(Metre)) * 100.0, FVector(Agac.Value.Z)));
	}
}

void UHevselBahceleri::Kur()
{
	const double Basla = FPlatformTime::Seconds();
	Dikilen.Reset();
	Dikilen.SetNum(int32(EBitki::Sayi));
	Yuzeyler.Reset();
	// Odun yığınları oyun açılırken kuruluyor, üstlerine ağaç gelmesin
	for (TActorIterator<AWoodPile> It(GetWorld()); It; ++It) Isaretle(Yasak, FVector2D(It->GetActorLocation()) / 100.0, 2.5);
	FRandomStream Batida(Tohum), Doguda(Tohum + 1), Kuzeyde(Tohum + 2), Guneyde(Tohum + 3), Kirda(Tohum + 4), Avluda(Tohum + 5);
	const double Kenar = Arazi.Yari() - 20.0;
	Vadi(1, Uc.X, Uc.Y, true, Batida);
	Vadi(-1, -Kenar, Kenar, false, Doguda);
	Vadi(1, -Kenar, Uc.X, false, Kuzeyde);
	Vadi(1, Uc.Y, Kenar, false, Guneyde);
	// Karşı kıyının ve bahçelerin dışında kalan kıyının söğütleri; şehrin önündeki kıyı açık kalır
	for (double Z = -Kenar; Z < Kenar; Z += Doguda.FRandRange(7.f, 22.f))
	{
		for (const int32 Taraf : { -1, 1 })
		{
			const FVector2D Yer(Arazi.NehirX(Z) - Taraf * Doguda.FRandRange(36.f, 43.f), Z);
			const float Zar = Doguda.FRand();
			const double Olcek = Doguda.FRandRange(0.65f, 1.1f);
			const double Y = Arazi.Yukseklik(Yer);
			if ((Taraf == 1 && Z > Uc.X && Z < Uc.Y) || Y < HevselBahce::TabanAlt || Y > HevselBahce::TabanUst) continue;
			if (Zar < 0.62f) Dik(EBitki::Sogut, Yer, Olcek, Doguda);
			else Dik(Zar < 0.8f ? EBitki::Kavak2 : EBitki::Cali, Yer, Olcek, Doguda);
			for (int32 K = 0; K < 3; ++K) Dik(EBitki::Kamis, Yer + FVector2D(Taraf * Doguda.FRandRange(2.f, 6.f), Doguda.FRandRange(-5.f, 5.f)), Doguda.FRandRange(0.7f, 1.1f), Doguda);
		}
	}
	Kir(Kirda);
	Avlular(Avluda);

	int32 Toplam = 0, Ucgen = 0;
	const bool bTelefon = GetWorld()->GetFeatureLevel() <= ERHIFeatureLevel::ES3_1;
	for (int32 B = 0; B < Dikilen.Num(); ++B)
	{
		if (!Modeller[B] || Dikilen[B].IsEmpty()) continue;
		const HevselBahce::FModel& Model = HevselBahce::Bitkiler[B];
		UHierarchicalInstancedStaticMeshComponent* Parca = NewObject<UHierarchicalInstancedStaticMeshComponent>(Tutucu);
		Parca->SetStaticMesh(Modeller[B]);
		Parca->SetMobility(EComponentMobility::Static);
		Parca->SetGenerateOverlapEvents(false);
		Parca->SetCanEverAffectNavigation(false);
		if (Model.bEngel && Model.Gorunur <= 0.0)
		{
			// Gövde yalnız yürüyeni durdurur: yukarıdan zemin arayan ışınlar (odun, çayır, halk) ağaca takılmaz
			Parca->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
			Parca->SetCollisionObjectType(ECC_WorldStatic);
			Parca->SetCollisionResponseToAllChannels(ECR_Ignore);
			Parca->SetCollisionResponseToChannel(ECC_Pawn, ECR_Block);
		}
		else
		{
			Parca->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		}
		Parca->SetCastShadow(Model.bGolge && !bTelefon && Kalite >= 2);
		Parca->bAffectDistanceFieldLighting = false;
		Parca->bAffectDynamicIndirectLighting = false;
		// Rüzgârda kıpırdayan yaprak gölge önbelleğini her karede yeniletmesin
		Parca->ShadowCacheInvalidationBehavior = EShadowCacheInvalidationBehavior::Static;
		Parca->SetWorldPositionOffsetDisableDistance(5000);
		if (Model.Gorunur > 0.0)
		{
			const double Uzak = Model.Gorunur * 100.0 * (Kalite >= 3 ? 1.0 : Kalite == 2 ? 0.8 : 0.5);
			Parca->SetCullDistances(FMath::RoundToInt32(Uzak * 0.8), FMath::RoundToInt32(Uzak));
		}
		Parca->SetupAttachment(Tutucu->GetRootComponent());
		Parca->RegisterComponent();
		Parca->AddInstances(Dikilen[B], false, true);
		Toplam += Dikilen[B].Num();
	}
	for (TPair<FIntVector, FYuzey>& Cift : Yuzeyler)
	{
		FYuzey& Y = Cift.Value;
		const TCHAR* Ad = HevselBahce::Ortuler[Cift.Key.X];
		UMaterialInterface* Malzeme = LoadObject<UMaterialInterface>(nullptr, *FString::Printf(TEXT("/Game/Modeller/Doga/Bahce/%s.%s"), Ad, Ad));
		if (!Malzeme || Y.Ucgen.IsEmpty()) continue;
		TArray<FProcMeshTangent> Tegetler;
		Tegetler.Reserve(Y.Teget.Num());
		for (const FVector& T : Y.Teget) Tegetler.Add(FProcMeshTangent(T, false));
		UProceduralMeshComponent* Parca = NewObject<UProceduralMeshComponent>(Tutucu);
		Parca->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Parca->SetCanEverAffectNavigation(false);
		Parca->SetCastShadow(false);
		Parca->bAffectDistanceFieldLighting = false;
		Parca->bAffectDynamicIndirectLighting = false;
		Parca->SetupAttachment(Tutucu->GetRootComponent());
		Parca->RegisterComponent();
		Parca->CreateMeshSection_LinearColor(0, Y.Kose, Y.Ucgen, Y.Normal, Y.UV, Y.Renk, Tegetler, false, false);
		Parca->SetMaterial(0, Malzeme);
		Ucgen += Y.Ucgen.Num() / 3;
	}
	int32 Agac = 0;
	for (int32 B = 0; B < Dikilen.Num(); ++B) Agac += HevselBahce::Bitkiler[B].Gorunur <= 0.0 ? Dikilen[B].Num() : 0;
	UE_LOG(LogHevsel, Log, TEXT("Hevsel ve kır kuruldu: %d ağaç, %d ot, çalı, sebze ve kaya, %d örtü (%d üçgen), kalite %d, %.0f ms"),
		Agac, Toplam - Agac, Yuzeyler.Num(), Ucgen, Kalite, (FPlatformTime::Seconds() - Basla) * 1000.0);
	Dikilen.Empty();
	Yuzeyler.Empty();
}

void UHevselBahceleri::Kaldir()
{
	TInlineComponentArray<UPrimitiveComponent*> Parcalar(Tutucu);
	for (UPrimitiveComponent* Parca : Parcalar) Parca->DestroyComponent();
}

void UHevselBahceleri::Tick(float Gecen)
{
	Super::Tick(Gecen);
	Bakis -= Gecen;
	if (!bHazir || Bakis > 0.f) return;
	Bakis = 1.f;
	static const IConsoleVariable* Bitki = IConsoleManager::Get().FindConsoleVariable(TEXT("sg.FoliageQuality"));
	int32 Istenen = FMath::Clamp(Bitki ? Bitki->GetInt() : 3, 0, 3);
	// Telefonun çizicisinde orta kalite bile bir masaüstünün düşüğü kadar kaldırır
	if (GetWorld()->GetFeatureLevel() <= ERHIFeatureLevel::ES3_1) Istenen = FMath::Min(Istenen, 1);
	if (Istenen == Kalite) return;
	if (Kalite >= 0) Kaldir();
	Kalite = Istenen;
	Kur();
}
