#include "DicleKiyisi.h"

#include "Components/AudioComponent.h"
#include "Components/BoxComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/CollisionProfile.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInterface.h"
#include "PlanData.h"
#include "ProceduralMeshComponent.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundBase.h"

DEFINE_LOG_CATEGORY_STATIC(LogDicleKiyisi, Log, All);

// Adlı ad alanı: modül tek birim olarak derleniyor, başka dosyalarda aynı adlı yardımcılar var
namespace DicleKiyi
{
#if PLATFORM_ANDROID || PLATFORM_IOS
	/** Telefonda dereler köpüksüz, kıyı taşları seyrek ve daha yakından çizilir. */
	constexpr bool bSade = true;
#else
	constexpr bool bSade = false;
#endif
	/** Bundan uzaktaki çark ve tekneler kımıldamaz (cm): oradan hareketi seçilmiyor. */
	constexpr double HareketUzakligi = 25000.0;
	/** Şeridin zeminden yüksekliği (cm); dere patikanın üstünden geçer. */
	constexpr double PatikaPayi = 4.0;
	constexpr double DerePayi = 7.0;
	/** Çayır örneklemesi gibi: yüksekten aşağı, açık zemin aranır. */
	constexpr double IsinUst = 6000.0;
	constexpr double IsinBoy = 10000.0;

	double Sayi(const FJsonObject& Kayit, const TCHAR* Alan, double Yoksa)
	{
		double Deger = Yoksa;
		Kayit.TryGetNumberField(Alan, Deger);
		return Deger;
	}

	TArray<TSharedPtr<FJsonObject>> Liste(const FJsonObject& Kok, const TCHAR* Alan)
	{
		TArray<TSharedPtr<FJsonObject>> Kayitlar;
		const TArray<TSharedPtr<FJsonValue>>* Degerler = nullptr;
		if (Kok.TryGetArrayField(Alan, Degerler))
		{
			for (const TSharedPtr<FJsonValue>& Deger : *Degerler)
			{
				const TSharedPtr<FJsonObject>* Kayit = nullptr;
				if (Deger->TryGetObject(Kayit)) Kayitlar.Add(*Kayit);
			}
		}
		return Kayitlar;
	}

	/** Veri dosyasındaki köşelerden geçen eğri, metrede bir nokta. */
	TArray<FVector2D> Egri(const FJsonObject& Kayit)
	{
		TArray<FVector2D> Kose;
		const TArray<TSharedPtr<FJsonValue>>* Noktalar = nullptr;
		if (Kayit.TryGetArrayField(TEXT("noktalar"), Noktalar))
		{
			for (const TSharedPtr<FJsonValue>& Deger : *Noktalar)
			{
				const TArray<TSharedPtr<FJsonValue>>* Cift = nullptr;
				if (Deger->TryGetArray(Cift) && Cift->Num() == 2) Kose.Add(FVector2D((*Cift)[0]->AsNumber(), (*Cift)[1]->AsNumber()));
			}
		}
		TArray<FVector2D> Yol;
		for (int32 I = 0; I + 1 < Kose.Num(); ++I)
		{
			const FVector2D& A = Kose[I];
			const FVector2D& B = Kose[I + 1];
			const FVector2D TA = (B - Kose[FMath::Max(I - 1, 0)]) * 0.5;
			const FVector2D TB = (Kose[FMath::Min(I + 2, Kose.Num() - 1)] - A) * 0.5;
			const int32 Adim = FMath::Max(1, FMath::RoundToInt32(FVector2D::Distance(A, B)));
			for (int32 K = 0; K < Adim; ++K) Yol.Add(FMath::CubicInterp(A, TA, B, TB, double(K) / Adim));
		}
		if (Kose.Num() > 1) Yol.Add(Kose.Last());
		return Yol;
	}
}

bool UDicleKiyisi::DoesSupportWorldType(const EWorldType::Type Tur) const
{
	return Tur == EWorldType::Game || Tur == EWorldType::PIE;
}

