#include "Sahmaran.h"

#include "BosYer.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GorevYoneticisi.h"
#include "KawaCharacter.h"
#include "Kismet/GameplayStatics.h"
#include "PlanData.h"
#include "ZincirGovde.h"

DEFINE_LOG_CATEGORY_STATIC(LogSahmaran, Log, All);

namespace SahmaranIci
{
	const TCHAR* const Kuyruk = TEXT("/Game/Karakterler/SahmaranKuyrugu/sahmaran_kuyrugu/SkeletalMeshes/sahmaran_kuyrugu.sahmaran_kuyrugu");
	const FName KuyuYeri(TEXT("kuyu"));

	// Kuyruğun boyu ve kıvrımı (cm)
	constexpr double KuyrukBoyu = 640.0;
	constexpr double IlkHalka = 44.0;
	constexpr double HalkaAraligi = 31.0;
	constexpr double KivrimYaricapi = 100.0;

	/** Kuyruğun kökten Uzak cm sonraki kalınlığı (yarıçap); modeldeki ölçü. */
	double Kalinlik(double Uzak)
	{
		static const FVector2D Olcu[] = { { 0, 15 }, { 50, 16.5 }, { 120, 16 }, { 260, 14 }, { 420, 9.5 }, { 560, 4.5 }, { 630, 1.2 }, { 640, 0.4 } };
		for (int32 I = 1; I < UE_ARRAY_COUNT(Olcu); ++I)
		{
			if (Uzak <= Olcu[I].X) return FMath::GetMappedRangeValueClamped(FVector2D(Olcu[I - 1].X, Olcu[I].X), FVector2D(Olcu[I - 1].Y, Olcu[I].Y), Uzak);
		}
		return 0.4;
	}

	/** Şahmaran'ın bölümündeki tırnak içi sözler. */
	TArray<FString> Sozler()
	{
		TArray<FString> Sonuc;
		const TSharedPtr<FJsonObject> Hikaye = PlanData::Read(TEXT("hikaye.json"));
		const TArray<TSharedPtr<FJsonValue>>* Bolumler = nullptr;
		if (!Hikaye || !Hikaye->TryGetArrayField(TEXT("bolumler"), Bolumler)) return Sonuc;
		for (const TSharedPtr<FJsonValue>& Bolum : *Bolumler)
		{
			FString Baslik;
			TArray<FString> Satirlar;
			if (!Bolum->AsObject()->TryGetStringField(TEXT("baslik"), Baslik) || Baslik != TEXT("Şahmaran") || !Bolum->AsObject()->TryGetStringArrayField(TEXT("metin"), Satirlar)) continue;
			for (const FString& Satir : Satirlar)
			{
				int32 Bas = 0;
				while ((Bas = Satir.Find(TEXT("“"), ESearchCase::CaseSensitive, ESearchDir::FromStart, Bas)) != INDEX_NONE)
				{
					const int32 Son = Satir.Find(TEXT("”"), ESearchCase::CaseSensitive, ESearchDir::FromStart, Bas);
					if (Son == INDEX_NONE) break;
					FString Soz = Satir.Mid(Bas + 1, Son - Bas - 1);
					Soz.RemoveFromEnd(TEXT(","));
					Sonuc.Add(Soz);
					Bas = Son;
				}
			}
		}
		return Sonuc;
	}
}

// --- Şahmaran

ASahmaran::ASahmaran()
{
	Kit = TEXT("/Game/Karakterler/Sahmaran/sahmaran");
	// Kuyruğun kıvrımı kadar yer tutar, yerinden oynamaz
	GetCapsuleComponent()->InitCapsuleSize(85.f, 90.f);
	GetCharacterMovement()->GravityScale = 0.f;
	GetCharacterMovement()->DefaultLandMovementMode = MOVE_None;
	GetCharacterMovement()->bOrientRotationToMovement = false;

	Kuyruk = CreateDefaultSubobject<UZincirGovdesi>(TEXT("Kuyruk"));
	Kuyruk->SetupAttachment(RootComponent);
}

