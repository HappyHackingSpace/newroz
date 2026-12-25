#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "SurKit.h"
#include "SurPlan.h"
#include "SurCity.generated.h"

/**
 * Everything inside the walls: the palace and the monuments, the coppersmiths' street, the
 * Sahmaran well, the courtyard houses and their lanes, market stalls and street lamps.
 * The recipes and the random seed are the web version's, so the lanes run where they did there.
 *
 * Uses the surfaces Basalt, DarkBasalt, Limestone, Ablak, Plaster, Roof, Wood, LightWood, Gold,
 * Copper, Iron, Lead, Tile, Ember, Kilim, Lamp, Window, Water, Street and Awning0 to Awning3.
 */
UCLASS()
class NEWROZ_API ASurCity : public AActor
{
	GENERATED_BODY()

public:
	ASurCity();

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Sur")
	FSurPlan Plan;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Sur")
	FSurKitSettings Kit;

	/** Lays the city out again from the plan, replacing what the last call built. */
	UFUNCTION(BlueprintCallable, CallInEditor, Category = "Sur")
	void Rebuild();
};
