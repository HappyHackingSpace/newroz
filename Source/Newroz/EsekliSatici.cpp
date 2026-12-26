#include "EsekliSatici.h"

#include "AIController.h"
#include "Components/BoxComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "HayvanGovdesi.h"
#include "KawaCharacter.h"
#include "KurmanciAdlar.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	/** Satıcının Kawa'ya söyledikleri: Kurmancî ve Türkçesi. Kurmancî metinler gözden geçirilmeli (#96). */
	const TCHAR* Sozler[] = {
		TEXT("Gûz û mewîj! Were, hosta Kawa! (Ceviz ve kuru üzüm! Gel, Kawa usta!)"),
		TEXT("Kerê min westiyaye, em hinekî bisekinin. (Eşeğim yoruldu, biraz duralım.)"),
		TEXT("Bazar îro xweş e. (Çarşı bugün güzel.)"),
		TEXT("Gûzên çiyê ne, ji bo Newrozê. (Dağ cevizi, Newroz için.)"),
	};

	constexpr double IzAraligi = 20.0;
	/** Eşeğin ön ve arka ayakları ize göre satıcının bu kadar gerisinde (cm). */
	constexpr double OnUzaklik = 175.0;
	constexpr double AyakArasi = 74.0;
	/** Eşeğin olağan yürüyüşünde bir ayağın iki basışı arasında aldığı yol; yavaşladıkça adımını kısaltır. */
	constexpr double EsekAdimBoyu = 118.0;
	constexpr double OlaganHiz = 105.0;
	/** Ayağın yerde geçirdiği pay. */
	constexpr double YerdePay = 0.62;
	constexpr int32 IpBogumu = 10;
	/** Bundan uzakta satıcı da eşeği de çizilmez, eşeğin duruşu hesaplanmaz. */
	constexpr double CizimUzakligi = 12000.0;

	/** Adım evresine bağlı açı eğrisinin düğümü; eğri evre 1'de başa döner. */
	struct FAdimDugumu { double Evre, Aci; };

	// Yürüyen eşeğin dizden aşağısı ve toynağı (derece; artı değer ucu öne götürür). Evre 0'da ayak yere basar.
	const FAdimDugumu OnBilekAcilari[] = { { 0, 31 }, { 0.15, 19 }, { 0.31, 4 }, { 0.46, -11 }, { 0.56, -24 }, { 0.64, -42 }, { 0.73, -54 }, { 0.82, -34 }, { 0.91, 14 }, { 0.96, 30 } };
	const FAdimDugumu OnToynakAcilari[] = { { 0, 4 }, { 0.06, 0 }, { 0.30, 0 }, { 0.46, 0 }, { 0.55, -16 }, { 0.63, -52 }, { 0.72, -92 }, { 0.82, -58 }, { 0.92, 2 }, { 0.97, 7 } };
	const FAdimDugumu ArkaBilekAcilari[] = { { 0, 20 }, { 0.12, 13 }, { 0.31, 3 }, { 0.46, -10 }, { 0.56, -27 }, { 0.64, -42 }, { 0.73, -45 }, { 0.83, -20 }, { 0.93, 13 }, { 0.97, 20 } };
	const FAdimDugumu ArkaToynakAcilari[] = { { 0, 4 }, { 0.06, 0 }, { 0.30, 0 }, { 0.46, 0 }, { 0.55, -18 }, { 0.63, -55 }, { 0.72, -84 }, { 0.82, -46 }, { 0.92, 2 }, { 0.97, 7 } };

	double AdimAcisi(TConstArrayView<FAdimDugumu> Egri, double Evre)
	{
		const int32 Sayi = Egri.Num();
		int32 Sira = Sayi - 1;
		while (Sira > 0 && Egri[Sira].Evre > Evre) --Sira;
		const auto Al = [&](int32 I) { return FVector2D(Egri[(I + Sayi) % Sayi].Evre + (I < 0 ? -1 : I / Sayi), Egri[(I + Sayi) % Sayi].Aci); };
		const FVector2D A = Al(Sira - 1), B = Al(Sira), C = Al(Sira + 1), D = Al(Sira + 2);
		const double En = C.X - B.X;
		return FMath::CubicInterp(B.Y, (C.Y - A.Y) / (C.X - A.X) * En, C.Y, (D.Y - B.Y) / (D.X - B.X) * En, (Evre - B.X) / En);
	}

	/** Toynağın ucunun ayak ekleminden uzaklığı: topuk bu ucun çevresinde kalkar. */
	FVector ToynakUcu(bool bOn)
	{
		return bOn ? FVector(8, 0, -12.3) : FVector(8.5, 0, -13.2);
	}

	/** Toynak döndükçe ucu yerinde kalsın diye ayak ekleminin kayması. */
	FVector ToynakKaymasi(bool bOn, double Aci)
	{
		return ToynakUcu(bOn) - FRotator(Aci, 0, 0).RotateVector(ToynakUcu(bOn));
	}

	/** Karakterleri saymadan zemini bulur. */
	double ZeminZ(const UWorld& Dunya, const FVector& Yer)
	{
		FHitResult Vurus;
		return Dunya.LineTraceSingleByObjectType(Vurus, Yer + FVector(0, 0, 90), Yer - FVector(0, 0, 200), FCollisionObjectQueryParams(ECC_WorldStatic))
			? Vurus.ImpactPoint.Z : Yer.Z;
	}
}

