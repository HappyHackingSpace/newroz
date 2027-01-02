#include "SonSavas.h"

#include "BosYer.h"
#include "Camera/PlayerCameraManager.h"
#include "Combat.h"
#include "Components/CapsuleComponent.h"
#include "Components/LightComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/PostProcessComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/DirectionalLight.h"
#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "Engine/PostProcessVolume.h"
#include "FotografModu.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "GorevYoneticisi.h"
#include "GunDongusu.h"
#include "Halay.h"
#include "KawaCharacter.h"
#include "Kismet/GameplayStatics.h"
#include "NewrozAyarlar.h"
#include "NewrozHUD.h"
#include "PlanData.h"
#include "SahneParca.h"
#include "Sound/SoundBase.h"
#include "Styling/CoreStyle.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SDPIScaler.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

DEFINE_LOG_CATEGORY_STATIC(LogSonSavas, Log, All);

namespace SonSavasIci
{
	const FName Etiket(TEXT("SonSavas"));
	const FLinearColor Altin(1.f, 0.78f, 0.35f);
	const FLinearColor Ates(1.f, 0.42f, 0.1f);
	// Kıyafetlerin çarpanı; sonuncusu kayıp arkadaşın sarı ceketi
	const FLinearColor Ceketler[] = { {0.35f, 1.3f, 0.5f}, {0.4f, 0.75f, 1.9f}, {1.4f, 0.45f, 1.5f}, {1.9f, 0.6f, 0.25f}, {1.7f, 1.7f, 1.6f}, {2.1f, 1.5f, 0.12f} };
	// Tapınak şehrin çok üstüne kurulur: aşağıda yükseklik sisi koyulaşıyor. Kapalı oda olduğu için fark edilmez
	constexpr double TapinakYuksekligi = 40000.0;
	constexpr double TapinakSiniri = 20000.0;
	constexpr float Kararma = 0.45f;
	constexpr float KutsamaBoyu = 4.5f;
	constexpr float SafakBoyu = 14.f;
	constexpr float JenerigeKadar = 6.f;

	const TCHAR* const Kup = TEXT("/Engine/BasicShapes/Cube.Cube");
	const TCHAR* const Silindir = TEXT("/Engine/BasicShapes/Cylinder.Cylinder");
	const TCHAR* const Kure = TEXT("/Engine/BasicShapes/Sphere.Sphere");
	const TCHAR* const Koni = TEXT("/Engine/BasicShapes/Cone.Cone");
	const TCHAR* const Boya = TEXT("/Game/Efektler/Ates/M_Odun.M_Odun");
	const TCHAR* const Kor = TEXT("/Game/Efektler/Ates/M_Kivilcim.M_Kivilcim");
	const TCHAR* const Bazalt = TEXT("/Game/Malzemeler/MI_Basalt.MI_Basalt");
	const TCHAR* const KoyuBazalt = TEXT("/Game/Malzemeler/MI_DarkBasalt.MI_DarkBasalt");

	template <typename T>
	T* Bul(const TCHAR* Yol)
	{
		return ConstructorHelpers::FObjectFinder<T>(Yol).Object;
	}

	UPointLightComponent* IsikKoy(AActor& Sahip, const FVector& Yer, float Siddet, float Yaricap, const FLinearColor& Renk)
	{
		UPointLightComponent* I = NewObject<UPointLightComponent>(&Sahip);
		I->SetupAttachment(Sahip.GetRootComponent());
		I->SetRelativeLocation(Yer);
		I->SetMobility(EComponentMobility::Movable);
		I->SetIntensity(Siddet);
		I->SetAttenuationRadius(Yaricap);
		I->SetLightColor(Renk);
		I->SetCastShadows(false);
		I->RegisterComponent();
		return I;
	}

	/** Bazı setlerde kemik adlarının sonunda ek var, baştan eşleyerek bulunur. */
	FName Kemik(const USkeletalMeshComponent& Govde, const TCHAR* Ad)
	{
		for (int32 i = 0; i < Govde.GetNumBones(); ++i)
		{
			const FString K = Govde.GetBoneName(i).ToString();
			if (K == Ad || K.StartsWith(FString(Ad) + TEXT("_"))) return Govde.GetBoneName(i);
		}
		return NAME_None;
	}

	FTransform Yer(const FVector& Konum, const FVector& Boy, const FRotator& Aci = FRotator::ZeroRotator)
	{
		return FTransform(Aci, Konum, Boy / 100.0);
	}
}

// --- Çekiç

ACekic::ACekic()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Kok"));
	using namespace SonSavasIci;
	this->Kup = Bul<UStaticMesh>(SonSavasIci::Kup);
	this->Silindir = Bul<UStaticMesh>(SonSavasIci::Silindir);
	this->Kure = Bul<UStaticMesh>(SonSavasIci::Kure);
	this->Boya = Bul<UMaterialInterface>(SonSavasIci::Boya);
	this->Kor = Bul<UMaterialInterface>(SonSavasIci::Kor);
}

void ACekic::BeginPlay()
{
	Super::BeginPlay();
	using namespace SahneParca;
	using SonSavasIci::Yer;
	// Sap yukarı uzanır, baş ucunda
	Parca(*this, RootComponent, Silindir, Boyali(this, Boya, FLinearColor(0.16f, 0.07f, 0.03f)), Yer(FVector(0, 0, 18), FVector(4, 4, 56)), false);
	Parca(*this, RootComponent, Kup, Boyali(this, Boya, FLinearColor(0.09f, 0.09f, 0.1f)), Yer(FVector(0, 0, 47), FVector(24, 11, 11)), false);
	KorBas = Parca(*this, RootComponent, Kup, Kor, Yer(FVector(0, 0, 47), FVector(24.6, 11.6, 7)), false);
	KorBas->SetVisibility(false);
	for (int32 i = 0; i < USonSavas::SozSayisi + 1; ++i)
	{
		UStaticMeshComponent* K = Parca(*this, RootComponent, Kure, Kor, Yer(FVector::ZeroVector, FVector(3.2)), false);
		K->SetCastShadow(false);
		K->SetVisibility(false);
		Kivilcimlar.Add(K);
	}
	Isik = SonSavasIci::IsikKoy(*this, FVector(0, 0, 55), 0.f, 300.f, SonSavasIci::Ates);
}

void ACekic::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Saat += DeltaSeconds;
	// Kawa gizlenince (sinematik gibi) elinde asılı kalmasın
	if (const AActor* Tutan = GetAttachParentActor()) SetActorHiddenInGame(Tutan->IsHidden());
	for (int32 i = 0; i < Kivilcimlar.Num(); ++i)
	{
		const bool bVar = i < Kivilcim;
		Kivilcimlar[i]->SetVisibility(bVar);
		if (!bVar) continue;
		const float Aci = Saat * 2.2f + i * UE_TWO_PI / FMath::Max(1, Kivilcim);
		Kivilcimlar[i]->SetRelativeLocation(FVector(FMath::Cos(Aci) * 19.f, FMath::Sin(Aci) * 19.f, 47.f + FMath::Sin(Saat * 3.f + i) * 5.f));
	}
	KorBas->SetVisibility(Parlaklik > 0.35f);
	const float Titreme = 1.f + 0.15f * FMath::Sin(Saat * 11.f) * FMath::Sin(Saat * 4.3f);
	Isik->SetIntensity((Kivilcim * 14.f + Parlaklik * 1400.f) * Titreme);
	Isik->SetAttenuationRadius(300.f + Parlaklik * 1100.f);
}

// --- Arkadaşlar

FText ASozArkadasi::EtkilesimYazisi() const
{
	return FText::FromString(TEXT("Arkadaşınla konuş"));
}

void ASozArkadasi::Etkiles(AKawaCharacter* Kawa)
{
	if (Kawa) Kawa->Soyle(FText::FromString(TEXT("Arkadaşın")), FText::FromString(Soz), 5.f);
}

// --- Etkileşimli yerler

ASavasNoktasi::ASavasNoktasi()
{
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Kok"));
	using namespace SonSavasIci;
	this->Kup = Bul<UStaticMesh>(SonSavasIci::Kup);
	this->Silindir = Bul<UStaticMesh>(SonSavasIci::Silindir);
	this->Kure = Bul<UStaticMesh>(SonSavasIci::Kure);
	this->Tas = Bul<UMaterialInterface>(SonSavasIci::Bazalt);
	this->Kor = Bul<UMaterialInterface>(SonSavasIci::Kor);
	this->Boya = Bul<UMaterialInterface>(SonSavasIci::Boya);
}

