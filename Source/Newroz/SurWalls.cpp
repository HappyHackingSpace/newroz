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
			Ground.Box(1.15, SurWall::MerlonHeight, 0.75, Basalt, At.X + FMath::Sin(Angle) * (R - 0.3), H, At.Y + FMath::Cos(Angle) * (R - 0.3), Angle);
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
		const double Edge = OutSide * (T / 2 - 0.35);
		// The gaps between merlons are wide enough to walk through, so a parapet closes them
		Stretch.Box(Length, SurWall::ParapetHeight, 0.75, Basalt, 0, H, Edge);
		for (int32 I = 0; I < Merlons; ++I)
		{
			Stretch.Box(1.15, SurWall::MerlonHeight, 0.75, Basalt, ((I + 0.5) / Merlons - 0.5) * Length, H + SurWall::ParapetHeight, Edge);
		}
		return Out;
	}

	/** +1 or -1: which local Z side of a place laid along Dir faces Out. */
	double OutSideOf(FSurKit& Kit, const FVector2D& Centre, const FVector2D& Dir, const FVector2D& Out)
	{
		const FSurPlace Place{Kit, Centre.X, Centre.Y, YawOf(Dir)};
		return FVector2D::DotProduct(Place.Ground(0, 1) - Centre, Out) > 0 ? 1 : -1;
	}

	/** Measures of the gate details in metres. */
	namespace GateDetail
	{
		/** The gatehouse is this much deeper than the wall it stands in. */
		constexpr double Proud = 1.6;
		constexpr double SideDoorWidth = 2.2;
		constexpr double SideDoorHeight = 3.6;
		/** Solid stone between the large arch and a side door, and beyond the door to the end of the block. */
		constexpr double SideDoorPier = 1.3;
		constexpr double PilasterRadius = 0.42;
		constexpr double ReliefWidth = 1.5;
		constexpr double ReliefHeight = 1.1;
		constexpr double ReliefBase = 4.6;
		constexpr double BastionBite = 0.6;
	}

	/**
	 * A gatehouse block across a gap in a wall, with its arch and open doors. OutSide is +1 or -1:
	 * the local Z side that faces the country.
	 */
	void Gate(FSurKit& Kit, const FVector2D& Centre, const FVector2D& Along, double Width, double T, const FSurGate& Build, double OutSide)
	{
		const FSurPlace Gate{Kit, Centre.X, Centre.Y, YawOf(Along)};
		const double H = Build.Height;
		const double Depth = T + GateDetail::Proud;
		const double Face = Depth / 2;
		if (Build.Passages >= 3)
		{
			// A large arch with a small square-headed door on each side: stone to the door, the door, stone to the end
			const double Bay = Build.ArchWidth + 2 * GateDetail::SideDoorPier;
			Gate.Arches(Bay, H, Depth, Build.ArchWidth, Build.ArchHeight, 1, Basalt, 0, 0, 0);
			const double Wing = (Width - Bay) / 2;
			const double End = Wing - GateDetail::SideDoorWidth;
			for (const int32 Side : {-1, 1})
			{
				const double Door = Side * (Bay / 2 + GateDetail::SideDoorWidth / 2);
				Gate.Box(GateDetail::SideDoorWidth, H - GateDetail::SideDoorHeight, Depth, Basalt, Door, GateDetail::SideDoorHeight, 0);
				Gate.Box(GateDetail::SideDoorWidth + 0.5, 0.4, Depth + 0.1, Limestone, Door, GateDetail::SideDoorHeight, 0);
				if (End > UE_KINDA_SMALL_NUMBER)
				{
					Gate.Box(End, H, Depth, Basalt, Side * (Width / 2 - End / 2), 0, 0);
				}
			}
		}
		else
		{
			Gate.Arches(Width, H, Depth, Build.ArchWidth, Build.ArchHeight, 1, Basalt, 0, 0, 0);
		}
		// Inscription panel over the arch, on both faces
		for (const int32 Side : {-1, 1})
		{
			Gate.Box(Build.ArchWidth * 0.68, 1.1, 0.3, Limestone, 0, Build.ArchHeight + 0.5, Side * (Face + 0.05));
		}
		// The wooden leaves stand open, swung back into the city
		const double Leaf = Build.ArchWidth / 2 - 0.2;
		for (const int32 Side : {-1, 1})
		{
			const double Open = Side * 1.25;
			Gate.Box(Leaf, Build.ArchHeight * 0.78, 0.3, Wood, Side * Build.ArchWidth / 2 - FMath::Cos(Open) * Side * Leaf / 2, 0, FMath::Sin(Open) * Side * Leaf / 2, Open);
		}
		if (Build.bPilasters)
		{
			// Half columns on a plinth carry a moulding over the arch
			const double Shaft = Build.ArchHeight - Build.ArchWidth * SurPart::ArchRise;
			for (const int32 Side : {-1, 1})
			{
				const double X = Side * (Build.ArchWidth / 2 + GateDetail::PilasterRadius + 0.15);
				Gate.Box(1.1, 0.7, 0.7, DarkBasalt, X, 0, OutSide * (Face + 0.1));
				Gate.Cyl(GateDetail::PilasterRadius, Shaft - 0.7, Basalt, X, 0.7, OutSide * Face);
				Gate.Box(1.1, 0.35, 0.7, Limestone, X, Shaft, OutSide * (Face + 0.1));
			}
			Gate.Box(Build.ArchWidth + 2.6, 0.35, 0.45, Limestone, 0, Build.ArchHeight + 1.9, OutSide * (Face + 0.05));
		}
		if (Build.bReliefs)
		{
			// The carved animals are a pale slab in a dark frame; no figure is modelled
			for (const int32 Side : {-1, 1})
			{
				const double X = Side * (Build.ArchWidth / 2 + 1.5 + GateDetail::ReliefWidth / 2);
				Gate.Box(GateDetail::ReliefWidth + 0.4, GateDetail::ReliefHeight + 0.4, 0.2, DarkBasalt, X, GateDetail::ReliefBase - 0.2, OutSide * (Face + 0.02));
				Gate.Box(GateDetail::ReliefWidth, GateDetail::ReliefHeight, 0.2, Limestone, X, GateDetail::ReliefBase, OutSide * (Face + 0.08));
			}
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
			const int32 Index = Plan.GateEdges.IndexOfByKey(I);
			const FSurGate Build = Plan.Gates.IsValidIndex(Index) ? Plan.Gates[Index] : FSurGate();
			double Block = Build.BlockWidth > 0 ? Build.BlockWidth : GateBlock;
			// Side doors need room beside the arch, clear of the bastions that bite into the block's ends
			const double Least = Build.ArchWidth + 2 * (GateDetail::SideDoorPier + GateDetail::SideDoorWidth + GateDetail::BastionBite);
			if (Build.Passages >= 3 && Block < Least)
			{
				UE_LOG(LogTemp, Warning, TEXT("%s: the gate on edge %d is %.1f m wide, too narrow for side doors; built %.1f m wide"), *GetName(), I, Block, Least);
				Block = Least;
			}
			const FVector2D Out = Wall(Builder, A, Mid - Dir * Block / 2, SurWall::Height, SurWall::Thickness, Inside);
			Wall(Builder, Mid + Dir * Block / 2, B, SurWall::Height, SurWall::Thickness, Inside);
			Gate(Builder, Mid, Dir, Block, SurWall::Thickness, Build, OutSideOf(Builder, Mid, Dir, Out));
			// A bastion bites no more than this into the gatehouse, so it hides neither a side door nor the portal's trim
			const double Gap = FMath::Max(SurWall::GateTowerGap, Build.BastionRadius - GateDetail::BastionBite);
			for (const int32 Side : {-1, 1})
			{
				const FVector2D At = Mid + Dir * Side * (Block / 2 + Gap) + Out * Build.BastionOffset;
				Tower(Ground, At, Build.BastionRadius, Build.BastionHeight);
				if (FVector2D::DotProduct(Dir * Side, Build.InscribedBastion) > 0.5)
				{
					Ground.Cyl(Build.BastionRadius + 0.14, 1.0, Limestone, At.X, Build.BastionHeight * 0.45, At.Y);
				}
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
		FSurGate Plain;
		Plain.Height = SurWall::CitadelHeight + 2;
		Gate(Builder, Gap, Dir, GateBlock, SurWall::CitadelThickness, Plain, 1);
		for (const int32 Side : {-1, 1})
		{
			Tower(Ground, Gap + Dir * Side * (GateBlock / 2 + 1.2), 3.8, 11.0);
		}
	}

	Builder.Finish();
}