AEsekliSatici::AEsekliSatici()
{
	// Halk erkeğinin modelinde eller yok; yuları tutacak el bu kıyafette var
	Kit = TEXT("/Game/Karakterler/HalkRanger/halk_ranger");
	YurumeHizi = 105.f;
	AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;
	AIControllerClass = AAIController::StaticClass();
	GetCharacterMovement()->RotationRate = FRotator(0.f, 160.f, 0.f);

	EsekGovdesi = CreateDefaultSubobject<UBoxComponent>(TEXT("EsekGovdesi"));
	EsekGovdesi->SetupAttachment(RootComponent);
	EsekGovdesi->SetUsingAbsoluteLocation(true);
	EsekGovdesi->SetUsingAbsoluteRotation(true);
	EsekGovdesi->SetBoxExtent(FVector(80, 52, 65));
	EsekGovdesi->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	EsekGovdesi->SetCollisionObjectType(ECC_WorldDynamic);
	EsekGovdesi->SetCollisionResponseToAllChannels(ECR_Ignore);
	EsekGovdesi->SetCollisionResponseToChannel(ECC_Pawn, ECR_Block);
	EsekGovdesi->SetCanEverAffectNavigation(false);
	EsekGovdesi->CanCharacterStepUpOn = ECB_No;

	Esek = CreateDefaultSubobject<UHayvanGovdesi>(TEXT("Esek"));
	Esek->SetupAttachment(RootComponent);
	Esek->SetUsingAbsoluteLocation(true);
	Esek->SetUsingAbsoluteRotation(true);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> Silindir(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	for (int32 I = 0; I < IpBogumu; ++I)
	{
		UStaticMeshComponent* Bogum = CreateDefaultSubobject<UStaticMeshComponent>(*FString::Printf(TEXT("Ip%d"), I));
		Bogum->SetupAttachment(RootComponent);
		Bogum->SetStaticMesh(Silindir.Object);
		Bogum->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Bogum->SetCanEverAffectNavigation(false);
		Ip.Add(Bogum);
	}
}

void AEsekliSatici::BeginPlay()
{
	Super::BeginPlay();
	Ad = UKurmanciAdKutuphanesi::RastgeleAdOner(EAdCinsiyet::Erkek).Ad;

	if (!Esek->Kur(EHayvanTuru::Esek))
	{
		UE_LOG(LogTemp, Warning, TEXT("Eşeğin modeli yüklenemedi; satıcı yalnız dolaşacak"));
		Esek->SetVisibility(false);
		for (UStaticMeshComponent* Bogum : Ip) Bogum->SetVisibility(false);
		EsekGovdesi->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}
	UMaterialInterface* IpMalzemesi = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Hayvanlar/Esek/esek/Materials/Ip.Ip"));
	for (UStaticMeshComponent* Bogum : Ip) Bogum->SetMaterial(0, IpMalzemesi);
	ForEachComponent<UPrimitiveComponent>(false, [](UPrimitiveComponent* Parca) { Parca->SetCullDistance(CizimUzakligi); });

	// Eşek satıcının tam arkasında dursun diye geçmediği yolu izde geçmiş gibi gösterir
	const FVector Ayak = GetActorLocation() - FVector(0, 0, GetSimpleCollisionHalfHeight());
	const FVector Geri = -GetActorForwardVector().GetSafeNormal2D();
	for (double Uzaklik = 400; Uzaklik >= 0; Uzaklik -= IzAraligi) Iz.Add(Ayak + Geri * Uzaklik);
	EsekOn = IzdeGeri(OnUzaklik);
	EsekArka = IzdeGeri(OnUzaklik + AyakArasi);
	EsegiYurut(0.f);
	DurumaGec(EDurum::Yuru, FMath::FRandRange(10.f, 20.f));
}

void AEsekliSatici::DurumaGec(EDurum Yeni, float Sure)
{
	Durum = Yeni;
	DurumSure = Sure;
	if (Yeni != EDurum::Yuru)
	{
		// Hızı varken başlayan döngüyü AKitKarakter hemen keser
		ConsumeMovementInputVector();
		GetCharacterMovement()->StopMovementImmediately();
	}
	Dongu(Yeni == EDurum::Yuru ? TEXT("") : TEXT("Idle_Talking_Loop"));
}

void AEsekliSatici::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Zaman += DeltaSeconds;
	DurumSure -= DeltaSeconds;
	switch (Durum)
	{
	case EDurum::Yuru:
		Yuru(DeltaSeconds);
		if (DurumSure <= 0.f) DurumaGec(EDurum::Sat, FMath::FRandRange(6.f, 11.f));
		break;
	case EDurum::Konus:
		if (const AActor* Kisi = Muhatap.Get())
		{
			const FRotator Donus = (Kisi->GetActorLocation() - GetActorLocation()).GetSafeNormal2D().Rotation();
			SetActorRotation(FMath::RInterpTo(GetActorRotation(), Donus, DeltaSeconds, 6.f));
		}
		[[fallthrough]];
	case EDurum::Sat:
		if (DurumSure <= 0.f) DurumaGec(EDurum::Yuru, FMath::FRandRange(16.f, 28.f));
		break;
	}
	EsegiYurut(DeltaSeconds);
}

