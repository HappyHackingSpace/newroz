#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "SpringMeadow.generated.h"

class UInstancedStaticMeshComponent;
class UMaterialInterface;
class UStaticMesh;

/**
 * Newroz is in March: grass, nergis and gelincik grow on the banks of the Dicle and on the mound,
 * and the country around the walls has grass in patches, with stones and scrub between them.
 * The meadow only exists around the player, a 24 m cell at a time, because the river bank is far too
 * large to plant whole. Where things grow comes from the plan in Veri/harita.json, so nothing is
 * placed by hand and the map file is not touched.
 */
UCLASS()
class NEWROZ_API USpringMeadow : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void OnWorldBeginPlay(UWorld& World) override;
	virtual void Tick(float DeltaSeconds) override;
	virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(USpringMeadow, STATGROUP_Tickables); }

protected:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

private:
	struct FCell
	{
		/** One for each kind of plant or stone that the cell has. */
		TArray<TWeakObjectPtr<UInstancedStaticMeshComponent>> Patches;
	};

	/** How green the plan says a spot is, 0 to 1, before looking at what actually stands there. */
	double Green(const FVector2D& Metres) const;
	/** 1 in the open country outside the walls, 0 in the city and in the river. */
	double Open(const FVector2D& Metres) const;
	FCell Plant(const FIntPoint& Cell, const AActor* Player);
	UInstancedStaticMeshComponent* Patch(UStaticMesh* Mesh, double DrawnWithin, int32 CustomFloats, bool bShadow);
	void Clear(FCell& Cell);

	UPROPERTY()
	TArray<TObjectPtr<UStaticMesh>> Species;
	UPROPERTY()
	TObjectPtr<UStaticMesh> Gelincik;
	UPROPERTY()
	TObjectPtr<UStaticMesh> Nergis;

	/** Owns every patch, so they are cleaned up with the world. */
	UPROPERTY()
	TObjectPtr<AActor> Holder;

	TArray<FVector2D> River;
	TArray<FVector2D> Wall;
	FVector2D Mound = FVector2D::ZeroVector;
	double MoundRadius = 0.0;

	TMap<FIntPoint, FCell> Cells;
	/** The sg.FoliageQuality the planted cells were grown at. */
	int32 Quality = 3;
	float SinceLook = 0.f;
};
