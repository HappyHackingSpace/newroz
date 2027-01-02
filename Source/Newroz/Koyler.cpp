#include "Koyler.h"

#include "Components/BoxComponent.h"
#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "HalkKarakteri.h"
#include "HalkUretici.h"
#include "PlanData.h"

DEFINE_LOG_CATEGORY_STATIC(LogKoyler, Log, All);

namespace KoyKurulum
{
	/** Köylüler Kawa bu kadar yaklaşınca gelir, bu kadar uzaklaşınca gider (metre). */
	constexpr double Gelis = 130.0;
	constexpr double Gidis = 210.0;
	/** Ufak tefek bundan ötede çizilmez (metre). */
	constexpr double EsyaUzagi = 260.0;
	constexpr double DuvarParcasi = 2.0;

	/** Evin damında duran loğ taşı: modelin kendi ekseninde yeri, metre. */
	struct FLog { const TCHAR* Ev; FVector Yer; };
	const FLog Loglar[] = { { TEXT("KoyEvTek"), FVector(1.9, -0.9, 3.06) }, { TEXT("KoyEvBazalt"), FVector(-0.9, -1.6, 3.21) }, { TEXT("KoyEvIki"), FVector(-3.2, -0.6, 2.91) } };

	FVector2D Nokta(const TSharedPtr<FJsonValue>& Deger)
	{
		const TArray<TSharedPtr<FJsonValue>>* Cift = nullptr;
		return Deger->TryGetArray(Cift) && Cift->Num() == 2 ? FVector2D((*Cift)[0]->AsNumber(), (*Cift)[1]->AsNumber()) : FVector2D::ZeroVector;
	}

	TArray<FVector2D> Hat(const TArray<TSharedPtr<FJsonValue>>& Degerler)
	{
		TArray<FVector2D> Liste;
		for (const TSharedPtr<FJsonValue>& Deger : Degerler) Liste.Add(Nokta(Deger));
		return Liste;
	}

	TArray<FKoyPlani::FYer> Yerler(const FJsonObject& Kayit, const TCHAR* Alan)
	{
		TArray<FKoyPlani::FYer> Liste;
		for (const TSharedPtr<FJsonValue>& Deger : Kayit.GetArrayField(Alan))
		{
			const TSharedPtr<FJsonObject> O = Deger->AsObject();
			Liste.Add({ O->GetStringField(TEXT("model")), FVector2D(O->GetNumberField(TEXT("x")), O->GetNumberField(TEXT("z"))), O->GetNumberField(TEXT("yon")) });
		}
		return Liste;
	}
}

bool FKoyPlani::Oku()
{
	using namespace KoyKurulum;
	Yerlesimler.Reset();
	Suruler.Reset();
	const TSharedPtr<FJsonObject> Kok = PlanData::Read(TEXT("koyler.json"));
	if (!Kok) return false;
	for (const TCHAR* Alan : { TEXT("koyler"), TEXT("obalar") })
	{
		for (const TSharedPtr<FJsonValue>& Deger : Kok->GetArrayField(Alan))
		{
			const TSharedPtr<FJsonObject> O = Deger->AsObject();
			FYerlesim& Y = Yerlesimler.AddDefaulted_GetRef();
			Y.Ad = O->GetStringField(TEXT("ad"));
			Y.Merkez = Hat({ O->TryGetField(TEXT("merkez")) })[0];
			Y.Yaricap = O->GetNumberField(TEXT("yaricap"));
			Y.Halk = O->GetIntegerField(TEXT("halk"));
			Y.Yol = Hat(O->GetArrayField(TEXT("yol")));
			Y.Evler = Yerler(*O, TEXT("evler"));
			Y.Esyalar = Yerler(*O, TEXT("esyalar"));
			for (const TSharedPtr<FJsonValue>& Duvar : O->GetArrayField(TEXT("duvarlar"))) Y.Duvarlar.Add(Hat(Duvar->AsArray()));
			for (const TSharedPtr<FJsonValue>& Agac : O->GetArrayField(TEXT("agaclar")))
			{
				const TSharedPtr<FJsonObject> A = Agac->AsObject();
				Y.Agaclar.Add({ A->GetStringField(TEXT("tur")), FVector2D(A->GetNumberField(TEXT("x")), A->GetNumberField(TEXT("z"))), A->GetNumberField(TEXT("boy")) });
			}
			Y.bOba = FCString::Strcmp(Alan, TEXT("obalar")) == 0;
		}
	}
	for (const TSharedPtr<FJsonValue>& Deger : Kok->GetArrayField(TEXT("suruler")))
	{
		const TSharedPtr<FJsonObject> O = Deger->AsObject();
		FSuru& S = Suruler.AddDefaulted_GetRef();
		S.Ne = O->GetStringField(TEXT("ne"));
		S.Koyun = O->GetIntegerField(TEXT("koyun"));
		S.Koc = O->GetIntegerField(TEXT("koc"));
		S.Kuzu = O->GetIntegerField(TEXT("kuzu"));
		S.Keci = O->GetIntegerField(TEXT("keci"));
		S.Yaricap = O->GetNumberField(TEXT("yaricap"));
		S.Duraklar = Hat(O->GetArrayField(TEXT("duraklar")));
	}
	return !Yerlesimler.IsEmpty();
}