bool AEsekliSatici::OnuAcik(const FVector& Yon) const
{
	FCollisionQueryParams Ayar;
	Ayar.AddIgnoredActor(this);
	FCollisionObjectQueryParams Turler(ECC_WorldStatic);
	Turler.AddObjectTypesToQuery(ECC_WorldDynamic);
	Turler.AddObjectTypesToQuery(ECC_Pawn);
	FHitResult Vurus;
	// Gövde kalınlığında, dizden yukarı: eşik ve kaldırım engel sayılmaz
	return !GetWorld()->SweepSingleByObjectType(Vurus, GetActorLocation() + FVector(0, 0, 10), GetActorLocation() + FVector(0, 0, 10) + Yon * 190.0,
		FQuat::Identity, Turler, FCollisionShape::MakeCapsule(42.f, 55.f), Ayar);
}

void AEsekliSatici::Yuru(float DeltaSeconds)
{
	if (Yol.Num() < 2) return;
	// Eşek geride kaldıysa (önünü biri kesmiştir) bekle
	if (FVector::Dist2D(GetActorLocation(), EsekOn) > OnUzaklik + 130.0) return;

	const FVector2D Fark = Yol[Hedef % Yol.Num()] - FVector2D(GetActorLocation());
	if (Fark.Size() < 90.0)
	{
		Hedef = (Hedef + 1) % Yol.Num();
		return;
	}
	const FVector Dogru(Fark.GetSafeNormal(), 0);
	SapmaSure -= DeltaSeconds;
	if (SapmaSure <= 0.f)
	{
		// Önü kapalıysa en az sapmayla geçebileceği yanı seç, bir süre ondan şaşma
		Sapma = 0;
		SapmaSure = 0.25f;
		if (!OnuAcik(Dogru))
		{
			for (const double Aci : { 30.0, -30.0, 60.0, -60.0, 90.0, -90.0, 130.0, -130.0 })
			{
				if (OnuAcik(Dogru.RotateAngleAxis(Aci, FVector::UpVector)))
				{
					Sapma = Aci;
					SapmaSure = 1.2f;
					break;
				}
			}
		}
	}
	AddMovementInput(Dogru.RotateAngleAxis(Sapma, FVector::UpVector));

	// Yine de ilerleyemiyorsa bu noktayı bırakıp sonrakine yönel
	TakilmaSure = GetVelocity().Size2D() < 25.f ? TakilmaSure + DeltaSeconds : 0.f;
	if (TakilmaSure > 5.f)
	{
		TakilmaSure = 0.f;
		Hedef = (Hedef + 1) % Yol.Num();
	}
}

