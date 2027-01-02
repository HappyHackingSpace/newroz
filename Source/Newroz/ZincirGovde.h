#pragma once

#include "CoreMinimal.h"
#include "Components/PoseableMeshComponent.h"
#include "ZincirGovde.generated.h"

/**
 * Kemikleri bir çizgi boyunca dizilen yılan gövdesi: Dehak'ın yılanları ve Şahmaran'ın kuyruğu (#3).
 * Model Araclar/hikaye_karakterleri.py'den gelir: k00, k01... zinciri dümdüz uzanır, varsa "cene" kemiği ağzı açar.
 */
UCLASS()
class NEWROZ_API UZincirGovdesi : public UPoseableMeshComponent
{
	GENERATED_BODY()

public:
	/** Modeli takar. Model yoksa ya da zinciri tanınmazsa false. */
	bool Kur(const TCHAR* Yol);
	int32 KemikSayisi() const { return Zincir.Num(); }

	/** Zinciri çizgiye dizer. Cizgi ve Yukari bileşenin kendi uzayında; Yukari, uçtaki sırtın baktığı yön. Agiz derece. */
	void Diz(TConstArrayView<FVector> Cizgi, const FVector& Yukari, float Agiz = 0.f);

	/** Noktalardan geçen yumuşak eğri. */
	static TArray<FVector> Egri(TConstArrayView<FVector> Noktalar, int32 AraSayisi = 12);

private:
	TArray<FTransform> Asil;
	TArray<int32> Ebeveyn;
	TArray<int32> Zincir;
	int32 Cene = INDEX_NONE;
};
