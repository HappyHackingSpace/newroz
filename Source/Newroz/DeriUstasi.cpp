#include "DeriUstasi.h"

#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/PlayerController.h"
#include "GorevYoneticisi.h"
#include "HAL/IConsoleManager.h"
#include "KawaCharacter.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"

namespace SancakIci
{
	const TCHAR* const KayitAdi = TEXT("DeriUstasi");

	const FLinearColor Deri(0.16f, 0.07f, 0.03f);
	const FLinearColor AcikDeri(0.3f, 0.15f, 0.07f);
	const FLinearColor KokBoya(0.3f, 0.02f, 0.015f);
	const FLinearColor Ahsap(0.12f, 0.06f, 0.028f);
	const FLinearColor Demir(0.05f, 0.05f, 0.055f);
	const FLinearColor Altin(0.75f, 0.42f, 0.08f);

	// Yerler Veri/hikaye.json'daki plana göre, metre (x, z)
	const FVector2D UstaYeri(38.5, 57);

	struct FMalzemeYeri
	{
		FVector2D Plan;
		const TCHAR* Ad;
	};

	const FMalzemeYeri& Yeri(ESancakAdimi Tur)
	{
		static const FMalzemeYeri DeriYeri{ FVector2D(262, 34), TEXT("Hevsel tabakhanesi") };
		static const FMalzemeYeri BoyaYeri{ FVector2D(6, 29), TEXT("Dört Yol’daki çarşı") };
		static const FMalzemeYeri SapYeri{ FVector2D(28, 57), TEXT("Demirhane") };
		return Tur == ESancakAdimi::Deri ? DeriYeri : Tur == ESancakAdimi::Boya ? BoyaYeri : SapYeri;
	}