FVector AEsekliSatici::IzdeGeri(double Uzaklik) const
{
	FVector Once = GetActorLocation() - FVector(0, 0, GetSimpleCollisionHalfHeight());
	for (int32 I = Iz.Num() - 1; I >= 0; --I)
	{
		const double Parca = FVector::Dist2D(Once, Iz[I]);
		if (Parca >= Uzaklik && Parca > UE_KINDA_SMALL_NUMBER) return FMath::Lerp(Once, Iz[I], Uzaklik / Parca);
		Uzaklik -= Parca;
		Once = Iz[I];
	}
	return Once;
}

void AEsekliSatici::EsegiYurut(float DeltaSeconds)
{
	const FVector Ayak = GetActorLocation() - FVector(0, 0, GetSimpleCollisionHalfHeight());
	if (Iz.IsEmpty() || FVector::Dist2D(Iz.Last(), Ayak) > IzAraligi)
	{
		Iz.Add(Ayak);
		if (Iz.Num() > 60) Iz.RemoveAt(0);
	}

	// Ön ayaklar izi izler, arka ayaklar öndekilerin peşinden sürüklenir: dönüşte gövde savrulmaz
	FVector Hedefi = IzdeGeri(OnUzaklik);
	FVector2D Fark(Hedefi - EsekOn);
	double Ilerleme = FMath::Min(Fark.Size(), 170.0 * DeltaSeconds);
	if (Ilerleme > UE_KINDA_SMALL_NUMBER)
	{
		// Önünde biri duruyorsa itmez, bekler
		const FVector Ileri(Fark.GetSafeNormal(), 0);
		FCollisionQueryParams Ayar;
		Ayar.AddIgnoredActor(this);
		if (GetWorld()->OverlapAnyTestByObjectType(EsekOn + Ileri * 45.0 + FVector(0, 0, 80), FQuat::Identity, FCollisionObjectQueryParams(ECC_Pawn), FCollisionShape::MakeSphere(38.f), Ayar))
		{
			Ilerleme = 0;
		}
		EsekOn += Ileri * Ilerleme;
	}
	else
	{
		Ilerleme = 0;
	}
	EsekHizi = DeltaSeconds > 0.f ? FMath::FInterpTo(EsekHizi, Ilerleme / DeltaSeconds, DeltaSeconds, 6.0) : 0.0;
	AdimEvresi = FMath::Frac(AdimEvresi + Ilerleme / AdimBoyu());
	const FVector2D Geri = FVector2D(EsekArka - EsekOn).GetSafeNormal();
	EsekArka = FVector(FVector2D(EsekOn) + Geri * AyakArasi, EsekArka.Z);

	const auto Oturt = [&](FVector& Nokta)
	{
		const double Z = ZeminZ(*GetWorld(), Nokta);
		Nokta.Z = DeltaSeconds > 0.f ? FMath::FInterpTo(Nokta.Z, Z, DeltaSeconds, 10.0) : Z;
	};
	Oturt(EsekOn);
	Oturt(EsekArka);
	const FTransform Yer = EsekYeri();
	EsekGovdesi->SetWorldLocationAndRotation(Yer.TransformPosition(FVector(22, 0, 72)), Yer.GetRotation());
	Esek->SetWorldTransform(Yer);
	if (Gorunebilir())
	{
		EsegiDurusla();
		IpiGer();
	}
}

bool AEsekliSatici::Gorunebilir() const
{
	const APlayerController* Oyuncu = GetWorld()->GetFirstPlayerController();
	// Görüntü ayarı çizim uzaklığını büyütebilir: çizilen eşeğin duruşu hiç donmaz
	if (!Oyuncu || Esek->WasRecentlyRendered(0.5f)) return true;
	FVector Bakan;
	FRotator Donus;
	Oyuncu->GetPlayerViewPoint(Bakan, Donus);
	// Payı, çizilmeye başladığı karede duruşu hazır olsun diye
	return FVector::Dist(Bakan, Esek->GetComponentLocation()) < CizimUzakligi + 500.0;
}