bool UDicleKiyisi::Zemin(const FVector2D& Metre, FVector& Yer, FVector& Normal) const
{
	const FCollisionQueryParams Sorgu(SCENE_QUERY_STAT(DicleKiyisi), false, Tutucu);
	const FVector Ust(Metre.X * 100.0, Metre.Y * 100.0, DicleKiyi::IsinUst);
	FHitResult Isabet;
	if (!GetWorld()->LineTraceSingleByChannel(Isabet, Ust, Ust - FVector(0, 0, DicleKiyi::IsinBoy), ECC_WorldStatic, Sorgu)) return false;
	Yer = Isabet.ImpactPoint;
	Normal = Isabet.ImpactNormal;
	return true;
}

UStaticMeshComponent* UDicleKiyisi::Koy(const FJsonObject& Kayit, bool bHareketli)
{
	const FString Ad = Kayit.GetStringField(TEXT("model"));
	UStaticMesh* Model = LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/Modeller/Dicle/%s.%s"), *Ad, *Ad));
	if (!Model)
	{
		UE_LOG(LogDicleKiyisi, Warning, TEXT("%s modeli yok"), *Ad);
		return nullptr;
	}
	const FVector2D Metre(Kayit.GetNumberField(TEXT("x")), Kayit.GetNumberField(TEXT("z")));
	FVector Yer = FSurPlan::ToWorld(Metre, DicleKiyi::Sayi(Kayit, TEXT("y"), 0.0));
	FVector Normal;
	// Yüksekliği verilmeyen model zemine oturur
	if (!Kayit.HasField(TEXT("y"))) Zemin(Metre, Yer, Normal);
	Yer.Z += DicleKiyi::Sayi(Kayit, TEXT("yukari"), 0.0) * 100.0;

	UStaticMeshComponent* Parca = NewObject<UStaticMeshComponent>(Tutucu);
	Parca->SetStaticMesh(Model);
	Parca->SetMobility(bHareketli ? EComponentMobility::Movable : EComponentMobility::Static);
	bool bCarpisma = true;
	Kayit.TryGetBoolField(TEXT("carpisma"), bCarpisma);
	Parca->SetCollisionProfileName(bCarpisma ? UCollisionProfile::BlockAll_ProfileName : UCollisionProfile::NoCollision_ProfileName);
	// Su yüzeyleri gölge düşürmez
	Parca->SetCastShadow(bCarpisma || bHareketli);
	Parca->SetGenerateOverlapEvents(false);
	Parca->SetCanEverAffectNavigation(bCarpisma && !bHareketli);
	Parca->SetupAttachment(Tutucu->GetRootComponent());
	// Yüzenlerde "yatis" salınımın genliği; duranlarda sabit eğim
	const double Yatis = bHareketli ? 0.0 : DicleKiyi::Sayi(Kayit, TEXT("yatis"), 0.0);
	Parca->SetRelativeLocationAndRotation(Yer, FRotator(0.0, DicleKiyi::Sayi(Kayit, TEXT("yon"), 0.0), Yatis));
	Parca->RegisterComponent();
	return Parca;
}

void UDicleKiyisi::Yuzey(const TArray<FVector>& Koseler, const TArray<int32>& Ucgenler, const TArray<FVector>& Normaller, const TArray<FVector2D>& UV,
	const TArray<FLinearColor>& Renkler, const TArray<FProcMeshTangent>& Tegetler, UMaterialInterface* Malzeme)
{
	if (!Malzeme) return;
	UProceduralMeshComponent* Parca = NewObject<UProceduralMeshComponent>(Tutucu);
	Parca->SetupAttachment(Tutucu->GetRootComponent());
	Parca->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Parca->SetCanEverAffectNavigation(false);
	Parca->SetCastShadow(false);
	Parca->RegisterComponent();
	Parca->CreateMeshSection_LinearColor(0, Koseler, Ucgenler, Normaller, UV, Renkler, Tegetler, false, false);
	Parca->SetMaterial(0, Malzeme);
}

