#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "SurKit.h"
#include "SurPlan.h"
#include "SurWalls.generated.h"

/**
 * The basalt city walls: the outer wall with its towers and four gates, and the citadel's
 * inner wall. Uses the surfaces CutBasalt, RoundBasalt and CutLimestone from Content/Malzemeler/Yapi and the modelled pieces.
 */
UCLASS()
class NEWROZ_API ASurWalls : public AActor
{
	GENERATED_BODY()

public:
	ASurWalls();

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Sur")
	FSurPlan Plan;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Sur")
	FSurKitSettings Kit;

	/** Lays the walls out again from the plan, replacing what the last call built. */
	UFUNCTION(BlueprintCallable, CallInEditor, Category = "Sur")
	void Rebuild();

	/** Lays the walls out again when the saved ones were built from an older recipe: the map need not be saved for every change here. */
	virtual void PostInitializeComponents() override;

private:
	/** Raise this whenever Rebuild() lays anything out differently. */
	static constexpr int32 Recipe = 1;

	/** The recipe the components in the map came from. */
	UPROPERTY()
	int32 BuiltFrom = 0;
};
