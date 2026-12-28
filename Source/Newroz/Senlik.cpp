#include "Senlik.h"

#include "BosYer.h"
#include "Combat.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "Engine/StaticMesh.h"
#include "FireJumps.h"
#include "FotografModu.h"
#include "GameFramework/PlayerController.h"
#include "GorevYoneticisi.h"
#include "HalayRound.h"
#include "KawaCharacter.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "NewrozAtesi.h"
#include "NewrozAyarlar.h"
#include "NewrozHUD.h"
#include "PlanData.h"
#include "SahneParca.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundBase.h"
#include "Styling/CoreStyle.h"
#include "UObject/ConstructorHelpers.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SDPIScaler.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

DEFINE_LOG_CATEGORY_STATIC(LogSenlik, Log, All);

namespace SenlikIci
{
	const FLinearColor Altin(1.f, 0.78f, 0.35f);
	// Kıyafet dokusu soluk, çarpınca canlı dursun diye 1'in üstünde
	const FLinearColor Kiyafet[] = {
		{1.9f, 0.28f, 0.22f}, {1.9f, 1.25f, 0.2f}, {0.35f, 1.35f, 0.45f}, {0.3f, 0.65f, 1.9f}, {1.35f, 0.4f, 1.5f}, {1.9f, 0.7f, 0.2f}, {1.8f, 1.75f, 1.6f} };
	const FLinearColor Bez[] = { {0.75f, 0.04f, 0.03f}, {0.85f, 0.5f, 0.03f}, {0.05f, 0.4f, 0.1f}, {0.05f, 0.16f, 0.55f} };
	// Davulcu bu kadar uzaktaki oyuncuya kadar bekler; oyuncu daha uzağa giderse şenlik dağılır
	constexpr double Dagilma = 20000.0;
	constexpr float HalkaBoslugu = 600.f;
	// İki tel arası (sn) ve sekizlik düzen: 2 düm, 1 tek
	constexpr float Adim = 0.28f;
	constexpr int32 Ritim[] = { 2, 0, 1, 2, 2, 0, 1, 1 };
	// Başka bir finalin (son savaş) sürdüğünü gösteren etiket
	const FName SonSavas(TEXT("SonSavas"));
}