void UDicleKiyisi::Ser(const FJsonObject& Kayit, UMaterialInterface* Malzeme, bool bDere, double Kat)
{
	FSerit Serit;
	Serit.Yol = DicleKiyi::Egri(Kayit);
	Serit.Yari = DicleKiyi::Sayi(Kayit, TEXT("genislik"), 2.0) * 0.5 * Kat;
	const int32 Boy = Serit.Yol.Num();
	if (Boy < 2 || !Malzeme) return;
	for (const FVector2D& Nokta : Serit.Yol) Serit.Sinir += Nokta;
	Serit.Sinir = Serit.Sinir.ExpandBy(Serit.Yari + 1.0);

	constexpr int32 En = 7;
	TArray<FVector> Koseler;
	TArray<int32> Ucgenler;
	TArray<FVector> Normaller;
	TArray<FVector2D> UV;
	TArray<FLinearColor> Renkler;
	TArray<FProcMeshTangent> Tegetler;
	// Dere ince: su dokusu metre başına daha sık yinelensin ki dalgası küçük görünsün
	const double Sik = bDere ? 3.0 : 1.0;
	double Akis = 0.0;
	double Onceki = TNumericLimits<double>::Max();
	int32 Bos = 0;
	for (int32 I = 0; I < Boy; ++I)
	{
		const FVector2D Yon = (Serit.Yol[FMath::Min(I + 1, Boy - 1)] - Serit.Yol[FMath::Max(I - 1, 0)]).GetSafeNormal();
		const FVector2D Yan(-Yon.Y, Yon.X);
		if (I > 0) Akis += FVector2D::Distance(Serit.Yol[I - 1], Serit.Yol[I]);
		// Kenarlar cetvelle çizilmiş gibi durmasın
		const double Yari = Serit.Yari * (1.0 + 0.18 * FMath::PerlinNoise1D(I * 0.23f) + 0.10 * FMath::PerlinNoise1D(I * 0.71f + 9.f));
		const double Uc = bDere ? 1.0 : FMath::Clamp(FMath::Min(I, Boy - 1 - I) / 3.0, 0.0, 1.0);
		TArray<FVector, TInlineAllocator<En>> Sira;
		TArray<FVector, TInlineAllocator<En>> SiraNormal;
		double EnAlcak = TNumericLimits<double>::Max();
		for (int32 J = 0; J < En; ++J)
		{
			const double U = 2.0 * J / (En - 1) - 1.0;
			const FVector2D Metre = Serit.Yol[I] + Yan * U * Yari;
			FVector Yer = FSurPlan::ToWorld(Metre);
			FVector Normal = FVector::UpVector;
			if (Zemin(Metre, Yer, Normal)) EnAlcak = FMath::Min(EnAlcak, Yer.Z);
			else ++Bos;
			Sira.Add(Yer);
			SiraNormal.Add(Normal);
		}
		double Su = 0.0;
		if (bDere)
		{
			// Su enine düzdür ve yokuş yukarı akmaz
			for (const FVector& Yer : Sira) Su += Yer.Z / En;
			Su = FMath::Min(Su, Onceki);
			Onceki = Su;
		}
		for (int32 J = 0; J < En; ++J)
		{
			const double U = 2.0 * J / (En - 1) - 1.0;
			FVector Yer = Sira[J];
			// Zemin suyun üstüne çıkıyorsa su yine de görünsün diye zemine uyar
			Yer.Z = bDere ? FMath::Max(Su, Yer.Z - 3.0) + DicleKiyi::DerePayi : Yer.Z + DicleKiyi::PatikaPayi;
			Koseler.Add(Yer);
			Normaller.Add(bDere ? FVector::UpVector : SiraNormal[J]);
			UV.Add(FVector2D(U * Yari, Akis) * Sik);
			Renkler.Add(FLinearColor((1.0 - FMath::Square(U)) * Uc, 0.f, 0.f));
			Tegetler.Add(FProcMeshTangent(FVector(Yan, 0.0), false));
			if (I > 0 && J > 0)
			{
				const int32 K = I * En + J;
				Ucgenler.Append({ K - En - 1, K - En, K - 1, K - En, K, K - 1 });
			}
		}
	}

	if (bDere && !DicleKiyi::bSade)
	{
		// Akan suyun üstündeki köpük lifleri: aynı yüzey, bir parmak yukarıda
		TArray<FVector> Ust = Koseler;
		TArray<FVector2D> UstUV = UV;
		TArray<FLinearColor> UstRenk;
		for (FVector& Yer : Ust) Yer.Z += 1.5;
		for (FVector2D& Nokta : UstUV) Nokta /= Sik;
		for (const FLinearColor& Renk : Renkler) UstRenk.Add(FLinearColor(Renk.R * 0.55f, 0.12f, 0.f));
		Yuzey(Ust, Ucgenler, Normaller, UstUV, UstRenk, Tegetler, LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Modeller/Dicle/M_Selale.M_Selale")));
	}
	Yuzey(Koseler, Ucgenler, Normaller, UV, Renkler, Tegetler, Malzeme);
	if (Bos > 0) UE_LOG(LogDicleKiyisi, Warning, TEXT("%s şeridinin %d noktasında zemin yok"), *Kayit.GetStringField(TEXT("id")), Bos);
	// Derenin çamuru yalnız görüntü: taşlar ve ot sınırı suyun kendisine göre
	if (Kat > 1.0) return;
	if (bDere) Taslar(Serit);
	Seritler.Add(MoveTemp(Serit));
}

void UDicleKiyisi::Taslar(const FSerit& Serit)
{
	constexpr int32 Tur = 3;
	TArray<FTransform> Yerler[Tur];
	FRandomStream Sans(Serit.Yol.Num() * 7 + 103);
	for (int32 I = 1; I + 1 < Serit.Yol.Num(); ++I)
	{
		const FVector2D Yon = (Serit.Yol[I + 1] - Serit.Yol[I - 1]).GetSafeNormal();
		const FVector2D Yan(-Yon.Y, Yon.X);
		// Patikanın geçtiği yerde kenar taşı yok, suyun içinde basılacak yassı taşlar var
		const bool bGecit = Kapali(Serit.Yol[I]);
		for (const double Kenar : { -1.0, 1.0 })
		{
			for (int32 K = 0; K < (DicleKiyi::bSade ? 1 : 3); ++K)
			{
				const double Boy = bGecit ? Sans.FRandRange(0.45f, 0.62f) : FMath::Lerp(0.16, 0.55, FMath::Square(double(Sans.FRand())));
				const double Uzak = bGecit ? Serit.Yari * Sans.FRandRange(0.1f, 1.f) : Serit.Yari * Sans.FRandRange(0.92f, 1.12f) + Boy * 0.3;
				const FVector2D Metre = Serit.Yol[I] + Yan * Kenar * Uzak + Yon * Sans.FRandRange(-0.5f, 0.5f);
				const FRotator Donus(Sans.FRandRange(-9.f, 9.f), Sans.FRandRange(0.f, 360.f), Sans.FRandRange(-9.f, 9.f));
				const int32 Hangi = Sans.RandRange(0, Tur - 1);
				FVector Yer, Normal;
				if (Zemin(Metre, Yer, Normal)) Yerler[Hangi].Add(FTransform(Donus, Yer + FVector(0, 0, Boy * 6.0), FVector(Boy, Boy, bGecit ? Boy * 0.8 : Boy)));
			}
		}
	}
	for (int32 T = 0; T < Tur; ++T)
	{
		UStaticMesh* Model = LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/Modeller/Dicle/SM_DereTasi%d.SM_DereTasi%d"), T + 1, T + 1));
		if (!Model || Yerler[T].IsEmpty()) continue;
		UInstancedStaticMeshComponent* Obek = NewObject<UInstancedStaticMeshComponent>(Tutucu);
		Obek->SetStaticMesh(Model);
		Obek->SetMobility(EComponentMobility::Static);
		// Ayak boyundaki taşlara takılmak yürüyüşü bozar
		Obek->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Obek->SetCanEverAffectNavigation(false);
		Obek->SetCullDistances(DicleKiyi::bSade ? 2500 : 6000, DicleKiyi::bSade ? 4000 : 9000);
		Obek->SetupAttachment(Tutucu->GetRootComponent());
		Obek->RegisterComponent();
		Obek->AddInstances(Yerler[T], false, true);
	}
}

void UDicleKiyisi::OnWorldBeginPlay(UWorld& Dunya)
{
	Super::OnWorldBeginPlay(Dunya);
	const TSharedPtr<FJsonObject> Kok = PlanData::Read(TEXT("dicleKiyisi.json"));
	if (!Kok)
	{
		UE_LOG(LogDicleKiyisi, Warning, TEXT("Veri/dicleKiyisi.json okunamadı, kıyı boş kalıyor"));
		return;
	}
	FActorSpawnParameters Ayar;
	Ayar.ObjectFlags |= RF_Transient;
	Tutucu = Dunya.SpawnActor<AActor>(Ayar);
	USceneComponent* Kokcuk = NewObject<USceneComponent>(Tutucu);
	Kokcuk->SetMobility(EComponentMobility::Static);
	Tutucu->SetRootComponent(Kokcuk);
	Kokcuk->RegisterComponent();

	int32 Model = 0;
	for (const TSharedPtr<FJsonObject>& Kayit : DicleKiyi::Liste(*Kok, TEXT("modeller"))) Model += Koy(*Kayit, false) != nullptr;
	for (const TSharedPtr<FJsonObject>& Kayit : DicleKiyi::Liste(*Kok, TEXT("carklar")))
	{
		UStaticMeshComponent* Parca = Koy(*Kayit, true);
		if (!Parca) continue;
		// Dönen kaşıklar oyuncuyu itip sıkıştırmasın: çarpışmayı çevresindeki duran kutu yapar
		Parca->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		const double Alt = DicleKiyi::Sayi(*Kayit, TEXT("engelAlt"), -1.0) * 100.0;
		const double Ust = DicleKiyi::Sayi(*Kayit, TEXT("engelUst"), 1.0) * 100.0;
		const double Yari = DicleKiyi::Sayi(*Kayit, TEXT("engelYaricap"), 1.0) * 100.0;
		UBoxComponent* Engel = NewObject<UBoxComponent>(Tutucu);
		Engel->SetMobility(EComponentMobility::Static);
		Engel->SetBoxExtent(FVector(Yari, Yari, (Ust - Alt) * 0.5));
		Engel->SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);
		Engel->SetGenerateOverlapEvents(false);
		Engel->SetupAttachment(Tutucu->GetRootComponent());
		Engel->SetRelativeLocation(Parca->GetRelativeLocation() + FVector(0, 0, (Ust + Alt) * 0.5));
		Engel->RegisterComponent();
		Carklar.Add({ Parca, DicleKiyi::Sayi(*Kayit, TEXT("hiz"), 60.0) });
	}
	// Arası açık basamaklar kapsülü takıyor: üstlerine görünmez, düz bir eğim
	for (const TSharedPtr<FJsonObject>& Kayit : DicleKiyi::Liste(*Kok, TEXT("rampalar")))
	{
		const FVector Bas(Kayit->GetNumberField(TEXT("x0")), Kayit->GetNumberField(TEXT("z0")), Kayit->GetNumberField(TEXT("y0")));
		const FVector Son(Kayit->GetNumberField(TEXT("x1")), Kayit->GetNumberField(TEXT("z1")), Kayit->GetNumberField(TEXT("y1")));
		const FRotator Egim = (Son - Bas).Rotation();
		constexpr double Kalinlik = 5.0;
		UBoxComponent* Rampa = NewObject<UBoxComponent>(Tutucu);
		Rampa->SetMobility(EComponentMobility::Static);
		Rampa->SetBoxExtent(FVector((Son - Bas).Size() * 50.0, DicleKiyi::Sayi(*Kayit, TEXT("genislik"), 1.4) * 50.0, Kalinlik));
		Rampa->SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);
		Rampa->SetGenerateOverlapEvents(false);
		Rampa->SetupAttachment(Tutucu->GetRootComponent());
		Rampa->SetRelativeLocationAndRotation((Bas + Son) * 50.0 - Egim.RotateVector(FVector(0, 0, Kalinlik)), Egim);
		Rampa->RegisterComponent();
	}
	for (const TSharedPtr<FJsonObject>& Kayit : DicleKiyi::Liste(*Kok, TEXT("yuzenler")))
	{
		if (UStaticMeshComponent* Parca = Koy(*Kayit, true))
		{
			Yuzenler.Add({ Parca, Parca->GetRelativeLocation(), DicleKiyi::Sayi(*Kayit, TEXT("yon"), 0.0),
				DicleKiyi::Sayi(*Kayit, TEXT("salinim"), 0.03) * 100.0, DicleKiyi::Sayi(*Kayit, TEXT("yatis"), 2.0), Yuzenler.Num() * 2.3 });
		}
	}
	// Önce patikalar: dere taşları nereden patika geçtiğini bilmeli
	UMaterialInterface* Patika = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Modeller/Dicle/M_Patika.M_Patika"));
	UMaterialInterface* Camur = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Modeller/Dicle/MI_DereKiyisi.MI_DereKiyisi"));
	UMaterialInterface* Dere = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Modeller/Dicle/MI_Dere.MI_Dere"));
	for (const TSharedPtr<FJsonObject>& Kayit : DicleKiyi::Liste(*Kok, TEXT("patikalar"))) Ser(*Kayit, Patika, false);
	for (const TSharedPtr<FJsonObject>& Kayit : DicleKiyi::Liste(*Kok, TEXT("dereler")))
	{
		Ser(*Kayit, Camur, false, 1.9);
		Ser(*Kayit, Dere, true);
	}
	for (const TSharedPtr<FJsonObject>& Kayit : DicleKiyi::Liste(*Kok, TEXT("otsuz")))
	{
		Otsuz.Add(FBox2D(FVector2D(Kayit->GetNumberField(TEXT("x0")), Kayit->GetNumberField(TEXT("z0"))),
			FVector2D(Kayit->GetNumberField(TEXT("x1")), Kayit->GetNumberField(TEXT("z1")))));
	}
	const auto Nokta = [this](const FJsonObject& Kayit)
	{
		FVector Yer = PlanData::Point(Kayit, DicleKiyi::Sayi(Kayit, TEXT("y"), 0.0));
		FVector Normal;
		if (!Kayit.HasField(TEXT("y"))) Zemin(FVector2D(Kayit.GetNumberField(TEXT("x")), Kayit.GetNumberField(TEXT("z"))), Yer, Normal);
		return Yer;
	};
	for (const TSharedPtr<FJsonObject>& Kayit : DicleKiyi::Liste(*Kok, TEXT("sesler")))
	{
		const FString Ad = Kayit->GetStringField(TEXT("ses"));
		USoundBase* Ses = LoadObject<USoundBase>(nullptr, *FString::Printf(TEXT("/Game/Sesler/%s.%s"), *Ad, *Ad));
		if (!Ses) continue;
		UAudioComponent* Kaynak = NewObject<UAudioComponent>(Tutucu);
		Kaynak->SetSound(Ses);
		Kaynak->bAutoActivate = true;
		Kaynak->bAllowSpatialization = true;
		Kaynak->bOverrideAttenuation = true;
		Kaynak->AttenuationOverrides.AttenuationShapeExtents = FVector(DicleKiyi::Sayi(*Kayit, TEXT("ic"), 2.0) * 100.0);
		Kaynak->AttenuationOverrides.FalloffDistance = DicleKiyi::Sayi(*Kayit, TEXT("dis"), 20.0) * 100.0;
		Kaynak->SetVolumeMultiplier(DicleKiyi::Sayi(*Kayit, TEXT("guc"), 1.0));
		Kaynak->SetPitchMultiplier(DicleKiyi::Sayi(*Kayit, TEXT("perde"), 1.0));
		Kaynak->SetupAttachment(Tutucu->GetRootComponent());
		Kaynak->SetRelativeLocation(Nokta(*Kayit));
		Kaynak->RegisterComponent();
	}
	for (const TSharedPtr<FJsonObject>& Kayit : DicleKiyi::Liste(*Kok, TEXT("isiklar")))
	{
		UPointLightComponent* Isik = NewObject<UPointLightComponent>(Tutucu);
		Isik->SetMobility(EComponentMobility::Movable);
		Isik->SetIntensityUnits(ELightUnits::Candelas);
		Isik->SetIntensity(DicleKiyi::Sayi(*Kayit, TEXT("siddet"), 8.0));
		Isik->SetAttenuationRadius(DicleKiyi::Sayi(*Kayit, TEXT("erim"), 8.0) * 100.0);
		Isik->SetLightColor(FLinearColor(1.f, 0.62f, 0.28f));
		Isik->SetCastShadows(false);
		Isik->MaxDrawDistance = 6000.f;
		Isik->MaxDistanceFadeRange = 1000.f;
		Isik->SetupAttachment(Tutucu->GetRootComponent());
		Isik->SetRelativeLocation(Nokta(*Kayit));
		Isik->RegisterComponent();
	}
	UE_LOG(LogDicleKiyisi, Log, TEXT("Dicle kıyısı kuruldu: %d model, %d çark, %d yüzen, %d patika ve dere"), Model, Carklar.Num(), Yuzenler.Num(), Seritler.Num());
}