void ASahmaran::BeginPlay()
{
	Super::BeginPlay();
	KuyrukYonu = GetActorRotation().Yaw;
	Sozler = SahmaranIci::Sozler();
	GetCharacterMovement()->DisableMovement();
	// Kuyruk kendi dünyasında kalsın, gövdeyle dönmesin
	Kuyruk->SetUsingAbsoluteRotation(true);
	Kuyruk->SetWorldRotation(FRotator(0.f, KuyrukYonu, 0.f));
	if (!Kuyruk->Kur(SahmaranIci::Kuyruk))
	{
		UE_LOG(LogSahmaran, Warning, TEXT("Şahmaran'ın kuyruğu yüklenemedi: %s"), SahmaranIci::Kuyruk);
	}
	KuyruguOynat();
}

void ASahmaran::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Saat += DeltaSeconds;
	if (KonusmaSuresi > 0.f && (KonusmaSuresi -= DeltaSeconds) <= 0.f) Dongu(TEXT(""));

	// Yaklaşana döner; kuyruğunu çiğneyecek kadar değil
	const APawn* Kawa = UGameplayStatics::GetPlayerPawn(this, 0);
	float Istenen = KuyrukYonu;
	if (Kawa && FVector::Dist2D(Kawa->GetActorLocation(), GetActorLocation()) < 900.0)
	{
		const float Yon = (Kawa->GetActorLocation() - GetActorLocation()).Rotation().Yaw;
		Istenen = KuyrukYonu + FMath::Clamp(FMath::FindDeltaAngleDegrees(KuyrukYonu, Yon), -110.f, 110.f);
	}
	// Kuyruğun olmadığı yandan döner: açı hep kıvrıma göre sayılır
	const float Simdi = FMath::FindDeltaAngleDegrees(KuyrukYonu, float(GetActorRotation().Yaw));
	const float Hedef = FMath::FindDeltaAngleDegrees(KuyrukYonu, Istenen);
	SetActorRotation(FRotator(0.f, KuyrukYonu + FMath::FInterpTo(Simdi, Hedef, DeltaSeconds, 2.2f), 0.f));

	if (Kuyruk->WasRecentlyRendered(0.5f)) KuyruguOynat();
}

void ASahmaran::KuyruguOynat()
{
	using namespace SahmaranIci;
	const double Taban = -double(GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight());
	const FName KalcaKemigi(TEXT("pelvis"));
	const FVector Kalca = Kuyruk->GetComponentTransform().InverseTransformPosition(GetMesh()->GetSocketLocation(KalcaKemigi));

	// Kalçadan yere iner, sonra çevresine bir buçuk kat dolanır
	const double Nefes = FMath::Sin(Saat * 0.9);
	const FVector Kok(Kalca.X - 1.0, Kalca.Y, Kalca.Z + 5.0);
	const FVector Inis[] = {
		Kok,
		FVector(Kok.X + 1.0, Kok.Y * 0.8, Taban + 66.0),
		FVector(Kok.X - 9.0, Kok.Y * 0.4 - 5.0 + Nefes, Taban + 36.0),
		FVector(-IlkHalka * 0.72, -20.0, Taban + 17.5) };
	TArray<FVector> Cizgi = UZincirGovdesi::Egri(Inis, 6);
	double Boy = 0.0;
	for (int32 I = 1; I < Cizgi.Num(); ++I) Boy += FVector::Dist(Cizgi[I - 1], Cizgi[I]);

	double Aci = UE_DOUBLE_PI * 1.16;
	const double IlkAci = Aci;
	while (Boy < KuyrukBoyu)
	{
		Aci += 0.14;
		const double Dolanan = Aci - IlkAci;
		const double Uc = FMath::SmoothStep(KuyrukBoyu - 150.0, KuyrukBoyu, Boy);
		// Halkalar ağır ağır gerilip gevşer, uç kıpırdanır
		const double R = IlkHalka + HalkaAraligi * Dolanan / UE_DOUBLE_TWO_PI + 1.6 * FMath::Sin(Saat * 0.9 - Dolanan * 0.8) + Uc * 9.0 * FMath::Sin(Saat * 1.7);
		const double Kalkis = Uc * Uc * (17.0 + 6.0 * FMath::Sin(Saat * 1.3 + 1.0));
		const FVector Nokta(R * FMath::Cos(Aci), R * FMath::Sin(Aci), Taban + Kalinlik(Boy) * 0.86 - 0.5 + Kalkis);
		Boy += FVector::Dist(Cizgi.Last(), Nokta);
		Cizgi.Add(Nokta);
	}
	Kuyruk->Diz(Cizgi, FVector::ZAxisVector);
}

