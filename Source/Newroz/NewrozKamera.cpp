#include "NewrozKamera.h"

#include "Camera/CameraShakeBase.h"
#include "NewrozAyarlar.h"

namespace KameraIci
{
	bool SarsintiAcik()
	{
		const UNewrozAyarlar* Ayarlar = UNewrozAyarlar::Get();
		return !Ayarlar || Ayarlar->bKameraSarsintisi;
	}
}

UCameraShakeBase* ANewrozKamera::StartCameraShake(TSubclassOf<UCameraShakeBase> ShakeClass, float Scale, ECameraShakePlaySpace PlaySpace, FRotator UserPlaySpaceRot)
{
	return KameraIci::SarsintiAcik() ? Super::StartCameraShake(ShakeClass, Scale, PlaySpace, UserPlaySpaceRot) : nullptr;
}

UCameraShakeBase* ANewrozKamera::StartCameraShake(TSubclassOf<UCameraShakeBase> ShakeClass, const FAddCameraShakeParams& Params)
{
	return KameraIci::SarsintiAcik() ? Super::StartCameraShake(ShakeClass, Params) : nullptr;
}

UCameraShakeBase* ANewrozKamera::StartCameraShakeFromSource(TSubclassOf<UCameraShakeBase> ShakeClass, UCameraShakeSourceComponent* SourceComponent, float Scale,
	ECameraShakePlaySpace PlaySpace, FRotator UserPlaySpaceRot)
{
	return KameraIci::SarsintiAcik() ? Super::StartCameraShakeFromSource(ShakeClass, SourceComponent, Scale, PlaySpace, UserPlaySpaceRot) : nullptr;
}
