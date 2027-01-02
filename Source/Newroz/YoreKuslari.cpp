#include "YoreKuslari.h"

#include "Components/InstancedStaticMeshComponent.h"
#include "Dom/JsonObject.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

DEFINE_LOG_CATEGORY_STATIC(LogYoreKuslari, Log, All);

namespace YoreKusu
{
	// Uzunluklar cm, süreler saniye
	constexpr double YuvaTabani = 40.0;
	constexpr double LeylekHizi = 950.0;
	constexpr double EbabilHizi = 1700.0;
	/** Haritadaki su şeritlerinin üstü, planın su seviyesinden biraz yüksek. */
	constexpr double SuPayi = 14.0;
	constexpr double UrkmeUzakligi = 1100.0;
	constexpr double BalikcilHizi = 850.0;
	constexpr double BalikcilAdimi = 18.0;
	constexpr double KacmaUzakligi = 1000.0;
	/** Bundan uzaktaki yer ve su kuşları durur: o uzaklıktan kimse görmez. */
	constexpr double UykuUzakligi = 20000.0;

	TSharedPtr<FJsonObject> Oku(const TCHAR* Dosya)
	{
		FString Metin;
		TSharedPtr<FJsonObject> Sonuc;
		if (FFileHelper::LoadFileToString(Metin, *(FPaths::ProjectDir() / Dosya)))
		{
			FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Metin), Sonuc);
		}
		return Sonuc;
	}

	TArray<TSharedPtr<FJsonObject>> Liste(const FJsonObject& Veri, const TCHAR* Ad)
	{
		TArray<TSharedPtr<FJsonObject>> Sonuc;
		const TArray<TSharedPtr<FJsonValue>>* Degerler = nullptr;
		if (Veri.TryGetArrayField(Ad, Degerler))
		{
			for (const TSharedPtr<FJsonValue>& Deger : *Degerler)
			{
				const TSharedPtr<FJsonObject>* Nesne = nullptr;
				if (Deger->TryGetObject(Nesne)) Sonuc.Add(*Nesne);
			}
		}
		return Sonuc;
	}

	double Sayi(const FJsonObject& Nesne, const TCHAR* Ad, double Yoksa = 0)
	{
		double Deger = Yoksa;
		Nesne.TryGetNumberField(Ad, Deger);
		return Deger;
	}

	FVector2D Ikili(const TSharedPtr<FJsonValue>& Deger)
	{
		const TArray<TSharedPtr<FJsonValue>>* Dizi = nullptr;
		return Deger.IsValid() && Deger->TryGetArray(Dizi) && Dizi->Num() == 2 ? FVector2D((*Dizi)[0]->AsNumber(), (*Dizi)[1]->AsNumber()) * 100.0 : FVector2D::ZeroVector;
	}

	/** Tepeden inen ışının değdiği yükseklik. */
	double Yuzey(const UWorld& Dunya, const FVector2D& Nokta, double Yoksa)
	{
		FHitResult Isabet;
		return Dunya.LineTraceSingleByChannel(Isabet, FVector(Nokta, 20000), FVector(Nokta, -10000), ECC_WorldStatic) ? Isabet.ImpactPoint.Z : Yoksa;
	}

	double Yumusak(double T)
	{
		T = FMath::Clamp(T, 0.0, 1.0);
		return T * T * (3 - 2 * T);
	}

	/** Açıyı kısa yoldan, saniyede en çok Hiz radyan çevirir. */
	double Cevir(double Yon, double Hedef, double Hiz, double Saniye)
	{
		return Yon + FMath::Clamp(FMath::FindDeltaAngleRadians(Yon, Hedef), -Hiz * Saniye, Hiz * Saniye);
	}
}

using namespace YoreKusu;

bool UYoreKuslari::DoesSupportWorldType(const EWorldType::Type Tur) const
{
	return Tur == EWorldType::Game || Tur == EWorldType::PIE;
}

void UYoreKuslari::OnWorldBeginPlay(UWorld& Dunya)
{
	Super::OnWorldBeginPlay(Dunya);
	const TSharedPtr<FJsonObject> Veri = Oku(TEXT("Veri/kuslar.json"));
	if (!Veri.IsValid())
	{
		UE_LOG(LogYoreKuslari, Warning, TEXT("Veri/kuslar.json okunamadı; yörenin kuşları yok"));
		return;
	}
	Kur(Dunya, *Veri);
}

