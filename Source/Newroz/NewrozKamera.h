#pragma once

#include "CoreMinimal.h"
#include "Camera/PlayerCameraManager.h"
#include "NewrozKamera.generated.h"

/**
 * Oyuncunun kamera yöneticisi. Oyundaki bütün kamera sarsıntıları buradan geçer;
 * ayarlarda sarsıntı kapalıysa hiçbiri başlamaz (UNewrozAyarlar::bKameraSarsintisi).
 */
UCLASS()
class NEWROZ_API ANewrozKamera : public APlayerCameraManager
{
	GENERATED_BODY()

public:
	virtual UCameraShakeBase* StartCameraShake(TSubclassOf<UCameraShakeBase> ShakeClass, float Scale = 1.f,
		ECameraShakePlaySpace PlaySpace = ECameraShakePlaySpace::CameraLocal, FRotator UserPlaySpaceRot = FRotator::ZeroRotator) override;
	virtual UCameraShakeBase* StartCameraShake(TSubclassOf<UCameraShakeBase> ShakeClass, const FAddCameraShakeParams& Params) override;
	virtual UCameraShakeBase* StartCameraShakeFromSource(TSubclassOf<UCameraShakeBase> ShakeClass, UCameraShakeSourceComponent* SourceComponent, float Scale = 1.f,
		ECameraShakePlaySpace PlaySpace = ECameraShakePlaySpace::CameraLocal, FRotator UserPlaySpaceRot = FRotator::ZeroRotator) override;
};
