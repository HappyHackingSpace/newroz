#pragma once

#include "CoreMinimal.h"
#include "SurPlan.generated.h"

/** Measures of the walls in metres, the web version's. Whatever stands on or against the walls reads them here. */
namespace SurWall
{
	inline constexpr double Height = 12.0;
	inline constexpr double Thickness = 3.2;
	/** A merlon every MerlonStep along the outer edge, MerlonHeight above the parapet. */
	inline constexpr double MerlonStep = 2.3;
	inline constexpr double MerlonHeight = 1.05;
	/** Solid course under the merlons along the outer edge of the wall walk. */
	inline constexpr double ParapetHeight = 1.0;
	/** Depth of the parapet and of every merlon, the towers' too. */
	inline constexpr double ParapetThickness = 0.75;
	/** The parapet's centre line runs this far inside the wall's outer face. */
	inline constexpr double ParapetInset = 0.35;

	inline constexpr double CornerTowerRadius = 6.0;
	inline constexpr double CornerTowerHeight = 15.0;
	inline constexpr double MajorTowerRadius = 9.5;
	inline constexpr double MajorTowerHeight = 19.0;
	/** The merlons on a tower are centred this far inside its rim. */
	inline constexpr double TowerMerlonInset = 0.3;
	/** The splayed foot is this many times the tower's radius. */
	inline constexpr double TowerFootScale = 1.2;
	/** Stretches longer than MidTowerSpacing get evenly spaced smaller towers, set MidTowerOffset outside the wall line. */
	inline constexpr double MidTowerSpacing = 30.0;
	inline constexpr double MidTowerRadius = 4.4;
	inline constexpr double MidTowerHeight = 14.0;
	inline constexpr double MidTowerOffset = 1.8;

	/** The gatehouse block is GatePier wider than the plan's gate width on each side and GatehouseHeight tall. */
	inline constexpr double GatePier = 3.0;
	inline constexpr double GatehouseHeight = 15.0;
	/** How much deeper than the wall the gatehouse block is, both faces together. */
	inline constexpr double GatehouseExtraDepth = 1.6;
	inline constexpr double GateArchWidth = 6.2;
	inline constexpr double GateArchHeight = 8.2;
	/** A tower flanks the gatehouse on each side, its centre GateTowerGap beyond the block. */
	inline constexpr double GateTowerRadius = 5.0;
	inline constexpr double GateTowerHeight = 16.5;
	inline constexpr double GateTowerGap = 1.5;

	inline constexpr double CitadelHeight = 8.0;
	inline constexpr double CitadelThickness = 2.6;
}

/**
 * The plan of the old city as Veri/harita.json records it: metres on the ground, X east and
 * Y south (the web version's x and z). Araclar/haritayi_kur.py fills it in, so the plan lives
 * in one file and the builders only decide how each thing is built.
 */
USTRUCT(BlueprintType)
struct NEWROZ_API FSurPlan
{
	GENERATED_BODY()

	/** Corners of the outer wall, in order around the city. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Sur")
	TArray<FVector2D> OuterWall;

	/** Corners that carry one of the great towers. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Sur")
	TArray<int32> MajorTowers;

	/** Wall edges (corner i to i + 1) with a main gate at their midpoint. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Sur")
	TArray<int32> GateEdges;

	/** Width of a gate in the plan; the gatehouse adds its piers around it. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Sur")
	double GateWidth = 8.0;

	/** The citadel's inner wall, from where it leaves the outer wall to where it rejoins it. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Sur")
	TArray<FVector2D> CitadelWall;

	/** Where the citadel gate stands on that wall. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Sur")
	FVector2D CitadelGate = FVector2D::ZeroVector;

	/** Unreal wants centimetres with Z up; plan Y stays on world Y so the map is not mirrored. */
	static FVector ToWorld(const FVector2D& Point, double Height = 0.0) { return FVector(Point.X, Point.Y, Height) * 100.0; }

	/** A point inside the walls, to tell a wall's outer face from its inner one. */
	FVector2D Centre() const
	{
		FVector2D Sum = FVector2D::ZeroVector;
		for (const FVector2D& Corner : OuterWall)
		{
			Sum += Corner;
		}
		return OuterWall.IsEmpty() ? Sum : Sum / OuterWall.Num();
	}
};