void ASavasNoktasi::BeginPlay()
{
	Super::BeginPlay();
	using namespace SahneParca;
	using SonSavasIci::Yer;
	const auto Koy = [this](UStaticMesh* Sekil, UMaterialInterface* M, const FTransform& T, bool bKati) { return Parca(*this, RootComponent, Sekil, M, T, bKati); };
	switch (Tur)
	{
	case ESavasNoktasi::TasKapi:
	case ESavasNoktasi::DonusKapisi:
	{
		// İki dikme, bir kapak taşı; içi ışıklı
		for (const double Y : { -115.0, 115.0 })
		{
			Koy(Kup, Tas, Yer(FVector(0, Y, 150), FVector(70, 60, 300)), true);
			Koy(Kup, Tas, Yer(FVector(0, Y, 14), FVector(96, 84, 28)), true);
		}
		Koy(Kup, Tas, Yer(FVector(0, 0, 325), FVector(84, 330, 56)), true);
		for (int32 i = 0; i < 7; ++i)
		{
			const double A = FMath::DegreesToRadians(180.0 * i / 6);
			const FVector Nokta(45, FMath::Cos(A) * 78, 210 + FMath::Sin(A) * 70);
			Koy(Kure, Kor, Yer(Nokta, FVector(7)), false)->SetCastShadow(false);
			Koy(Kure, Kor, Yer(Nokta * FVector(-1, 1, 1), FVector(7)), false)->SetCastShadow(false);
		}
		SonSavasIci::IsikKoy(*this, FVector(0, 0, 170), 420.f, 700.f, FLinearColor(1.f, 0.65f, 0.3f));
		break;
	}
	case ESavasNoktasi::Sunak:
		Koy(Kup, Tas, Yer(FVector(0, 0, 12), FVector(150, 220, 24)), true);
		Koy(Kup, Tas, Yer(FVector(0, 0, 58), FVector(80, 140, 76)), true);
		Koy(Kup, Tas, Yer(FVector(0, 0, 100), FVector(100, 164, 14)), true);
		SonSavasIci::IsikKoy(*this, FVector(0, 0, 230), 500.f, 480.f, SonSavasIci::Altin);
		break;
	case ESavasNoktasi::Kafes:
	{
		UMaterialInstanceDynamic* Demir = Boyali(this, Boya, FLinearColor(0.05f, 0.05f, 0.055f));
		for (int32 i = 0; i < 12; ++i)
		{
			const FVector P = FRotator(0, i * 30, 0).Vector() * 95.0;
			Koy(Silindir, Demir, Yer(P + FVector(0, 0, 125), FVector(6, 6, 250)), true);
		}
		Koy(Silindir, Demir, Yer(FVector(0, 0, 252), FVector(206, 206, 10)), true);
		SonSavasIci::IsikKoy(*this, FVector(0, 0, 215), 900.f, 400.f, FLinearColor(1.f, 0.85f, 0.5f));
		break;
	}
	}
}

FText ASavasNoktasi::EtkilesimYazisi() const
{
	switch (Tur)
	{
	case ESavasNoktasi::TasKapi: return FText::FromString(TEXT("Taş kapıdan geç"));
	case ESavasNoktasi::DonusKapisi: return FText::FromString(TEXT("Amed’e dön"));
	case ESavasNoktasi::Sunak: return FText::FromString(TEXT("Çekici sunağa koy"));
	default: return FText::FromString(TEXT("Arkadaşını kurtar"));
	}
}

void ASavasNoktasi::Etkiles(AKawaCharacter* Kawa)
{
	if (USonSavas* S = GetWorld()->GetSubsystem<USonSavas>()) S->Dokun(Tur);
}

bool ASavasNoktasi::EtkilesimeAcik() const
{
	const USonSavas* S = GetWorld()->GetSubsystem<USonSavas>();
	if (!S) return false;
	if (Tur == ESavasNoktasi::Sunak) return !S->Kutsandi();
	if (Tur == ESavasNoktasi::Kafes) return S->KafesAcilir();
	return true;
}

// --- Tapınak

ATapinak::ATapinak()
{
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Kok"));
	using namespace SonSavasIci;
	this->Kup = Bul<UStaticMesh>(SonSavasIci::Kup);
	this->Silindir = Bul<UStaticMesh>(SonSavasIci::Silindir);
	this->Kure = Bul<UStaticMesh>(SonSavasIci::Kure);
	this->Tas = Bul<UMaterialInterface>(SonSavasIci::Bazalt);
	this->KoyuTas = Bul<UMaterialInterface>(SonSavasIci::KoyuBazalt);
	this->Kor = Bul<UMaterialInterface>(SonSavasIci::Kor);
	this->Boya = Bul<UMaterialInterface>(SonSavasIci::Boya);
}

void ATapinak::BeginPlay()
{
	Super::BeginPlay();
	using namespace SahneParca;
	using SonSavasIci::Yer;
	const auto Koy = [this](UStaticMesh* Sekil, UMaterialInterface* M, const FTransform& T, bool bKati) { return Parca(*this, RootComponent, Sekil, M, T, bKati); };
	// Kamera duvarın dışına çıkmasın
	const auto Duvar = [&Koy, this](UMaterialInterface* M, const FVector& P, const FVector& Boy)
	{
		Koy(Kup, M, Yer(P, Boy), true)->SetCollisionResponseToChannel(ECC_Camera, ECR_Block);
	};
	const double U = Uzunluk, G = Genislik, H = Yukseklik;
	Duvar(Tas, FVector(0, 0, -30), FVector(U + 200, G + 200, 60));
	Duvar(KoyuTas, FVector(0, 0, H + 50), FVector(U + 200, G + 200, 100));
	Duvar(KoyuTas, FVector(0, -G / 2 - 50, H / 2), FVector(U + 200, 100, H + 100));
	Duvar(KoyuTas, FVector(0, G / 2 + 50, H / 2), FVector(U + 200, 100, H + 100));
	Duvar(KoyuTas, FVector(-U / 2 - 50, 0, H / 2), FVector(100, G + 200, H + 100));
	Duvar(KoyuTas, FVector(U / 2 + 50, 0, H / 2), FVector(100, G + 200, H + 100));

	UMaterialInstanceDynamic* Bakir = Boyali(this, Boya, FLinearColor(0.35f, 0.16f, 0.06f));
	for (const double Y : { -G / 2 + 95, G / 2 - 95 })
	{
		// Yanlarda taş sıralar, aralarında sütunlar
		Koy(Kup, Tas, Yer(FVector(-60, Y + (Y > 0 ? 40 : -40), 22), FVector(U * 0.7, 90, 44)), true);
		for (int32 i = 0; i < 4; ++i)
		{
			const double X = -U / 2 + 190 + i * 270;
			Koy(Silindir, Tas, Yer(FVector(X, Y, H / 2), FVector(46, 46, H)), true);
			Koy(Kup, Tas, Yer(FVector(X, Y, H - 20), FVector(74, 74, 40)), false);
			Koy(Kup, Tas, Yer(FVector(X, Y, 16), FVector(70, 70, 32)), false);
		}
		for (const double X : { -U / 2 + 325, U / 2 - 210 })
		{
			Koy(Silindir, Bakir, Yer(FVector(X, Y, 62), FVector(16, 16, 124)), true);
			Koy(Silindir, Bakir, Yer(FVector(X, Y, 126), FVector(46, 46, 12)), false);
			Koy(Kure, Kor, Yer(FVector(X, Y, 134), FVector(24, 24, 14)), false)->SetCastShadow(false);
			SonSavasIci::IsikKoy(*this, FVector(X, Y * 0.92, 190), 700.f, 750.f, FLinearColor(1.f, 0.55f, 0.22f));
		}
	}
	// Taş koyu olunca göz fazla açılıyor, açık renkli kıyafetler patlamasın
	UPostProcessComponent* Poz = NewObject<UPostProcessComponent>(this);
	Poz->SetupAttachment(RootComponent);
	Poz->bUnbound = true;
	Poz->Priority = 6.f;
	Poz->Settings.bOverride_AutoExposureBias = true;
	Poz->Settings.AutoExposureBias = -1.6f;
	Poz->RegisterComponent();

	// Doğu duvarında ışınlı güneş
	const FVector Gunes(U / 2 - 4, 0, 265);
	Koy(Silindir, Bakir, Yer(Gunes, FVector(96, 96, 10), FRotator(90, 0, 0)), false);
	for (int32 i = 0; i < 12; ++i)
	{
		const double A = i * 30.0;
		const FVector Yon(0, FMath::Sin(FMath::DegreesToRadians(A)), FMath::Cos(FMath::DegreesToRadians(A)));
		Koy(Kup, Kor, Yer(Gunes + Yon * (i % 2 ? 72.0 : 80.0), FVector(3, 5, i % 2 ? 26 : 42), FRotator(0, 0, -A)), false)->SetCastShadow(false);
	}
}

// --- Dehak