bool UDicleKiyisi::Kapali(const FVector2D& Metre) const
{
	for (const FBox2D& Kutu : Otsuz)
	{
		if (Kutu.IsInside(Metre)) return true;
	}
	for (const FSerit& Serit : Seritler)
	{
		if (!Serit.Sinir.IsInside(Metre)) continue;
		const double Kare = FMath::Square(Serit.Yari * 0.85);
		for (const FVector2D& Nokta : Serit.Yol)
		{
			// Noktalar metrede bir: parçalara izdüşüm almaya gerek yok
			if (FVector2D::DistSquared(Nokta, Metre) < Kare + 0.2) return true;
		}
	}
	return false;
}

void UDicleKiyisi::Tick(float Gecen)
{
	Super::Tick(Gecen);
	if (!Tutucu || (Carklar.IsEmpty() && Yuzenler.IsEmpty())) return;
	Sure += Gecen;
	const APlayerController* Oyuncu = GetWorld()->GetFirstPlayerController();
	if (!Oyuncu) return;
	FVector Goz;
	FRotator Bakis;
	Oyuncu->GetPlayerViewPoint(Goz, Bakis);
	const auto Yakin = [&Goz](const USceneComponent& Parca)
	{
		return FVector::DistSquared(Goz, Parca.GetComponentLocation()) < FMath::Square(DicleKiyi::HareketUzakligi);
	};
	for (const FCark& Cark : Carklar)
	{
		USceneComponent* Parca = Cark.Parca.Get();
		if (Parca && Yakin(*Parca)) Parca->SetRelativeRotation(FRotator(0.0, FMath::Fmod(Sure * Cark.Hiz, 360.0), 0.0));
	}
	for (const FYuzen& Yuzen : Yuzenler)
	{
		USceneComponent* Parca = Yuzen.Parca.Get();
		if (!Parca || !Yakin(*Parca)) continue;
		// Birbirine bölünmeyen iki dalga üst üste: salınım kendini belli bir düzende yinelemez
		const double T = Sure + Yuzen.Evre;
		const double Inis = 0.65 * FMath::Sin(T * 1.13) + 0.35 * FMath::Sin(T * 1.91 + 1.3);
		const double Yalpa = 0.7 * FMath::Sin(T * 0.97 + 0.6) + 0.3 * FMath::Sin(T * 2.17);
		const double Bas = 0.35 * FMath::Sin(T * 0.83 + 2.1);
		const double Surunme = 0.6 * FMath::Sin(T * 0.31);
		Parca->SetRelativeLocationAndRotation(Yuzen.Yer + FVector(0, 0, Inis * Yuzen.Salinim),
			FRotator(Bas * Yuzen.Yatis, Yuzen.Yon + Surunme * Yuzen.Yatis, Yalpa * Yuzen.Yatis));
	}
}
