#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "IcMekan.generated.h"

class APostProcessVolume;
class ASurCity;
class UReverbEffect;

/**
 * Kawa girilebilen bir odaya (Ulu Cami'nin harimi, Hasan Paşa Hanı'nın odaları; #43) girince ses yankılanır, dışarının
 * sesi duvarın ardında kalır, göz loşluğa alışır. Odaların yerini ve yankısını şehri kuran kod söyler (ASurCity::GetInteriors).
 */
UCLASS()
class NEWROZ_API UIcMekan : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void OnWorldBeginPlay(UWorld& Dunya) override;
	virtual void Tick(float Gecen) override;
	virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(UIcMekan, STATGROUP_Tickables); }

	/** Dışarının sesinden içeride duyulan pay: dışarıda 1. */
	float DisSes() const;
	/** 0 dışarıda, 1 içeride; eşikte yavaşça geçer. */
	float Icerilik() const { return Icerisi; }

protected:
	virtual bool DoesSupportWorldType(const EWorldType::Type Tur) const override;

private:
	TWeakObjectPtr<ASurCity> Sehir;

	UPROPERTY()
	TObjectPtr<UReverbEffect> Yanki;
	UPROPERTY()
	TObjectPtr<APostProcessVolume> Isik;

	int32 Oda = INDEX_NONE;
	float Icerisi = 0.f;
	float Bakis = 0.f;
};
