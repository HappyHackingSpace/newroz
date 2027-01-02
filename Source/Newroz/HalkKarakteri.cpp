#include "HalkKarakteri.h"
#include "Errands.h"
#include "Kiyafet.h"
#include "PlanData.h"

#include "AIController.h"
#include "Animation/AnimSequence.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "KawaCharacter.h"
#include "KurmanciAdlar.h"

// Named, not anonymous: file-local names of different files must not meet when the module is compiled as one unit
namespace TownTalk
{
	// Kawa is talking to someone while he stands this near (cm); past it the line closes
	constexpr double Earshot = 350.0;
	constexpr float LineSeconds = 6.f;

	/** The conversations of Veri/diyaloglar.json, read once. */
	const TArray<TArray<FString>>& All()
	{
		static TArray<TArray<FString>> Talks;
		static bool bRead = false;
		if (!bRead)
		{
			bRead = true;
			const TSharedPtr<FJsonObject> Data = PlanData::Read(TEXT("diyaloglar.json"));
			const TArray<TSharedPtr<FJsonValue>>* Listed = nullptr;
			if (Data && Data->TryGetArrayField(TEXT("halk"), Listed))
			{
				for (const TSharedPtr<FJsonValue>& One : *Listed)
				{
					TArray<FString> Lines;
					for (const TSharedPtr<FJsonValue>& Line : One->AsArray())
					{
						Lines.Add(Line->AsString());
					}
					// An empty list has no first line to say
					if (!Lines.IsEmpty())
					{
						Talks.Add(MoveTemp(Lines));
					}
				}
			}
			if (Talks.IsEmpty())
			{
				UE_LOG(LogTemp, Warning, TEXT("Veri/diyaloglar.json has no conversations (halk): the townspeople have nothing to say"));
			}
		}
		return Talks;
	}
}

AHalkKarakteri::AHalkKarakteri()
{
	Kit = TEXT("/Game/Karakterler/HalkErkek/halk_erkek");
	YurumeHizi = 140.f;
	AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;
	AIControllerClass = AAIController::StaticClass();
	GetCharacterMovement()->RotationRate = FRotator(0.f, 220.f, 0.f);
	GetCharacterMovement()->MaxWalkSpeed = YurumeHizi;
}

void AHalkKarakteri::BeginPlay()
{
	Super::BeginPlay();
	YoreselGiyin();
	Merkez = GetActorLocation();

	const FKurmanciAd Secilen = UKurmanciAdKutuphanesi::RastgeleAdOner(bKadin ? EAdCinsiyet::Kadin : EAdCinsiyet::Erkek);
	Ad = Secilen.Ad;

	if (bSohbetci) DurumaGec(EDurum::Sohbet, 1e9f);
	else DurumaGec(FMath::RandBool() ? EDurum::Dolas : EDurum::Dur, FMath::FRandRange(1.f, 6.f));
}

void AHalkKarakteri::YoreselGiyin()
{
	// Kendi kılığı olanlar (deri ustası) olduğu gibi kalır
	if (Kit != (bKadin ? TEXT("/Game/Karakterler/HalkKadin/halk_kadin") : TEXT("/Game/Karakterler/HalkErkek/halk_erkek"))) return;
	const FRandomStream Rastgele(FMath::Rand());
	// Boyu onu koyanca verilmiş kişi o boyda kalır; yetişkinden çok kısaysa çocuktur
	const float Boyu = GetActorScale3D().Z;
	if (Yas == EYas::Rastgele) Yas = Boyu < 0.85f ? EYas::Cocuk : Yuz::RastgeleYas(Rastgele);
	const FYuzSecimi Yuzu = Yuz::Rastgele(bKadin, Yas, Rastgele);
	if (Kiyafet::Giydir(*this, bKadin, Kiyafet::RastgeleTakim(bKadin, Rastgele, Yas), Rastgele, &Yuzu) && SuankiAnim)
	{
		GetMesh()->PlayAnimation(SuankiAnim, true);
	}
	if (FMath::IsNearlyEqual(Boyu, 1.f)) Boyla(Yuzu.Boy);
}

