#include "KitKarakter.h"

#include "Animation/AnimSequence.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Materials/MaterialInstanceDynamic.h"

AKitKarakter::AKitKarakter()
{
	PrimaryActorTick.bCanEverTick = true;
	GetCapsuleComponent()->InitCapsuleSize(35.f, 90.f);

	bUseControllerRotationYaw = false;
	UCharacterMovementComponent* Hareket = GetCharacterMovement();
	Hareket->bOrientRotationToMovement = true;
	Hareket->RotationRate = FRotator(0.f, 540.f, 0.f);
	Hareket->MaxWalkSpeed = YurumeHizi;

	// Modeller +Y'ye bakıyor; karakterin önü +X.
	GetMesh()->SetRelativeLocation(FVector(0.f, 0.f, -90.f));
	GetMesh()->SetRelativeRotation(FRotator(0.f, -90.f, 0.f));
	GetMesh()->SetAnimationMode(EAnimationMode::AnimationSingleNode);
	GetMesh()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	// Kameranın önünden biri geçince kamera Kawa'nın ensesine yapışmasın
	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
}

void AKitKarakter::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	Giydir();
}

void AKitKarakter::BeginPlay()
{
	Super::BeginPlay();
	Giydir();
	GetCharacterMovement()->MaxWalkSpeed = YurumeHizi;

	// İlk karede T duruşu görünmesin
	if (UAnimSequence* Bekleme = Anim(TEXT("Idle_Loop")))
	{
		GetMesh()->PlayAnimation(Bekleme, true);
		SuankiAnim = Bekleme;
	}
}

void AKitKarakter::Giydir()
{
	if (Kit.IsEmpty() || Kit == GiyilenKit)
	{
		return;
	}
	GiyilenKit = Kit;
	Animler.Reset();
	for (USkeletalMeshComponent* Eski : Parcalar)
	{
		if (Eski) Eski->DestroyComponent();
	}
	Parcalar.Reset();

	// Kitteki bütün iskeletli parçaları bul: adında "_Body" geçen gövde, kalanlar ona bağlı
	TArray<FAssetData> Varliklar;
	IAssetRegistry& Kayit = FModuleManager::LoadModuleChecked<FAssetRegistryModule>("AssetRegistry").Get();
	// Oyun açılırken varlık listesi henüz taranıyor olabilir: bu klasörü hemen tara
	Kayit.ScanPathsSynchronous({ Kit + TEXT("/SkeletalMeshes") }, false);
	Kayit.GetAssetsByPath(FName(Kit + TEXT("/SkeletalMeshes")), Varliklar, false);

	TArray<USkeletalMesh*> Diger;
	USkeletalMesh* Govde = nullptr;
	for (const FAssetData& Veri : Varliklar)
	{
		if (Veri.AssetClassPath != USkeletalMesh::StaticClass()->GetClassPathName()) continue;
		USkeletalMesh* Model = Cast<USkeletalMesh>(Veri.GetAsset());
		if (!Model) continue;
		if (!Govde && Model->GetName().Contains(TEXT("_Body"))) Govde = Model;
		else Diger.Add(Model);
	}
	if (!Govde)
	{
		return;
	}

	GetMesh()->SetSkeletalMesh(Govde);
	for (USkeletalMesh* Model : Diger)
	{
		USkeletalMeshComponent* Parca = NewObject<USkeletalMeshComponent>(this, NAME_None, RF_Transient);
		Parca->SetupAttachment(GetMesh());
		Parca->SetSkeletalMesh(Model);
		Parca->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Parca->RegisterComponent();
		Parca->SetLeaderPoseComponent(GetMesh());
		Parcalar.Add(Parca);
	}
}

UAnimSequence* AKitKarakter::Anim(const TCHAR* Klip)
{
	const FName Ad(Klip);
	if (TObjectPtr<UAnimSequence>* Var = Animler.Find(Ad))
	{
		return *Var;
	}
	// Aktarılan animasyonlar "<glb adı><Klip>" diye adlanıyor (ör. kawaWalk_Loop)
	const FString Onek = FPaths::GetCleanFilename(Kit);
	auto Yukle = [this, &Onek](const FString& KlipAdi)
	{
		const FString Yol = FString::Printf(TEXT("%s/SkeletalMeshes/%s%s.%s%s"), *Kit, *Onek, *KlipAdi, *Onek, *KlipAdi);
		return LoadObject<UAnimSequence>(nullptr, *Yol, nullptr, LOAD_NoWarn | LOAD_Quiet);
	};
	UAnimSequence* Bulunan = Tarz.IsEmpty() ? nullptr : Yukle(Tarz + Klip);
	if (!Bulunan) Bulunan = Yukle(Klip);
	Animler.Add(Ad, Bulunan);
	return Bulunan;
}

