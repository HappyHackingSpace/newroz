#include "IcMekan.h"

#include "Engine/PostProcessVolume.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/ReverbEffect.h"
#include "SurCity.h"

DEFINE_LOG_CATEGORY_STATIC(LogIcMekan, Log, All);

namespace IcAyari
{
	const FName Etiket(TEXT("IcMekan"));
	/** Eşikten geçiş, saniye. */
	constexpr float Gecis = 0.9f;
	/** Kapılar açık: dışarısı büsbütün susmaz. */
	constexpr float KapidanGelen = 0.3f;
}

bool UIcMekan::DoesSupportWorldType(const EWorldType::Type Tur) const
{
	return Tur == EWorldType::Game || Tur == EWorldType::PIE;
}

float UIcMekan::DisSes() const
{
	return FMath::Lerp(1.f, IcAyari::KapidanGelen, Icerisi);
}

void UIcMekan::OnWorldBeginPlay(UWorld& Dunya)
{
	Super::OnWorldBeginPlay(Dunya);
	if (TActorIterator<ASurCity> It(&Dunya); It) Sehir = *It;
	if (!Sehir.IsValid() || Sehir->GetInteriors().IsEmpty()) return;
	FActorSpawnParameters Ayar;
	Ayar.ObjectFlags |= RF_Transient;
	Isik = Dunya.SpawnActor<APostProcessVolume>(Ayar);
	Isik->bUnbound = true;
	Isik->BlendWeight = 0.f;
	Isik->bEnabled = false;
	// Lumen'de oda zaten karanlıktır, göz ona alışırken loşluğu silmesin; telefonda gök ışığı duvardan geçer, onu bu kısar
	FPostProcessSettings& S = Isik->Settings;
	S.bOverride_AutoExposureBias = true;
	S.AutoExposureBias = Dunya.GetFeatureLevel() <= ERHIFeatureLevel::ES3_1 ? -1.0f : -0.5f;
	UE_LOG(LogIcMekan, Log, TEXT("%d oda"), Sehir->GetInteriors().Num());
}

void UIcMekan::Tick(float Gecen)
{
	Super::Tick(Gecen);
	if (!Isik || !Sehir.IsValid()) return;
	Bakis -= Gecen;
	if (Bakis <= 0.f)
	{
		Bakis = 0.15f;
		const APlayerController* Oyuncu = GetWorld()->GetFirstPlayerController();
		const APawn* Kawa = Oyuncu ? Oyuncu->GetPawn() : nullptr;
		const TArray<FSurInterior>& Odalar = Sehir->GetInteriors();
		const int32 Simdi = Kawa ? Odalar.IndexOfByPredicate([Yer = Sehir->GetActorTransform().InverseTransformPosition(Kawa->GetActorLocation())](const FSurInterior& O) { return O.Contains(Yer); }) : INDEX_NONE;
		if (Simdi != Oda)
		{
			if (Oda != INDEX_NONE) UGameplayStatics::DeactivateReverbEffect(this, IcAyari::Etiket);
			Oda = Simdi;
			if (Oda != INDEX_NONE)
			{
				const float Sonme = Odalar[Oda].Decay;
				Yanki = NewObject<UReverbEffect>(this);
				Yanki->DecayTime = Sonme;
				// Taş tiz sesi halıdan ve ahşaptan çok yansıtır: büyük harim parlak, kilimli oda boğuk
				Yanki->DecayHFRatio = Sonme > 1.5f ? 0.7f : 0.45f;
				Yanki->Density = 1.f;
				Yanki->Diffusion = 1.f;
				Yanki->Gain = 0.4f;
				Yanki->GainHF = Sonme > 1.5f ? 0.7f : 0.4f;
				Yanki->ReflectionsDelay = Sonme > 1.5f ? 0.03f : 0.006f;
				Yanki->LateDelay = Sonme > 1.5f ? 0.04f : 0.01f;
				Yanki->LateGain = 1.4f;
				UGameplayStatics::ActivateReverbEffect(this, Yanki, IcAyari::Etiket, 1.f, 1.f, IcAyari::Gecis);
			}
			UE_LOG(LogIcMekan, Verbose, TEXT("Oda %d"), Oda);
		}
	}
	const float Hedef = Oda == INDEX_NONE ? 0.f : 1.f;
	if (Icerisi != Hedef)
	{
		Icerisi = FMath::FInterpConstantTo(Icerisi, Hedef, Gecen, 1.f / IcAyari::Gecis);
		Isik->BlendWeight = FMath::SmoothStep(0.f, 1.f, Icerisi);
		Isik->bEnabled = Icerisi > 0.f;
	}
}