ASenlikKisisi::ASenlikKisisi()
{
	static ConstructorHelpers::FObjectFinder<UStaticMesh> S(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> K(TEXT("/Engine/BasicShapes/Cone.Cone"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> M(TEXT("/Game/Efektler/Ates/M_Odun.M_Odun"));
	Silindir = S.Object;
	Koni = K.Object;
	Boya = M.Object;
	DolasmaYaricapi = 700.f;
}

void ASenlikKisisi::BeginPlay()
{
	Super::BeginPlay();

	TArray<USkeletalMeshComponent*> Giysiler;
	GetComponents(Giysiler);
	for (USkeletalMeshComponent* G : Giysiler)
	{
		for (int32 i = 0; i < G->GetNumMaterials(); ++i)
		{
			const UMaterialInterface* M = G->GetMaterial(i);
			// Ten ve saç kendi renginde kalır
			if (!M || !M->GetName().Contains(TEXT("Peasant"))) continue;
			if (UMaterialInstanceDynamic* D = G->CreateDynamicMaterialInstance(i)) D->SetVectorParameterValue(TEXT("BaseColorFactor"), Renk);
		}
	}

	if (Rol == ESenlikRolu::Davulcu)
	{
		// Davul karnının önünde, derileri iki yana bakar
		const FTransform Kasnak(FRotator(0, 0, 90), FVector(34, 0, 6), FVector(0.55, 0.55, 0.34));
		SahneParca::Parca(*this, RootComponent, Silindir, SahneParca::Boyali(this, Boya, FLinearColor(0.28f, 0.07f, 0.03f)), Kasnak, false);
		for (const double Yan : { -18.0, 18.0 })
		{
			const FTransform Deri(FRotator(0, 0, 90), FVector(34, Yan, 6), FVector(0.52, 0.52, 0.015));
			SahneParca::Parca(*this, RootComponent, Silindir, SahneParca::Boyali(this, Boya, FLinearColor(0.75f, 0.62f, 0.42f)), Deri, false);
		}
	}
	else if (Rol == ESenlikRolu::Zurnaci)
	{
		// Zurna ağzından öne ve aşağı uzanır
		const FTransform Boru(FRotator(-65, 0, 0), FVector(36, 0, 48), FVector(0.045, 0.045, 0.4));
		const FTransform Agiz(FRotator(25, 0, 0), FVector(55, 0, 39), FVector(0.13, 0.13, 0.12));
		UMaterialInstanceDynamic* Agac = SahneParca::Boyali(this, Boya, FLinearColor(0.3f, 0.12f, 0.04f));
		SahneParca::Parca(*this, RootComponent, Silindir, Agac, Boru, false);
		SahneParca::Parca(*this, RootComponent, Koni, Agac, Agiz, false);
	}
}

FText ASenlikKisisi::EtkilesimYazisi() const
{
	if (Rol != ESenlikRolu::Davulcu) return Super::EtkilesimYazisi();
	const USenlik* S = GetWorld()->GetSubsystem<USenlik>();
	return FText::FromString(S && S->Acik() ? TEXT("Şenliği bitir") : TEXT("Newroz şenliğini başlat"));
}

void ASenlikKisisi::Etkiles(AKawaCharacter* Kawa)
{
	USenlik* S = GetWorld()->GetSubsystem<USenlik>();
	if (Rol != ESenlikRolu::Davulcu || !S)
	{
		Super::Etkiles(Kawa);
		return;
	}
	const bool bVardi = S->Acik();
	if (bVardi) S->Bitir();
	else S->Baslat();
	if (Kawa && S->Acik() != bVardi)
	{
		Kawa->Soyle(FText::FromString(TEXT("Davulcu")), FText::FromString(bVardi
			? TEXT("Sala din dîsa li vir! (Seneye yine burada!)")
			: TEXT("Newroz pîroz be! Werin govendê! (Newroz kutlu olsun! Halaya gelin!)")), 5.f);
	}
}

ASenlikTezgahi::ASenlikTezgahi()
{
	static ConstructorHelpers::FObjectFinder<UStaticMesh> K(TEXT("/Engine/BasicShapes/Cube.Cube"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> S(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> M(TEXT("/Game/Efektler/Ates/M_Odun.M_Odun"));
	Kup = K.Object;
	Silindir = S.Object;
	Boya = M.Object;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Kok"));
}

void ASenlikTezgahi::BeginPlay()
{
	Super::BeginPlay();
	using namespace SahneParca;
	UMaterialInstanceDynamic* Agac = Boyali(this, Boya, FLinearColor(0.2f, 0.1f, 0.045f));
	UMaterialInstanceDynamic* Tente = Boyali(this, Boya, TenteRengi);
	UMaterialInstanceDynamic* Beyaz = Boyali(this, Boya, FLinearColor(0.7f, 0.65f, 0.55f));
	UMaterialInstanceDynamic* Bakir = Boyali(this, Boya, FLinearColor(0.5f, 0.2f, 0.08f));
	UMaterialInstanceDynamic* Lezzet = Boyali(this, Boya, YemekRengi);

	// Masa: önü +X, satıcı arkada durur
	Parca(*this, RootComponent, Kup, Agac, FTransform(FRotator::ZeroRotator, FVector(0, 0, 45), FVector(0.8, 2.2, 0.9)), true);
	Parca(*this, RootComponent, Kup, Beyaz, FTransform(FRotator::ZeroRotator, FVector(2, 0, 92), FVector(0.9, 2.3, 0.03)), false);
	for (const double X : { -45.0, 45.0 })
	{
		for (const double Y : { -108.0, 108.0 })
		{
			Parca(*this, RootComponent, Silindir, Agac, FTransform(FRotator::ZeroRotator, FVector(X, Y, 115), FVector(0.07, 0.07, 2.3)), false);
		}
	}
	// Tente yol yol, öne eğik
	for (int32 i = 0; i < 6; ++i)
	{
		Parca(*this, RootComponent, Kup, i % 2 ? Beyaz : Tente, FTransform(FRotator(-14, 0, 0), FVector(10, -100 + i * 40, 236), FVector(1.7, 0.4, 0.03)), false);
	}
	for (int32 i = 0; i < 3; ++i)
	{
		const FVector Tepsi(8, -68 + i * 68, 95);
		Parca(*this, RootComponent, Silindir, Bakir, FTransform(FRotator::ZeroRotator, Tepsi, FVector(0.5, 0.5, 0.03)), false);
		for (int32 j = 0; j < 5; ++j)
		{
			const FVector Lokma = Tepsi + FRotator(0, j * 72, 0).Vector() * 13.0 + FVector(0, 0, 5);
			Parca(*this, RootComponent, Silindir, Lezzet, FTransform(FRotator::ZeroRotator, Lokma, FVector(0.11, 0.11, 0.08)), false);
		}
	}
}

FText ASenlikTezgahi::EtkilesimYazisi() const
{
	return FText::FromString(FString::Printf(TEXT("%s: tadına bak"), *Yemek));
}

void ASenlikTezgahi::Etkiles(AKawaCharacter* Kawa)
{
	// Can bir kere dolar, yoksa tezgâh bedava şifa yeri oluyor
	UCombat* Can = GetWorld()->GetSubsystem<UCombat>();
	if (Can && !bTadildi) Can->Mend(25.f);
	bTadildi = true;
	if (Kawa) Kawa->Soyle(FText::FromString(Satici), FText::FromString(Soz), 5.f);
	if (USenlik* S = GetWorld()->GetSubsystem<USenlik>()) S->Tadildi(*this);
}

ASenlikFlamalari::ASenlikFlamalari()
{
	static ConstructorHelpers::FObjectFinder<UStaticMesh> K(TEXT("/Engine/BasicShapes/Cube.Cube"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> S(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> M(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	Boya = M.Object;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Kok"));
	const auto Yap = [this](const FString& Ad, UStaticMesh* Sekil)
	{
		UInstancedStaticMeshComponent* C = CreateDefaultSubobject<UInstancedStaticMeshComponent>(*Ad);
		C->SetupAttachment(RootComponent);
		C->SetStaticMesh(Sekil);
		C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		return C;
	};
	Direk = Yap(TEXT("Direk"), S.Object);
	for (int32 i = 0; i < UE_ARRAY_COUNT(SenlikIci::Bez); ++i)
	{
		Flama.Add(Yap(FString::Printf(TEXT("Flama%d"), i), K.Object));
		Flama[i]->SetCastShadow(false);
	}
}

void ASenlikFlamalari::As(const TArray<FVector>& Direkler)
{
	Direk->SetMaterial(0, SahneParca::Boyali(this, Boya, FLinearColor(0.2f, 0.1f, 0.045f), TEXT("Color")));
	for (int32 i = 0; i < Flama.Num(); ++i) Flama[i]->SetMaterial(0, SahneParca::Boyali(this, Boya, SenlikIci::Bez[i], TEXT("Color")));

	const FVector Tepe(0, 0, 420);
	for (const FVector& D : Direkler) Direk->AddInstance(FTransform(FRotator::ZeroRotator, D + Tepe * 0.5, FVector(0.09, 0.09, 4.2)), true);
	int32 Sira = 0;
	for (int32 i = 0; i < Direkler.Num(); ++i)
	{
		const FVector A = Direkler[i] + Tepe;
		const FVector B = Direkler[(i + 1) % Direkler.Num()] + Tepe;
		const int32 Adet = FMath::Clamp(FMath::RoundToInt32(FVector::Dist(A, B) / 70.0), 2, 24);
		const double Yon = (B - A).Rotation().Yaw;
		for (int32 j = 1; j < Adet; ++j)
		{
			const double U = double(j) / Adet;
			// İp ortada sarkar
			const FVector P = FMath::Lerp(A, B, U) - FVector(0, 0, 4.0 * U * (1.0 - U) * 70.0 + 16.0);
			Flama[Sira++ % Flama.Num()]->AddInstance(FTransform(FRotator(0, Yon, FMath::Sin(j * 2.1) * 9.0), P, FVector(0.26, 0.012, 0.34)), true);
		}
	}
}

bool USenlik::DoesSupportWorldType(const EWorldType::Type Type) const
{
	return Type == EWorldType::Game || Type == EWorldType::PIE;
}

void USenlik::OnWorldBeginPlay(UWorld& Dunya)
{
	Super::OnWorldBeginPlay(Dunya);
	Dum = LoadObject<USoundBase>(nullptr, TEXT("/Game/Sesler/S_Dum.S_Dum"));
	Tek = LoadObject<USoundBase>(nullptr, TEXT("/Game/Sesler/S_Tek.S_Tek"));
	Uzaklik = NewObject<USoundAttenuation>(this);
	Uzaklik->Attenuation.AttenuationShapeExtents = FVector(600.f);
	Uzaklik->Attenuation.FalloffDistance = 5000.f;
	if (UGameViewportClient* Ekran = Dunya.GetGameViewport())
	{
		Pencere = PencereKur();
		Ekran->AddViewportWidgetContent(Pencere.ToSharedRef(), 4);
	}
}

void USenlik::Deinitialize()
{
	UGameViewportClient* Ekran = GetWorld() ? GetWorld()->GetGameViewport() : nullptr;
	if (Pencere && Ekran) Ekran->RemoveViewportWidgetContent(Pencere.ToSharedRef());
	Pencere.Reset();
	Super::Deinitialize();
}

bool USenlik::HikayeBitti() const
{
	const UGameInstance* Oyun = GetWorld()->GetGameInstance();
	const UGorevYoneticisi* Gorevler = Oyun ? Oyun->GetSubsystem<UGorevYoneticisi>() : nullptr;
	if (!Gorevler || !Gorevler->HepsiBitti()) return false;
	for (TActorIterator<AActor> It(GetWorld()); It; ++It)
	{
		if (It->ActorHasTag(SenlikIci::SonSavas)) return false;
	}
	return true;
}

ASenlikKisisi* USenlik::KisiKoy(const FVector& Zemin, const FVector& Bak, ESenlikRolu Rol, int32 No)
{
	const bool bKadin = Rol == ESenlikRolu::Halk && No % 2 == 0;
	const FTransform T(FRotator(0, (Bak - Zemin).Rotation().Yaw, 0), Zemin + FVector(0, 0, 95));
	ASenlikKisisi* Kisi = GetWorld()->SpawnActorDeferred<ASenlikKisisi>(ASenlikKisisi::StaticClass(), T, nullptr, nullptr,
		ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn);
	if (!Kisi) return nullptr;
	Kisi->Kit = bKadin ? TEXT("/Game/Karakterler/HalkKadin/halk_kadin") : TEXT("/Game/Karakterler/HalkErkek/halk_erkek");
	Kisi->bKadin = bKadin;
	Kisi->bSohbetci = Rol != ESenlikRolu::Halk;
	Kisi->Rol = Rol;
	Kisi->Renk = SenlikIci::Kiyafet[No % UE_ARRAY_COUNT(SenlikIci::Kiyafet)];
	Kisi->FinishSpawning(T);
	return Kisi;
}

void USenlik::DavulcuyuKoy()
{
	const TSharedPtr<FJsonObject> Plan = PlanData::Read(TEXT("harita.json"));
	const TSharedPtr<FJsonObject>* Yerler = nullptr;
	const TSharedPtr<FJsonObject>* DortYol = nullptr;
	if (!Plan || !Plan->TryGetObjectField(TEXT("yerler"), Yerler) || !(*Yerler)->TryGetObjectField(TEXT("dortYol"), DortYol))
	{
		bYerYok = true;
		return;
	}
	const FVector Orta = PlanData::Point(**DortYol, 0.0);
	// Atlama ateşlerinin üstüne kurulmasın
	const auto Uygun = [this](const FVector& Yer)
	{
		for (TActorIterator<ANewrozAtesi> It(GetWorld()); It; ++It)
		{
			if (FVector::Dist2D(It->GetActorLocation(), Yer) < 1100.0) return false;
		}
		return true;
	};
	TOptional<FVector> Yer = BosYer::Ara(*GetWorld(), Orta, SenlikIci::HalkaBoslugu, 4000.0, Uygun);
	if (!Yer) Yer = BosYer::Ara(*GetWorld(), Orta, 260.f, 4000.0, Uygun);
	if (!Yer)
	{
		bYerYok = true;
		UE_LOG(LogSenlik, Warning, TEXT("Dört Yol'da şenlik için boş yer yok"));
		return;
	}
	Meydan = *Yer;
	const TOptional<FVector> Ayak = BosYer::Ara(*GetWorld(), Meydan + FVector(620, 0, 0), 60.f, 500.0, [this](const FVector& P) { return FVector::Dist2D(P, Meydan) > 480.0; });
	Davulcu = KisiKoy(Ayak.Get(Meydan + FVector(500, 0, 0)), Meydan, ESenlikRolu::Davulcu, 0);
	UE_LOG(LogSenlik, Log, TEXT("Davulcu Dört Yol'da bekliyor, meydan %s"), *Meydan.ToCompactString());
	Duyur(TEXT("Dört Yol’da davulcu Newroz şenliği için seni bekliyor"), 9.f);
}

void USenlik::Baslat()
{
	if (bAcik || !Davulcu.IsValid()) return;
	bAcik = true;
	bTamam = bHalay = false;
	AtlayisSayisi = 0;
	const UFireJumps* Atlama = GetWorld()->GetSubsystem<UFireJumps>();
	bAtlanabilir = Atlama && Atlama->FiresOut() > 0;
	OncekiSeri = Atlama ? Atlama->Streak() : 0;

	const FTransform AtesYeri(Meydan);
	ANewrozAtesi* A = GetWorld()->SpawnActorDeferred<ANewrozAtesi>(ANewrozAtesi::StaticClass(), AtesYeri, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (A)
	{
		A->Boyut = 1.5f;
		A->CagirmaYaricapi = 2500.f;
		A->FinishSpawning(AtesYeri);
		Ates = A;
		Kurulan.Add(A);
	}

	// Kalabalık halkanın biraz dışında durur, ateş yanınca yerini alır
#if PLATFORM_ANDROID || PLATFORM_IOS
	constexpr int32 Kisi = KalabalikTelefon;
#else
	constexpr int32 Kisi = KalabalikBilgisayar;
#endif
	for (int32 i = 0; i < Kisi; ++i)
	{
		const FVector Yer = Meydan + FRotator(0, 360.0 * i / Kisi, 0).Vector() * (560.0 + 90.0 * (i % 3));
		if (const TOptional<FVector> Z = BosYer::Zemin(*GetWorld(), Yer, 45.f)) Kurulan.Add(KisiKoy(*Z, Meydan, ESenlikRolu::Halk, i));
	}
	if (A) A->Yak();

	// Zurnacı davulcunun yanında; ateş yandıktan sonra gelir ki halkaya karışmasın
	const FVector Yan = FVector::CrossProduct(FVector::UpVector, (Meydan - Davulcu->GetActorLocation()).GetSafeNormal2D());
	Kurulan.Add(KisiKoy(Davulcu->GetActorLocation() + Yan * 130.0 - FVector(0, 0, 90), Meydan, ESenlikRolu::Zurnaci, 1));
	Davulcu->HalayaKatil(true, A);
	Davulcu->HalayaKatil(false, nullptr);

	const TSharedPtr<FJsonObject> Veri = PlanData::Read(TEXT("senlik.json"));
	const TArray<TSharedPtr<FJsonValue>>* Liste = nullptr;
	if (Veri && Veri->TryGetArrayField(TEXT("tezgahlar"), Liste))
	{
		const auto Renk = [](const FJsonObject& O, const TCHAR* Ad, const FLinearColor& Yoksa)
		{
			const TArray<TSharedPtr<FJsonValue>>* R = nullptr;
			if (!O.TryGetArrayField(Ad, R) || R->Num() < 3)
			{
				UE_LOG(LogSenlik, Warning, TEXT("senlik.json: \"%s\" üç sayı olmalı, varsayılan renk kullanılıyor"), Ad);
				return Yoksa;
			}
			return FLinearColor((*R)[0]->AsNumber(), (*R)[1]->AsNumber(), (*R)[2]->AsNumber());
		};
		for (int32 i = 0; i < Liste->Num(); ++i)
		{
			const FJsonObject& O = *(*Liste)[i]->AsObject();
			const FVector Aranan = Meydan + FRotator(0, 100.0 + 80.0 * i, 0).Vector() * 1150.0;
			const TOptional<FVector> Yer = BosYer::Ara(*GetWorld(), Aranan, 150.f, 1500.0, [this](const FVector& P)
			{
				if (FVector::Dist2D(P, Meydan) < 950.0 || FVector::Dist2D(P, Davulcu->GetActorLocation()) < 400.0) return false;
				for (const TWeakObjectPtr<ASenlikTezgahi>& T : Tezgahlar)
				{
					if (T.IsValid() && FVector::Dist2D(T->GetActorLocation(), P) < 450.0) return false;
				}
				for (TActorIterator<ANewrozAtesi> It(GetWorld()); It; ++It)
				{
					if (FVector::Dist2D(It->GetActorLocation(), P) < 450.0) return false;
				}
				return true;
			});
			if (!Yer) continue;
			const FTransform T(FRotator(0, (Meydan - *Yer).Rotation().Yaw, 0), *Yer);
			ASenlikTezgahi* Tezgah = GetWorld()->SpawnActorDeferred<ASenlikTezgahi>(ASenlikTezgahi::StaticClass(), T, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
			if (!Tezgah) continue;
			Tezgah->Yemek = O.GetStringField(TEXT("yemek"));
			Tezgah->Satici = O.GetStringField(TEXT("satici"));
			Tezgah->Soz = O.GetStringField(TEXT("soz"));
			Tezgah->TenteRengi = Renk(O, TEXT("tente"), Tezgah->TenteRengi);
			Tezgah->YemekRengi = Renk(O, TEXT("renk"), Tezgah->YemekRengi);
			Tezgah->FinishSpawning(T);
			Tezgahlar.Add(Tezgah);
			Kurulan.Add(Tezgah);
		}
	}

	TArray<FVector> Direkler;
	for (int32 i = 0; i < 5; ++i)
	{
		const FVector Yer = Meydan + FRotator(0, 36.0 + 72.0 * i, 0).Vector() * 820.0;
		if (const TOptional<FVector> Z = BosYer::Zemin(*GetWorld(), Yer, 35.f)) Direkler.Add(*Z);
	}
	if (Direkler.Num() >= 3)
	{
		ASenlikFlamalari* F = GetWorld()->SpawnActor<ASenlikFlamalari>(Meydan, FRotator::ZeroRotator);
		F->As(Direkler);
		Kurulan.Add(F);
	}
	UE_LOG(LogSenlik, Log, TEXT("Şenlik başladı: %d tezgâh, %d direk, atlama %d"), Tezgahlar.Num(), Direkler.Num(), bAtlanabilir);
}

void USenlik::Bitir()
{
	if (!bAcik) return;
	bAcik = false;
	if (Ates.IsValid())
	{
		// Ateşin topladığı mahalleli işine döner
		for (TActorIterator<AHalkKarakteri> It(GetWorld()); It; ++It)
		{
			if (Kurulan.Contains(*It) || *It == Davulcu.Get() || FVector::Dist2D(It->GetActorLocation(), Ates->GetActorLocation()) > Ates->CagirmaYaricapi) continue;
			It->HalayaKatil(true, nullptr);
			It->HalayaKatil(false, nullptr);
		}
	}
	for (const TWeakObjectPtr<AActor>& K : Kurulan)
	{
		if (K.IsValid()) K->Destroy();
	}
	Kurulan.Reset();
	Tezgahlar.Reset();
	UE_LOG(LogSenlik, Log, TEXT("Şenlik bitti (tamam %d)"), bTamam);
}

int32 USenlik::Tadilan() const
{
	int32 N = 0;
	for (const TWeakObjectPtr<ASenlikTezgahi>& T : Tezgahlar) N += T.IsValid() && T->bTadildi;
	return N;
}

void USenlik::Tadildi(const ASenlikTezgahi& Tezgah)
{
	UE_LOG(LogSenlik, Log, TEXT("Tadıldı: %s (%d/%d)"), *Tezgah.Yemek, Tadilan(), Tezgahlar.Num());
}

void USenlik::Duyur(const FString& Ne, float Sure)
{
	Yazi = FText::FromString(Ne);
	YaziSuresi = Sure;
}

TOptional<double> USenlik::DavulVurusu(const AActor* At) const
{
	if (!bAcik || !Davulcu.IsValid() || !At || Ates.Get() != At) return {};
	// Davul adımın iki katı hızda vuruyor
	return (VurusNo - Vurus / SenlikIci::Adim) * 0.5;
}

void USenlik::Cal(float DeltaTime)
{
	// Halay oyununun kendi davulu var, ikisi üst üste binmesin
	const UHalayRound* Halay = GetWorld()->GetSubsystem<UHalayRound>();
	if (!Davulcu.IsValid() || (Halay && Halay->Dancing())) return;
	Vurus -= DeltaTime;
	if (Vurus > 0.f) return;
	Vurus = FMath::Max(Vurus + SenlikIci::Adim, 0.f);
	const int32 Ses = SenlikIci::Ritim[VurusNo++ % UE_ARRAY_COUNT(SenlikIci::Ritim)];
	if (USoundBase* S = Ses == 2 ? Dum : Ses == 1 ? Tek : nullptr)
	{
		UGameplayStatics::PlaySoundAtLocation(this, S, Davulcu->GetActorLocation(), 0.8f, 1.f, 0.f, Uzaklik);
	}
}

void USenlik::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	const APlayerController* PC = GetWorld()->GetFirstPlayerController();
	const AKawaCharacter* Kawa = PC ? Cast<AKawaCharacter>(PC->GetPawn()) : nullptr;
	const ANewrozHUD* Hud = PC ? Cast<ANewrozHUD>(PC->GetHUD()) : nullptr;
	bGizli = !Hud || !Hud->bShowHUD || Hud->EkraniKapliyor();
	// Ekran gizliyken (jenerik, fotoğraf modu) yazı beklesin, açılınca kaldığı yerden okunur
	if (!bGizli) YaziSuresi = FMath::Max(0.f, YaziSuresi - DeltaTime);
	if (!Kawa) return;

	// Hikâyenin durumu saniyede bir bakılsa yeter
	if ((Kontrol -= DeltaTime) <= 0.f)
	{
		Kontrol = 1.f;
		const bool bBitti = HikayeBitti();
		if (bBitti && !Davulcu.IsValid() && !bYerYok) DavulcuyuKoy();
		if (!bBitti && Davulcu.IsValid())
		{
			// Hikâye baştan başladı
			Bitir();
			Davulcu->Destroy();
		}
		if (bAcik && FVector::Dist2D(Kawa->GetActorLocation(), Meydan) > SenlikIci::Dagilma) Bitir();
	}
	if (!bAcik) return;

	Cal(DeltaTime);
	if (const UFireJumps* Atlama = GetWorld()->GetSubsystem<UFireJumps>())
	{
		if (Atlama->Streak() > OncekiSeri) ++AtlayisSayisi;
		OncekiSeri = Atlama->Streak();
	}
	const UHalayRound* Halay = GetWorld()->GetSubsystem<UHalayRound>();
	bHalay = bHalay || (Halay && Halay->Dancing() && Halay->Clock() > 6.0);

	if (!bTamam && bHalay && Tadilan() == Tezgahlar.Num() && (!bAtlanabilir || AtlayisSayisi >= AtlayisHedefi))
	{
		bTamam = true;
		Duyur(TEXT("Newroz pîroz be! Şenliğin tadını çıkardın"), 7.f);
		UE_LOG(LogSenlik, Log, TEXT("Şenlikte hepsi yapıldı"));
	}
}

FText USenlik::Panel(int32 Satir) const
{
	const auto Durum = [](const TCHAR* Ad, int32 Kac, int32 Hedef)
	{
		return FText::FromString(Kac >= Hedef ? FString::Printf(TEXT("%s · tamam"), Ad) : FString::Printf(TEXT("%s · %d/%d"), Ad, Kac, Hedef));
	};
	switch (Satir)
	{
	case 0: return Durum(TEXT("Ateşten atla"), AtlayisSayisi, AtlayisHedefi);
	case 1: return Durum(TEXT("Halaya gir"), bHalay, 1);
	default: return Durum(TEXT("Yemeklerin tadına bak"), Tadilan(), Tezgahlar.Num());
	}
}

TSharedRef<SWidget> USenlik::PencereKur()
{
	const TWeakObjectPtr<USenlik> Ben(this);
	const FSlateBrush* Duz = FCoreStyle::Get().GetBrush("WhiteBrush");
	const TSharedRef<SVerticalBox> Satirlar = SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight()
		[
			SNew(STextBlock).Font(FCoreStyle::GetDefaultFontStyle("Bold", 16)).ColorAndOpacity(SenlikIci::Altin).Text(FText::FromString(TEXT("NEWROZ ŞENLİĞİ")))
		];
	for (int32 i = 0; i < 3; ++i)
	{
		Satirlar->AddSlot().AutoHeight().Padding(FMargin(0, 5, 0, 0))
		[
			SNew(STextBlock).Font(FCoreStyle::GetDefaultFontStyle("Regular", 14))
			.Visibility_Lambda([Ben, i] { return i > 0 || (Ben.IsValid() && Ben->bAtlanabilir) ? EVisibility::HitTestInvisible : EVisibility::Collapsed; })
			.Text_Lambda([Ben, i] { return Ben.IsValid() ? Ben->Panel(i) : FText::GetEmpty(); })
		];
	}
	return SNew(SDPIScaler).Visibility(EVisibility::HitTestInvisible)
		.DPIScale_Lambda([Ben]
		{
			FVector2D Boyut(1920, 1080);
			if (Ben.IsValid() && Ben->GetWorld() && Ben->GetWorld()->GetGameViewport()) Ben->GetWorld()->GetGameViewport()->GetViewportSize(Boyut);
			return FMath::Clamp(float(Boyut.Y / 1080.0), 0.6f, 2.f);
		})
		[
			SNew(SOverlay)
			.Visibility_Lambda([Ben] { return Ben.IsValid() && !Ben->bGizli ? EVisibility::HitTestInvisible : EVisibility::Collapsed; })
			+ SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Top).Padding(FMargin(20, 345, 0, 0))
			[
				SNew(SBorder).BorderImage(Duz).BorderBackgroundColor(FLinearColor(0, 0, 0, 0.45f)).Padding(FMargin(16, 12))
				.Visibility_Lambda([Ben] { return Ben.IsValid() && Ben->bAcik ? EVisibility::HitTestInvisible : EVisibility::Collapsed; })
				[
					Satirlar
				]
			]
			+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Top).Padding(FMargin(0, 210, 0, 0))
			[
				SNew(SBorder).BorderImage(Duz).BorderBackgroundColor(FLinearColor(0.02f, 0.02f, 0.02f, 0.6f)).Padding(FMargin(20, 10))
				.Visibility_Lambda([Ben] { return Ben.IsValid() && Ben->YaziSuresi > 0.f ? EVisibility::HitTestInvisible : EVisibility::Collapsed; })
				[
					SNew(STextBlock).Font_Lambda([] { return FCoreStyle::GetDefaultFontStyle("Bold", FMath::RoundToInt32(18 * UNewrozAyarlar::AltyaziOlcegi())); }).ColorAndOpacity(SenlikIci::Altin).WrapTextAt(1100.f).Justification(ETextJustify::Center)
					.Text_Lambda([Ben] { return Ben.IsValid() ? Ben->Yazi : FText::GetEmpty(); })
				]
			]
		];
}