ADehak::ADehak()
{
	using namespace SonSavasIci;
	this->Kure = Bul<UStaticMesh>(SonSavasIci::Kure);
	this->Koni = Bul<UStaticMesh>(SonSavasIci::Koni);
	this->Boya = Bul<UMaterialInterface>(SonSavasIci::Boya);
	this->Kor = Bul<UMaterialInterface>(SonSavasIci::Kor);
	SetActorScale3D(FVector(1.5));
	MaxLife = TamCan;
	Life = TamCan;
}

void ADehak::BeginPlay()
{
	Super::BeginPlay();
	using namespace SahneParca;
	TArray<USkeletalMeshComponent*> Giysiler;
	GetComponents(Giysiler);
	for (USkeletalMeshComponent* G : Giysiler)
	{
		for (int32 i = 0; i < G->GetNumMaterials(); ++i)
		{
			const UMaterialInterface* M = G->GetMaterial(i);
			if (!M || !M->GetName().Contains(TEXT("Ranger"))) continue;
			if (UMaterialInstanceDynamic* D = G->CreateDynamicMaterialInstance(i)) D->SetVectorParameterValue(TEXT("BaseColorFactor"), FLinearColor(0.5f, 0.1f, 0.12f));
		}
	}
	UMaterialInstanceDynamic* Pul = Boyali(this, Boya, FLinearColor(0.03f, 0.09f, 0.03f));
	UMaterialInstanceDynamic* Karin = Boyali(this, Boya, FLinearColor(0.12f, 0.13f, 0.04f));
	for (int32 Yan = 0; Yan < 2; ++Yan)
	{
		for (int32 i = 0; i < Bogum; ++i)
		{
			const bool bBas = i == Bogum - 1;
			const double Kalin = bBas ? 15.0 : 14.0 - i * 0.7;
			UStaticMeshComponent* B = Parca(*this, RootComponent, Kure, i % 2 ? Karin : Pul, FTransform(FRotator::ZeroRotator, FVector::ZeroVector, FVector(bBas ? 0.24 : Kalin / 85.0, Kalin / 100.0, Kalin / 100.0)), false);
			Yilan.Add(B);
		}
		for (int32 i = 0; i < 2; ++i)
		{
			UStaticMeshComponent* G = Parca(*this, RootComponent, Kure, Kor, FTransform(FRotator::ZeroRotator, FVector::ZeroVector, FVector(0.032)), false);
			G->SetCastShadow(false);
			Goz.Add(G);
		}
	}
	Omuzlar[0] = SonSavasIci::Kemik(*GetMesh(), TEXT("upperarm_l"));
	Omuzlar[1] = SonSavasIci::Kemik(*GetMesh(), TEXT("upperarm_r"));
	const FName Bas = SonSavasIci::Kemik(*GetMesh(), TEXT("Head"));
	// Taç: başın çevresinde sivri uçlar
	UMaterialInstanceDynamic* Altin = Boyali(this, Boya, FLinearColor(0.6f, 0.36f, 0.06f));
	for (int32 i = 0; i < 9; ++i)
	{
		UStaticMeshComponent* T = Parca(*this, GetMesh(), Koni, Altin, FTransform::Identity, false, Bas);
		const FVector Tepe = GetMesh()->GetSocketLocation(Bas);
		const FVector Yan = FRotator(0, i * 40, 0).Vector();
		T->SetWorldLocationAndRotation(Tepe + FVector(0, 0, 33) + Yan * 17.0, FRotator::ZeroRotator);
		T->SetWorldScale3D(FVector(0.07, 0.07, i % 2 ? 0.16 : 0.24));
	}
}

void ADehak::YilanlariOynat(float DeltaSeconds)
{
	Saat += DeltaSeconds;
	const float Boy = GetActorScale3D().X;
	const FVector On = GetActorForwardVector();
	const FVector Sag = GetActorRightVector();
	const float Geri = Gerilme > 0.f ? 1.f : 0.f;
	const float Ileri = Atilma > 0.f ? FMath::Sin(Atilma / 0.35f * UE_PI) : 0.f;
	for (int32 Yan = 0; Yan < 2; ++Yan)
	{
		const float Isaret = Yan ? 1.f : -1.f;
		const FVector Omuz = GetMesh()->GetSocketLocation(Omuzlar[Yan]) - Sag * Isaret * 6.f * Boy;
		FVector Onceki = Omuz;
		for (int32 i = 0; i < Bogum; ++i)
		{
			const float U = float(i) / (Bogum - 1);
			const float Dalga = FMath::Sin(Saat * (bKalkan ? 4.5f : 2.4f) - i * 0.75f + Yan * 1.7f) * 9.f * U;
			FVector P = Omuz;
			P += FVector(0, 0, (FMath::Sin(U * 2.1f) * 58.f + Geri * U * 22.f - Ileri * U * 30.f) * Boy);
			P += Sag * (Isaret * FMath::Sin(U * UE_PI) * 13.f + Dalga) * Boy;
			P += On * (U * U * 26.f - Geri * U * 20.f + Ileri * U * 150.f) * Boy;
			UStaticMeshComponent* B = Yilan[Yan * Bogum + i];
			B->SetWorldLocation(P);
			if (i > 0) B->SetWorldRotation(i == Bogum - 1 ? On.Rotation() : (P - Onceki).Rotation());
			Onceki = P;
		}
		for (int32 i = 0; i < 2; ++i) Goz[Yan * 2 + i]->SetWorldLocation(Onceki + (On * 9.f + Sag * (i ? 4.f : -4.f) + FVector(0, 0, 4)) * Boy);
	}
}

void ADehak::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Pips->SetVisibility(false);
	YilanlariOynat(DeltaSeconds);
	Atilma = FMath::Max(0.f, Atilma - DeltaSeconds);

	const AKawaCharacter* Kawa = Cast<AKawaCharacter>(UGameplayStatics::GetPlayerPawn(this, 0));
	const UDewPatrols* Devriye = GetWorld()->GetSubsystem<UDewPatrols>();
	if (!Kawa || State != EDewMind::Chase || (Devriye && Devriye->Busy()))
	{
		Gerilme = 0.f;
		return;
	}
	const FVector Fark = Kawa->GetActorLocation() - GetActorLocation();
	if (Gerilme > 0.f)
	{
		// Gerildikleri görülür, yuvarlanan ya da geri çekilen kurtulur
		if ((Gerilme -= DeltaSeconds) <= 0.f)
		{
			Atilma = 0.35f;
			UCombat* Dovus = GetWorld()->GetSubsystem<UCombat>();
			if (Dovus && Fark.Size2D() < YilanErimi && FMath::Abs(Fark.Z) < 170.0 && FVector::DotProduct(GetActorForwardVector(), Fark.GetSafeNormal2D()) > 0.35f)
			{
				Dovus->Hurt(YilanHasari, *this);
			}
		}
		return;
	}
	YilanBekle -= DeltaSeconds;
	if (YilanBekle <= 0.f && !Mesgul() && Fark.Size2D() > 170.0 && Fark.Size2D() < YilanErimi)
	{
		Gerilme = 0.75f;
		YilanBekle = 6.f;
	}
}

void ADehak::Hurt(float Damage, const AActor& From, bool bHeavy)
{
	if (!Alive()) return;
	LastSeen = From.GetActorLocation();
	Unseen = 0.f;
	Doubt = 1.f;
	if (State != EDewMind::Chase) Become(EDewMind::Chase);
	if (bSonDarbe)
	{
		// Son darbe Kawa'nın; yoldaşın vuruşu bitirmez
		if (!From.IsA<AKawaCharacter>()) return;
		for (UStaticMeshComponent* B : Yilan) B->SetVisibility(false);
		for (UStaticMeshComponent* G : Goz) G->SetVisibility(false);
		Super::Hurt(Life, From, true);
		return;
	}
	if (bKalkan) return;
	Life = FMath::Max(KalkanCani, Life - Damage);
	bKalkan = Life <= KalkanCani;
	// Dêw'ler gibi savrulmaz, ağır vuruş onu biraz durdurur
	if (bHeavy && LandIn < 0.f)
	{
		TekSeferlik(TEXT("Hit_Chest"), 1.f);
		Rest = FMath::Max(Rest, 1.1f);
	}
}

void ADehak::KalkaniKaldir()
{
	bKalkan = false;
	bSonDarbe = true;
}

void ADehak::Toparlan()
{
	if (!Alive()) return;
	StandDown();
	Gerilme = Atilma = 0.f;
	YilanBekle = 5.f;
	if (bSonDarbe) return;
	bKalkan = false;
	Life = TamCan;
}

// --- Son savaş

bool USonSavas::DoesSupportWorldType(const EWorldType::Type Type) const
{
	return Type == EWorldType::Game || Type == EWorldType::PIE;
}

FString USonSavas::Metin(const TCHAR* Ad) const
{
	const FString* M = Yazilar.Find(Ad);
	return M ? *M : FString();
}