	/** Parca'nın kullandığı varlıklar. Kurucuda yüklenir ki pakete de girsinler; dönen dizi onları bellekte tutar. */
	TArray<TObjectPtr<UObject>> Varliklar()
	{
		static ConstructorHelpers::FObjectFinder<UStaticMesh> Kup(TEXT("/Engine/BasicShapes/Cube.Cube"));
		static ConstructorHelpers::FObjectFinder<UStaticMesh> Silindir(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
		static ConstructorHelpers::FObjectFinder<UStaticMesh> Koni(TEXT("/Engine/BasicShapes/Cone.Cone"));
		static ConstructorHelpers::FObjectFinder<UMaterialInterface> Boya(TEXT("/Game/Efektler/Ates/M_Odun.M_Odun"));
		return { Kup.Object.Get(), Silindir.Object.Get(), Koni.Object.Get(), Boya.Object.Get() };
	}

	bool MalzemeMi(ESancakAdimi A)
	{
		return A == ESancakAdimi::Deri || A == ESancakAdimi::Boya || A == ESancakAdimi::Sap;
	}

	/** Motorun hazır şekillerinden, çarpışmasız bir parça. Boyut metre, yer santimetre. */
	UStaticMeshComponent* Parca(AActor* Sahip, const TCHAR* Sekil, const FVector& Boyut, const FVector& Yer, const FRotator& Yon, const FLinearColor& Renk, float Kor = 0.f)
	{
		UStaticMeshComponent* P = NewObject<UStaticMeshComponent>(Sahip);
		P->SetupAttachment(Sahip->GetRootComponent());
		P->SetStaticMesh(FindObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Engine/BasicShapes/%s.%s"), Sekil, Sekil)));
		P->SetRelativeTransform(FTransform(Yon, Yer, Boyut));
		P->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		P->RegisterComponent();
		if (UMaterialInstanceDynamic* Boya = UMaterialInstanceDynamic::Create(FindObject<UMaterialInterface>(nullptr, TEXT("/Game/Efektler/Ates/M_Odun.M_Odun")), Sahip))
		{
			Boya->SetVectorParameterValue(TEXT("Renk"), Renk);
			Boya->SetScalarParameterValue(TEXT("Kor"), Kor);
			P->SetMaterial(0, Boya);
		}
		return P;
	}
}

// ---------------------------------------------------------------- Deri Ustası

ADeriUstasi::ADeriUstasi()
{
	Kit = TEXT("/Game/Karakterler/DeriUstasi/deri_ustasi");
	bSohbetci = true;
}

void ADeriUstasi::BeginPlay()
{
	Super::BeginPlay();
	Ad = TEXT("Deri Ustası");
}

void ADeriUstasi::Etkiles(AKawaCharacter* Kawa)
{
	// Dönüp bakması ve konuşma hareketi halktan herkes gibi; sözü yan görevden gelir
	Super::Etkiles(Kawa);
	USancakGorevi* Gorev = GetWorld()->GetSubsystem<USancakGorevi>();
	if (Kawa && Gorev) Kawa->Soyle(FText::FromString(Ad), Gorev->UstaylaKonus(), 6.f);
}

// ---------------------------------------------------------------- Malzeme

ASancakMalzemesi::ASancakMalzemesi()
{
	PrimaryActorTick.bCanEverTick = true;
	USphereComponent* Alan = CreateDefaultSubobject<USphereComponent>(TEXT("Alan"));
	Alan->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Alan->SetCollisionObjectType(ECC_WorldDynamic);
	Alan->SetCollisionResponseToAllChannels(ECR_Ignore);
	Alan->SetGenerateOverlapEvents(false);
	Alan->SetCanEverAffectNavigation(false);
	Alan->SetSphereRadius(80.f);
	RootComponent = Alan;
	Varliklar = SancakIci::Varliklar();
}

void ASancakMalzemesi::Kur(ESancakAdimi YeniTur)
{
	using namespace SancakIci;
	Tur = YeniTur;
	switch (Tur)
	{
	case ESancakAdimi::Deri:
		// Katlanmış iki post
		Parca(this, TEXT("Cube"), FVector(0.7f, 0.5f, 0.07f), FVector(0, 0, 4), FRotator(0, 12, 0), SancakIci::Deri);
		Parca(this, TEXT("Cube"), FVector(0.62f, 0.46f, 0.07f), FVector(3, 2, 11), FRotator(0, -8, 0), AcikDeri);
		break;
	case ESancakAdimi::Boya:
		// Kök boya çanağı ve kökler
		Parca(this, TEXT("Cylinder"), FVector(0.42f, 0.42f, 0.18f), FVector(0, 0, 9), FRotator::ZeroRotator, Ahsap);
		Parca(this, TEXT("Cylinder"), FVector(0.36f, 0.36f, 0.02f), FVector(0, 0, 18), FRotator::ZeroRotator, KokBoya);
		for (int32 i = 0; i < 4; ++i)
		{
			Parca(this, TEXT("Cylinder"), FVector(0.03f, 0.03f, 0.4f), FVector(38 + i * 5, -8 + i * 5, 3), FRotator(90, 20.f * i, 0), KokBoya * 0.6f);
		}
		break;
	default:
		// Örse dayalı uzun sap
		Parca(this, TEXT("Cylinder"), FVector(0.3f, 0.3f, 0.5f), FVector(0, 0, 25), FRotator::ZeroRotator, Ahsap);
		Parca(this, TEXT("Cylinder"), FVector(0.05f, 0.05f, 2.2f), FVector(22, 0, 106), FRotator(12, 0, 0), AcikDeri);
		break;
	}
	Isaret = Parca(this, TEXT("Cube"), FVector(0.13f), FVector(0, 0, 150), FRotator(45, 0, 45), Altin, 3.f);
	Isaret->SetCastShadow(false);
}

void ASancakMalzemesi::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!Isaret) return;
	Isaret->AddLocalRotation(FRotator(0, 70.f * DeltaSeconds, 0));
	Isaret->SetRelativeLocation(FVector(0, 0, (Tur == ESancakAdimi::Sap ? 245.f : 110.f) + 8.f * FMath::Sin(GetWorld()->GetTimeSeconds() * 2.f)));
}

FText ASancakMalzemesi::EtkilesimYazisi() const
{
	return FText::Format(NSLOCTEXT("Sancak", "Al", "{0} al"), USancakGorevi::MalzemeAdi(Tur));
}

