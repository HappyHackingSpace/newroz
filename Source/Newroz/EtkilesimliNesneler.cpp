#include "EtkilesimliNesneler.h"

#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/OverlapResult.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "KawaCharacter.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "NesneSesi.h"
#include "UObject/ConstructorHelpers.h"

namespace NesneIci
{
	const FLinearColor Bazalt(0.05f, 0.048f, 0.046f);
	const FLinearColor Ahsap(0.12f, 0.06f, 0.028f);
	const FLinearColor KoyuAhsap(0.06f, 0.032f, 0.016f);
	const FLinearColor Demir(0.03f, 0.03f, 0.032f);
	const FLinearColor IpRengi(0.3f, 0.22f, 0.12f);
	const FLinearColor SuRengi(0.02f, 0.07f, 0.09f);
	const FLinearColor Bakir(0.45f, 0.15f, 0.055f);
	const FLinearColor Kalay(0.36f, 0.35f, 0.33f);

	// Kuyunun ölçüleri (cm)
	constexpr float BilezikYaricapi = 240.f;
	constexpr float BilezikBoyu = 100.f;
	constexpr float SuYuksekligi = 60.f;
	constexpr float CikrikYuksekligi = 250.f;
	constexpr float KovaUstte = 165.f;
	constexpr float KovaAltta = 50.f;
	constexpr float InisSuresi = 1.6f;
	constexpr float DolmaSuresi = 0.5f;
	constexpr float CikisSuresi = 2.2f;

	// Han kapısının ölçüleri (cm): kemer 4,4 m, kemerin düz kısmı 3,75 m
	constexpr float KemerEni = 440.f;
	constexpr float KanatBoyu = 360.f;
	constexpr float KanatKalinligi = 14.f;
	constexpr float AcikAci = 100.f;
	constexpr float KapiHizi = 85.f;

	constexpr int32 KapSayisi = 4;
	constexpr float SallanmaSuresi = 1.4f;
}

// ---------------------------------------------------------------- Ortak