void AHalkKarakteri::Boyla(float Boy)
{
	const float Eski = GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	SetActorScale3D(GetActorScale3D() * Boy);
	AddActorWorldOffset(FVector(0.f, 0.f, GetCapsuleComponent()->GetScaledCapsuleHalfHeight() - Eski), false, nullptr, ETeleportType::TeleportPhysics);
	// Kısa bacak kısa adım atar: ayak yerde kaymasın
	YurumeHizi *= Boy;
	GetCharacterMovement()->MaxWalkSpeed = YurumeHizi;
}

void AHalkKarakteri::DurumaGec(EDurum Yeni, float Sure)
{
	if (Durum == EDurum::AteseKos) GetCharacterMovement()->MaxWalkSpeed = YurumeHizi;
	Durum = Yeni;
	DurumSure = Sure;
	switch (Durum)
	{
	case EDurum::Dolas: YeniYon(); Dongu(TEXT("")); break;
	case EDurum::Dur: Dongu(TEXT("")); break;
	case EDurum::Sohbet: Dongu(TEXT("Idle_Talking_Loop")); break;
	case EDurum::Konus: Dongu(TEXT("Idle_Talking_Loop")); break;
	case EDurum::Halay: Dongu(TEXT("Dance_Loop")); break;
	case EDurum::AteseKos: Dongu(TEXT("")); break;
	}
}

void AHalkKarakteri::YeniYon()
{
	// Merkezden uzaklaştıysa geri dön, değilse rastgele bir yöne yürü
	const FVector Fark = Merkez - GetActorLocation();
	if (Fark.Size2D() > DolasmaYaricapi)
	{
		Yon = Fark.GetSafeNormal2D().RotateAngleAxis(FMath::FRandRange(-30.f, 30.f), FVector::UpVector);
	}
	else
	{
		Yon = FVector::ForwardVector.RotateAngleAxis(FMath::FRandRange(0.f, 360.f), FVector::UpVector);
	}
	TakilmaSure = 0.f;
}

void AHalkKarakteri::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	DurumSure -= DeltaSeconds;

	switch (Durum)
	{
	case EDurum::Dolas:
		AddMovementInput(Yon, 1.f);
		// Bir duvara ya da eve takıldıysa yön değiştir
		TakilmaSure = GetVelocity().Size2D() < 30.f ? TakilmaSure + DeltaSeconds : 0.f;
		if (TakilmaSure > 0.6f) YeniYon();
		if (DurumSure <= 0.f) DurumaGec(EDurum::Dur, FMath::FRandRange(2.f, 6.f));
		break;
	case EDurum::Dur:
		if (DurumSure <= 0.f) DurumaGec(EDurum::Dolas, FMath::FRandRange(4.f, 10.f));
		break;
	case EDurum::Konus:
		if (AActor* Kisi = Muhatap.Get())
		{
			const FRotator Hedef = (Kisi->GetActorLocation() - GetActorLocation()).GetSafeNormal2D().Rotation();
			SetActorRotation(FMath::RInterpTo(GetActorRotation(), Hedef, DeltaSeconds, 6.f));
		}
		if (AKawaCharacter* Kawa = Cast<AKawaCharacter>(Muhatap.Get());
			Kawa && FVector::Dist2D(Kawa->GetActorLocation(), GetActorLocation()) > TownTalk::Earshot)
		{
			// He has walked off: the line does not follow him down the street
			if (Kawa->KonusmaVar() && Kawa->GetKonusan().ToString() == Ad)
			{
				Kawa->Soyle(FText::GetEmpty(), FText::GetEmpty(), 0.f);
			}
			DurumSure = 0.f;
		}
		if (DurumSure <= 0.f) DurumaGec(bSohbetci ? EDurum::Sohbet : EDurum::Dur, bSohbetci ? 1e9f : 2.f);
		break;
	case EDurum::AteseKos:
	{
		const FVector Fark = HedefYer - GetActorLocation();
		if (Fark.Size2D() < 60.f || DurumSure <= 0.f)
		{
			HalayaKatil(true, Muhatap.Get());
			break;
		}
		// Önü kapanınca biraz yana sapıp tekrar dener
		TakilmaSure = GetVelocity().Size2D() < 40.f ? TakilmaSure + DeltaSeconds : 0.f;
		if (TakilmaSure > 0.5f)
		{
			TakilmaSure = 0.f;
			SapmaSure = 0.9f;
			SapmaAcisi = FMath::RandBool() ? 75.f : -75.f;
		}
		SapmaSure -= DeltaSeconds;
		AddMovementInput(Fark.GetSafeNormal2D().RotateAngleAxis(SapmaSure > 0.f ? SapmaAcisi : 0.f, FVector::UpVector));
		break;
	}
	case EDurum::Halay:
	case EDurum::Sohbet:
		break;
	}
}