void ASancakMalzemesi::Etkiles(AKawaCharacter* Kawa)
{
	USancakGorevi* Gorev = GetWorld()->GetSubsystem<USancakGorevi>();
	if (!Gorev) return;
	if (Kawa)
	{
		Kawa->Soyle(NSLOCTEXT("Sancak", "Baslik", "Sancağın hazırlanışı"), FText::Format(NSLOCTEXT("Sancak", "Alindi", "{0} alındı."), USancakGorevi::MalzemeAdi(Tur)), 3.f);
	}
	Gorev->MalzemeAlindi(Tur); // Bu aktör burada yok edilir
}

// ---------------------------------------------------------------- Sancak

ASancak::ASancak()
{
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Kok"));
	Varliklar = SancakIci::Varliklar();
}

void ASancak::BeginPlay()
{
	Super::BeginPlay();
	using namespace SancakIci;
	Parcalar.Add(Parca(this, TEXT("Cylinder"), FVector(0.035f, 0.035f, 2.f), FVector(0, 0, 60), FRotator::ZeroRotator, Ahsap));
	Parcalar.Add(Parca(this, TEXT("Cone"), FVector(0.07f, 0.07f, 0.16f), FVector(0, 0, 168), FRotator::ZeroRotator, Demir));
	Parcalar.Add(Parca(this, TEXT("Cylinder"), FVector(0.025f, 0.025f, 0.5f), FVector(0, 0, 150), FRotator(0, 0, 90), Ahsap));
	// Deri önlük: boyalı orta, açık kenar
	Parcalar.Add(Parca(this, TEXT("Cube"), FVector(0.012f, 0.44f, 0.5f), FVector(-3, 0, 124), FRotator(3, 0, 0), KokBoya));
	Parcalar.Add(Parca(this, TEXT("Cube"), FVector(0.016f, 0.44f, 0.05f), FVector(-4, 0, 100), FRotator(3, 0, 0), Altin));
	Parcalar.Add(Parca(this, TEXT("Cube"), FVector(0.016f, 0.1f, 0.1f), FVector(-3.4f, 0, 126), FRotator(3, 0, 45), Altin));
}

void ASancak::Tak(ACharacter* Tasiyan)
{
	// Kemiğin ekseni modele göre değişir: önce dünyada sırta konur, sonra olduğu gibi kemiğe bağlanır
	USkeletalMeshComponent* Govde = Tasiyan->GetMesh();
	SetActorTransform(FTransform(FRotator(-6, 0, -8), FVector(-20, -8, 20)) * Tasiyan->GetActorTransform());
	FName Kemik = NAME_None;
	for (const TCHAR* Aday : { TEXT("spine_03"), TEXT("spine_02"), TEXT("spine_01") })
	{
		if (Govde->DoesSocketExist(Aday))
		{
			Kemik = Aday;
			break;
		}
	}
	AttachToComponent(Govde, FAttachmentTransformRules::KeepWorldTransform, Kemik);
	SetOwner(Tasiyan);
}

// ---------------------------------------------------------------- Yan görev

bool USancakGorevi::DoesSupportWorldType(const EWorldType::Type Tur) const
{
	return Tur == EWorldType::Game || Tur == EWorldType::PIE;
}

FText USancakGorevi::MalzemeAdi(ESancakAdimi Tur)
{
	switch (Tur)
	{
	case ESancakAdimi::Deri: return NSLOCTEXT("Sancak", "Deri", "Deri");
	case ESancakAdimi::Boya: return NSLOCTEXT("Sancak", "Boya", "Kök boya");
	default: return NSLOCTEXT("Sancak", "Sap", "Mızrak sapı");
	}
}

void USancakGorevi::OnWorldBeginPlay(UWorld& Dunya)
{
	Super::OnWorldBeginPlay(Dunya);
	if (UGameplayStatics::DoesSaveGameExist(SancakIci::KayitAdi, 0))
	{
		if (const USancakKaydi* Kayit = Cast<USancakKaydi>(UGameplayStatics::LoadGameFromSlot(SancakIci::KayitAdi, 0)))
		{
			Adim = ESancakAdimi(FMath::Min(uint8(Kayit->Adim), uint8(ESancakAdimi::Bitti)));
		}
	}
}