void AKitKarakter::Boya(const FLinearColor& Kiyafet, const FLinearColor& Sac)
{
	TArray<USkeletalMeshComponent*> Giysiler;
	GetComponents(Giysiler);
	for (USkeletalMeshComponent* G : Giysiler)
	{
		for (int32 i = 0; i < G->GetNumMaterials(); ++i)
		{
			const UMaterialInterface* M = G->GetMaterial(i);
			const FString Ad = M ? M->GetName() : FString();
			const bool bSac = Ad.Contains(TEXT("Hair"));
			if (!bSac && !Ad.Contains(TEXT("Peasant")) && !Ad.Contains(TEXT("Ranger"))) continue;
			UMaterialInstanceDynamic* D = G->CreateDynamicMaterialInstance(i);
			if (!D) continue;
			D->SetVectorParameterValue(TEXT("BaseColorFactor"), bSac ? Sac : Kiyafet);
			if (bSac)
			{
				// Kitin saçı metal sayılıyor: gökyüzünü yansıtıp ağarmış görünüyordu
				D->SetScalarParameterValue(TEXT("MetallicFactor"), 0.f);
				D->SetScalarParameterValue(TEXT("RoughnessFactor"), 0.7f);
			}
		}
	}
}

float AKitKarakter::HareketAni() const
{
	return GetMesh()->GetPosition();
}

void AKitKarakter::TekSeferlik(const TCHAR* Klip, float Hiz)
{
	if (UAnimSequence* A = Anim(Klip))
	{
		GetMesh()->PlayAnimation(A, false);
		GetMesh()->SetPlayRate(Hiz);
		SuankiAnim = A;
		MesgulSure = A->GetPlayLength() / FMath::Max(Hiz, 0.1f);
	}
}

void AKitKarakter::Dongu(const TCHAR* Klip)
{
	DonguAnim = (Klip && *Klip) ? Anim(Klip) : nullptr;
	if (DonguAnim)
	{
		GetMesh()->PlayAnimation(DonguAnim, true);
		GetMesh()->SetPlayRate(1.f);
		SuankiAnim = DonguAnim;
	}
}

void AKitKarakter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (MesgulSure > 0.f)
	{
		MesgulSure -= DeltaSeconds;
		return;
	}

	// Küçük bedenin adımı da kısa: aynı hızda daha sık adım atar
	const float Hiz = GetVelocity().Size2D() / FMath::Max(0.1f, GetActorScale3D().Z);
	// Döngülü animasyon (halay, sohbet) yürümeye başlayınca biter
	if (DonguAnim)
	{
		if (Hiz < 30.f && !GetCharacterMovement()->IsFalling()) return;
		DonguAnim = nullptr;
	}

	// Hıza göre: dur → bekleme, yavaş → yürüme, normal → koşu, hızlı → depar, havada → zıplama
	const TCHAR* Klip = TEXT("Idle_Loop");
	float OynatmaHizi = 1.f;
	if (GetCharacterMovement()->IsFalling())
	{
		Klip = TEXT("Jump_Loop");
	}
	else if (Hiz > 520.f)
	{
		Klip = TEXT("Sprint_Loop");
		OynatmaHizi = Hiz / KosmaHizi;
	}
	else if (Hiz > 230.f)
	{
		Klip = TEXT("Jog_Fwd_Loop");
		OynatmaHizi = Hiz / 340.f;
	}
	else if (Hiz > 10.f)
	{
		Klip = TEXT("Walk_Loop");
		OynatmaHizi = FMath::Max(0.5f, Hiz / 160.f);
	}

	UAnimSequence* Secilen = Anim(Klip);
	if (Secilen && Secilen != SuankiAnim)
	{
		GetMesh()->PlayAnimation(Secilen, true);
		SuankiAnim = Secilen;
	}
	GetMesh()->SetPlayRate(OynatmaHizi);
}
