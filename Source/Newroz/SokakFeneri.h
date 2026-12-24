#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "SokakFeneri.generated.h"

class UMaterialInstanceDynamic;
class UPointLightComponent;
class UStaticMeshComponent;

/**
 * Direğin tepesinde küçük bir fener. Gece–gündüz döngüsü (UGunDongusu) akşam yakar, sabah söndürür.
 * Haritaya elle de konabilir; konmadıysa döngü kapılara ve önemli yerlere kendisi koyar.
 */
UCLASS()
class NEWROZ_API ASokakFeneri : public AActor
{
	GENERATED_BODY()

public:
	ASokakFeneri();

	virtual void Tick(float DeltaSeconds) override;

	/** 0 sönük, 1 tam yanık. */
	void SetGuc(float YeniGuc);

	/** Fenerin tam yanıkken ışığı (cd). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Fener")
	float IsikSiddeti = 15.f;

	/** Oyun başlarken altındaki zemine otursun. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Fener")
	bool bZemineOtur = true;

protected:
	virtual void BeginPlay() override;

private:
	UPROPERTY(VisibleAnywhere, Category = "Fener")
	TObjectPtr<UStaticMeshComponent> Direk;

	UPROPERTY(VisibleAnywhere, Category = "Fener")
	TObjectPtr<UStaticMeshComponent> Kafes;

	UPROPERTY(VisibleAnywhere, Category = "Fener")
	TObjectPtr<UPointLightComponent> Isik;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> KafesRengi;

	float Guc = 0.f;
	float Zaman = 0.f;

	void Parlat(float Titreme);
};