bool USancakGorevi::IlkGorevBitti() const
{
	const UGameInstance* Oyun = GetWorld()->GetGameInstance();
	const UGorevYoneticisi* Gorevler = Oyun ? Oyun->GetSubsystem<UGorevYoneticisi>() : nullptr;
	return Gorevler && Gorevler->Sayi() > 0 && Gorevler->Sira() > 0;
}

FVector USancakGorevi::Zemin(const FVector2D& Plan) const
{
	const FVector Yer(Plan.X * 100.0, Plan.Y * 100.0, 0);
	TArray<FHitResult> Vuruslar;
	GetWorld()->LineTraceMultiByObjectType(Vuruslar, Yer + FVector(0, 0, 8000), Yer - FVector(0, 0, 8000), FCollisionObjectQueryParams(ECC_WorldStatic));
	// Vuruşlar yukarıdan aşağı sıralı. Çarşının üstü örtülü: en üstteki yüzey çatı olabilir.
	// Üstünde insan boyu boşluk olan en alttaki yüzey zemindir; arazinin yüksekliği ne olursa olsun.
	for (int32 i = Vuruslar.Num() - 1; i > 0; --i)
	{
		if (Vuruslar[i - 1].ImpactPoint.Z - Vuruslar[i].ImpactPoint.Z > 200.0) return Vuruslar[i].ImpactPoint;
	}
	return Vuruslar.IsEmpty() ? Yer : Vuruslar[0].ImpactPoint;
}

void USancakGorevi::AdimaGec(ESancakAdimi Yeni)
{
	Adim = Yeni;
	if (Adim == ESancakAdimi::Baslamadi)
	{
		UGameplayStatics::DeleteGameInSlot(SancakIci::KayitAdi, 0);
	}
	else
	{
		USancakKaydi* Kayit = Cast<USancakKaydi>(UGameplayStatics::CreateSaveGameObject(USancakKaydi::StaticClass()));
		Kayit->Adim = Adim;
		UGameplayStatics::SaveGameToSlot(Kayit, SancakIci::KayitAdi, 0);
	}
	DunyayiKur();
}

/** Dünyadaki aktörleri adıma uydurur: usta, sıradaki malzeme ve biten görevin sancağı. */
void USancakGorevi::DunyayiKur()
{
	UWorld* Dunya = GetWorld();
	FActorSpawnParameters P;
	P.ObjectFlags |= RF_Transient;
	P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;

	if (!Usta.IsValid())
	{
		Usta = Dunya->SpawnActor<ADeriUstasi>(Zemin(SancakIci::UstaYeri) + FVector(0, 0, 95), FRotator(0, 90, 0), P);
	}

	if (Malzeme.IsValid() && Malzeme->GetTur() != Adim) Malzeme->Destroy();
	if (SancakIci::MalzemeMi(Adim) && !Malzeme.IsValid())
	{
		const SancakIci::FMalzemeYeri& Yer = SancakIci::Yeri(Adim);
		Malzeme = Dunya->SpawnActor<ASancakMalzemesi>(Zemin(Yer.Plan), FRotator::ZeroRotator, P);
		if (Malzeme.IsValid()) Malzeme->Kur(Adim);
	}

	const APlayerController* PC = Dunya->GetFirstPlayerController();
	ACharacter* Oyuncu = PC ? Cast<ACharacter>(PC->GetPawn()) : nullptr;
	if (Adim != ESancakAdimi::Bitti)
	{
		if (Sancak.IsValid()) Sancak->Destroy();
	}
	else if (Oyuncu && (!Sancak.IsValid() || Sancak->GetOwner() != Oyuncu))
	{
		if (Sancak.IsValid()) Sancak->Destroy();
		Sancak = Dunya->SpawnActor<ASancak>(P);
		if (Sancak.IsValid()) Sancak->Tak(Oyuncu);
	}
}

void USancakGorevi::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	Sayac -= DeltaTime;
	if (Sayac > 0.f) return;
	Sayac = 0.5f;

	// Görevler baştan başladıysa bu da başa döner
	if (Adim != ESancakAdimi::Baslamadi && !IlkGorevBitti())
	{
		AdimaGec(ESancakAdimi::Baslamadi);
		return;
	}
	DunyayiKur();
}

