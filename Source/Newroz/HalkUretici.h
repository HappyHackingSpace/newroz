#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "HalkUretici.generated.h"

/**
 * Haritaya konan halk üreticisi: oyun başlayınca çevresine Sayi kadar halk karakteri koyar.
 * Kıyafetler (erkek, kadın, kapüşonlu yolcu) karışık seçilir; bir kısmı yerinde sohbet eder.
 * Karakterler yalnız sokak hizasındaki zemine konur (çatılara değil).
 */
UCLASS()
class NEWROZ_API AHalkUretici : public AActor
{
	GENERATED_BODY()

public:
	AHalkUretici();

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Halk")
	int32 Sayi = 10;

	/** Karakterlerin konacağı alanın yarıçapı (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Halk")
	float Yaricap = 2500.f;

	/** Yerinde sohbet edenlerin oranı (0–1). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Halk")
	float SohbetOrani = 0.3f;

	/** Halkın içinde çocukların oranı (0–1). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Halk")
	float CocukOrani = 0.14f;

protected:
	virtual void BeginPlay() override;
};