double FKoyPlani::Kaplar(const FString& Model)
{
	return Model == TEXT("KoyEvBazalt") ? 6.4 : Model == TEXT("KoyEvIki") ? 6.2 : Model == TEXT("KoyEvTek") ? 5.3 : Model == TEXT("KoyAhir") ? 5.0 : Model == TEXT("KilCadir") ? 5.2 : 1.2;
}

bool UKoyler::DoesSupportWorldType(const EWorldType::Type Tur) const
{
	return Tur == EWorldType::Game || Tur == EWorldType::PIE;
}

void UKoyler::OnWorldBeginPlay(UWorld& Dunya)
{
	Super::OnWorldBeginPlay(Dunya);
	const double Basla = FPlatformTime::Seconds();
	const TSharedPtr<FJsonObject> Plan = PlanData::Read(TEXT("harita.json"));
	FKoyPlani Koy;
	if (!Plan || !Koy.Oku() || !Arazi.Yukle(*Plan))
	{
		UE_LOG(LogKoyler, Warning, TEXT("Veri/koyler.json, harita.json ya da arazi okunamadı; sur dışında köy yok"));
		return;
	}
	FActorSpawnParameters Ayar;
	Ayar.ObjectFlags |= RF_Transient;
	Tutucu = Dunya.SpawnActor<AActor>(Ayar);
	USceneComponent* Kok = NewObject<USceneComponent>(Tutucu);
	Kok->SetMobility(EComponentMobility::Static);
	Tutucu->SetRootComponent(Kok);
	Kok->RegisterComponent();
	int32 Ev = 0;
	for (const FKoyPlani::FYerlesim& Yer : Koy.Yerlesimler)
	{
		Kur(Yer);
		Ev += Yer.Evler.Num();
		Koyler.Add({ Yer.Merkez, Yer.Yaricap, Yer.Halk });
	}
	UE_LOG(LogKoyler, Log, TEXT("Sur dışı kuruldu: %d köy ve oba, %d ev ve çadır, %.0f ms"), Koy.Yerlesimler.Num(), Ev, (FPlatformTime::Seconds() - Basla) * 1000.0);
}