FText USancakGorevi::UstaylaKonus()
{
	switch (Adim)
	{
	case ESancakAdimi::Baslamadi:
		if (!IlkGorevBitti()) return NSLOCTEXT("Sancak", "Selam", "Hoş geldin. Önlük hazır, al götür; sonra yine uğra, sana bir işim var.");
		AdimaGec(ESancakAdimi::Deri);
		return NSLOCTEXT("Sancak", "Basla", "Bu önlükten sancak olur, ama eksiğim var: deri, kök boya, bir de sağlam sap. Önce Hevsel’deki tabakhaneden deri getir.");
	case ESancakAdimi::Deri: return NSLOCTEXT("Sancak", "DeriBekle", "Deri Hevsel’de, tabakhanede. Yeni Kapı’dan çık, yamaçtan in.");
	case ESancakAdimi::Boya: return NSLOCTEXT("Sancak", "BoyaBekle", "Güzel deri. Şimdi rengi lazım: kök boya Dört Yol’daki çarşıda bulunur.");
	case ESancakAdimi::Sap: return NSLOCTEXT("Sancak", "SapBekle", "Bu kırmızı uzaktan görünür. Bir sap kaldı, demirhanenin önünde duruyor.");
	case ESancakAdimi::Teslim:
		AdimaGec(ESancakAdimi::Bitti);
		return NSLOCTEXT("Sancak", "Bitti", "Oldu işte. Ben diktim, sen taşı: bunu gören yalnız olmadığını bilsin.");
	default: return NSLOCTEXT("Sancak", "Sonra", "Sancak sana yakıştı. Yolun açık olsun.");
	}
}

void USancakGorevi::MalzemeAlindi(ESancakAdimi Tur)
{
	if (Tur != Adim || !SancakIci::MalzemeMi(Adim)) return;
	AdimaGec(ESancakAdimi(uint8(Adim) + 1));
}

FText USancakGorevi::Durum(const AActor* Kimden) const
{
	if (!Kimden || Adim == ESancakAdimi::Bitti || (Adim == ESancakAdimi::Baslamadi && !IlkGorevBitti())) return FText::GetEmpty();
	const AActor* Hedef = SancakIci::MalzemeMi(Adim) ? static_cast<const AActor*>(Malzeme.Get()) : Usta.Get();
	if (!Hedef) return FText::GetEmpty();

	FText Is = NSLOCTEXT("Sancak", "IsBaslat", "Deri Ustası’nın sana bir işi var");
	if (Adim == ESancakAdimi::Teslim) Is = NSLOCTEXT("Sancak", "IsTeslim", "Deri Ustası’na dön");
	else if (Adim != ESancakAdimi::Baslamadi)
	{
		Is = FText::Format(NSLOCTEXT("Sancak", "IsBul", "{0} bul: {1}"), MalzemeAdi(Adim), FText::FromString(SancakIci::Yeri(Adim).Ad));
	}
	const int32 Metre = FMath::RoundToInt32(FVector::Dist2D(Kimden->GetActorLocation(), Hedef->GetActorLocation()) / 100.0);
	return FText::Format(NSLOCTEXT("Sancak", "Satir", "{0} · {1} m"), Is, FText::AsNumber(Metre));
}

#if !UE_BUILD_SHIPPING
namespace SancakIci
{
	FAutoConsoleCommandWithWorld KomutDurum(TEXT("newroz.SancakDurum"), TEXT("Deri Ustası yan görevinin adımını yazar"),
		FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* Dunya)
		{
			const USancakGorevi* G = Dunya ? Dunya->GetSubsystem<USancakGorevi>() : nullptr;
			const APlayerController* PC = Dunya ? Dunya->GetFirstPlayerController() : nullptr;
			if (G && PC) UE_LOG(LogTemp, Display, TEXT("Sancak adım %d: %s"), int32(G->GetAdim()), *G->Durum(PC->GetPawn()).ToString());
		}));
}
#endif