FTransform AEsekliSatici::EsekYeri() const
{
	return FTransform(FRotationMatrix::MakeFromXZ(EsekOn - EsekArka, FVector::UpVector).ToQuat(), (EsekOn + EsekArka) / 2);
}

double AEsekliSatici::AdimBoyu() const
{
	return EsekAdimBoyu * FMath::Clamp(EsekHizi / OlaganHiz, 0.45, 1.05);
}

void AEsekliSatici::EsegiDurusla()
{
	const double Yuruyus = FMath::SmoothStep(4.0, 32.0, EsekHizi);
	const double Durus = 1 - Yuruyus;
	const auto Dalga = [this](double Evre, int32 Kat = 1) { return FMath::Sin((AdimEvresi - Evre) * UE_DOUBLE_TWO_PI * Kat); };
	// Sol arka, sol ön, sağ arka, sağ ön: her ayak bir öncekinden çeyrek adım sonra basar
	const double Evreler[] = { 0.25, 0.75, 0.0, 0.5 };
	FHayvanDurusu D;
	D.bBacakAcili = true;

	// Gövde her basışta alçalır, dik bacağın üstünde yükselir; ağırlık basan ayağın üstüne kayar, öteki yan düşer
	const double OnSalinti = -FMath::Cos((AdimEvresi - 0.31) * UE_DOUBLE_TWO_PI * 2) * Yuruyus;
	const double ArkaSalinti = -FMath::Cos((AdimEvresi - 0.06) * UE_DOUBLE_TWO_PI * 2) * Yuruyus;
	const double OnYan = Dalga(0.31) * Yuruyus, ArkaYan = Dalga(0.06) * Yuruyus;
	// Uzun duruşta arka ayaklarından birini dinlendirir
	const double Nobet = FMath::Sin(Zaman * 0.23);
	const double Dinlenme = Durus * FMath::SmoothStep(0.25, 0.55, FMath::Abs(Nobet));
	const int32 Dinlenen = Nobet > 0 ? 3 : 2;
	D.Kalca = FVector(-26.5, -0.9 * ArkaYan, 84.6 - 1.4 * Yuruyus + 1.3 * ArkaSalinti - 0.8 * Dinlenme);
	D.Omuz = FVector(49, -0.7 * OnYan, 75.2 - 0.9 * Yuruyus + 1.3 * OnSalinti);
	D.KalcaYatma = 3.2 * ArkaYan + (Dinlenen == 3 ? 3.5 : -3.5) * Dinlenme;
	D.OmuzYatma = 2.0 * OnYan;

	const double Yerde = AdimBoyu() * YerdePay;
	for (int32 I = 0; I < 4; ++I)
	{
		const bool bOn = I < 2;
		const double Evre = FMath::Frac(1.0 - Evreler[I] + AdimEvresi);
		const FVector Duran(bOn ? AyakArasi / 2 + 2 * Yuruyus : -AyakArasi / 2, I % 2 == 0 ? -10 : 10, 0);
		FVector Uc = FVector::ZeroVector;
		if (Evre < YerdePay)
		{
			Uc.X = Yerde * (0.5 - Evre / YerdePay);
		}
		else
		{
			const double Havada = (Evre - YerdePay) / (1 - YerdePay);
			Uc.X = Yerde * (0.8 * FMath::SmoothStep(0.0, 1.0, Havada) + 0.2 * Havada - 0.5);
			Uc.Z = (bOn ? 8 : 5) * FMath::Pow(FMath::Max(0.0, FMath::Sin(Havada * UE_DOUBLE_PI)), 1.3) * (1 - 0.35 * Havada);
		}
		// Kısa adımda eklemler de az bükülür
		const double Genlik = Yuruyus * FMath::Clamp(AdimBoyu() / EsekAdimBoyu, 0.0, 1.0);
		D.Bilek[I] = AdimAcisi(bOn ? OnBilekAcilari : ArkaBilekAcilari, Evre) * Genlik;
		D.Toynak[I] = AdimAcisi(bOn ? OnToynakAcilari : ArkaToynakAcilari, Evre) * Genlik;
		if (I == Dinlenen)
		{
			D.Bilek[I] -= 16 * Dinlenme;
			D.Toynak[I] -= 38 * Dinlenme;
			Uc.X += 7 * Dinlenme;
		}
		D.Ayak[I] = Duran + FVector(Uc.X * (I == Dinlenen ? FMath::Max(Yuruyus, Dinlenme) : Yuruyus), 0, Uc.Z * Yuruyus) + ToynakKaymasi(bOn, D.Toynak[I]);
		D.Kurek[I] = (D.Ayak[I].X - Duran.X) * (bOn ? 0.17 : 0.10);
	}

	// Yürürken başı ön ayakların basışıyla iner kalkar; dururken ara sıra başını eğer
	const double BasSalinti = -FMath::Cos((AdimEvresi - 0.27) * UE_DOUBLE_TWO_PI * 2) * Yuruyus;
	const double Dalgin = Durus * FMath::SmoothStep(0.2, 0.7, FMath::Sin(Zaman * 0.45));
	D.Bas = FMath::Lerp(FVector(83 + 1.2 * BasSalinti, -0.4 * OnYan, 125 - 6.5 * Yuruyus + 2.6 * BasSalinti), FVector(94, 0, 105), Dalgin);
	D.BasEgim = FMath::Lerp(2 * Yuruyus + 3 * BasSalinti, -9.0, Dalgin);
	D.BasYana = Durus * 14 * FMath::Sin(Zaman * 0.7) + 1.5 * OnYan;
	// Kuyruk kalçayla sallanır, ara sıra sinek kovar
	D.KuyrukKalkik = -78;
	D.KuyrukYana = 9 * Dalga(0.22) * Yuruyus + 60 * FMath::Sin(Zaman * 5.2) * FMath::Pow(FMath::Max(0.0, FMath::Sin(Zaman * 0.6)), 6.0);
	for (int32 I = 0; I < 2; ++I)
	{
		// Kulaklar adımla sallanır, ayrı ayrı sesin geldiği yana döner
		const double Dinleme = FMath::SmoothStep(0.35, 0.75, FMath::Sin(Zaman * (I == 0 ? 0.83 : 0.61) + 2.1 * I));
		D.Kulak[I] = 6 * Yuruyus - 4 * FMath::Sin((AdimEvresi - 0.43) * UE_DOUBLE_TWO_PI * 2) * Yuruyus + 16 * Dinleme;
		D.KulakYana[I] = 55 * Dinleme;
	}
	// Birkaç saniyede bir göz kırpar
	const double Kirpma = FMath::Fmod(Zaman, 4.3);
	D.Goz = Kirpma < 0.24 ? FMath::Abs(1 - Kirpma / 0.12) : 1 - 0.25 * Dalgin;
	Esek->Durusla(D);
}