void UKoyler::Kur(const FKoyPlani::FYerlesim& Yer)
{
	using namespace KoyKurulum;
	// Model başına dizilen yerler; her köy kendi bileşenlerini alır ki görünmeyen köy hiç çizilmesin
	TMap<FString, TArray<FTransform>> Dizi;
	const auto Dunyada = [this](const FVector2D& Metre) { return FVector(Metre, Arazi.Yukseklik(Metre)) * 100.0; };
	FRandomStream Sans(GetTypeHash(FIntPoint(FMath::RoundToInt32(Yer.Merkez.X), FMath::RoundToInt32(Yer.Merkez.Y))));

	for (const FKoyPlani::FYer& Ev : Yer.Evler)
	{
		const FTransform T(FRotator(0.0, -FMath::RadiansToDegrees(Ev.Yon), 0.0), Dunyada(Ev.Metre));
		Dizi.FindOrAdd(TEXT("/Game/Modeller/Koy/SM_") + Ev.Model).Add(T);
		if (Ev.Model == TEXT("KilCadir"))
		{
			// Çadırın önü açık, içine girilir; yalnız arka ve yan hasırlar durdurur
			for (const FBox& Duvar : { FBox(FVector(-450, -236, 0), FVector(450, -222, 110)), FBox(FVector(-457, -230, 0), FVector(-443, 230, 170)), FBox(FVector(443, -230, 0), FVector(457, 230, 170)) })
			{
				UBoxComponent* Kutu = NewObject<UBoxComponent>(Tutucu);
				Kutu->SetMobility(EComponentMobility::Static);
				Kutu->InitBoxExtent(Duvar.GetExtent());
				Kutu->SetCollisionProfileName(TEXT("BlockAll"));
				Kutu->SetCanEverAffectNavigation(false);
				Kutu->SetRelativeTransform(FTransform(Duvar.GetCenter()) * T);
				Kutu->SetupAttachment(Tutucu->GetRootComponent());
				Kutu->RegisterComponent();
			}
		}
		for (const FLog& Log : Loglar)
		{
			if (Ev.Model != Log.Ev) continue;
			Dizi.FindOrAdd(TEXT("/Game/Modeller/Yapi/SM_RoofRoller")).Add(FTransform(FRotator(0.0, Sans.FRandRange(-25.f, 25.f), 0.0), Log.Yer * 100.0) * T);
		}
	}
	for (const FKoyPlani::FYer& Esya : Yer.Esyalar)
	{
		// Ufak eşya yerin eğimine yatar
		const FVector N = Arazi.Normal(Esya.Metre);
		const FQuat Egim = FQuat::FindBetweenNormals(FVector::UpVector, N);
		const bool bSehirden = Esya.Model.StartsWith(TEXT("SM_"));
		Dizi.FindOrAdd((bSehirden ? TEXT("/Game/Modeller/Yapi/") : TEXT("/Game/Modeller/Koy/SM_")) + Esya.Model)
			.Add(FTransform(Egim * FRotator(0.0, -FMath::RadiansToDegrees(Esya.Yon), 0.0).Quaternion(), Dunyada(Esya.Metre), FVector(Sans.FRandRange(0.9f, 1.1f))));
	}
	for (const TArray<FVector2D>& Duvar : Yer.Duvarlar)
	{
		for (int32 I = 0; I + 1 < Duvar.Num(); ++I)
		{
			const double Boy = FVector2D::Distance(Duvar[I], Duvar[I + 1]);
			const int32 Parca = FMath::Max(1, FMath::RoundToInt32(Boy / DuvarParcasi));
			for (int32 K = 0; K < Parca; ++K)
			{
				const FVector A = Dunyada(FMath::Lerp(Duvar[I], Duvar[I + 1], double(K) / Parca)), B = Dunyada(FMath::Lerp(Duvar[I], Duvar[I + 1], double(K + 1) / Parca));
				// Aynı parça yan yana tekrar etmesin: ters çevrilir, boyu ve yeri biraz oynar
				const bool bTers = Sans.FRand() < 0.5f;
				const FRotator Yon = (bTers ? A - B : B - A).Rotation();
				Dizi.FindOrAdd(TEXT("/Game/Modeller/Koy/SM_KoyKuruDuvar")).Add(FTransform(Yon, (A + B) * 0.5 - FVector(0, 0, Sans.FRandRange(0.f, 12.f)),
					FVector(Boy / Parca / DuvarParcasi, Sans.FRandRange(0.95f, 1.12f), Sans.FRandRange(0.9f, 1.08f))));
			}
		}
	}

	const bool bTelefon = GetWorld()->GetFeatureLevel() <= ERHIFeatureLevel::ES3_1;
	for (const TPair<FString, TArray<FTransform>>& Cift : Dizi)
	{
		UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, *(Cift.Key + TEXT(".") + FPaths::GetBaseFilename(Cift.Key)));
		if (!Mesh)
		{
			UE_LOG(LogKoyler, Warning, TEXT("%s modeli yok"), *Cift.Key);
			continue;
		}
		const bool bBuyuk = Mesh->GetBounds().SphereRadius > 350.0;
		UHierarchicalInstancedStaticMeshComponent* Parca = NewObject<UHierarchicalInstancedStaticMeshComponent>(Tutucu);
		Parca->SetStaticMesh(Mesh);
		Parca->SetMobility(EComponentMobility::Static);
		Parca->SetCollisionProfileName(Cift.Key.EndsWith(TEXT("KilCadir")) || Cift.Key.EndsWith(TEXT("KoyYayik")) ? TEXT("NoCollision") : TEXT("BlockAll"));
		Parca->SetCanEverAffectNavigation(false);
		Parca->SetCastShadow(bBuyuk || !bTelefon);
		if (!bBuyuk && !Cift.Key.EndsWith(TEXT("KoyKuruDuvar"))) Parca->SetCullDistances(FMath::RoundToInt32(EsyaUzagi * 80.0), FMath::RoundToInt32(EsyaUzagi * 100.0));
		Parca->SetupAttachment(Tutucu->GetRootComponent());
		Parca->RegisterComponent();
		Parca->AddInstances(Cift.Value, false, true);
	}
}

