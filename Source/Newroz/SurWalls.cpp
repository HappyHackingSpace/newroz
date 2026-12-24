#include "SurWalls.h"

namespace
{
	const FName Basalt("Basalt");
	const FName DarkBasalt("DarkBasalt");
	const FName Limestone("Limestone");
	const FName Wood("Wood");

	/** three.js yaw that turns local +X onto the plan direction Dir. */
	double YawOf(const FVector2D& Dir)
	{
		return -FMath::Atan2(Dir.Y, Dir.X);
	}

	void Tower(const FSurPlace& Ground, const FVector2D& At, double R, double H)
	{
		Ground.Cyl(R, H, Basalt, At.X, 0, At.Y);
		// Splayed foot and the white inscription band
		Ground.Cyl(R * SurWall::TowerFootScale, 1.6, DarkBasalt, At.X, 0, At.Y);
		Ground.Cyl(R + 0.12, 0.6, Limestone, At.X, H - 1.7, At.Y);
		const int32 Merlons = FMath::Max(8, FMath::RoundToInt32(R * UE_TWO_PI / 2.2));
		for (int32 I = 0; I < Merlons; ++I)
		{
			const double Angle = I * UE_TWO_PI / Merlons;
			Ground.Box(1.15, SurWall::MerlonHeight, SurWall::ParapetThickness, Basalt, At.X + FMath::Sin(Angle) * (R - SurWall::TowerMerlonInset), H, At.Y + FMath::Cos(Angle) * (R - SurWall::TowerMerlonInset), Angle);
		}
	}

	/** Returns the wall's outward normal on the plan, or zero for a stretch too short to build. */
	FVector2D Wall(FSurKit& Kit, const FVector2D& A, const FVector2D& B, double H, double T, const FVector2D& Inside)
	{
		const double Length = FVector2D::Distance(A, B);
		if (Length < 0.5)
		{
			return FVector2D::ZeroVector;
		}
		const FVector2D Mid = (A + B) * 0.5;
		const FVector2D Dir = (B - A) / Length;
		const FSurPlace Stretch{Kit, Mid.X, Mid.Y, YawOf(Dir)};
		Stretch.Box(Length, H, T, Basalt, 0, 0, 0);
		// Sloped plinth and the white inscription band that run along the real walls
		Stretch.Box(Length, 1.8, T + 1.4, DarkBasalt, 0, 0, 0);
		Stretch.Box(Length, 0.55, T + 0.15, Limestone, 0, H - 1.775, 0);

		FVector2D Out(-Dir.Y, Dir.X);
		if (FVector2D::DotProduct(Mid - Inside, Out) < 0)
		{
			Out = -Out;
		}
		// Merlons stand on the outer edge, which is local +Z or -Z depending on how the wall runs
		const double OutSide = FVector2D::DotProduct(Stretch.Ground(0, 1) - Mid, Out) > 0 ? 1 : -1;
		const int32 Merlons = FMath::FloorToInt32(Length / SurWall::MerlonStep);
		const double Edge = OutSide * (T / 2 - SurWall::ParapetInset);
		// The gaps between merlons are wide enough to walk through, so a parapet closes them
		Stretch.Box(Length, SurWall::ParapetHeight, SurWall::ParapetThickness, Basalt, 0, H, Edge);
		for (int32 I = 0; I < Merlons; ++I)
		{
			Stretch.Box(1.15, SurWall::MerlonHeight, SurWall::ParapetThickness, Basalt, ((I + 0.5) / Merlons - 0.5) * Length, H + SurWall::ParapetHeight, Edge);
		}
		return Out;
	}

	/** A gatehouse block across a gap in a wall, with the pointed arch and its open doors. */
	void Gate(FSurKit& Kit, const FVector2D& Centre, const FVector2D& Along, double Width, double H, double T)
	{
		const FSurPlace Gate{Kit, Centre.X, Centre.Y, YawOf(Along)};
		Gate.Arches(Width, H, T + SurWall::GatehouseExtraDepth, SurWall::GateArchWidth, SurWall::GateArchHeight, 1, Basalt, 0, 0, 0);
		// Inscription panel over the arch, on both faces
		for (const int32 Side : {-1, 1})
		{
			Gate.Box(4.2, 1.1, 0.3, Limestone, 0, SurWall::GateArchHeight + 0.5, Side * ((T + SurWall::GatehouseExtraDepth) / 2 + 0.05));
		}
		// The wooden leaves stand open, swung back into the city
		for (const int32 Side : {-1, 1})
		{
			const double Open = Side * 1.25;
			Gate.Box(2.9, 6.4, 0.3, Wood, Side * 3.1 - FMath::Cos(Open) * Side * 1.45, 0, FMath::Sin(Open) * Side * 1.45, Open);
		}
	}
}