void UYoreKuslari::Kur(UWorld& Dunya, const FJsonObject& Veri)
{
	const TSharedPtr<FJsonObject> Plan = Oku(TEXT("Veri/harita.json"));
	const double Su = SuYuksekligi = (Plan.IsValid() ? Sayi(*Plan, TEXT("suSeviyesi"), -15.5) : -15.5) * 100.0;
	TArray<FVector2D> Nehir;
	if (Plan.IsValid())
	{
		for (const TSharedPtr<FJsonObject>& Nokta : Liste(*Plan, TEXT("dicle")))
		{
			Nehir.Add(FVector2D(Sayi(*Nokta, TEXT("x")), Sayi(*Nokta, TEXT("z"))) * 100.0);
		}
	}

	FActorSpawnParameters P;
	P.ObjectFlags |= RF_Transient;
	AActor* Tutucu = Dunya.SpawnActor<AActor>(P);
	USceneComponent* Kok = NewObject<USceneComponent>(Tutucu);
	Tutucu->SetRootComponent(Kok);
	Kok->RegisterComponent();

	TArray<FTransform> Yuvalar;
	for (const TSharedPtr<FJsonObject>& Yuva : Liste(Veri, TEXT("yuvalar")))
	{
		const FVector2D Yer = FVector2D(Sayi(*Yuva, TEXT("x")), Sayi(*Yuva, TEXT("z"))) * 100.0;
		// Minare külahının çarpışması yok, ışın altından geçer; yüksekliği böyle yerlerde veri söyler
		double Tepe = 0;
		Tepe = Yuva->TryGetNumberField(TEXT("tepe"), Tepe) ? Tepe * 100.0 : Yuzey(Dunya, Yer, 0.0);
		const FVector Taban(Yer, Tepe - Sayi(*Yuva, TEXT("gomme")) * 100.0);
		const double Yon = Sayi(*Yuva, TEXT("yon"));
		Yuvalar.Add(FTransform(FRotator(0, Yon * 1.7, 0), Taban));
		UE_LOG(LogYoreKuslari, Log, TEXT("leylek yuvası %.0f, %.0f: %.1f m yüksekte"), Yer.X * 0.01, Yer.Y * 0.01, Taban.Z * 0.01);
		const int32 Kac = FMath::Clamp(static_cast<int32>(Sayi(*Yuva, TEXT("leylek"), 1)), 0, 2);
		for (int32 I = 0; I < Kac; ++I)
		{
			// İki kuş yan yana, biri biraz başka yana bakar
			const FRotator Bakis(0, Yon + I * 50.0, 0);
			const FVector Kayma = Kac > 1 ? FRotator(0, Yon, 0).RotateVector(FVector(0, I ? 26 : -26, 0)) : FVector::ZeroVector;
			Yuvadakiler.Add({FTransform(Bakis, Taban + Kayma + FVector(0, 0, YuvaTabani)), Rastgele.FRandRange(0.0, 30.0)});
		}
	}
	const auto DonenEkle = [&](const FJsonObject& Suru, bool bEbabil)
	{
		const FVector2D Orta = FVector2D(Sayi(Suru, TEXT("x")), Sayi(Suru, TEXT("z"))) * 100.0;
		const FVector2D Yaricap = bEbabil ? Ikili(Suru.TryGetField(TEXT("yaricap"))) : FVector2D(Sayi(Suru, TEXT("yaricap")) * 100.0);
		if (Yaricap.GetMin() < 500)
		{
			UE_LOG(LogYoreKuslari, Warning, TEXT("Dönen sürünün yarıçapı eksik ya da çok küçük: %.0f, %.0f"), Orta.X * 0.01, Orta.Y * 0.01);
			return;
		}
		const int32 Kac = FMath::Clamp(static_cast<int32>(Sayi(Suru, TEXT("sayi"))), 0, 60);
		const double Bas = Rastgele.FRandRange(0.0, UE_DOUBLE_TWO_PI);
		for (int32 I = 0; I < Kac; ++I)
		{
			FDonen& Kus = Donenler.AddDefaulted_GetRef();
			Kus.bEbabil = bEbabil;
			// Ebabiller öbek hâlinde kovalaşır, leylekler sütunun içine dağılır
			const double Pay = bEbabil ? Rastgele.FRandRange(0.72, 1.16) : Rastgele.FRandRange(0.6, 1.1);
			Kus.Orta = FVector(Orta, (Sayi(Suru, TEXT("yukseklik")) + (bEbabil ? Rastgele.FRandRange(-5.0, 7.0) : I * 9.0)) * 100.0);
			Kus.Yaricap = Yaricap * Pay;
			Kus.Aci = Bas + (bEbabil ? Rastgele.FRandRange(-0.55, 0.55) : Rastgele.FRandRange(0.0, UE_DOUBLE_TWO_PI));
			Kus.Hiz = (bEbabil ? EbabilHizi : LeylekHizi) * Rastgele.FRandRange(0.95, 1.05);
			Kus.Faz = Rastgele.FRandRange(0.0, UE_DOUBLE_TWO_PI);
		}
	};
	for (const TSharedPtr<FJsonObject>& Suru : Liste(Veri, TEXT("suzulenler"))) DonenEkle(*Suru, false);
	const int32 Suzulen = Donenler.Num();
	for (const TSharedPtr<FJsonObject>& Suru : Liste(Veri, TEXT("ebabiller"))) DonenEkle(*Suru, true);

	for (const TSharedPtr<FJsonObject>& Biri : Liste(Veri, TEXT("akbalikcillar")))
	{
		FBalikcil Kus;
		const TArray<TSharedPtr<FJsonValue>>* Duraklar = nullptr;
		if (!Biri->TryGetArrayField(TEXT("duraklar"), Duraklar) || Nehir.IsEmpty()) continue;
		for (const TSharedPtr<FJsonValue>& Durak : *Duraklar)
		{
			// Yazılan noktadan nehre doğru yürüyüp suyun kenarındaki son kuru yeri bulur
			FVector2D Yer = Ikili(Durak);
			FVector2D Orta = Nehir[0];
			for (const FVector2D& N : Nehir)
			{
				if (FVector2D::DistSquared(N, Yer) < FVector2D::DistSquared(Orta, Yer)) Orta = N;
			}
			const FVector2D Adim = (Orta - Yer).GetSafeNormal() * 20.0;
			double Z = Yuzey(Dunya, Yer, Su);
			for (int32 I = 0; I < 100; ++I)
			{
				const double Ileri = Yuzey(Dunya, Yer + Adim, Su);
				if (Ileri < Su + SuPayi) break;
				Yer += Adim;
				Z = Ileri;
			}
			Kus.Duraklar.Add(FVector(Yer, Z));
			UE_LOG(LogYoreKuslari, Verbose, TEXT("akbalıkçıl durağı %.0f %.0f %.0f"), Yer.X, Yer.Y, Z);
		}
		if (Kus.Duraklar.IsEmpty()) continue;
		Kus.Yer = Kus.Duraklar[0];
		Kus.Yon = Rastgele.FRandRange(-0.8, 0.8);
		Kus.Sure = Rastgele.FRandRange(2.0, 7.0);
		Balikcillar.Add(MoveTemp(Kus));
	}

	int32 Sayilar[2] = {0, 0};
	for (const TSharedPtr<FJsonObject>& Obek : Liste(Veri, TEXT("camurcunlar")))
	{
		const FVector2D Orta = FVector2D(Sayi(*Obek, TEXT("x")), Sayi(*Obek, TEXT("z"))) * 100.0;
		const double SuYuzu = Yuzey(Dunya, Orta, Su);
		for (int32 Disi = 0; Disi < 2; ++Disi)
		{
			const int32 Kac = FMath::Clamp(static_cast<int32>(Sayi(*Obek, Disi ? TEXT("disi") : TEXT("erkek"))), 0, 20);
			for (int32 I = 0; I < Kac; ++I)
			{
				FOrdek& Kus = Ordekler.AddDefaulted_GetRef();
				Kus.Orta = Orta;
				Kus.Yaricap = FMath::Max(1.0, Sayi(*Obek, TEXT("yaricap"), 6)) * 100.0;
				Kus.Su = SuYuzu;
				Kus.Yer = Kus.Hedef = Orta + FVector2D(Rastgele.GetUnitVector()) * Kus.Yaricap * Rastgele.FRandRange(0.2, 0.9);
				Kus.Yon = Rastgele.FRandRange(0.0, UE_DOUBLE_TWO_PI);
				Kus.Bekle = Rastgele.FRandRange(0.0, 6.0);
				Kus.Faz = Rastgele.FRandRange(0.0, 60.0);
				Kus.bDisi = Disi == 1;
				Kus.Sira = Sayilar[Disi]++;
			}
		}
	}

	if (UStaticMesh* Ag = Yuvalar.IsEmpty() ? nullptr : LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Hayvanlar/Kuslar/SM_LeylekYuvasi.SM_LeylekYuvasi")))
	{
		auto* Parca = NewObject<UInstancedStaticMeshComponent>(Tutucu);
		Parca->SetStaticMesh(Ag);
		Parca->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Parca->SetCanEverAffectNavigation(false);
		Parca->SetupAttachment(Kok);
		Parca->RegisterComponent();
		Parca->AddInstances(Yuvalar, false, true);
	}

	// Modeli bulunamayan tür çizilmez; öbürleri yine de gelir
	Leylekler.Setup(*Tutucu, TEXT("Leylek"), Yuvadakiler.Num() + Suzulen);
	Ebabiller.Setup(*Tutucu, TEXT("Ebabil"), Donenler.Num() - Suzulen);
	Akbalikcillar.Setup(*Tutucu, TEXT("Akbalikcil"), Balikcillar.Num());
	Erkekler.Setup(*Tutucu, TEXT("Camurcun"), Sayilar[0]);
	if (Disiler.Setup(*Tutucu, TEXT("Camurcun"), Sayilar[1]))
	{
		Disiler.SetStandingMaterial(TEXT("/Game/Hayvanlar/Kuslar/MI_camurcun_disi_Duran.MI_camurcun_disi_Duran"));
	}
	for (int32 I = 0; I < Yuvadakiler.Num() + Suzulen; ++I) Leylekler.Paint(I, Rastgele.FRand());
	for (int32 I = Suzulen; I < Donenler.Num(); ++I) Ebabiller.Paint(I - Suzulen, Rastgele.FRand());
	for (int32 I = 0; I < Balikcillar.Num(); ++I) Akbalikcillar.Paint(I, Rastgele.FRand());
	UE_LOG(LogYoreKuslari, Log, TEXT("%d yuva, %d leylek, %d ebabil, %d akbalıkçıl, %d çamurcun"),
		Yuvalar.Num(), Yuvadakiler.Num() + Suzulen, Donenler.Num() - Suzulen, Balikcillar.Num(), Ordekler.Num());
}

void UYoreKuslari::Tick(float Saniye)
{
	Super::Tick(Saniye);
	const APlayerController* Kumanda = GetWorld()->GetFirstPlayerController();
	const APawn* Piyon = Kumanda ? Kumanda->GetPawn() : nullptr;
	const FVector Oyuncu = Piyon ? Piyon->GetActorLocation() : FVector(1e9);
	const bool bIlk = Zaman == 0;
	Zaman += Saniye;

	for (int32 I = 0; I < Yuvadakiler.Num(); ++I) Leylekler.Set(I, Yuvada(Yuvadakiler[I]));
	int32 Leylek = Yuvadakiler.Num(), Ebabil = 0;
	for (FDonen& Kus : Donenler)
	{
		const FBirdPose Durus = Don(Kus, Saniye);
		if (Kus.bEbabil) Ebabiller.Set(Ebabil++, Durus);
		else Leylekler.Set(Leylek++, Durus);
	}
	Leylekler.Flush();
	Ebabiller.Flush();

	for (int32 I = 0; I < Balikcillar.Num(); ++I)
	{
		if (!bIlk && FVector::Dist2D(Balikcillar[I].Yer, Oyuncu) > UykuUzakligi) continue;
		Akbalikcillar.Set(I, Avlan(Balikcillar[I], Oyuncu, Saniye));
	}
	for (FOrdek& Kus : Ordekler)
	{
		if (!bIlk && FVector2D::Distance(Kus.Yer, FVector2D(Oyuncu)) > UykuUzakligi) continue;
		(Kus.bDisi ? Disiler : Erkekler).Set(Kus.Sira, Yuz(Kus, Oyuncu, Saniye));
	}
	Akbalikcillar.Flush();
	Erkekler.Flush();
	Disiler.Flush();
}

FBirdPose UYoreKuslari::Yuvada(const FYuvadaki& Kus) const
{
	FBirdPose Durus;
	Durus.Where = Kus.Yer;
	const double T = FMath::Fmod(Zaman + Kus.Faz, 34.0);
	if (T < 5.0)
	{
		// Gaga takırdatma: baş sırta kadar geri atılır, öne iner, titrer
		const double Acik = Yumusak(T / 1.1) * (1 - Yumusak((T - 3.6) / 1.2));
		Durus.Effort = -Acik * (0.96 + 0.04 * FMath::Sin(T * 40.0));
	}
	else if (T > 14.0 && T < 20.0)
	{
		// Yuvanın dallarını düzeltir
		const double Egik = Yumusak((T - 14.0) / 1.4) * (1 - Yumusak((T - 18.4) / 1.4));
		Durus.Effort = Egik * (0.62 + 0.07 * FMath::Sin(T * 5.0));
	}
	else
	{
		Durus.Reach = 1.5 * FMath::Sin((Zaman + Kus.Faz) * 0.7);
	}
	return Durus;
}

FBirdPose UYoreKuslari::Don(FDonen& Kus, double Saniye) const
{
	// Çember tam çember değil: yarıçap ve yükseklik yavaşça dalgalanır
	const auto Yer = [&Kus](double A)
	{
		const double Dalga = Kus.bEbabil ? 1.0 + 0.20 * FMath::Sin(A * 2.0 + Kus.Faz) + 0.07 * FMath::Sin(A * 5.0 + Kus.Faz * 3.0) : 1.0 + 0.10 * FMath::Sin(A + Kus.Faz);
		const double Inis = Kus.bEbabil ? 420.0 * FMath::Sin(A * 3.0 + Kus.Faz * 2.0) + 200.0 * FMath::Sin(A * 7.0 + Kus.Faz) : 300.0 * FMath::Sin(A * 0.5 + Kus.Faz);
		return Kus.Orta + FVector(FMath::Cos(A) * Kus.Yaricap.X * Dalga, FMath::Sin(A) * Kus.Yaricap.Y * Dalga, Inis);
	};
	constexpr double Pay = 0.01;
	const FVector Hiz1 = Yer(Kus.Aci + Pay) - Yer(Kus.Aci);
	const FVector Hiz0 = Yer(Kus.Aci) - Yer(Kus.Aci - Pay);
	// Yol boyunca hız aynı kalsın diye açı, o andaki yay boyuna göre ilerler
	const double Donus = Kus.Hiz / FMath::Max(1.0, Hiz1.Size() / Pay);
	const double Yon0 = FMath::Atan2(Hiz0.Y, Hiz0.X), Yon1 = FMath::Atan2(Hiz1.Y, Hiz1.X);
	const double Savrulma = FMath::FindDeltaAngleRadians(Yon0, Yon1) / Pay * Donus;
	const double Sinir = Kus.bEbabil ? 68.0 : 32.0;
	const double Yatis = FMath::Clamp(FMath::RadiansToDegrees(FMath::Atan(Kus.Hiz * Savrulma / 981.0)), -Sinir, Sinir);
	Kus.Yatis = FMath::FInterpTo(Kus.Yatis, Yatis, Saniye, 5.0);
	Kus.Aci = FMath::Fmod(Kus.Aci + Donus * Saniye, UE_DOUBLE_TWO_PI * 2.0);

	FBirdPose Durus;
	Durus.bAloft = true;
	Durus.Where = FTransform(FRotator(FMath::RadiansToDegrees(FMath::Atan2(Hiz1.Z, Hiz1.Size2D())), FMath::RadiansToDegrees(Yon1), Kus.Yatis), Yer(Kus.Aci));
	const double T = Zaman + Kus.Faz * 4.0;
	// Ebabil kısa kısa çırpar, araları süzülür; leylek sıcak havada neredeyse hiç çırpmaz
	Durus.Effort = Kus.bEbabil ? Yumusak(0.5 + 2.2 * (FMath::Sin(T * 1.9) + 0.35 * FMath::Sin(T * 0.7))) : Yumusak(6.0 * (FMath::Sin(T * 0.22) - 0.86));
	return Durus;
}

FBirdPose UYoreKuslari::Avlan(FBalikcil& Kus, const FVector& Oyuncu, double Saniye)
{
	using EIs = FBalikcil::EIs;
	Kus.Saat += Saniye;
	const auto Gec = [&Kus](EIs Is, double Sure)
	{
		Kus.Is = Is;
		Kus.Saat = 0;
		Kus.Sure = Sure;
	};
	if (Kus.Is != EIs::Ucuyor && Kus.Duraklar.Num() > 1 && FVector::Dist(Kus.Yer, Oyuncu) < UrkmeUzakligi)
	{
		// Oyuncunun yanındaki durağa inmesin
		int32 Yeni = Kus.Durak;
		for (int32 I = 1; I < Kus.Duraklar.Num(); ++I)
		{
			const int32 Aday = (Kus.Durak + I) % Kus.Duraklar.Num();
			if (FVector::Dist(Kus.Duraklar[Aday], Oyuncu) > UrkmeUzakligi * 1.5)
			{
				Yeni = Aday;
				break;
			}
		}
		if (Yeni != Kus.Durak)
		{
			Kus.Durak = Yeni;
			Kus.Nereden = Kus.Yer;
			Gec(EIs::Ucuyor, FMath::Max(3.0, FVector::Dist(Kus.Yer, Kus.Duraklar[Yeni]) / BalikcilHizi));
			UE_LOG(LogYoreKuslari, Verbose, TEXT("akbalıkçıl %d. durağa uçuyor"), Yeni);
		}
	}

	FBirdPose Durus;
	switch (Kus.Is)
	{
	case EIs::Ucuyor:
	{
		const FVector& Varis = Kus.Duraklar[Kus.Durak];
		const auto Yol = [&](double T)
		{
			// Kalkışta ve inişte yavaş, arada düz; alçaktan, nehrin üstünden
			const FVector Duz = FMath::Lerp(Kus.Nereden, Varis, FMath::Lerp(T, Yumusak(T), 0.6));
			return Duz + FVector(0, 0, 650.0 * Yumusak(T * 4.0) * Yumusak((1 - T) * 3.0));
		};
		const double T = Kus.Saat / Kus.Sure;
		if (T >= 1)
		{
			Kus.Yer = Varis;
			UE_LOG(LogYoreKuslari, Verbose, TEXT("akbalıkçıl %d. durağa kondu"), Kus.Durak);
			Gec(EIs::Bekliyor, Rastgele.FRandRange(4.0, 9.0));
			break;
		}
		const FVector Gidis = Yol(FMath::Min(1.0, T + 0.01)) - Yol(FMath::Max(0.0, T - 0.01));
		Kus.Yer = Yol(T);
		Kus.Yon = Cevir(Kus.Yon, FMath::Atan2(Gidis.Y, Gidis.X), 4.0, Saniye);
		Durus.bAloft = true;
		const double Kalkis = FMath::RadiansToDegrees(FMath::Atan2(Gidis.Z, FMath::Max(1.0, Gidis.Size2D()))) * 0.5;
		// Konarken gövdesini dikleştirir
		Durus.Where = FTransform(FRotator(FMath::Lerp(Kalkis, 35.0, Yumusak((T - 0.88) / 0.1)), FMath::RadiansToDegrees(Kus.Yon), 0), Kus.Yer + FVector(0, 0, 32));
		Durus.Effort = 1.0 + 0.3 * (1 - Yumusak(T * 5.0)) + 0.3 * Yumusak((T - 0.85) * 8.0);
		return Durus;
	}
	case EIs::Bekliyor:
		if (Kus.Saat > Kus.Sure)
		{
			if (Rastgele.FRand() < 0.45)
			{
				Gec(EIs::Avlaniyor, 1.6);
			}
			else
			{
				const FVector& Durak = Kus.Duraklar[Kus.Durak];
				Kus.Hedef = FVector2D(Durak) + FVector2D(Rastgele.FRandRange(-25.0, 25.0), Rastgele.FRandRange(-260.0, 260.0));
				Gec(EIs::Yuruyor, 14.0);
			}
		}
		break;
	case EIs::Avlaniyor:
		if (Kus.Saat > Kus.Sure) Gec(EIs::Bekliyor, Rastgele.FRandRange(2.0, 6.0));
		break;
	case EIs::Yuruyor:
	{
		const FVector2D Ileri = Kus.Hedef - FVector2D(Kus.Yer);
		const double Kalan = Ileri.Size();
		if (Kalan < 4.0 || Kus.Saat > Kus.Sure)
		{
			Kus.Adim = FMath::RoundToDouble(Kus.Adim / UE_DOUBLE_PI) * UE_DOUBLE_PI;
			Gec(EIs::Bekliyor, Rastgele.FRandRange(3.0, 8.0));
			break;
		}
		Kus.Yon = Cevir(Kus.Yon, FMath::Atan2(Ileri.Y, Ileri.X), 1.8, Saniye);
		const double Boy = FMath::Min(Kalan, 22.0 * Saniye) * FMath::Max(0.0, FMath::Cos(FMath::FindDeltaAngleRadians(Kus.Yon, FMath::Atan2(Ileri.Y, Ileri.X))));
		Kus.Yer += FVector(Ileri / Kalan * Boy, 0);
		// Suyun yüzü ışını tutar; kuş üstünde yürümez, sığlıkta bileğine kadar girer
		double Zemin = Yuzey(*GetWorld(), FVector2D(Kus.Yer), Kus.Yer.Z);
		if (Zemin < SuYuksekligi + SuPayi) Zemin -= 11.0;
		Kus.Yer.Z = FMath::FInterpTo(Kus.Yer.Z, Zemin, Saniye, 6.0);
		Kus.Adim += Boy / BalikcilAdimi * UE_DOUBLE_PI;
		Durus.Reach = 2.0 * FMath::Sin(Kus.Adim * 2.0);
		break;
	}
	}
	if (Kus.Is == EIs::Avlaniyor)
	{
		// Önce eğilip bekler, sonra gagasını birden suya vurur
		const double T = Kus.Saat;
		Durus.Effort = 0.35 * Yumusak(T / 0.6) + 0.65 * Yumusak((T - 0.75) / 0.13) - Yumusak((T - 1.0) / 0.6);
	}
	Durus.Stride = Kus.Adim;
	Durus.Where = FTransform(FRotator(0, FMath::RadiansToDegrees(Kus.Yon), 0), Kus.Yer);
	return Durus;
}

FBirdPose UYoreKuslari::Yuz(FOrdek& Kus, const FVector& Oyuncu, double Saniye)
{
	Kus.Faz += Saniye;
	const FVector2D Uzak = Kus.Yer - FVector2D(Oyuncu);
	const bool bKaciyor = Uzak.Size() < KacmaUzakligi;
	if (bKaciyor)
	{
		// Öbeğin çevresinden çok açılmadan oyuncudan uzağa yüzer
		const FVector2D Hedef = Kus.Yer + Uzak.GetSafeNormal() * 400.0 - Kus.Orta;
		Kus.Hedef = Kus.Orta + Hedef.GetClampedToMaxSize(Kus.Yaricap * 1.6);
		Kus.Bekle = 0;
	}
	const FVector2D Ileri = Kus.Hedef - Kus.Yer;
	double Istenen = 0;
	if (Kus.Bekle > 0)
	{
		Kus.Bekle -= Saniye;
	}
	else if (Ileri.Size() < 25.0)
	{
		Kus.Bekle = Rastgele.FRandRange(3.0, 9.0);
		Kus.Hedef = Kus.Orta + FVector2D(Rastgele.GetUnitVector()) * Kus.Yaricap * Rastgele.FRandRange(0.1, 1.0);
	}
	else
	{
		Kus.Yon = Cevir(Kus.Yon, FMath::Atan2(Ileri.Y, Ileri.X), bKaciyor ? 2.6 : 1.1, Saniye);
		Istenen = bKaciyor ? 95.0 : 28.0;
	}
	Kus.Hiz = FMath::FInterpTo(Kus.Hiz, Istenen, Saniye, 1.5);
	Kus.Yer += FVector2D(FMath::Cos(Kus.Yon), FMath::Sin(Kus.Yon)) * Kus.Hiz * Saniye;

	FBirdPose Durus;
	// Dururken gagasını suya daldırıp süzer
	const double T = FMath::Fmod(Kus.Faz, 11.0);
	if (Kus.Bekle > 0 && T < 3.6) Durus.Effort = Yumusak(T / 0.5) * (1 - Yumusak((T - 3.0) / 0.5)) * (0.9 + 0.08 * FMath::Sin(T * 9.0));
	Durus.Reach = 0.35 * FMath::Sin(Kus.Faz * 5.0) * FMath::Min(1.0, Kus.Hiz / 28.0);
	Durus.Where = FTransform(FRotator(1.5 * FMath::Sin(Kus.Faz * 1.7), FMath::RadiansToDegrees(Kus.Yon), 1.8 * FMath::Sin(Kus.Faz * 1.3)),
		FVector(Kus.Yer, Kus.Su + 0.5 * FMath::Sin(Kus.Faz * 2.1)));
	return Durus;
}
