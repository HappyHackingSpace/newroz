#include "SurWalls.h"

namespace
{
	const FName CutBasalt("CutBasalt");
	const FName CutLimestone("CutLimestone");

	/** How far the cornice reaches out, and its height. */
	constexpr double CorniceDeep = 0.165;
	constexpr double CorniceTall = 0.26;

	/** three.js yaw that turns local +X onto the plan direction Dir. */
	double YawOf(const FVector2D& Dir)
	{
		return -FMath::Atan2(Dir.Y, Dir.X);
	}

	/** Pieces a metre wide side by side around a tower of radius R. Reach is how far they come out of it, where they have to meet. */
	void Ring(const FSurPlace& P, FName Name, const FVector2D& At, double R, double Y, double Reach, double Across = 1, double Tall = 1)
	{
		const int32 Count = FMath::Max(12, FMath::RoundToInt32(R * UE_TWO_PI / 1.5));
		const double Wide = 2 * (R + Reach) * FMath::Tan(UE_PI / Count);
		for (int32 I = 0; I < Count; ++I)
		{
			const double Angle = I * UE_TWO_PI / Count;
			P.Piece(Name, At.X + FMath::Sin(Angle) * R, Y, At.Y + FMath::Cos(Angle) * R, Angle, FVector(Wide, Across, Tall));
		}
	}

	/**
	 * A merlon at LX/LZ. Centuries have worn each one differently and broken some off short; the box that stops
	 * the player is as large as a whole one all the same.
	 */
	void Merlon(const FSurPlace& P, FRandomStream& Age, double LX, double LY, double LZ, double Ry = 0)
	{
		constexpr double Wide = 1.15;
		const double Left = Age.FRand() < 0.14 ? Age.FRandRange(0.3, 0.6) : Age.FRandRange(0.84, 1.0);
		P.Piece(SurPart::Merlon, LX, LY, LZ, Ry + Age.FRandRange(-0.03, 0.03), FVector(Wide * Age.FRandRange(0.88, 1.0), SurWall::ParapetThickness, SurWall::MerlonHeight * Left));
		P.Blocker(Wide, SurWall::MerlonHeight, SurWall::ParapetThickness, LX, LY, LZ, Ry);
	}

	/** Grass rooted in the joints of old masonry: a tuft or two close together, on average one place in Every metres of Length. */
	template <typename PlaceType>
	void Weeds(FRandomStream& Age, double Length, double Every, const PlaceType& Put)
	{
		for (double At = Age.FRandRange(0, 2 * Every); At < Length; At += Age.FRandRange(0.2, 2 * Every))
		{
			Put(At, FVector(Age.FRandRange(0.8, 1.9)), Age.FRandRange(0, UE_TWO_PI));
		}
	}

	/** CutBasalt wrapped around a drum of radius R. Each of these goes round a whole number of times, so the courses meet; the nearest fits. */
	FName RoundBasalt(double R)
	{
		struct FWrap
		{
			double Times;
			FName Material;
		};
		static const FWrap Wraps[] = {{13, "RoundBasalt13"}, {18, "RoundBasalt18"}, {24, "RoundBasalt24"}, {32, "RoundBasalt32"}};
		constexpr double Tile = 2.055;
		const FWrap* Best = &Wraps[0];
		for (const FWrap& Wrap : Wraps)
		{
			if (FMath::Abs(Wrap.Times - R * UE_TWO_PI / Tile) < FMath::Abs(Best->Times - R * UE_TWO_PI / Tile))
			{
				Best = &Wrap;
			}
		}
		return Best->Material;
	}

