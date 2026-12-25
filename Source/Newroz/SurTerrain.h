#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "SurTerrain.generated.h"

class ALandscape;
class UMaterialInterface;

/** Editor-side terrain tools for Araclar/haritayi_kur.py. */
UCLASS()
class NEWROZ_API USurTerrain : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
#if WITH_EDITOR
	/**
	 * Creates a Landscape from a square 16-bit RAW heightmap (rows run west to east, north row first),
	 * centred on the origin. Spacing is the distance between samples in cm. A sample of 32768 lands on
	 * MidHeight (cm) and one step is HeightScale / 128 cm, which is the Landscape's own convention.
	 * Only every Stride-th sample is kept: gentle ground needs no 2 m grid, and a coarser one is
	 * a quarter of the data in the map file and on a phone.
	 * Returns null when the file does not hold Size x Size samples or the kept grid does not fit 63-quad sections.
	 */
	UFUNCTION(BlueprintCallable, Category = "Sur", meta = (WorldContext = "WorldContext"))
	static ALandscape* ImportHeightmap(UObject* WorldContext, const FString& File, int32 Size, int32 Stride, double Spacing,
		double HeightScale, double MidHeight, UMaterialInterface* Material);
#endif
};
