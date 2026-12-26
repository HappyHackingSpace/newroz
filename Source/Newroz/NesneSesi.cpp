#include "NesneSesi.h"

#include "Components/AudioComponent.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundWaveProcedural.h"
#include "TimerManager.h"

TArray<float> NesneSesi::Uret(ENesneSesi Tur, float Perde)
{
	float Sure = 1.f;
	switch (Tur)
	{
	case ENesneSesi::Bakir: Sure = 2.2f; break;
	case ENesneSesi::Kapi: Sure = 1.2f; break;
	case ENesneSesi::Cikrik: Sure = 1.6f; break;
	case ENesneSesi::Su: Sure = 0.9f; break;
	case ENesneSesi::Fisilti: Sure = 2.4f; break;
	}

	TArray<float> Dalga;
	Dalga.SetNumZeroed(FMath::RoundToInt32(Sure * OrnekHizi));
	FRandomStream Rastgele(FMath::Rand());
	float Faz = 0.f, Alcak = 0.f, Yuksek = 0.f;
	for (int32 i = 0; i < Dalga.Num(); ++i)
	{
		const float T = float(i) / OrnekHizi;
		const float Oran = T / Sure;
		const float Gurultu = Rastgele.FRandRange(-1.f, 1.f);
		float D = 0.f;
		switch (Tur)
		{
		case ENesneSesi::Bakir:
		{
			// Dövme bakır kap: katları tam sayı olmayan titreşimler, inceler çabuk söner
			static constexpr float Kat[] = { 1.f, 1.52f, 2.31f, 3.17f, 4.43f };
			static constexpr float Guc[] = { 0.5f, 0.32f, 0.24f, 0.14f, 0.1f };
			for (int32 k = 0; k < UE_ARRAY_COUNT(Kat); ++k)
			{
				D += Guc[k] * FMath::Exp(-T * (1.8f + 1.9f * k)) * FMath::Sin(UE_TWO_PI * 430.f * Perde * Kat[k] * T);
			}
			D += Gurultu * 0.4f * FMath::Exp(-T * 220.f);
			break;
		}
		case ENesneSesi::Kapi:
		{
			// Ahşap gıcırtısı: takıla takıla kayan testere dişi
			const float Frekans = Perde * (95.f + 55.f * FMath::Sin(T * 5.3f) + 18.f * FMath::Sin(T * 31.f));
			Faz = FMath::Frac(Faz + Frekans / OrnekHizi);
			Alcak += 0.18f * ((Faz * 2.f - 1.f) + Gurultu * 0.25f - Alcak);
			D = Alcak * (0.35f + 0.25f * FMath::Sin(T * 17.f)) * FMath::Sin(UE_PI * Oran);
			break;
		}
		case ENesneSesi::Cikrik:
		{
			// Çıkrığın tahta dişleri: düzenli tıkırtı
			const float Dis = FMath::Fmod(T, 0.16f);
			D = FMath::Exp(-Dis * 70.f) * (0.35f * FMath::Sin(UE_TWO_PI * 310.f * Perde * Dis) + 0.12f * Gurultu);
			break;
		}
		case ENesneSesi::Su:
			// Kovanın suya değmesi: gürültü gittikçe boğuklaşır
			Alcak += FMath::Lerp(0.45f, 0.05f, Oran) * (Gurultu - Alcak);
			D = Alcak * 1.1f * FMath::Exp(-T * 5.f) * FMath::Min(1.f, T * 80.f);
			break;
		case ENesneSesi::Fisilti:
			// Nefes gibi, hecelere bölünmüş tıslama
			Alcak += 0.55f * (Gurultu - Alcak);
			Yuksek += 0.2f * (Alcak - Yuksek);
			D = (Alcak - Yuksek) * 0.5f * FMath::Square(FMath::Sin(T * 6.5f)) * FMath::Sin(UE_PI * Oran);
			break;
		}
		Dalga[i] = FMath::Clamp(D, -1.f, 1.f);
	}
	// Sonda tık sesi çıkmasın
	const int32 Kuyruk = FMath::Min(Dalga.Num(), OrnekHizi / 50);
	for (int32 i = 0; i < Kuyruk; ++i) Dalga[Dalga.Num() - 1 - i] *= float(i) / Kuyruk;
	return Dalga;
}

void NesneSesi::Cal(const AActor* Nerede, ENesneSesi Tur, float Perde)
{
	UWorld* Dunya = Nerede ? Nerede->GetWorld() : nullptr;
	if (!Dunya || !Dunya->bAllowAudioPlayback || !Dunya->GetAudioDeviceRaw()) return;

	const TArray<float> Dalga = Uret(Tur, Perde);
	TArray<int16> Ornekler;
	Ornekler.Reserve(Dalga.Num());
	for (const float D : Dalga) Ornekler.Add(int16(D * 32000.f));

	USoundWaveProcedural* Ses = NewObject<USoundWaveProcedural>(Dunya);
	Ses->SetSampleRate(OrnekHizi);
	Ses->NumChannels = 1;
	Ses->Duration = float(Dalga.Num()) / OrnekHizi;
	Ses->SoundGroup = SOUNDGROUP_Default;
	Ses->QueueAudio(reinterpret_cast<const uint8*>(Ornekler.GetData()), Ornekler.Num() * sizeof(int16));

	USoundAttenuation* Uzaklik = NewObject<USoundAttenuation>(Dunya);
	Uzaklik->Attenuation.AttenuationShapeExtents = FVector(400.f);
	Uzaklik->Attenuation.FalloffDistance = 2500.f;

	UAudioComponent* Calan = UGameplayStatics::SpawnSoundAtLocation(Dunya, Ses, Nerede->GetActorLocation(), FRotator::ZeroRotator, 1.f, 1.f, 0.f, Uzaklik);
	if (!Calan) return;
	// Hesaplanan ses kendiliğinden bitmez, sessizlik çalmayı sürdürür
	FTimerHandle Zamanlayici;
	Dunya->GetTimerManager().SetTimer(Zamanlayici, FTimerDelegate::CreateWeakLambda(Calan, [Calan] { Calan->Stop(); }), Ses->Duration + 0.3f, false);
}