void USonSavas::OnWorldBeginPlay(UWorld& Dunya)
{
	Super::OnWorldBeginPlay(Dunya);
	Cinlama = LoadObject<USoundBase>(nullptr, TEXT("/Game/Sesler/S_Hammer.S_Hammer"));
	if (const TSharedPtr<FJsonObject> Veri = PlanData::Read(TEXT("sonSavas.json")))
	{
		for (const auto& Alan : Veri->Values)
		{
			FString Deger;
			if (Alan.Value->TryGetString(Deger)) Yazilar.Add(FString(Alan.Key), Deger);
		}
		const TArray<TSharedPtr<FJsonValue>>* Liste = nullptr;
		if (Veri->TryGetArrayField(TEXT("sozler"), Liste))
		{
			for (const TSharedPtr<FJsonValue>& S : *Liste)
			{
				Sozler.Add(S->AsObject()->GetStringField(TEXT("soz")));
				Tutulanlar.Add(S->AsObject()->GetStringField(TEXT("tutuldu")));
			}
		}
	}
	UGorevYoneticisi* Gorevler = Dunya.GetGameInstance() ? Dunya.GetGameInstance()->GetSubsystem<UGorevYoneticisi>() : nullptr;
	if (Gorevler)
	{
		GorevKancasi = Gorevler->GorevBitti.AddUObject(this, &USonSavas::GorevBitti);
		BastanKancasi = Gorevler->StartedOver.AddUObject(this, &USonSavas::Bastan);
		// Görevler bitmemişse eski kaydın anlamı yok
		if (Gorevler->HepsiBitti())
		{
			if (const USonSavasKaydi* Kayit = Cast<USonSavasKaydi>(UGameplayStatics::LoadGameFromSlot(KayitAdi, 0)))
			{
				bKutsandi = Kayit->bKutsandi;
				bBitti = Kayit->bBitti;
			}
		}
	}
	for (TActorIterator<ADirectionalLight> It(&Dunya); It; ++It)
	{
		if (It->GetLightComponent()->Mobility == EComponentMobility::Movable)
		{
			Gunes = *It;
			break;
		}
	}
	if (!bBitti)
	{
		Isaret = Dunya.SpawnActor<AActor>();
		Isaret->Tags.Add(SonSavasIci::Etiket);
	}
	if (UGameViewportClient* Ekran = Dunya.GetGameViewport())
	{
		Pencere = PencereKur();
		Ekran->AddViewportWidgetContent(Pencere.ToSharedRef(), 4);
	}
}

void USonSavas::Deinitialize()
{
	UGorevYoneticisi* Gorevler = GetWorld() && GetWorld()->GetGameInstance() ? GetWorld()->GetGameInstance()->GetSubsystem<UGorevYoneticisi>() : nullptr;
	if (Gorevler)
	{
		Gorevler->GorevBitti.Remove(GorevKancasi);
		Gorevler->StartedOver.Remove(BastanKancasi);
	}
	UGameViewportClient* Ekran = GetWorld() ? GetWorld()->GetGameViewport() : nullptr;
	if (Pencere && Ekran) Ekran->RemoveViewportWidgetContent(Pencere.ToSharedRef());
	Pencere.Reset();
	Super::Deinitialize();
}

void USonSavas::Duyur(const FString& Ne, float Sure)
{
	Yazi = FText::FromString(Ne);
	YaziSuresi = Sure;
	UE_LOG(LogSonSavas, Log, TEXT("%s"), *Ne);
}

void USonSavas::Kaydet() const
{
	USonSavasKaydi* Kayit = NewObject<USonSavasKaydi>();
	Kayit->bKutsandi = bKutsandi;
	Kayit->bBitti = bBitti;
	UGameplayStatics::SaveGameToSlot(Kayit, KayitAdi, 0);
}

int32 USonSavas::Kivilcim() const
{
	const UGorevYoneticisi* Gorevler = GetWorld()->GetGameInstance() ? GetWorld()->GetGameInstance()->GetSubsystem<UGorevYoneticisi>() : nullptr;
	return (Gorevler ? FMath::Min(Gorevler->Sira(), SozSayisi) : 0) + (bKurtuldu || bBitti ? 1 : 0);
}

bool USonSavas::Tapinakta() const
{
	const APawn* Kawa = UGameplayStatics::GetPlayerPawn(this, 0);
	return Kawa && Kawa->GetActorLocation().Z > SonSavasIci::TapinakSiniri;
}

ASavasNoktasi* USonSavas::GetNokta(ESavasNoktasi Tur) const
{
	for (const TWeakObjectPtr<ASavasNoktasi>& N : Noktalar)
	{
		if (N.IsValid() && N->Tur == Tur) return N.Get();
	}
	return nullptr;
}

void USonSavas::GorevBitti(const FGorevSatiri& Biten)
{
	const UGorevYoneticisi* Gorevler = GetWorld()->GetGameInstance()->GetSubsystem<UGorevYoneticisi>();
	const int32 No = Gorevler->Sira() - 1;
	if (Tutulanlar.IsValidIndex(No) && No < SozSayisi) Duyur(FString::Printf(TEXT("%s Çekice kıvılcım düştü (%d/6)"), *Tutulanlar[No], No + 1), 7.f);
	else if (Gorevler->HepsiBitti()) Duyur(Metin(TEXT("kapi")), 9.f);
}

void USonSavas::Bastan()
{
	if (Tapinakta() && bKapiYeri)
	{
		if (APawn* Kawa = UGameplayStatics::GetPlayerPawn(this, 0)) Kawa->TeleportTo(KapiYeri + FVector(250, 0, 100), FRotator::ZeroRotator, false, true);
	}
	Temizle();
	bKutsandi = bKurtuldu = bBitti = bSavas = false;
	ZaferSuresi = KutsamaSuresi = -1.f;
	Dalga = 0;
	YaziSuresi = 0.f;
	UGameplayStatics::DeleteGameInSlot(KayitAdi, 0);
	if (!Isaret.IsValid())
	{
		Isaret = GetWorld()->SpawnActor<AActor>();
		Isaret->Tags.Add(SonSavasIci::Etiket);
	}
}

void USonSavas::Temizle()
{
	const auto Kaldir = [](auto& Liste)
	{
		for (auto& A : Liste)
		{
			if (A.IsValid()) A->Destroy();
		}
		Liste.Reset();
	};
	Kaldir(Noktalar);
	Kaldir(Arkadaslar);
	Kaldir(Dewler);
	if (Dehak.IsValid()) Dehak->Destroy();
	if (Esir.IsValid()) Esir->Destroy();
	if (Tapinak.IsValid()) Tapinak->Destroy();
}

namespace SonSavasIci
{
	/** İki yakın nokta arasında yürünür mü; varılan zemin Zemin'e yazılır. */
	bool AdimAt(const UWorld& Dunya, const FVector& Nereden, const FVector& Nereye, double Basamak, const FCollisionQueryParams& Ayar, FVector& Zemin)
	{
		FHitResult Alt;
		if (!Dunya.LineTraceSingleByChannel(Alt, FVector(Nereye.X, Nereye.Y, Nereden.Z + 8000), FVector(Nereye.X, Nereye.Y, Nereden.Z - 1000), ECC_WorldStatic, Ayar)) return false;
		if (FMath::Abs(Alt.ImpactPoint.Z - Nereden.Z) > Basamak) return false;
		Zemin = Alt.ImpactPoint;
		const FVector Govde(0, 0, 115);
		return !Dunya.SweepTestByChannel(Nereden + Govde, Zemin + Govde, FQuat::Identity, ECC_Pawn, FCollisionShape::MakeCapsule(38.f, 62.f), Ayar);
	}

	FCollisionQueryParams KisisizAyar(UWorld& Dunya, const TArray<TWeakObjectPtr<ASavasNoktasi>>& Noktalar)
	{
		FCollisionQueryParams Ayar;
		for (TActorIterator<APawn> It(&Dunya); It; ++It) Ayar.AddIgnoredActor(*It);
		for (const TWeakObjectPtr<ASavasNoktasi>& N : Noktalar)
		{
			if (N.IsValid()) Ayar.AddIgnoredActor(N.Get());
		}
		return Ayar;
	}
}

bool USonSavas::Ulasilir(const FVector& Nereden, const FVector& Nereye) const
{
	FVector Zemin;
	return SonSavasIci::AdimAt(*GetWorld(), Nereden, Nereye, 150.0, SonSavasIci::KisisizAyar(*GetWorld(), Noktalar), Zemin);
}