AEtkilesimliNesne::AEtkilesimliNesne()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Kok"));

	static ConstructorHelpers::FObjectFinder<UStaticMesh> KupM(TEXT("/Engine/BasicShapes/Cube.Cube"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> SilindirM(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> KureM(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> BoyaM(TEXT("/Game/Efektler/Ates/M_Odun.M_Odun"));
	Kup = KupM.Object;
	Silindir = SilindirM.Object;
	Kure = KureM.Object;
	Boya = BoyaM.Object;

	Alan = CreateDefaultSubobject<USphereComponent>(TEXT("Alan"));
	Alan->SetupAttachment(RootComponent);
	Alan->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Alan->SetCollisionObjectType(ECC_WorldDynamic);
	Alan->SetCollisionResponseToAllChannels(ECR_Ignore);
	Alan->SetGenerateOverlapEvents(false);
	Alan->SetCanEverAffectNavigation(false);
	Alan->SetSphereRadius(100.f);
}

UStaticMeshComponent* AEtkilesimliNesne::Parca(const TCHAR* Ad, UStaticMesh* Sekil, USceneComponent* Ust, const FVector& Boyut, const FVector& Yer,
	const FLinearColor& Renk, bool bKati)
{
	UStaticMeshComponent* P = CreateDefaultSubobject<UStaticMeshComponent>(Ad);
	P->SetupAttachment(Ust);
	P->SetStaticMesh(Sekil);
	P->SetMaterial(0, Boya);
	P->SetRelativeLocation(Yer);
	P->SetRelativeScale3D(Boyut);
	if (bKati)
	{
		P->SetCollisionProfileName(TEXT("BlockAllDynamic"));
		// Kamera ince kanada ve direğe takılıp sıçramasın
		P->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
	}
	else
	{
		P->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}
	Parcalar.Add(P);
	Renkler.Add(Renk);
	return P;
}

void AEtkilesimliNesne::BeginPlay()
{
	Super::BeginPlay();

	// Şehrin içi düz: tepeden değil göz hizasından bakılır ki çatıya oturmasın
	const FVector Olcu = GetActorTransform().TransformPosition(ZeminNoktasi);
	FCollisionQueryParams Ayar;
	Ayar.AddIgnoredActor(this);
	FHitResult Zemin;
	if (GetWorld()->LineTraceSingleByObjectType(Zemin, Olcu + FVector(0, 0, 150), Olcu - FVector(0, 0, 3000), FCollisionObjectQueryParams(ECC_WorldStatic), Ayar))
	{
		const FVector Yer = GetActorLocation();
		SetActorLocation(FVector(Yer.X, Yer.Y, Zemin.ImpactPoint.Z));
	}

	// Aynı renkteki parçalar tek malzemeyi paylaşır
	TArray<TPair<FLinearColor, UMaterialInstanceDynamic*>> Boyalar;
	for (int32 i = 0; i < Parcalar.Num() && i < Renkler.Num(); ++i)
	{
		TPair<FLinearColor, UMaterialInstanceDynamic*>* Bulunan = Boyalar.FindByPredicate([&](const TPair<FLinearColor, UMaterialInstanceDynamic*>& B) { return B.Key == Renkler[i]; });
		if (!Bulunan)
		{
			UMaterialInstanceDynamic* Yeni = UMaterialInstanceDynamic::Create(Boya, this);
			Yeni->SetVectorParameterValue(TEXT("Renk"), Renkler[i]);
			Bulunan = &Boyalar.Emplace_GetRef(Renkler[i], Yeni);
		}
		Parcalar[i]->SetMaterial(0, Bulunan->Value);
	}
}

void AEtkilesimliNesne::YapiyiGizle()
{
	for (UStaticMeshComponent* P : Yapi)
	{
		P->SetVisibility(false);
		P->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}
}

bool AEtkilesimliNesne::DuvarVar(const FVector& Bas, const FVector& Son) const
{
	FCollisionQueryParams Ayar;
	Ayar.AddIgnoredActor(this);
	FHitResult Carpma;
	const FTransform& Yer = GetActorTransform();
	return GetWorld()->LineTraceSingleByObjectType(Carpma, Yer.TransformPosition(Bas), Yer.TransformPosition(Son), FCollisionObjectQueryParams(ECC_WorldStatic), Ayar);
}

// ---------------------------------------------------------------- Kuyu

AKuyu::AKuyu()
{
	using namespace NesneIci;
	Alan->SetSphereRadius(BilezikYaricapi);
	ZeminNoktasi = FVector(0, BilezikYaricapi + 80.f, 0);

	// Bilezik: on iki bazalt blok
	constexpr int32 Blok = 12;
	constexpr float Kalinlik = 40.f;
	const float Orta = BilezikYaricapi - Kalinlik / 2;
	const float En = 2 * Orta * FMath::Tan(UE_PI / Blok) + 12.f;
	for (int32 i = 0; i < Blok; ++i)
	{
		const float Derece = 360.f * i / Blok;
		UStaticMeshComponent* B = Parca(*FString::Printf(TEXT("Bilezik%d"), i), Kup, RootComponent, FVector(Kalinlik, En, BilezikBoyu) / 100.f,
			FRotator(0, Derece, 0).Vector() * Orta + FVector(0, 0, BilezikBoyu / 2), Bazalt, true);
		B->SetRelativeRotation(FRotator(0, Derece, 0));
		Yapi.Add(B);
	}
	Yapi.Add(Parca(TEXT("Su"), Silindir, RootComponent, FVector(4.1f, 4.1f, 0.05f), FVector(0, 0, SuYuksekligi), SuRengi));
	for (const int32 Yan : { -1, 1 })
	{
		Yapi.Add(Parca(Yan < 0 ? TEXT("DirekSol") : TEXT("DirekSag"), Silindir, RootComponent, FVector(0.3f, 0.3f, 3.4f), FVector(Yan * 210.f, 0, 210), Ahsap, true));
	}
	Yapi.Add(Parca(TEXT("Kiris"), Kup, RootComponent, FVector(4.6f, 0.3f, 0.3f), FVector(0, 0, 370), Ahsap));

	UStaticMeshComponent* Mil = Parca(TEXT("Cikrik"), Silindir, RootComponent, FVector(0.2f, 0.2f, 4.5f), FVector(0, 0, CikrikYuksekligi), KoyuAhsap);
	Mil->SetRelativeRotation(FRotator(90, 0, 0));
	Kol = CreateDefaultSubobject<USceneComponent>(TEXT("Kol"));
	Kol->SetupAttachment(RootComponent);
	Kol->SetRelativeLocation(FVector(230, 0, CikrikYuksekligi));
	Parca(TEXT("KolUzun"), Kup, Kol, FVector(0.05f, 0.06f, 0.5f), FVector(0, 0, 22), Demir);
	Parca(TEXT("KolTutma"), Kup, Kol, FVector(0.24f, 0.06f, 0.06f), FVector(12, 0, 46), KoyuAhsap);

	Ip = Parca(TEXT("Ip"), Silindir, RootComponent, FVector(0.04f, 0.04f, 1.f), FVector(0, 0, 200), IpRengi);
	Kova = CreateDefaultSubobject<USceneComponent>(TEXT("Kova"));
	Kova->SetupAttachment(RootComponent);
	Parca(TEXT("KovaGovde"), Silindir, Kova, FVector(0.36f, 0.36f, 0.36f), FVector(0, 0, 18), Ahsap);
	Parca(TEXT("KovaCember"), Silindir, Kova, FVector(0.38f, 0.38f, 0.04f), FVector(0, 0, 28), Demir);
	KovaSuyu = Parca(TEXT("KovaSuyu"), Silindir, Kova, FVector(0.32f, 0.32f, 0.02f), FVector(0, 0, 36), SuRengi);
	KovaSuyu->SetVisibility(false);
	KovayiKoy(KovaUstte);
}

void AKuyu::BeginPlay()
{
	Super::BeginPlay();
	// Bileziğin üstünden aşağı bakınca taş varsa kuyu şehir modelinde yapılmış demektir
	const float Orta = NesneIci::BilezikYaricapi - 35.f;
	if (DuvarVar(FVector(0, Orta, 150), FVector(0, Orta, 50))) YapiyiGizle();
}

void AKuyu::KovayiKoy(float Yukseklik)
{
	using namespace NesneIci;
	Kova->SetRelativeLocation(FVector(0, 0, Yukseklik));
	const float Alt = Yukseklik + 36.f;
	Ip->SetRelativeLocation(FVector(0, 0, (Alt + CikrikYuksekligi) / 2));
	Ip->SetRelativeScale3D(FVector(0.04f, 0.04f, (CikrikYuksekligi - Alt) / 100.f));
	// Çıkrığa sarılan ip kadar döner (yarıçap 10 cm)
	Kol->SetRelativeRotation(FRotator(0, 0, FMath::RadiansToDegrees((KovaUstte - Yukseklik) / 10.f)));
}

float AKuyu::KovaYuksekligi() const
{
	return Kova->GetRelativeLocation().Z;
}

FVector AKuyu::EtkilesimYeri(const FVector& Kimden) const
{
	// Bileziğin Kawa'ya en yakın kenarı
	const FVector Fark = (Kimden - GetActorLocation()) * FVector(1, 1, 0);
	const FVector Kenar = GetActorLocation() + Fark.GetClampedToMaxSize(NesneIci::BilezikYaricapi);
	return FVector(Kenar.X, Kenar.Y, Kimden.Z);
}

FText AKuyu::EtkilesimYazisi() const
{
	return NSLOCTEXT("Nesne", "KovayiCek", "Kovayı çek");
}

void AKuyu::Etkiles(AKawaCharacter* Kawa)
{
	if (!EtkilesimeAcik()) return;
	Ceken = Kawa;
	Sure = 0.f;
	bSuyaDegdi = false;
	KovaSuyu->SetVisibility(false);
	SetActorTickEnabled(true);
	NesneSesi::Cal(this, ENesneSesi::Cikrik);
}

void AKuyu::Tick(float DeltaSeconds)
{
	using namespace NesneIci;
	Super::Tick(DeltaSeconds);
	if (Sure < 0.f) return;

	const float Once = Sure;
	Sure += DeltaSeconds;
	const float Inis = FMath::SmoothStep(0.f, InisSuresi, Sure);
	const float Cikis = FMath::SmoothStep(0.f, CikisSuresi, Sure - InisSuresi - DolmaSuresi);
	KovayiKoy(FMath::Lerp(KovaUstte, KovaAltta, Inis - Cikis));

	if (!bSuyaDegdi && Inis > 0.85f)
	{
		bSuyaDegdi = true;
		KovaSuyu->SetVisibility(true);
		NesneSesi::Cal(this, ENesneSesi::Su);
	}
	const float Donus = InisSuresi + DolmaSuresi;
	if (Once < Donus && Sure >= Donus) NesneSesi::Cal(this, ENesneSesi::Cikrik, 0.85f);

	if (Sure >= Donus + CikisSuresi)
	{
		Sure = -1.f;
		SetActorTickEnabled(false);
		if (AKawaCharacter* K = Ceken.Get())
		{
			const FText Kim = NSLOCTEXT("Nesne", "KuyuAdi", "Şahmaran Kuyusu");
			if (!bFisildadi)
			{
				NesneSesi::Cal(this, ENesneSesi::Fisilti);
				K->Soyle(Kim, NSLOCTEXT("Nesne", "KuyuFisilti", "Kova buz gibi suyla çıktı. Aşağıdan bir fısıltı geliyor, sanki derinde biri uyanık."), 5.f);
			}
			else
			{
				K->Soyle(Kim, NSLOCTEXT("Nesne", "KuyuSu", "Buz gibi, tertemiz su."), 3.f);
			}
			bFisildadi = true;
		}
	}
}

// ---------------------------------------------------------------- Han kapısı

AHanKapisi::AHanKapisi()
{
	using namespace NesneIci;
	Alan->SetSphereRadius(KemerEni / 2);
	Alan->SetRelativeLocation(FVector(0, 0, 100));

	static ConstructorHelpers::FObjectFinder<UStaticMesh> KanatM(TEXT("/Game/Modeller/Yapi/SM_DoorLeaf.SM_DoorLeaf"));

	// Kapı kendi X yönüne bakar, kanatlar Y boyunca dizilir
	const float KanatEni = KemerEni / 2 - 2.f;
	for (const int32 Yan : { -1, 1 })
	{
		const TCHAR* Ad = Yan < 0 ? TEXT("Sol") : TEXT("Sag");
		USceneComponent* Mentese = CreateDefaultSubobject<USceneComponent>(*FString::Printf(TEXT("Mentese%s"), Ad));
		Mentese->SetupAttachment(RootComponent);
		Mentese->SetRelativeLocation(FVector(0, Yan * KemerEni / 2, 0));
		Kanatlar.Add(Mentese);

		const float Orta = -Yan * KanatEni / 2;
		Parca(*FString::Printf(TEXT("Kanat%s"), Ad), Kup, Mentese, FVector(KanatKalinligi, KanatEni, KanatBoyu) / 100.f, FVector(0, Orta, KanatBoyu / 2 + 4), Ahsap, true)->SetVisibility(false);
		// Görünen kanat tahtalı ve demir kuşaklıdır, iki yüzü sırt sırta; yukarıdaki kutu yalnız çarpışma içindir.
		// Parça 1,4 x 2,4 m; tokmak sağındadır, menteşeden uzak uca gelsin diye gerekirse aynalanır
		for (const int32 Yuz : { -1, 1 })
		{
			UStaticMeshComponent* Kanat = CreateDefaultSubobject<UStaticMeshComponent>(*FString::Printf(TEXT("Kanat%s%s"), Ad, Yuz < 0 ? TEXT("Arka") : TEXT("On")));
			Kanat->SetupAttachment(Mentese);
			Kanat->SetStaticMesh(KanatM.Object);
			Kanat->SetRelativeLocationAndRotation(FVector(0, Orta, 4), FRotator(0, -90.f * Yuz, 0));
			Kanat->SetRelativeScale3D(FVector(Yan * Yuz * KanatEni / 140.f, 1.f, KanatBoyu / 240.f));
			Kanat->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		}

		Yapi.Add(Parca(*FString::Printf(TEXT("Sove%s"), Ad), Kup, RootComponent, FVector(1.f, 0.8f, 4.2f), FVector(0, Yan * (KemerEni / 2 + 40.f), 210), Bazalt, true));
	}
	Yapi.Add(Parca(TEXT("Lento"), Kup, RootComponent, FVector(1.f, 6.f, 0.6f), FVector(0, 0, 450), Bazalt));
	Parca(TEXT("UstKiris"), Kup, RootComponent, FVector(0.2f, KemerEni / 100.f, 0.24f), FVector(0, 0, KanatBoyu + 18), KoyuAhsap);
	Yapi.Add(Parca(TEXT("UstDolgu"), Kup, RootComponent, FVector(0.2f, KemerEni / 100.f, 0.36f), FVector(0, 0, KanatBoyu + 48), KoyuAhsap));
}

void AHanKapisi::BeginPlay()
{
	Super::BeginPlay();
	// Kemerin iki yanında duvar varsa han yapılmıştır
	const float Yan = NesneIci::KemerEni / 2 + 60.f;
	if (DuvarVar(FVector(0, 0, 100), FVector(0, Yan, 100)) && DuvarVar(FVector(0, 0, 100), FVector(0, -Yan, 100))) YapiyiGizle();
}

FVector AHanKapisi::EtkilesimYeri(const FVector& Kimden) const
{
	// Kapı geniş: Kawa kanadın hangi ucunda durursa dursun önündeki nokta
	FVector Yerel = GetActorTransform().InverseTransformPosition(Kimden);
	Yerel.X = 0.f;
	Yerel.Y = FMath::Clamp(Yerel.Y, -NesneIci::KemerEni / 2, NesneIci::KemerEni / 2);
	return GetActorTransform().TransformPosition(Yerel);
}

FText AHanKapisi::EtkilesimYazisi() const
{
	return Acik() ? NSLOCTEXT("Nesne", "KapiyiKapat", "Han kapısını kapat") : NSLOCTEXT("Nesne", "KapiyiAc", "Han kapısını aç");
}

bool AHanKapisi::AradaBiriVar() const
{
	// Kanatların süpürdüğü alan: açıldıkları tarafta kanat boyu kadar
	const float Yon = HedefAci > 0.f ? 1.f : -1.f;
	const float Yari = NesneIci::KemerEni / 4 + 20.f;
	const FVector Orta = GetActorTransform().TransformPosition(FVector(Yon * (Yari - 40.f), 0, 100));
	TArray<FOverlapResult> Icindekiler;
	return GetWorld()->OverlapMultiByObjectType(Icindekiler, Orta, GetActorQuat(), FCollisionObjectQueryParams(ECC_Pawn),
		FCollisionShape::MakeBox(FVector(Yari, NesneIci::KemerEni / 2, 80)));
}

void AHanKapisi::Etkiles(AKawaCharacter* Kawa)
{
	if (!Kawa || !EtkilesimeAcik()) return;
	if (Acik())
	{
		if (AradaBiriVar())
		{
			Kawa->Soyle(NSLOCTEXT("Nesne", "KapiAdi", "Han kapısı"), NSLOCTEXT("Nesne", "KapiDolu", "Kapının önü dolu, kapanmıyor."), 2.5f);
			return;
		}
		HedefAci = 0.f;
	}
	else
	{
		// Kanatlar Kawa'dan uzağa açılır, ona çarpmaz
		const bool bOnde = GetActorTransform().InverseTransformPosition(Kawa->GetActorLocation()).X > 0.f;
		HedefAci = bOnde ? -NesneIci::AcikAci : NesneIci::AcikAci;
	}
	SetActorTickEnabled(true);
	NesneSesi::Cal(this, ENesneSesi::Kapi, Acik() ? 1.f : 0.85f);
}

void AHanKapisi::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Aci = FMath::FInterpConstantTo(Aci, HedefAci, DeltaSeconds, NesneIci::KapiHizi);
	// Sol menteşe (-Y) ile sağ menteşe (+Y) ters yöne döner, ikisi de aynı tarafa açılır
	Kanatlar[0]->SetRelativeRotation(FRotator(0, -Aci, 0));
	Kanatlar[1]->SetRelativeRotation(FRotator(0, Aci, 0));
	if (EtkilesimeAcik())
	{
		Aci = HedefAci;
		SetActorTickEnabled(false);
	}
}

// ---------------------------------------------------------------- Bakır kaplar

ABakirKaplar::ABakirKaplar()
{
	using namespace NesneIci;
	Alan->SetSphereRadius(120.f);
	Alan->SetRelativeLocation(FVector(0, 0, 80));

	Parca(TEXT("Tezgah"), Kup, RootComponent, FVector(0.6f, 2.4f, 0.08f), FVector(0, 0, 72), Ahsap, true);
	for (const int32 X : { -1, 1 })
	{
		for (const int32 Y : { -1, 1 })
		{
			Parca(*FString::Printf(TEXT("Ayak%d%d"), X, Y), Kup, RootComponent, FVector(0.08f, 0.08f, 0.68f), FVector(X * 24, Y * 112, 34), KoyuAhsap, true);
		}
	}
	for (int32 i = 0; i < KapSayisi; ++i)
	{
		// Soldan sağa küçülür, sesi incelir
		const float Boy = 0.46f - 0.07f * i;
		USceneComponent* Kap = CreateDefaultSubobject<USceneComponent>(*FString::Printf(TEXT("Kap%d"), i));
		Kap->SetupAttachment(RootComponent);
		Kap->SetRelativeLocation(FVector(0, -84.f + 56.f * i, 76));
		Kaplar.Add(Kap);
		Parca(*FString::Printf(TEXT("Govde%d"), i), Kure, Kap, FVector(Boy, Boy, Boy * 0.8f), FVector(0, 0, Boy * 38), Bakir);
		Parca(*FString::Printf(TEXT("Boyun%d"), i), Silindir, Kap, FVector(Boy * 0.55f, Boy * 0.55f, Boy * 0.35f), FVector(0, 0, Boy * 84), Bakir);
		Parca(*FString::Printf(TEXT("Agiz%d"), i), Silindir, Kap, FVector(Boy * 0.7f, Boy * 0.7f, 0.02f), FVector(0, 0, Boy * 102), Bakir);
		Parca(*FString::Printf(TEXT("Ic%d"), i), Silindir, Kap, FVector(Boy * 0.56f, Boy * 0.56f, 0.02f), FVector(0, 0, Boy * 102 + 0.4f), Kalay);
	}
}

FText ABakirKaplar::EtkilesimYazisi() const
{
	return NSLOCTEXT("Nesne", "KabaVur", "Bakır kaba dokun");
}

void ABakirKaplar::Etkiles(AKawaCharacter* Kawa)
{
	if (Sallanan != INDEX_NONE) Kaplar[Sallanan]->SetRelativeRotation(FRotator::ZeroRotator);
	Sallanan = Sira;
	Sira = (Sira + 1) % Kaplar.Num();
	Sure = 0.f;
	SetActorTickEnabled(true);
	NesneSesi::Cal(this, ENesneSesi::Bakir, 1.f + 0.19f * Sallanan);
}

void ABakirKaplar::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (Sallanan == INDEX_NONE) return;
	Sure += DeltaSeconds;
	const float Kalan = FMath::Max(0.f, 1.f - Sure / NesneIci::SallanmaSuresi);
	Kaplar[Sallanan]->SetRelativeRotation(FRotator(7.f * Kalan * Kalan * FMath::Sin(Sure * 22.f), 0, 0));
	if (Kalan <= 0.f)
	{
		Sallanan = INDEX_NONE;
		SetActorTickEnabled(false);
	}
}

// ---------------------------------------------------------------- Yerleştirme

bool UNesneYerlestirici::DoesSupportWorldType(const EWorldType::Type Tur) const
{
	return Tur == EWorldType::Game || Tur == EWorldType::PIE;
}

void UNesneYerlestirici::OnWorldBeginPlay(UWorld& Dunya)
{
	Super::OnWorldBeginPlay(Dunya);
	const auto Koy = [&Dunya](UClass* Tur, const FVector2D& Plan, float Yon)
	{
		if (TActorIterator<AActor>(&Dunya, Tur)) return;
		FActorSpawnParameters P;
		P.ObjectFlags |= RF_Transient;
		P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		Dunya.SpawnActor<AActor>(Tur, FVector(Plan.X, Plan.Y, 0) * 100.0, FRotator(0, Yon, 0), P);
	};
	// Yerler Veri/hikaye.json'daki plana göre, metre (x, z)
	Koy(AKuyu::StaticClass(), FVector2D(-168, 6), 0.f);
	Koy(AHanKapisi::StaticClass(), FVector2D(-13.5, -22), 0.f); // Hasan Paşa Hanı'nın doğuya bakan kemeri
	Koy(ABakirKaplar::StaticClass(), FVector2D(31, 55.4), 90.f); // demirhanenin saçağının altı
}
