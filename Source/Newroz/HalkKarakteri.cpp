#include "HalkKarakteri.h"
#include "Errands.h"

#include "AIController.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "KawaCharacter.h"
#include "KurmanciAdlar.h"

namespace
{
	/** Halkın Kawa'ya söyledikleri: Kurmancî ve Türkçesi. Kurmancî metinler gözden geçirilmeli (#96). */
	const TCHAR* Sozler[] = {
		TEXT("Roj baş, hosta Kawa! (Günaydın, Kawa usta!)"),
		TEXT("Newroz nêzîk e. (Newroz yaklaşıyor.)"),
		TEXT("Tu çawa yî? (Nasılsın?)"),
		TEXT("Bi xêr hatî Amedê! (Amed'e hoş geldin!)"),
		TEXT("Dehak dîsa ciwanan dixwaze... (Dehak yine gençleri istiyor...)"),
		TEXT("Agirê Newrozê dê dîsa vêkeve. (Newroz ateşi yine yanacak.)"),
	};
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
	Merkez = GetActorLocation();

	const FKurmanciAd Secilen = UKurmanciAdKutuphanesi::RastgeleAdOner(bKadin ? EAdCinsiyet::Kadin : EAdCinsiyet::Erkek);
	Ad = Secilen.Ad;

	if (bSohbetci) DurumaGec(EDurum::Sohbet, 1e9f);
	else DurumaGec(FMath::RandBool() ? EDurum::Dolas : EDurum::Dur, FMath::FRandRange(1.f, 6.f));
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

FText AHalkKarakteri::EtkilesimYazisi() const
{
	return FText::FromString(FString::Printf(TEXT("%s ile konuş"), *Ad));
}

void AHalkKarakteri::Etkiles(AKawaCharacter* Kawa)
{
	GetCharacterMovement()->StopMovementImmediately();
	Muhatap = Kawa;
	DurumaGec(EDurum::Konus, 4.f);
	// Someone with an errand for Kawa (#108) talks about that instead of a greeting
	UErrands* Errands = GetWorld()->GetSubsystem<UErrands>();
	if (Kawa && !(Errands && Errands->Talk(*this, *Kawa)))
	{
		const int32 Sira = FMath::RandRange(0, UE_ARRAY_COUNT(Sozler) - 1);
		Kawa->Soyle(FText::FromString(Ad), FText::FromString(Sozler[Sira]), 4.f);
	}
}