	void Tower(const FSurPlace& Ground, const FVector2D& At, double R, double H)
	{
		constexpr double FootTall = 1.6, Band = 0.6;
		const double FootDeep = R * (SurWall::TowerFootScale - 1), BandY = H - 1.7;
		FRandomStream Age(FMath::RoundToInt32(At.X * 31 + At.Y * 977));
		Ground.Cyl(R, H, RoundBasalt(R), At.X, 0, At.Y);
		// The splayed foot, and the white band under the top between two mouldings
		Ground.Cyl(R * SurWall::TowerFootScale, FootTall, RoundBasalt(R * SurWall::TowerFootScale), At.X, 0, At.Y);
		Ring(Ground, SurPart::Batter, At, R, FootTall, FootDeep, FootDeep, 1.2);
		Ground.Cyl(R + 0.1, Band, CutLimestone, At.X, BandY, At.Y);
		Ring(Ground, SurPart::Cornice, At, R, BandY - CorniceTall, CorniceDeep);
		Ring(Ground, SurPart::Cornice, At, R, H - CorniceTall, CorniceDeep);
		// Arrow slits in two storeys, one above the gap of the other
		const int32 Slits = FMath::RoundToInt32(R * UE_TWO_PI / 5);
		for (int32 I = 0; I < 2 * Slits; ++I)
		{
			const double Angle = I * UE_PI / Slits;
			Ground.Piece(SurPart::ArrowSlit, At.X + FMath::Sin(Angle) * R, H * (I % 2 ? 0.36 : 0.64), At.Y + FMath::Cos(Angle) * R, Angle);
		}
		const int32 Merlons = FMath::Max(8, FMath::RoundToInt32(R * UE_TWO_PI / 2.2));
		for (int32 I = 0; I < Merlons; ++I)
		{
			const double Angle = I * UE_TWO_PI / Merlons;
			Merlon(Ground, Age, At.X + FMath::Sin(Angle) * (R - SurWall::TowerMerlonInset), H, At.Y + FMath::Cos(Angle) * (R - SurWall::TowerMerlonInset), Angle);
		}
		// On the sloping foot, where earth gathers
		Weeds(Age, R * UE_TWO_PI, 1.6, [&](double Along, const FVector& Size, double Turned)
		{
			const double Up = Age.FRandRange(0.1, 0.95), Out = R + FootDeep * (1 - Up) - 0.03;
			Ground.Piece(SurPart::GrassTuft, At.X + FMath::Sin(Along / R) * Out, FootTall + 1.2 * Up - 0.03, At.Y + FMath::Cos(Along / R) * Out, Turned, Size);
		});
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
		Stretch.Box(Length, H, T, CutBasalt, 0, 0, 0);
		// The sloping foot and the white band that run along the real walls
		constexpr double FootTall = 1.8, FootDeep = 0.7, BandDeep = 0.075;
		Stretch.Box(Length, FootTall, T + 2 * FootDeep, CutBasalt, 0, 0, 0);
		Stretch.Box(Length, 0.55, T + 2 * BandDeep, CutLimestone, 0, H - 1.775, 0);
		for (const int32 Side : {-1, 1})
		{
			const double Ry = Side > 0 ? 0 : UE_PI;
			Stretch.Row(SurPart::Batter, Length, 0, FootTall, Side * T / 2, Ry, FootDeep);
			Stretch.Piece(SurPart::Cornice, 0, H - 1.775 - CorniceTall, Side * T / 2, Ry, FVector(Length, 1, 1));
		}

		FRandomStream Age(FMath::RoundToInt32(A.X * 31 + A.Y * 977 + B.X * 7));
		for (const int32 Side : {-1, 1})
		{
			Weeds(Age, Length, 1.6, [&](double Along, const FVector& Size, double Turned)
			{
				const double Up = Age.FRandRange(0.05, 0.95);
				Stretch.Piece(SurPart::GrassTuft, Along - Length / 2, FootTall + Up - 0.03, Side * (T / 2 + FootDeep * (1 - Up) - 0.03), Turned, Size);
			});
		}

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
		Stretch.Box(Length, SurWall::ParapetHeight, SurWall::ParapetThickness, CutBasalt, 0, H, Edge);
		const double OutRy = OutSide > 0 ? 0 : UE_PI;
		Stretch.Piece(SurPart::Cornice, 0, H - CorniceTall, OutSide * T / 2, OutRy, FVector(Length, 1, 1));
		const int32 Slits = FMath::FloorToInt32(Length / 7);
		for (int32 I = 0; I < Slits; ++I)
		{
			Stretch.Piece(SurPart::ArrowSlit, ((I + 0.5) / Slits - 0.5) * Length, H * 0.55, OutSide * T / 2, OutRy);
		}
		for (int32 I = 0; I < Merlons; ++I)
		{
			Merlon(Stretch, Age, ((I + 0.5) / Merlons - 0.5) * Length, H + SurWall::ParapetHeight, Edge);
		}
		// A few on the parapet as well, between the merlons
		Weeds(Age, Length, 5, [&](double Along, const FVector& Size, double Turned)
		{
			Stretch.Piece(SurPart::GrassTuft, Along - Length / 2, H + SurWall::ParapetHeight - 0.02, Edge, Turned, Size * 0.7);
		});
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
		constexpr double SideDoorHeight = 3.6;
		constexpr double PilasterRadius = 0.42;
		constexpr double ReliefWidth = 1.5;
		constexpr double ReliefHeight = 1.1;
		constexpr double ReliefBase = 4.6;
	}

