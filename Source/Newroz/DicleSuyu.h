#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "DicleSuyu.generated.h"

class UMaterialInterface;

/**
 * Dicle'nin suyu (#136): haritadaki düz mavi şeritlerin yerine tek parça, akan bir nehir çizer.
 * Yol Veri/harita.json → dicle'den, genişlik ve su yüksekliği haritadaki şeritlerden alınır; harita dosyasına dokunmaz.
 * Şeritlerin çarpışması yerinde kalır, yani suda yürüme eskisi gibidir.
 */
UCLASS()
class NEWROZ_API UDicleSuyu : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	UDicleSuyu();

	virtual void OnWorldBeginPlay(UWorld& Dunya) override;

protected:
	virtual bool DoesSupportWorldType(const EWorldType::Type Tur) const override;

private:
	UPROPERTY()
	TObjectPtr<UMaterialInterface> Su;
};