FText ASahmaran::EtkilesimYazisi() const
{
	return NSLOCTEXT("Hikaye", "SahmaranKonus", "Şahmaran ile konuş");
}

FVector ASahmaran::EtkilesimYeri(const FVector& Kimden) const
{
	const FVector Fark = Kimden - GetActorLocation();
	return GetActorLocation() + Fark.GetSafeNormal2D() * FMath::Min(Fark.Size2D(), SahmaranIci::KivrimYaricapi);
}

void ASahmaran::Etkiles(AKawaCharacter* Kawa)
{
	if (!Kawa || Sozler.IsEmpty()) return;
	Kawa->Soyle(NSLOCTEXT("Hikaye", "Sahmaran", "Şahmaran"), FText::FromString(Sozler[SozSirasi]), 6.f);
	SozSirasi = (SozSirasi + 1) % Sozler.Num();
	Dongu(TEXT("Idle_Talking_Loop"));
	KonusmaSuresi = 6.f;
}

// --- Yerleştirme

bool USahmaranKuyuda::DoesSupportWorldType(const EWorldType::Type Type) const
{
	return Type == EWorldType::Game || Type == EWorldType::PIE;
}

TStatId USahmaranKuyuda::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(USahmaranKuyuda, STATGROUP_Tickables);
}

void USahmaranKuyuda::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	if ((Bekleme -= DeltaTime) > 0.f) return;
	Bekleme = 1.f;
	const bool bKuyu = KuyuSirasi();
	if (bKuyu && !Sahmaran.IsValid()) SahmaraniKoy();
	// Hikâye baştan başladı: kuyusuna döner
	else if (!bKuyu && Sahmaran.IsValid()) Sahmaran->Destroy();
}

bool USahmaranKuyuda::KuyuSirasi() const
{
	const UGameInstance* Oyun = GetWorld()->GetGameInstance();
	const UGorevYoneticisi* Gorevler = Oyun ? Oyun->GetSubsystem<UGorevYoneticisi>() : nullptr;
	if (!Gorevler) return false;
	for (int32 I = 0; I < Gorevler->Sayi(); ++I)
	{
		const FGorevSatiri* Satir = Gorevler->Satir(I);
		if (Satir && Satir->Yer == SahmaranIci::KuyuYeri) return Gorevler->Sira() >= I;
	}
	return false;
}

void USahmaranKuyuda::SahmaraniKoy()
{
	using namespace SahmaranIci;
	UWorld& Dunya = *GetWorld();
	const TSharedPtr<FJsonObject> Plan = PlanData::Read(TEXT("harita.json"));
	const TSharedPtr<FJsonObject>* Yerler = nullptr;
	const TSharedPtr<FJsonObject>* Kuyu = nullptr;
	if (!Plan || !Plan->TryGetObjectField(TEXT("yerler"), Yerler) || !(*Yerler)->TryGetObjectField(TEXT("kuyu"), Kuyu)) return;
	const FVector Orta = PlanData::Point(**Kuyu, 0.0);
	// Kuyunun bileziğine sokulmadan, çevresindeki ilk düz yer
	TOptional<FVector> Zemin;
	for (int32 I = 0; I < 12 && !Zemin; ++I)
	{
		const float Yon = 90.f + (I % 2 ? 1 : -1) * ((I + 1) / 2) * 30.f;
		Zemin = BosYer::Zemin(Dunya, Orta + FRotator(0, Yon, 0).Vector() * 430.0, KivrimYaricapi);
	}
	if (!Zemin) return;
	const FTransform Yer(FRotator(0, (*Zemin - Orta).Rotation().Yaw, 0), *Zemin + FVector(0, 0, 90));
	Sahmaran = Dunya.SpawnActor<ASahmaran>(ASahmaran::StaticClass(), Yer);
	UE_LOG(LogSahmaran, Log, TEXT("Şahmaran kuyunun yanında: %s"), *Zemin->ToCompactString());
}