void AHalkKarakteri::AteseGel(AActor* Ates, const FVector& Yer)
{
	Muhatap = Ates;
	HedefYer = Yer;
	TakilmaSure = 0.f;
	SapmaSure = 0.f;
	DurumaGec(EDurum::AteseKos, 25.f);
	GetCharacterMovement()->MaxWalkSpeed = FMath::FRandRange(280.f, 360.f);
}

void AHalkKarakteri::HalayaKatil(bool bKatil, AActor* MerkezKisi)
{
	if (bKatil)
	{
		GetCharacterMovement()->StopMovementImmediately();
		if (MerkezKisi)
		{
			SetActorRotation((MerkezKisi->GetActorLocation() - GetActorLocation()).GetSafeNormal2D().Rotation());
		}
		DurumaGec(EDurum::Halay, 1e9f);
	}
	else if (Durum == EDurum::Halay)
	{
		DurumaGec(bSohbetci ? EDurum::Sohbet : EDurum::Dur, bSohbetci ? 1e9f : 2.f);
	}
}

bool AHalkKarakteri::MoreToSay() const
{
	return Durum == EDurum::Konus && TownTalk::All().IsValidIndex(Talk) && TalkLine + 1 < TownTalk::All()[Talk].Num();
}

FText AHalkKarakteri::EtkilesimYazisi() const
{
	return FText::FromString(MoreToSay() ? FString(TEXT("Devam et")) : FString::Printf(TEXT("%s ile konuş"), *Ad));
}

void AHalkKarakteri::Etkiles(AKawaCharacter* Kawa)
{
	GetCharacterMovement()->StopMovementImmediately();
	// Read before the state changes: E in the middle of a conversation goes on to its next line
	const bool bNext = MoreToSay();
	Muhatap = Kawa;
	DurumaGec(EDurum::Konus, TownTalk::LineSeconds);
	// Someone with an errand for Kawa (#108) talks about that instead of a greeting
	UErrands* Errands = GetWorld()->GetSubsystem<UErrands>();
	const TArray<TArray<FString>>& Talks = TownTalk::All();
	if (!Kawa || (Errands && Errands->Talk(*this, *Kawa)) || Talks.IsEmpty())
	{
		// Whatever they were in the middle of saying is dropped
		TalkLine = MAX_int32 - 1;
		return;
	}
	if (bNext)
	{
		++TalkLine;
	}
	else
	{
		// A different conversation from the one this person had last, when there is more than one
		const int32 Was = Talk;
		do
		{
			Talk = FMath::RandRange(0, Talks.Num() - 1);
		} while (Talk == Was && Talks.Num() > 1);
		TalkLine = 0;
	}
	Kawa->Soyle(FText::FromString(Ad), FText::FromString(Talks[Talk][TalkLine]), TownTalk::LineSeconds);
}