TArray<FVector> USonSavas::Tara(const FVector& Bas) const
{
	constexpr double Adim = 200.0;
	constexpr int32 Sinir = 35;
	const FCollisionQueryParams Ayar = SonSavasIci::KisisizAyar(*GetWorld(), Noktalar);
	TArray<FVector> Yerler{ Bas };
	TArray<FIntPoint> Kareler{ FIntPoint::ZeroValue };
	TSet<FIntPoint> Bakilan{ FIntPoint::ZeroValue };
	for (int32 i = 0; i < Kareler.Num(); ++i)
	{
		for (const FIntPoint& Yon : { FIntPoint(1, 0), FIntPoint(-1, 0), FIntPoint(0, 1), FIntPoint(0, -1) })
		{
			const FIntPoint Kare = Kareler[i] + Yon;
			if (FMath::Abs(Kare.X) > Sinir || FMath::Abs(Kare.Y) > Sinir || Bakilan.Contains(Kare)) continue;
			FVector Zemin;
			const FVector Nereden = Yerler[i];
			if (!SonSavasIci::AdimAt(*GetWorld(), Nereden, Bas + FVector(Kare.X * Adim, Kare.Y * Adim, 0), 60.0, Ayar, Zemin)) continue;
			Bakilan.Add(Kare);
			Kareler.Add(Kare);
			Yerler.Add(Zemin);
		}
	}
	return Yerler;
}

TOptional<FVector> USonSavas::EnYakin(const FVector& Aranan, float Yaricap, TFunctionRef<bool(const FVector&)> Uygun) const
{
	TArray<FVector> Sirali = Yurunen;
	Sirali.Sort([&Aranan](const FVector& A, const FVector& B) { return FVector::DistSquared2D(A, Aranan) < FVector::DistSquared2D(B, Aranan); });
	for (const FVector& P : Sirali)
	{
		if (!Uygun(P)) continue;
		const TOptional<FVector> Z = BosYer::Zemin(*GetWorld(), P, Yaricap);
		if (Z && FMath::Abs(Z->Z - P.Z) < 60.0) return Z;
	}
	return {};
}

void USonSavas::KapiYeriniBul()
{
	if (bKapiYeri) return;
	bKapiYeri = true;
	const FVector Orta = YerOku(TEXT("suleyman"));
	// Kapalı bir avluya denk gelmesin: çevresinde yürünecek yer olmalı
	const auto Acik = [this](const FVector& P)
	{
		const TOptional<FVector> Z = BosYer::Zemin(*GetWorld(), P, 200.f);
		if (!Z) return false;
		Yurunen = Tara(*Z);
		return Yurunen.Num() > 400;
	};
	for (const float Yaricap : { 320.f, 200.f })
	{
		if (const TOptional<FVector> Z = BosYer::Ara(*GetWorld(), Orta, Yaricap, 6000.0, Acik))
		{
			KapiYeri = *Z;
			return;
		}
	}
	// Şehir çok dolduysa Kawa'nın yanına
	UE_LOG(LogSonSavas, Warning, TEXT("Taş kapıya boş yer yok, Kawa'nın yanına kuruluyor"));
	KapiYeri = UGameplayStatics::GetPlayerPawn(this, 0)->GetActorLocation() - FVector(0, 0, 90) + FVector(400, 0, 0);
	Yurunen = Tara(KapiYeri);
}

void USonSavas::SavasYeriniBul()
{
	KapiYeriniBul();
	if (bSavasYeri) return;
	bSavasYeri = true;
	SavasYeri = KapiYeri;
	// Saray höyüğün üstünde, oraya yürünmüyor: höyüğün dibinde, kapıdan yürünen bir meydan.
	// Kapıdan dönünce Dehak hemen görmesin diye önce uzak olanlara bakılır
	const FVector Orta = YerOku(TEXT("ickale"));
	for (const double Uzak : { 2300.0, 1300.0 })
	{
		for (const float Yaricap : { 650.f, 480.f, 350.f })
		{
			if (const TOptional<FVector> Z = EnYakin(Orta, Yaricap, [this, Uzak](const FVector& P) { return FVector::Dist2D(P, KapiYeri) > Uzak; }))
			{
				SavasYeri = *Z;
				return;
			}
		}
	}
	UE_LOG(LogSonSavas, Warning, TEXT("Dehak'a meydan yok, kapının önünde dövüşülecek"));
}

FVector USonSavas::YerOku(const TCHAR* Ad) const
{
	const TSharedPtr<FJsonObject> Hikaye = PlanData::Read(TEXT("hikaye.json"));
	const TArray<TSharedPtr<FJsonValue>>* Yerler = nullptr;
	if (Hikaye && Hikaye->TryGetArrayField(TEXT("yerler"), Yerler))
	{
		for (const TSharedPtr<FJsonValue>& Y : *Yerler)
		{
			if (Y->AsObject()->GetStringField(TEXT("id")) == Ad) return PlanData::Point(*Y->AsObject()->GetObjectField(TEXT("pos")), 0.0);
		}
	}
	UE_LOG(LogSonSavas, Warning, TEXT("hikaye.json'da %s yok"), Ad);
	return FVector::ZeroVector;
}

