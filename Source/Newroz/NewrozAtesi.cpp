#include "NewrozAtesi.h"

#include "Basarimlar.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/CapsuleComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "EngineUtils.h"
#include "Firewood.h"
#include "Halay.h"
#include "HalkKarakteri.h"
#include "KawaCharacter.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	constexpr int32 AlevSayisi = 3;
	constexpr int32 OdunSayisi = 7;
	constexpr int32 TasSayisi = 10;
	constexpr int32 KivilcimSayisi = 40;
	constexpr int32 DumanSayisi = 10;
	/** Bundan uzakta duman ve kıvılcım hesaplanmaz (cm). */
	constexpr float AyrintiUzakligi = 12000.f;
}

ANewrozAtesi::ANewrozAtesi()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Kok"));

	static ConstructorHelpers::FObjectFinder<UStaticMesh> Duzlem(TEXT("/Engine/BasicShapes/Plane.Plane"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Silindir(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Kure(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Kup(TEXT("/Engine/BasicShapes/Cube.Cube"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> Alev(TEXT("/Game/Efektler/Ates/M_Alev.M_Alev"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> DumanM(TEXT("/Game/Efektler/Ates/M_Duman.M_Duman"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> KivilcimM(TEXT("/Game/Efektler/Ates/M_Kivilcim.M_Kivilcim"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> OdunM(TEXT("/Game/Efektler/Ates/M_Odun.M_Odun"));

	// Kawa ateşin içinden geçmesin, kamera takılmasın
	Engel = CreateDefaultSubobject<UCapsuleComponent>(TEXT("Engel"));
	Engel->SetupAttachment(RootComponent);
	Engel->SetCollisionProfileName(TEXT("BlockAllDynamic"));
	Engel->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
	Engel->SetCollisionResponseToChannel(ECC_Visibility, ECR_Ignore);

	auto Parca = [this](const FString& Ad, UStaticMesh* Mesh, UMaterialInterface* Malzeme, bool bGolge)
	{
		UStaticMeshComponent* P = CreateDefaultSubobject<UStaticMeshComponent>(*Ad);
		P->SetupAttachment(RootComponent);
		P->SetStaticMesh(Mesh);
		P->SetMaterial(0, Malzeme);
		P->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		P->SetCastShadow(bGolge);
		return P;
	};
	for (int32 i = 0; i < OdunSayisi; ++i) Odunlar.Add(Parca(FString::Printf(TEXT("Odun%d"), i), Silindir.Object, OdunM.Object, true));
	for (int32 i = 0; i < TasSayisi; ++i) Taslar.Add(Parca(FString::Printf(TEXT("Tas%d"), i), Kure.Object, OdunM.Object, true));
	for (int32 i = 0; i < AlevSayisi; ++i) Alevler.Add(Parca(FString::Printf(TEXT("Alev%d"), i), Duzlem.Object, Alev.Object, false));

	auto Coklu = [this](const TCHAR* Ad, UStaticMesh* Mesh, UMaterialInterface* Malzeme)
	{
		UInstancedStaticMeshComponent* P = CreateDefaultSubobject<UInstancedStaticMeshComponent>(Ad);
		P->SetupAttachment(RootComponent);
		P->SetStaticMesh(Mesh);
		P->SetMaterial(0, Malzeme);
		P->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		P->SetCastShadow(false);
		return P;
	};
	Kivilcimlar = Coklu(TEXT("Kivilcimlar"), Kup.Object, KivilcimM.Object);
	Dumanlar = Coklu(TEXT("Dumanlar"), Duzlem.Object, DumanM.Object);
	Dumanlar->SetNumCustomDataFloats(2);

	Isik = CreateDefaultSubobject<UPointLightComponent>(TEXT("Isik"));
	Isik->SetupAttachment(RootComponent);
	Isik->SetMobility(EComponentMobility::Movable);
	Isik->SetLightColor(FLinearColor(1.f, 0.38f, 0.1f));
	Isik->SetCastShadows(false);
	Isik->SetIntensity(0.f);
}

void ANewrozAtesi::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	Yerlestir();
}

void ANewrozAtesi::Yerlestir()
{
	Engel->SetCapsuleSize(65.f * Boyut, 90.f * Boyut);
	Engel->SetRelativeLocation(FVector(0.f, 0.f, 60.f * Boyut));
	Isik->SetRelativeLocation(FVector(0.f, 0.f, 150.f * Boyut));
	Isik->SetAttenuationRadius(1800.f * Boyut);

	// Çadır gibi çatılmış odunlar ve çevresinde taş halkası
	const FRandomStream Rastgele(7);
	for (int32 i = 0; i < Odunlar.Num(); ++i)
	{
		const float Aci = 360.f * i / Odunlar.Num() + Rastgele.FRandRange(-10.f, 10.f);
		const FVector Dis = FRotator(0.f, Aci, 0.f).Vector();
		const FVector Alt = Dis * 58.f;
		const FVector Ust = Dis * -10.f + FVector(0.f, 0.f, 105.f + Rastgele.FRandRange(-12.f, 12.f));
		Odunlar[i]->SetRelativeLocation((Alt + Ust) * 0.5f * Boyut);
		Odunlar[i]->SetRelativeRotation(FRotationMatrix::MakeFromZ(Ust - Alt).Rotator());
		Odunlar[i]->SetRelativeScale3D(FVector(0.14f, 0.14f, (Ust - Alt).Size() / 100.f) * Boyut);
	}
	for (int32 i = 0; i < Taslar.Num(); ++i)
	{
		const FVector Dis = FRotator(0.f, 360.f * i / Taslar.Num(), 0.f).Vector();
		Taslar[i]->SetRelativeLocation((Dis * 82.f + FVector(0.f, 0.f, 6.f)) * Boyut);
		Taslar[i]->SetRelativeRotation(FRotator(0.f, Rastgele.FRandRange(0.f, 180.f), 0.f));
		Taslar[i]->SetRelativeScale3D(FVector(0.34f, 0.26f, 0.22f) * Rastgele.FRandRange(0.8f, 1.15f) * Boyut);
	}
	for (UStaticMeshComponent* A : Alevler) A->SetVisibility(false);
}

void ANewrozAtesi::BeginPlay()
{
	Super::BeginPlay();
	if (bZemineOtur) ZemineOtur();
	Zaman = FMath::FRandRange(0.f, 50.f);

	for (int32 i = 0; i < Alevler.Num(); ++i)
	{
		UMaterialInstanceDynamic* Renk = Alevler[i]->CreateDynamicMaterialInstance(0);
		if (Renk) Renk->SetScalarParameterValue(TEXT("Tohum"), FMath::FRandRange(0.f, 40.f) + i * 13.f);
		AlevRenkleri.Add(Renk);
	}
	if (Odunlar.Num() > 0)
	{
		OdunRengi = Odunlar[0]->CreateDynamicMaterialInstance(0);
		for (UStaticMeshComponent* O : Odunlar) O->SetMaterial(0, OdunRengi);
	}
	for (UStaticMeshComponent* T : Taslar)
	{
		if (UMaterialInstanceDynamic* Renk = T->CreateDynamicMaterialInstance(0))
		{
			Renk->SetVectorParameterValue(TEXT("Renk"), FLinearColor(0.05f, 0.048f, 0.046f)); // bazalt
		}
	}

	const FTransform Gizli(FQuat::Identity, FVector::ZeroVector, FVector::ZeroVector);
	KivilcimVeri.SetNumZeroed(KivilcimSayisi);
	for (FKivilcim& K : KivilcimVeri)
	{
		KivilcimDogur(K);
		K.Omur = FMath::FRandRange(0.f, K.Sure);
		Kivilcimlar->AddInstance(Gizli);
	}
	DumanVeri.SetNumZeroed(DumanSayisi);
	for (int32 i = 0; i < DumanSayisi; ++i)
	{
		DumanVeri[i].Sure = 5.f;
		DumanVeri[i].Omur = 5.f * i / DumanSayisi;
		DumanVeri[i].Kayma = FMath::FRandRange(0.f, 5.f);
		Dumanlar->AddInstance(Gizli);
	}
	Guc = bYanik ? 1.f : 0.f;
	Kivilcimlar->SetVisibility(bYanik);
	Dumanlar->SetVisibility(bYanik);
}

void ANewrozAtesi::ZemineOtur()
{
	const FVector Yer = GetActorLocation();
	FCollisionQueryParams Ayar;
	Ayar.AddIgnoredActor(this);
	FHitResult Zemin;
	if (GetWorld()->LineTraceSingleByObjectType(Zemin, FVector(Yer.X, Yer.Y, Yer.Z + 5000.f), FVector(Yer.X, Yer.Y, Yer.Z - 5000.f),
		FCollisionObjectQueryParams(ECC_WorldStatic), Ayar))
	{
		SetActorLocation(Zemin.ImpactPoint);
	}
}

void ANewrozAtesi::KivilcimDogur(FKivilcim& K) const
{
	K.Yer = FVector(FMath::FRandRange(-28.f, 28.f), FMath::FRandRange(-28.f, 28.f), FMath::FRandRange(60.f, 120.f));
	K.Hiz = FVector(FMath::FRandRange(-25.f, 25.f), FMath::FRandRange(-25.f, 25.f), FMath::FRandRange(90.f, 230.f));
	K.Sure = FMath::FRandRange(1.f, 2.6f);
	K.Omur = 0.f;
}

void ANewrozAtesi::Yak()
{
	if (bYanik) return;
	bYanik = true;
	HalkiTopla();
}

void ANewrozAtesi::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	Guc = FMath::FInterpTo(Guc, bYanik ? 1.f : 0.f, DeltaSeconds, 1.4f);
	const bool bGorunur = Guc > 0.01f;
	for (UStaticMeshComponent* A : Alevler) A->SetVisibility(bGorunur);
	Kivilcimlar->SetVisibility(bGorunur);
	Dumanlar->SetVisibility(bGorunur);
	Isik->SetVisibility(bGorunur);
	if (!bGorunur) return;

	Zaman += DeltaSeconds;
	const float Titreme = 0.86f + 0.08f * FMath::Sin(Zaman * 13.f) + 0.06f * FMath::Sin(Zaman * 7.7f) + FMath::FRandRange(0.f, 0.05f);
	Isik->SetIntensity(IsikSiddeti * Boyut * Boyut * Titreme * Guc);
	if (OdunRengi) OdunRengi->SetScalarParameterValue(TEXT("Kor"), 0.09f * Guc * Titreme);

	const APlayerCameraManager* Kamera = UGameplayStatics::GetPlayerCameraManager(this, 0);
	if (!Kamera) return;
	const FVector Goz = Kamera->GetCameraLocation();
	const FVector Taban = GetActorLocation();
	FVector Kameraya = (Goz - Taban).GetSafeNormal2D();
	if (Kameraya.IsNearlyZero()) Kameraya = FVector::ForwardVector;

	// Alev dik durur ve hep kameraya döner. Düzlemin normali +Z, dokusunun altı +Y yönünde.
	const FRotator AlevYonu = FRotationMatrix::MakeFromZY(Kameraya, -FVector::UpVector).Rotator();
	const FVector Yan = FVector::CrossProduct(FVector::UpVector, Kameraya);
	const float Buyume = 0.25f + 0.75f * Guc;
	for (int32 i = 0; i < Alevler.Num(); ++i)
	{
		const float En = (210.f - i * 30.f) * Boyut * Buyume;
		const float Boy = (330.f - i * 45.f) * Boyut * Buyume;
		const FVector Yer = Taban + FVector(0.f, 0.f, 10.f * Boyut + Boy * 0.5f) + (Yan * (i - 1) * 16.f + Kameraya * i * 10.f) * Boyut;
		Alevler[i]->SetWorldLocationAndRotation(Yer, AlevYonu);
		Alevler[i]->SetWorldScale3D(FVector(En / 100.f, Boy / 100.f, 1.f));
		if (AlevRenkleri.IsValidIndex(i) && AlevRenkleri[i]) AlevRenkleri[i]->SetScalarParameterValue(TEXT("Guc"), Guc);
	}

	const bool bYakin = FVector::DistSquared(Goz, Taban) < FMath::Square(AyrintiUzakligi);
	Kivilcimlar->SetVisibility(bYakin);
	Dumanlar->SetVisibility(bYakin);
	if (!bYakin) return;

	TArray<FTransform> Yerler;
	Yerler.Reserve(KivilcimSayisi);
	for (int32 i = 0; i < KivilcimVeri.Num(); ++i)
	{
		FKivilcim& K = KivilcimVeri[i];
		K.Omur += DeltaSeconds;
		if (K.Omur > K.Sure) KivilcimDogur(K);
		K.Yer += K.Hiz * DeltaSeconds;
		K.Yer.X += FMath::Sin(Zaman * 3.f + i) * 30.f * DeltaSeconds;
		const float Kalan = 1.f - K.Omur / K.Sure;
		const float Olcek = 0.028f * Kalan * Guc * FMath::Sqrt(Boyut);
		Yerler.Add(FTransform(K.Hiz.Rotation(), Taban + K.Yer * Boyut, FVector(Olcek * 1.8f, Olcek, Olcek)));
	}
	Kivilcimlar->BatchUpdateInstancesTransforms(0, Yerler, true, true, true);

	Yerler.Reset();
	const FQuat DumanYonu = FRotationMatrix::MakeFromZ(Goz - (Taban + FVector(0.f, 0.f, 500.f))).ToQuat();
	for (int32 i = 0; i < DumanVeri.Num(); ++i)
	{
		FDuman& D = DumanVeri[i];
		D.Omur += DeltaSeconds;
		if (D.Omur > D.Sure)
		{
			D.Omur = 0.f;
			D.Yer = FVector(FMath::FRandRange(-20.f, 20.f), FMath::FRandRange(-20.f, 20.f), 0.f);
		}
		const float K = D.Omur / D.Sure;
		const FVector Yer = Taban + (D.Yer + FVector(90.f * K * K, 40.f * K, 230.f + 620.f * K)) * Boyut;
		const float Olcek = (1.f + 3.4f * K) * Boyut;
		Yerler.Add(FTransform(DumanYonu, Yer, FVector(Olcek, Olcek, 1.f)));
		Dumanlar->SetCustomDataValue(i, 0, FMath::Sin(PI * K) * 0.4f * Guc);
		Dumanlar->SetCustomDataValue(i, 1, D.Kayma);
	}
	Dumanlar->BatchUpdateInstancesTransforms(0, Yerler, true, true, true);
}

void ANewrozAtesi::HalkayiKur(int32 Kisi, const AActor& Yandaki)
{
	const FVector Taban = GetActorLocation();
	if (UHalayHalkasi* Halka = GetWorld()->GetSubsystem<UHalayHalkasi>()) Halka->Kur(*this, Taban, Kisi, 260.f * Boyut, (Yandaki.GetActorLocation() - Taban).Rotation().Yaw);
}

void ANewrozAtesi::HalkiTopla()
{
	const FVector Taban = GetActorLocation();
	TArray<AHalkKarakteri*> Gelenler;
	for (TActorIterator<AHalkKarakteri> It(GetWorld()); It; ++It)
	{
		const FVector Fark = It->GetActorLocation() - Taban;
		// Burcun tepesindeki ateşe aşağıdaki halk çağrılmasın
		if (Fark.Size2D() < CagirmaYaricapi && FMath::Abs(Fark.Z) < 400.f) Gelenler.Add(*It);
	}
	if (Gelenler.IsEmpty()) return;

	// Herkes kendi yönündeki yere geçsin ki yolları kesişmesin
	auto Aci = [&Taban](const AActor& A) { return (A.GetActorLocation() - Taban).Rotation().Yaw; };
	Gelenler.Sort([&Aci](const AHalkKarakteri& A, const AHalkKarakteri& B) { return Aci(A) < Aci(B); });

	HalkayiKur(Gelenler.Num(), *Gelenler[Gelenler.Num() / 2]);
	for (AHalkKarakteri* Gelen : Gelenler) Gelen->AteseGel(this);
}

FText ANewrozAtesi::EtkilesimYazisi() const
{
	return FText::FromString(bYanik ? TEXT("Halay çek") : TEXT("Newroz ateşini yak"));
}

void ANewrozAtesi::Etkiles(AKawaCharacter* Kawa)
{
	if (bYanik)
	{
		if (Kawa) Kawa->Halay();
		return;
	}
	// The great fire is laid with wood Kawa gathers first (#32)
	if (const UFirewood* Wood = GetWorld()->GetSubsystem<UFirewood>(); Wood && !Wood->Feed(*this, Kawa))
	{
		return;
	}
	Yak();
	if (UBasarimlar* Basarimlar = GetGameInstance() ? GetGameInstance()->GetSubsystem<UBasarimlar>() : nullptr) Basarimlar->AtesYakildi();
	if (Kawa) Kawa->Soyle(FText::FromString(TEXT("Kawa")), FText::FromString(TEXT("Newroz pîroz be! (Newroz kutlu olsun!)")), 6.f);
}