void AEsekliSatici::IpiGer()
{
	const FName El(TEXT("hand_r"));
	const FVector Elde = GetMesh()->DoesSocketExist(El) ? GetMesh()->GetSocketLocation(El) : GetActorLocation() - GetActorForwardVector() * 15;
	const FVector Halka = EsekYeri().TransformPosition(Esek->YularYeri());
	const double Sarkma = FMath::Clamp(170 - FVector::Dist(Halka, Elde), 6.0, 34.0);
	FVector Once = Halka;
	for (int32 I = 0; I < Ip.Num(); ++I)
	{
		const double Oran = static_cast<double>(I + 1) / Ip.Num();
		const FVector Simdi = FMath::Lerp(Halka, Elde, Oran) - FVector(0, 0, Sarkma * 4 * Oran * (1 - Oran));
		const FVector Fark = Simdi - Once;
		// Motorun silindiri 100 cm; uçlar az biner ki boğum araları açılmasın
		Ip[I]->SetWorldTransform(FTransform(FRotationMatrix::MakeFromZ(Fark).ToQuat(), (Once + Simdi) / 2, FVector(1.5, 1.5, Fark.Size() + 0.4) / 100.0));
		Once = Simdi;
	}
}

FText AEsekliSatici::EtkilesimYazisi() const
{
	return FText::FromString(FString::Printf(TEXT("%s ile konuş"), *Ad));
}

void AEsekliSatici::Etkiles(AKawaCharacter* Kawa)
{
	Muhatap = Kawa;
	DurumaGec(EDurum::Konus, 5.f);
	if (Kawa)
	{
		Kawa->Soyle(FText::FromString(Ad), FText::FromString(Sozler[FMath::RandRange(0, UE_ARRAY_COUNT(Sozler) - 1)]), 5.f);
	}
}
