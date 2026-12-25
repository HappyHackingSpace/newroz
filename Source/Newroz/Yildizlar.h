#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "Yildizlar.generated.h"

class UDirectionalLightComponent;
class UMaterialInstanceDynamic;
class UMaterialInterface;
class UStaticMesh;
class UStaticMeshComponent;

/**
 * Gece gökyüzündeki yıldızlar ve Samanyolu. Güneşin yüksekliğine bakar: batınca yavaşça belirir, doğmadan söner.
 * Gündüz hiç çizilmez. Gece–gündüz döngüsünün (#155) koduna bağlı değildir; güneşi kim döndürürse döndürsün çalışır.
 */
UCLASS()
class NEWROZ_API UYildizlar : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	UYildizlar();

	virtual void OnWorldBeginPlay(UWorld& Dunya) override;
	virtual void Tick(float Gecen) override;
	virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(UYildizlar, STATGROUP_Tickables); }

	/** 0 gündüz, 1 tam gece. */
	float Gece() const { return GeceDegeri; }

protected:
	virtual bool DoesSupportWorldType(const EWorldType::Type Tur) const override;

private:
	TWeakObjectPtr<UDirectionalLightComponent> Gunes;

	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> Kubbe;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> Malzeme;

	UPROPERTY()
	TObjectPtr<UStaticMesh> Kure;

	UPROPERTY()
	TObjectPtr<UMaterialInterface> Gok;

	float GeceDegeri = 0.f;
};