ASavasNoktasi* USonSavas::NoktaKoy(ESavasNoktasi Tur, const FVector& Yer, float Yon)
{
	const FTransform T(FRotator(0, Yon, 0), Yer);
	ASavasNoktasi* N = GetWorld()->SpawnActorDeferred<ASavasNoktasi>(ASavasNoktasi::StaticClass(), T, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (!N) return nullptr;
	N->Tur = Tur;
	N->FinishSpawning(T);
	Noktalar.Add(N);
	return N;
}

ASozArkadasi* USonSavas::ArkadasKoy(const FVector& Zemin, const FVector& Bak, int32 No, const FString& Soz)
{
	const FTransform T(FRotator(0, (Bak - Zemin).Rotation().Yaw, 0), Zemin + FVector(0, 0, 95));
	ASozArkadasi* A = GetWorld()->SpawnActorDeferred<ASozArkadasi>(ASozArkadasi::StaticClass(), T, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (!A) return nullptr;
	A->bKadin = No % 2 == 1;
	A->Kit = A->bKadin ? TEXT("/Game/Karakterler/HalkKadin/halk_kadin") : TEXT("/Game/Karakterler/HalkErkek/halk_erkek");
	A->bSohbetci = true;
	A->Renk = SonSavasIci::Ceketler[No];
	A->Soz = Soz;
	A->FinishSpawning(T);
	return A;
}

bool USonSavas::ArkadasUzak(const FVector& P) const
{
	return !Arkadaslar.ContainsByPredicate([&P](const TWeakObjectPtr<ASozArkadasi>& A) { return A.IsValid() && FVector::Dist2D(P, A->GetActorLocation()) < 150.0; });
}

void USonSavas::KapiyiKur()
{
	KapiYeriniBul();
	NoktaKoy(ESavasNoktasi::TasKapi, KapiYeri, 0.f);
	Siradaki = 0;
	UE_LOG(LogSonSavas, Log, TEXT("Taş kapı açıldı: %s"), *KapiYeri.ToCompactString());
}

void USonSavas::ArkadasGetir()
{
	const int32 i = Siradaki++;
	const FVector P = KapiYeri + FVector(i % 2 ? -170 : 190, (i - 2) * 105.0 + (i == 2 ? 230 : 0), 0);
	TOptional<FVector> Z = BosYer::Zemin(*GetWorld(), P, 40.f);
	if (!Z) Z = EnYakin(P, 40.f, [this](const FVector& Y) { return FVector::Dist2D(Y, KapiYeri) > 220.0 && ArkadasUzak(Y); });
	if (Z) Arkadaslar.Add(ArkadasKoy(*Z, KapiYeri, i, Sozler.IsValidIndex(i) ? Sozler[i] : FString()));
}

void USonSavas::SavasiKur()
{
	SavasYeriniBul();
	// Dehak geldiğimiz yöne bakar, kafes arkasında
	const FVector Yon = (KapiYeri - SavasYeri).GetSafeNormal2D(UE_SMALL_NUMBER, FVector::ForwardVector);
	const FVector DehakYeri = SavasYeri + FVector(0, 0, 145);
	const FTransform T(FRotator(0, Yon.Rotation().Yaw, 0), DehakYeri, FVector(1.5));
	ADehak* D = GetWorld()->SpawnActorDeferred<ADehak>(ADehak::StaticClass(), T, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (!D) return;
	D->FinishSpawning(T);
	D->Watch({ SavasYeri }, 0, Yon.Rotation().Yaw);
	Dehak = D;

	const TOptional<FVector> KafesYeri = EnYakin(SavasYeri - Yon * 560.0, 130.f, [this](const FVector& P) { return FVector::Dist2D(P, SavasYeri) > 350.0; });
	const FVector K = KafesYeri.Get(SavasYeri - Yon * 450.0);
	if (!bKurtuldu)
	{
		NoktaKoy(ESavasNoktasi::Kafes, K, 0.f);
		Esir = ArkadasKoy(K, SavasYeri, SozSayisi, Metin(TEXT("arkadas")));
		if (Esir.IsValid()) Esir->bEsir = true;
	}
	// Beş arkadaş meydanın kenarında bekler
	for (const TWeakObjectPtr<ASozArkadasi>& A : Arkadaslar)
	{
		if (A.IsValid()) A->Destroy();
	}
	Arkadaslar.Reset();
	for (int32 i = 0; i < SozSayisi; ++i)
	{
		const FVector Aranan = SavasYeri + Yon.RotateAngleAxis((i - 2) * 16.0, FVector::UpVector) * 1300.0;
		const TOptional<FVector> Z = EnYakin(Aranan, 40.f, [this, &K](const FVector& P) { return FVector::Dist2D(P, SavasYeri) > 550.0 && FVector::Dist2D(P, K) > 300.0 && ArkadasUzak(P); });
		if (Z) Arkadaslar.Add(ArkadasKoy(*Z, SavasYeri, i, Sozler.IsValidIndex(i) ? Sozler[i] : FString()));
	}
	Dalga = 0;
	bSavas = false;
	if (const UDewPatrols* Devriye = GetWorld()->GetSubsystem<UDewPatrols>()) Dusus = Devriye->Catches();
	UE_LOG(LogSonSavas, Log, TEXT("Dövüş yeri %s, kapıya %.0f m, meydanda %d arkadaş"), *SavasYeri.ToCompactString(), FVector::Dist2D(SavasYeri, KapiYeri) / 100.0, Arkadaslar.Num());
	Duyur(Metin(TEXT("savas")), 8.f);
}

void USonSavas::Gec(const FVector& Yer, float Yon, TFunction<void()> Is)
{
	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	AKawaCharacter* Kawa = PC ? Cast<AKawaCharacter>(PC->GetPawn()) : nullptr;
	if (bGecis || !Kawa) return;
	bGecis = true;
	Kawa->TuslariAc(false);
	Kawa->GetCharacterMovement()->StopMovementImmediately();
	if (PC->PlayerCameraManager) PC->PlayerCameraManager->StartCameraFade(0.f, 1.f, SonSavasIci::Kararma, FLinearColor::Black, false, true);
	Arada = [this, Yer, Yon, Is = MoveTemp(Is)]
	{
		APlayerController* Oyuncu = GetWorld()->GetFirstPlayerController();
		AKawaCharacter* K = Oyuncu ? Cast<AKawaCharacter>(Oyuncu->GetPawn()) : nullptr;
		bGecis = false;
		if (!K) return;
		Is();
		K->SetActorLocationAndRotation(Yer + FVector(0, 0, 95), FRotator(0, Yon, 0), false, nullptr, ETeleportType::TeleportPhysics);
		Oyuncu->SetControlRotation(FRotator(-10, Yon, 0));
		K->TuslariAc(true);
		if (Oyuncu->PlayerCameraManager) Oyuncu->PlayerCameraManager->StartCameraFade(1.f, 0.f, 0.8f, FLinearColor::Black, false, false);
	};
	GetWorld()->GetTimerManager().SetTimer(GecisSaati, FTimerDelegate::CreateWeakLambda(this, [this] { const TFunction<void()> Yap = MoveTemp(Arada); Arada = nullptr; if (Yap) Yap(); }), SonSavasIci::Kararma + 0.15f, false);
}

void USonSavas::Dokun(ESavasNoktasi Tur)
{
	if (bGecis) return;
	const FVector Oda(KapiYeri.X, KapiYeri.Y, SonSavasIci::TapinakYuksekligi);
	switch (Tur)
	{
	case ESavasNoktasi::TasKapi:
		Gec(Oda + FVector(-ATapinak::Uzunluk / 2 + 260, 0, 0), 0.f, [this, Oda]
		{
			Tapinak = GetWorld()->SpawnActor<ATapinak>(Oda, FRotator::ZeroRotator);
			NoktaKoy(ESavasNoktasi::DonusKapisi, Oda + FVector(-ATapinak::Uzunluk / 2 + 70, 0, 0), 0.f);
			NoktaKoy(ESavasNoktasi::Sunak, Oda + FVector(ATapinak::Uzunluk / 2 - 230, 0, 0), 0.f);
			Duyur(Metin(TEXT("tapinak")), 6.f);
		});
		break;
	case ESavasNoktasi::DonusKapisi:
		if (KutsamaSuresi >= 0.f) return;
		Gec(KapiYeri + FVector(300, 0, 0), 0.f, [this]
		{
			if (Tapinak.IsValid()) Tapinak->Destroy();
			for (const ESavasNoktasi N : { ESavasNoktasi::DonusKapisi, ESavasNoktasi::Sunak })
			{
				if (ASavasNoktasi* A = GetNokta(N)) A->Destroy();
			}
			// Kutsanan çekiçle dönüldü: kapının işi bitti, dövüş İçkale'de
			if (bKutsandi && !Dehak.IsValid())
			{
				if (ASavasNoktasi* K = GetNokta(ESavasNoktasi::TasKapi)) K->Destroy();
				SavasiKur();
			}
		});
		break;
	case ESavasNoktasi::Sunak:
		if (bKutsandi || !Cekic.IsValid()) return;
		bKutsandi = true;
		KutsamaSuresi = 0.f;
		Kaydet();
		if (const ASavasNoktasi* A = GetNokta(ESavasNoktasi::Sunak))
		{
			Cekic->DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
			Cekic->SetActorTransform(FTransform(FRotator::ZeroRotator, A->GetActorLocation() + FVector(0, 0, 135), FVector(1.3)));
		}
		Duyur(Metin(TEXT("kutsama")), 8.f);
		break;
	case ESavasNoktasi::Kafes:
		if (!KafesAcilir()) return;
		bKurtuldu = true;
		if (ASavasNoktasi* K = GetNokta(ESavasNoktasi::Kafes)) K->Destroy();
		if (Esir.IsValid())
		{
			Esir->bEsir = false;
			if (AKawaCharacter* Kawa = Cast<AKawaCharacter>(UGameplayStatics::GetPlayerPawn(this, 0))) Esir->Etkiles(Kawa);
		}
		Dehak->KalkaniKaldir();
		if (Cinlama) UGameplayStatics::PlaySound2D(this, Cinlama, 1.f, 0.7f);
		Duyur(Metin(TEXT("kurtuldu")), 9.f);
		break;
	}
}

void USonSavas::DewCagir(int32 Kac)
{
	const APawn* Kawa = UGameplayStatics::GetPlayerPawn(this, 0);
	if (!Dehak.IsValid() || !Kawa) return;
	int32 Gelen = 0;
	for (int32 i = 0; i < Kac; ++i)
	{
		const FVector Aranan = Dehak->GetActorLocation() + Dehak->GetActorRightVector() * (i % 2 ? 420.0 : -420.0) - Dehak->GetActorForwardVector() * 150.0;
		const TOptional<FVector> Z = BosYer::Ara(*GetWorld(), Aranan, 70.f, 750.0, [this, Kawa](const FVector& P) { return FVector::Dist2D(P, Kawa->GetActorLocation()) > 300.0 && Ulasilir(Kawa->GetActorLocation() - FVector(0, 0, 90), P); });
		if (!Z) continue;
		const float Yon = (Kawa->GetActorLocation() - *Z).Rotation().Yaw;
		FActorSpawnParameters Nasil;
		Nasil.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
		if (ADewGuard* D = GetWorld()->SpawnActor<ADewGuard>(*Z + FVector(0, 0, 130), FRotator(0, Yon, 0), Nasil))
		{
			D->Watch({ *Z }, 0, Yon);
			Dewler.Add(D);
			++Gelen;
		}
	}
	UE_LOG(LogSonSavas, Log, TEXT("Dehak %d Dêw çağırdı"), Gelen);
}

void USonSavas::SavasTick(float DeltaTime)
{
	const UDewPatrols* Devriye = GetWorld()->GetSubsystem<UDewPatrols>();
	if (Devriye && Devriye->Catches() != Dusus)
	{
		// Kawa düştü, karanlık bitince dövüş baştan
		if (Devriye->Busy()) return;
		Dusus = Devriye->Catches();
		for (const TWeakObjectPtr<ADewGuard>& D : Dewler)
		{
			if (D.IsValid()) D->Destroy();
		}
		Dewler.Reset();
		Dehak->Toparlan();
		Dalga = 0;
		bSavas = false;
		UE_LOG(LogSonSavas, Log, TEXT("Kawa düştü, Dehak toparlandı (can %.0f)"), Dehak->Health());
		return;
	}
	if (!Dehak->Alive())
	{
		Zafer();
		return;
	}
	bSavas = Dehak->Mind() == EDewMind::Chase || (bSavas && Dehak->Mind() != EDewMind::Patrol);
	if (!bSavas) return;
	if (Dalga == 0 && Dehak->Health() < 360.f)
	{
		Dalga = 1;
		DewCagir(1);
	}
	else if (Dalga == 1 && Dehak->Health() < 210.f)
	{
		Dalga = 2;
		DewCagir(2);
	}
	else if (Dalga == 2 && Dehak->Kalkanda())
	{
		Dalga = 3;
		Duyur(Metin(TEXT("kalkan")), 8.f);
	}
}

void USonSavas::Zafer()
{
	if (bBitti) return;
	bBitti = true;
	bSavas = false;
	ZaferSuresi = 0.f;
	Kaydet();
	for (const TWeakObjectPtr<ADewGuard>& D : Dewler)
	{
		if (D.IsValid() && D->Alive()) D->Hurt(1000.f, *Dehak, true);
	}
	if (UHalayHalkasi* Halka = GetWorld()->GetSubsystem<UHalayHalkasi>(); Halka && Esir.IsValid() && Arkadaslar.Num() > 0 && Arkadaslar[0].IsValid())
	{
		const FVector Orta = Esir->GetActorLocation();
		Halka->Kur(*Esir, Orta - FVector(0, 0, Esir->GetDefaultHalfHeight()), Arkadaslar.Num(), 200.0, (Arkadaslar[0]->GetActorLocation() - Orta).Rotation().Yaw);
	}
	for (const TWeakObjectPtr<ASozArkadasi>& A : Arkadaslar)
	{
		if (A.IsValid()) A->HalayaKatil(true, Esir.Get());
	}
	if (Esir.IsValid()) Esir->HalayaKatil(true, nullptr);
	if (Cinlama) UGameplayStatics::PlaySound2D(this, Cinlama, 1.f, 0.55f);
	Duyur(Metin(TEXT("zafer")), 9.f);
}

void USonSavas::IsikAyarla(float DeltaTime)
{
	// Dövüş şafaktan önceki loşlukta başlar, arkadaş kurtulunca gün ağarır, Dehak düşünce güneş yerine çıkar
	const bool bLos = Dehak.IsValid() && !bBitti && !Tapinakta()
		&& FVector::Dist2D(UGameplayStatics::GetPlayerPawn(this, 0)->GetActorLocation(), SavasYeri) < 6000.0;
	const float Istenen = bLos ? (bKurtuldu ? 0.55f : 1.f) : 0.f;
	if (Istenen == 0.f && Safak == 0.f) return;
	if (!Renk.IsValid())
	{
		APostProcessVolume* P = GetWorld()->SpawnActor<APostProcessVolume>();
		P->bUnbound = true;
		P->Priority = 5.f;
		P->Settings.bOverride_ColorGain = true;
		Renk = P;
	}
	UGunDongusu* Gun = GetWorld()->GetSubsystem<UGunDongusu>();
	if (Safak == 0.f && Gunes.IsValid())
	{
		// Şafağı bu sahne oynatır; gündüzün güneşi okunmadan önce saat durur, geceyse sabaha alınır
		if (Gun) Gun->GunesiBirak(true);
		GunesAcisi = Gunes->GetActorRotation();
		GunesGucu = Gunes->GetLightComponent()->Intensity;
	}
	Safak = FMath::FInterpConstantTo(Safak, Istenen, DeltaTime, 1.f / (bBitti ? SonSavasIci::SafakBoyu : 3.f));

	// 1: lacivert loşluk, 0.55: kızıl şafak, 0: normal gün
	const FVector Los(0.5, 0.58, 0.85), Kizil(1.12, 0.84, 0.62), Gunduz(1, 1, 1);
	const FVector Ton = Safak > 0.55f ? FMath::Lerp(Kizil, Los, (Safak - 0.55) / 0.45) : FMath::Lerp(Gunduz, Kizil, Safak / 0.55);
	Renk->Settings.ColorGain = FVector4(Ton, 1.0);
	if (Gunes.IsValid())
	{
		const float U = FMath::SmoothStep(0.f, 1.f, 1.f - Safak);
		// Güneş doğudan, ufkun hemen üstünden başlar
		const FRotator Ufuk(-3.f, 180.f, 0.f);
		const float Bas = FMath::Clamp((Safak - 0.55f) / 0.45f, 0.f, 1.f);
		const FQuat Aci = FQuat::Slerp(Ufuk.Quaternion(), GunesAcisi.Quaternion(), U);
		Gunes->SetActorRotation(Safak == 0.f ? GunesAcisi : Aci.Rotator());
		Gunes->GetLightComponent()->SetIntensity(Safak == 0.f ? GunesGucu : GunesGucu * FMath::Lerp(1.f, 0.45f, Bas));
	}
	if (Safak == 0.f)
	{
		Renk->Destroy();
		if (Gun) Gun->GunesiBirak(false);
	}
}

void USonSavas::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	YaziSuresi = FMath::Max(0.f, YaziSuresi - DeltaTime);
	const APlayerController* PC = GetWorld()->GetFirstPlayerController();
	AKawaCharacter* Kawa = PC ? Cast<AKawaCharacter>(PC->GetPawn()) : nullptr;
	const ANewrozHUD* Hud = PC ? Cast<ANewrozHUD>(PC->GetHUD()) : nullptr;
	bGizli = !Hud || !Hud->bShowHUD || Hud->EkraniKapliyor();
	const UGorevYoneticisi* Gorevler = GetWorld()->GetGameInstance() ? GetWorld()->GetGameInstance()->GetSubsystem<UGorevYoneticisi>() : nullptr;
	if (!Kawa || !Gorevler) return;

	if (!Cekic.IsValid()) Cekic = GetWorld()->SpawnActor<ACekic>();
	if (KutsamaSuresi >= 0.f)
	{
		KutsamaSuresi += DeltaTime;
		if (KutsamaSuresi > SonSavasIci::KutsamaBoyu)
		{
			KutsamaSuresi = -1.f;
			Cekic->SetActorScale3D(FVector::OneVector);
		}
	}
	// Halay başındayken elinde mendil var
	Cekic->SetActorHiddenInGame(KutsamaSuresi < 0.f && UHalayHalkasi::Basta(*Kawa));
	if (KutsamaSuresi < 0.f)
	{
		const USkeletalMeshComponent& Govde = *Kawa->GetMesh();
		if (Cekic->GetAttachParentActor() != Kawa)
		{
			ElKemikleri.Reset();
			for (const TCHAR* Ad : { TEXT("hand_r"), TEXT("index_01_r"), TEXT("index_03_r"), TEXT("pinky_01_r"), TEXT("pinky_03_r") }) ElKemikleri.Add(SonSavasIci::Kemik(Govde, Ad));
			Cekic->AttachToComponent(Kawa->GetMesh(), FAttachmentTransformRules::SnapToTargetNotIncludingScale, ElKemikleri[0]);
		}
		// Sap yumruğun içinden geçer: serçe parmaktan işaret parmağına doğru. İlk karede parmaklar daha açık,
		// o yüzden bir kere ölçmek yetmiyor
		const FTransform El = Govde.GetSocketTransform(ElKemikleri[0]);
		const auto Orta = [&](int32 Kok, int32 Uc) { return El.InverseTransformPosition((Govde.GetSocketLocation(ElKemikleri[Kok]) + Govde.GetSocketLocation(ElKemikleri[Uc])) * 0.5); };
		const FVector Isaret1 = Orta(1, 2);
		const FVector Serce = Orta(3, 4);
		// Eklemlerin ortası parmaklara yakın kalıyor, biraz bileğe çekilince avuca oturuyor
		const FVector Avuc = (Isaret1 + Serce) * 0.5 * 0.9;
		Cekic->SetActorRelativeTransform(FTransform(FRotationMatrix::MakeFromZX((Isaret1 - Serce).GetSafeNormal(), Avuc).ToQuat(), Avuc));
	}
	Cekic->Kivilcim = Kivilcim();
	const float Parla = KutsamaSuresi >= 0.f ? FMath::Sin(KutsamaSuresi / SonSavasIci::KutsamaBoyu * UE_PI)
		: bKurtuldu || ZaferSuresi >= 0.f ? 1.f : bBitti ? 0.4f : bKutsandi ? 0.25f : 0.f;
	Cekic->Parlaklik = FMath::FInterpTo(Cekic->Parlaklik, Parla, DeltaTime, 3.f);

	if (ZaferSuresi >= 0.f)
	{
		ZaferSuresi += DeltaTime;
		if (ZaferSuresi > SonSavasIci::JenerigeKadar && Isaret.IsValid()) Isaret->Destroy();
		if (ZaferSuresi > 25.f) ZaferSuresi = -1.f;
	}
	if (Dehak.IsValid() && !bBitti) SavasTick(DeltaTime);
	IsikAyarla(DeltaTime);

	// Beşi aynı karede doğunca oyun takılıyor, sırayla gelirler
	if (Siradaki < SozSayisi)
	{
		if (!GetNokta(ESavasNoktasi::TasKapi)) Siradaki = SozSayisi;
		else if ((ArkadasSuresi -= DeltaTime) <= 0.f)
		{
			ArkadasSuresi = 0.12f;
			ArkadasGetir();
		}
	}

	if ((Kontrol -= DeltaTime) > 0.f || bGecis) return;
	Kontrol = 0.5f;
	if (bBitti) return;
	// Yer aramak uzun sürüyor: oyun açılırken yapılır, kapı ve meydan kurulurken takılmasın
	SavasYeriniBul();
	if (!Gorevler->HepsiBitti()) return;
	if (!Tapinakta())
	{
		// Haritadan başka yere gidildiyse boş oda kalmasın
		if (Tapinak.IsValid())
		{
			Tapinak->Destroy();
			for (const ESavasNoktasi N : { ESavasNoktasi::DonusKapisi, ESavasNoktasi::Sunak })
			{
				if (ASavasNoktasi* A = GetNokta(N)) A->Destroy();
			}
		}
		if (!bKutsandi && !GetNokta(ESavasNoktasi::TasKapi)) KapiyiKur();
		if (bKutsandi && !Dehak.IsValid())
		{
			if (ASavasNoktasi* K = GetNokta(ESavasNoktasi::TasKapi)) K->Destroy();
			SavasiKur();
		}
	}
	Noktalar.RemoveAll([](const TWeakObjectPtr<ASavasNoktasi>& N) { return !N.IsValid(); });
}

TOptional<FSonHedef> USonSavas::Hedef() const
{
	const UGorevYoneticisi* Gorevler = GetWorld()->GetGameInstance() ? GetWorld()->GetGameInstance()->GetSubsystem<UGorevYoneticisi>() : nullptr;
	if (!Gorevler || !Gorevler->HepsiBitti() || bBitti) return {};
	FSonHedef H;
	H.Aciklama = FString::Printf(TEXT("Son söz: %s"), *Metin(TEXT("sonSoz")));
	if (Tapinakta())
	{
		H.Baslik = bKutsandi ? TEXT("Kapıdan Amed’e dön") : TEXT("Çekici sunağa koy");
		return H;
	}
	H.bIsaret = true;
	if (!bKutsandi)
	{
		H.Baslik = TEXT("İçkale’de açılan taş kapıdan geç");
		H.YerAdi = TEXT("Taş kapı");
		H.Yer = KapiYeri;
		H.bIsaret = bKapiYeri;
		return H;
	}
	const ASavasNoktasi* Kafes = GetNokta(ESavasNoktasi::Kafes);
	if (KafesAcilir() && Kafes)
	{
		H.Baslik = TEXT("Yılanlar Dehak’ı koruyor, kafesi aç");
		H.YerAdi = TEXT("Arkadaşın");
		H.Yer = Kafes->GetActorLocation();
		return H;
	}
	H.Baslik = bKurtuldu ? TEXT("Dehak’a son darbeyi vur") : TEXT("İçkale’de Dehak’la dövüş, arkadaşını kurtar");
	H.YerAdi = TEXT("Dehak");
	H.Yer = Dehak.IsValid() ? Dehak->GetActorLocation() : SavasYeri;
	// Dibindeyken işaret yüzünü kapatmasın
	const APawn* Kawa = UGameplayStatics::GetPlayerPawn(this, 0);
	H.bIsaret = Dehak.IsValid() && Kawa && FVector::Dist2D(Kawa->GetActorLocation(), H.Yer) > 1500.0;
	return H;
}

TSharedRef<SWidget> USonSavas::PencereKur()
{
	const TWeakObjectPtr<USonSavas> Ben(this);
	const FSlateBrush* Duz = FCoreStyle::Get().GetBrush("WhiteBrush");
	const auto Gorunsun = [Ben](TFunction<bool(const USonSavas&)> Kosul)
	{
		return TAttribute<EVisibility>::CreateLambda([Ben, Kosul] { return Ben.IsValid() && Kosul(*Ben) ? EVisibility::HitTestInvisible : EVisibility::Collapsed; });
	};
	constexpr float CanGenisligi = 620.f;
	return SNew(SDPIScaler).Visibility(EVisibility::HitTestInvisible)
		.DPIScale_Lambda([Ben]
		{
			FVector2D Boyut(1920, 1080);
			if (Ben.IsValid() && Ben->GetWorld() && Ben->GetWorld()->GetGameViewport()) Ben->GetWorld()->GetGameViewport()->GetViewportSize(Boyut);
			return FMath::Clamp(float(Boyut.Y / 1080.0), 0.6f, 2.f);
		})
		[
			SNew(SOverlay).Visibility(Gorunsun([](const USonSavas& S) { return !S.bGizli; }))
			+ SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Top).Padding(FMargin(20, 345, 0, 0))
			[
				SNew(SBorder).BorderImage(Duz).BorderBackgroundColor(FLinearColor(0, 0, 0, 0.45f)).Padding(FMargin(16, 12))
				.Visibility(Gorunsun([](const USonSavas& S) { return !S.bBitti; }))
				[
					SNew(SVerticalBox)
					+ SVerticalBox::Slot().AutoHeight()
					[
						SNew(STextBlock).Font(FCoreStyle::GetDefaultFontStyle("Bold", 15)).ColorAndOpacity(SonSavasIci::Altin)
						.Text_Lambda([Ben] { return FText::FromString(FString::Printf(TEXT("ÇEKİÇTEKİ KIVILCIMLAR %d/6"), Ben.IsValid() ? Ben->Kivilcim() : 0)); })
					]
					+ SVerticalBox::Slot().AutoHeight().Padding(FMargin(0, 5, 0, 0))
					[
						SNew(STextBlock).Font(FCoreStyle::GetDefaultFontStyle("Regular", 14)).WrapTextAt(420.f)
						.Visibility(Gorunsun([](const USonSavas& S) { return S.Sozler.IsValidIndex(S.Kivilcim()); }))
						.Text_Lambda([Ben]
						{
							const int32 No = Ben.IsValid() ? Ben->Kivilcim() : INDEX_NONE;
							return Ben.IsValid() && Ben->Sozler.IsValidIndex(No) ? FText::FromString(FString::Printf(TEXT("Verilen söz: %s"), *Ben->Sozler[No])) : FText::GetEmpty();
						})
					]
				]
			]
			+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Top).Padding(FMargin(0, 60, 0, 0))
			[
				SNew(SBorder).BorderImage(Duz).BorderBackgroundColor(FLinearColor(0, 0, 0, 0.55f)).Padding(FMargin(14, 9))
				.Visibility(Gorunsun([](const USonSavas& S) { return S.bSavas && S.Dehak.IsValid(); }))
				[
					SNew(SVerticalBox)
					+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
					[
						SNew(STextBlock).Font(FCoreStyle::GetDefaultFontStyle("Bold", 16)).ColorAndOpacity(SonSavasIci::Altin)
						.Text_Lambda([Ben] { return FText::FromString(Ben.IsValid() && Ben->KafesAcilir() ? TEXT("DEHAK · yılanlar koruyor") : TEXT("DEHAK")); })
					]
					+ SVerticalBox::Slot().AutoHeight().Padding(FMargin(0, 6, 0, 0))
					[
						SNew(SBox).WidthOverride(CanGenisligi).HeightOverride(12.f)
						[
							SNew(SOverlay)
							+ SOverlay::Slot()[SNew(SBorder).BorderImage(Duz).BorderBackgroundColor(FLinearColor(1, 1, 1, 0.12f))]
							+ SOverlay::Slot().HAlign(HAlign_Left)
							[
								SNew(SBox).WidthOverride_Lambda([Ben] { return FOptionalSize(Ben.IsValid() && Ben->Dehak.IsValid() ? 620.f * Ben->Dehak->Health() / ADehak::TamCan : 0.f); })
								[
									SNew(SBorder).BorderImage(Duz)
									.BorderBackgroundColor_Lambda([Ben] { return FSlateColor(Ben.IsValid() && Ben->KafesAcilir() ? FLinearColor(0.12f, 0.3f, 0.08f) : FLinearColor(0.55f, 0.03f, 0.02f)); })
								]
							]
						]
					]
				]
			]
			+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Top).Padding(FMargin(0, 480, 0, 0))
			[
				SNew(SBorder).BorderImage(Duz).BorderBackgroundColor(FLinearColor(0.02f, 0.02f, 0.02f, 0.6f)).Padding(FMargin(20, 10))
				.Visibility(Gorunsun([](const USonSavas& S) { return S.YaziSuresi > 0.f; }))
				[
					SNew(STextBlock).Font_Lambda([] { return FCoreStyle::GetDefaultFontStyle("Bold", FMath::RoundToInt32(18 * UNewrozAyarlar::AltyaziOlcegi())); }).ColorAndOpacity(SonSavasIci::Altin).WrapTextAt(900.f).Justification(ETextJustify::Center)
					.Text_Lambda([Ben] { return Ben.IsValid() ? Ben->Yazi : FText::GetEmpty(); })
				]
			]
		];
}