void UKoyler::Halk(FKoy& Koy, bool bGelsin)
{
	Koy.bGeldi = bGelsin;
	if (!bGelsin)
	{
		for (const TWeakObjectPtr<AActor>& Kisi : Koy.Kisiler)
		{
			if (Kisi.IsValid()) Kisi->Destroy();
		}
		Koy.Kisiler.Reset();
		return;
	}
	TSet<AActor*> Onceki;
	for (TActorIterator<AHalkKarakteri> It(GetWorld()); It; ++It) Onceki.Add(*It);
	const FTransform Yer(FVector(Koy.Merkez, Arazi.Yukseklik(Koy.Merkez)) * 100.0);
	AHalkUretici* Uretici = GetWorld()->SpawnActorDeferred<AHalkUretici>(AHalkUretici::StaticClass(), Yer);
	if (!Uretici) return;
	Uretici->Sayi = Koy.Halk;
	Uretici->Yaricap = float(Koy.Yaricap * 0.6 * 100.0);
	Uretici->FinishSpawning(Yer);
	Koy.Kisiler.Add(Uretici);
	for (TActorIterator<AHalkKarakteri> It(GetWorld()); It; ++It)
	{
		if (!Onceki.Contains(*It)) Koy.Kisiler.Add(*It);
	}
}

void UKoyler::Tick(float Gecen)
{
	Super::Tick(Gecen);
	Bakis -= Gecen;
	if (Bakis > 0.f || Koyler.IsEmpty()) return;
	Bakis = 1.f;
	const APlayerController* Oyuncu = GetWorld()->GetFirstPlayerController();
	const APawn* Kawa = Oyuncu ? Oyuncu->GetPawn() : nullptr;
	if (!Kawa) return;
	const FVector2D Yer = FVector2D(Kawa->GetActorLocation()) / 100.0;
	for (FKoy& Koy : Koyler)
	{
		const double Uzak = FVector2D::Distance(Yer, Koy.Merkez) - Koy.Yaricap;
		if (!Koy.bGeldi && Uzak < KoyKurulum::Gelis) Halk(Koy, true);
		else if (Koy.bGeldi && Uzak > KoyKurulum::Gidis) Halk(Koy, false);
	}
}