ASurWalls::ASurWalls()
{
	PrimaryActorTick.bCanEverTick = false;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	// Static instance components can only attach to a static parent
	RootComponent->SetMobility(EComponentMobility::Static);
}

void ASurWalls::Rebuild()
{
	Modify();
	FSurKit Builder(this, Kit);
	const FSurPlace Ground{Builder};
	const FVector2D Inside = Plan.Centre();
	const double GateBlock = Plan.GateWidth + 2 * SurWall::GatePier;

	const int32 Corners = Plan.OuterWall.Num();
	for (int32 I = 0; I < Corners; ++I)
	{
		const FVector2D A = Plan.OuterWall[I];
		const FVector2D B = Plan.OuterWall[(I + 1) % Corners];
		const bool bMajor = Plan.MajorTowers.Contains(I);
		Tower(Ground, A, bMajor ? SurWall::MajorTowerRadius : SurWall::CornerTowerRadius, bMajor ? SurWall::MajorTowerHeight : SurWall::CornerTowerHeight);

		const double Length = FVector2D::Distance(A, B);
		const FVector2D Dir = (B - A) / Length;
		if (Plan.GateEdges.Contains(I))
		{
			const FVector2D Mid = (A + B) * 0.5;
			Wall(Builder, A, Mid - Dir * GateBlock / 2, SurWall::Height, SurWall::Thickness, Inside);
			Wall(Builder, Mid + Dir * GateBlock / 2, B, SurWall::Height, SurWall::Thickness, Inside);
			Gate(Builder, Mid, Dir, GateBlock, SurWall::GatehouseHeight, SurWall::Thickness);
			for (const int32 Side : {-1, 1})
			{
				Tower(Ground, Mid + Dir * Side * (GateBlock / 2 + SurWall::GateTowerGap), SurWall::GateTowerRadius, SurWall::GateTowerHeight);
			}
			continue;
		}

		const FVector2D Out = Wall(Builder, A, B, SurWall::Height, SurWall::Thickness, Inside);
		// The real walls carry 82 towers; long stretches get smaller ones between the corners
		const int32 Extra = FMath::FloorToInt32(Length / SurWall::MidTowerSpacing);
		for (int32 K = 1; K <= Extra; ++K)
		{
			Tower(Ground, A + (B - A) * (double(K) / (Extra + 1)) + Out * SurWall::MidTowerOffset, SurWall::MidTowerRadius, SurWall::MidTowerHeight);
		}
	}

	// The citadel's inner wall: a tower at each bend and a gate where the plan puts it
	for (int32 I = 0; I + 1 < Plan.CitadelWall.Num(); ++I)
	{
		const FVector2D A = Plan.CitadelWall[I];
		const FVector2D B = Plan.CitadelWall[I + 1];
		if (I > 0)
		{
			Tower(Ground, A, 4.4, 11.5);
		}
		const FVector2D Gap = Plan.CitadelGate;
		if (FVector2D::Distance(Gap, FMath::ClosestPointOnSegment2D(Gap, A, B)) > SurWall::CitadelThickness)
		{
			Wall(Builder, A, B, SurWall::CitadelHeight, SurWall::CitadelThickness, Inside);
			continue;
		}
		const FVector2D Dir = (B - A).GetSafeNormal();
		Wall(Builder, A, Gap - Dir * GateBlock / 2, SurWall::CitadelHeight, SurWall::CitadelThickness, Inside);
		Wall(Builder, Gap + Dir * GateBlock / 2, B, SurWall::CitadelHeight, SurWall::CitadelThickness, Inside);
		Gate(Builder, Gap, Dir, GateBlock, SurWall::CitadelHeight + 2, SurWall::CitadelThickness);
		for (const int32 Side : {-1, 1})
		{
			Tower(Ground, Gap + Dir * Side * (GateBlock / 2 + 1.2), 3.8, 11.0);
		}
	}

	Builder.Finish();
}