	/**
	 * A gatehouse block across a gap in a wall, with its arch and open doors. OutSide is +1 or -1:
	 * the local Z side that faces the country.
	 */
	void Gate(FSurKit& Kit, const FVector2D& Centre, const FVector2D& Along, double Width, double T, const FSurGate& Build, double OutSide)
	{
		const FSurPlace Gate{Kit, Centre.X, Centre.Y, YawOf(Along)};
		const double H = Build.Height;
		const double Depth = T + SurWall::GatehouseExtraDepth;
		const double Face = Depth / 2;
		if (Build.Passages >= 3)
		{
			// A large arch with a small square-headed door on each side: stone to the door, the door, stone to the end
			const double Bay = Build.ArchWidth + 2 * SurWall::SideDoorPier;
			Gate.Arches(Bay, H, Depth, Build.ArchWidth, Build.ArchHeight, 1, CutBasalt, 0, 0, 0);
			const double Wing = (Width - Bay) / 2;
			const double End = Wing - SurWall::SideDoorWidth;
			for (const int32 Side : {-1, 1})
			{
				const double Door = Side * (Bay / 2 + SurWall::SideDoorWidth / 2);
				Gate.Box(SurWall::SideDoorWidth, H - GateDetail::SideDoorHeight, Depth, CutBasalt, Door, GateDetail::SideDoorHeight, 0);
				Gate.Box(SurWall::SideDoorWidth + 0.5, 0.4, Depth + 0.1, CutLimestone, Door, GateDetail::SideDoorHeight, 0);
				if (End > UE_KINDA_SMALL_NUMBER)
				{
					Gate.Box(End, H, Depth, CutBasalt, Side * (Width / 2 - End / 2), 0, 0);
				}
			}
		}
		else
		{
			Gate.Arches(Width, H, Depth, Build.ArchWidth, Build.ArchHeight, 1, CutBasalt, 0, 0, 0);
		}
		const double Spring = Build.ArchHeight - Build.ArchWidth * SurPart::ArchRise;
		for (const int32 Side : {-1, 1})
		{
			const double Ry = Side > 0 ? 0 : UE_PI;
			// Two-coloured stones around the arch and, where the block is tall enough, a blank white panel under a moulding
			Gate.Piece(SurPart::ArchRing, 0, Spring, Side * Face, Ry, FVector(Build.ArchWidth, 1, Build.ArchWidth));
			if (H > Build.ArchHeight + 3)
			{
				Gate.Box(Build.ArchWidth * 0.68, 1.1, 0.3, CutLimestone, 0, Build.ArchHeight + 1.25, Side * (Face + 0.05));
				Gate.Piece(SurPart::Cornice, 0, Build.ArchHeight + 2.35, Side * (Face + 0.05), Ry, FVector(Build.ArchWidth * 0.68 + 0.5, 1.6, 1));
			}
			Gate.Piece(SurPart::Cornice, 0, H - CorniceTall, Side * Face, Ry, FVector(Width, 1, 1));
		}
		// The wooden leaves stand open, swung back into the city
		const double Leaf = Build.ArchWidth / 2 - 0.2, LeafTall = Build.ArchHeight * 0.78;
		for (const int32 Side : {-1, 1})
		{
			const double Open = Side * 1.25;
			const double X = Side * Build.ArchWidth / 2 - FMath::Cos(Open) * Side * Leaf / 2, Z = FMath::Sin(Open) * Side * Leaf / 2;
			Gate.Blocker(Leaf, LeafTall, 0.3, X, 0, Z, Open);
			for (const double Turned : {Open, Open + UE_PI})
			{
				Gate.Piece(SurPart::DoorLeaf, X, 0.05, Z, Turned, FVector(Leaf / 1.4, 2, LeafTall / 2.4));
			}
		}
		if (Build.bPilasters)
		{
			// Half columns carry a moulding over the arch
			for (const int32 Side : {-1, 1})
			{
				const double X = Side * (Build.ArchWidth / 2 + GateDetail::PilasterRadius + 0.15), Z = OutSide * (Face + 0.1);
				Gate.Box(1.1, 0.7, 0.8, CutBasalt, X, 0, Z);
				Gate.Cyl(GateDetail::PilasterRadius, Spring - 0.7, CutBasalt, X, 0.7, Z);
				Gate.Piece(SurPart::ColumnCapital, X, Spring - 1.5 * GateDetail::PilasterRadius, Z, 0, FVector(GateDetail::PilasterRadius));
				Gate.Box(1.1, 0.35, 0.8, CutLimestone, X, Spring, Z);
			}
			Gate.Piece(SurPart::Cornice, 0, Build.ArchHeight + 2.7, OutSide * Face, OutSide > 0 ? 0 : UE_PI, FVector(Build.ArchWidth + 3.4, 2, 1.3));
		}
		if (Build.bReliefs)
		{
			// The carved animals are a pale slab in a dark frame; no figure is modelled
			for (const int32 Side : {-1, 1})
			{
				const double X = Side * (Build.ArchWidth / 2 + 1.5 + GateDetail::ReliefWidth / 2);
				Gate.Box(GateDetail::ReliefWidth + 0.4, GateDetail::ReliefHeight + 0.4, 0.2, CutBasalt, X, GateDetail::ReliefBase - 0.2, OutSide * (Face + 0.02));
				Gate.Box(GateDetail::ReliefWidth, GateDetail::ReliefHeight, 0.2, CutLimestone, X, GateDetail::ReliefBase, OutSide * (Face + 0.08));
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
			const FSurGateLayout Layout = Plan.GateLayout(I);
			const FSurGate& Build = Layout.Build;
			const double Block = Layout.Block;
			if (Layout.bWidened)
			{
				UE_LOG(LogTemp, Warning, TEXT("%s: the gate on edge %d is too narrow for side doors; built %.1f m wide"), *GetName(), I, Block);
			}
			const FVector2D Out = Wall(Builder, A, Mid - Dir * Block / 2, SurWall::Height, SurWall::Thickness, Inside);
			Wall(Builder, Mid + Dir * Block / 2, B, SurWall::Height, SurWall::Thickness, Inside);
			Gate(Builder, Mid, Dir, Block, SurWall::Thickness, Build, OutSideOf(Builder, Mid, Dir, Out));
			for (const int32 Side : {-1, 1})
			{
				const FVector2D At = Mid + Dir * Side * Layout.Bastion + Out * Build.BastionOffset;
				Tower(Ground, At, Build.BastionRadius, Build.BastionHeight);
				if (FVector2D::DotProduct(Dir * Side, Build.InscribedBastion) > 0.5)
				{
					Ground.Cyl(Build.BastionRadius + 0.14, 1.0, CutLimestone, At.X, Build.BastionHeight * 0.45, At.Y);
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
	BuiltFrom = Recipe;
	MarkPackageDirty();
}

void ASurWalls::PostInitializeComponents()
{
	Super::PostInitializeComponents();
	const UWorld* World = GetWorld();
	// One that was only just spawned has no plan yet: whoever spawned it builds it
	if (BuiltFrom != Recipe && Plan.OuterWall.Num() > 0 && World && World->IsGameWorld())
	{
		const double Start = FPlatformTime::Seconds();
		Rebuild();
		UE_LOG(LogTemp, Display, TEXT("%s: laid out again from recipe %d in %.0f ms"), *GetName(), Recipe, (FPlatformTime::Seconds() - Start) * 1000);
	}
}
