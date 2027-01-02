#include "SurCity.h"

namespace
{
	namespace Mat
	{
		const FName Basalt("Basalt"), DarkBasalt("DarkBasalt"), Limestone("Limestone"), Ablak("Ablak");
		const FName Plaster("Plaster"), Roof("Roof"), Wood("Wood"), LightWood("LightWood");
		const FName Gold("Gold"), Copper("Copper"), Iron("Iron"), Lead("Lead"), Tile("Tile");
		const FName Ember("Ember"), Kilim("Kilim"), Lamp("Lamp"), Window("Window");
		const FName Water("Water"), Street("Street"), Leaf("Leaf");
		const FName CutBasalt("CutBasalt"), CutLimestone("CutLimestone"), CutAblak("CutAblak"), RoofTile("RoofTile"), Render("Render"), Earth("Earth");
		const FName Carved("YapiSutun"), LeadSheet("YapiKursun");
		const FName Awnings[] = {"Awning0", "Awning1", "Awning2", "Awning3"};
	}

	// Value noise, fbm and the seeded generator repeat the web version's, so the generated
	// houses land where they stood there.
	double Hash(double X, double Y)
	{
		const double S = FMath::Sin(X * 127.1 + Y * 311.7) * 43758.5453;
		return S - FMath::Floor(S);
	}

	double Noise(double X, double Y)
	{
		const double CellX = FMath::Floor(X), CellY = FMath::Floor(Y);
		const double FX = X - CellX, FY = Y - CellY;
		const double UX = FX * FX * (3 - 2 * FX), UY = FY * FY * (3 - 2 * FY);
		const double A = Hash(CellX, CellY), B = Hash(CellX + 1, CellY), C = Hash(CellX, CellY + 1), D = Hash(CellX + 1, CellY + 1);
		return A + (B - A) * UX + (C - A) * UY + (A - B - C + D) * UX * UY;
	}

	double Fbm(double X, double Y)
	{
		double Value = 0, Amplitude = 0.5, Frequency = 1;
		for (int32 I = 0; I < 5; ++I)
		{
			Value += Amplitude * Noise(X * Frequency, Y * Frequency);
			Frequency *= 2;
			Amplitude *= 0.5;
		}
		return Value;
	}

	/** Mulberry32. */
	struct FRandom
	{
		uint32 State;

		explicit FRandom(uint32 Seed) : State(Seed) {}

		double operator()()
		{
			State += 0x6D2B79F5u;
			uint32 T = State;
			T = (T ^ (T >> 15)) * (T | 1u);
			T ^= T + (T ^ (T >> 7)) * (T | 61u);
			return double(T ^ (T >> 14)) / 4294967296.0;
		}
	};

	bool InPolygon(const FVector2D& P, const TArray<FVector2D>& Poly)
	{
		bool bInside = false;
		for (int32 I = 0, J = Poly.Num() - 1; I < Poly.Num(); J = I++)
		{
			const FVector2D& A = Poly[I];
			const FVector2D& B = Poly[J];
			if ((A.Y > P.Y) != (B.Y > P.Y) && P.X < (B.X - A.X) * (P.Y - A.Y) / (B.Y - A.Y) + A.X)
			{
				bInside = !bInside;
			}
		}
		return bInside;
	}

	double SegmentDistance(const FVector2D& P, const FVector2D& A, const FVector2D& B)
	{
		const FVector2D AB = B - A;
		const double T = FMath::Clamp(FVector2D::DotProduct(P - A, AB) / AB.SizeSquared(), 0.0, 1.0);
		return FVector2D::Distance(P, A + AB * T);
	}

	/** A circle on the plan that houses and stalls keep out of. */
	struct FReserved
	{
		FVector2D At;
		double R;
	};

	// --- House details ---

	/** Turns a piece's front, local +Z, towards +X; towards -X it is the negative, towards -Z it is Back. */
	constexpr double ToRight = UE_HALF_PI;
	constexpr double Back = UE_PI;

	/** Which sides or corners of a box get something, seen from above with the front at the bottom. */
	namespace ESide
	{
		constexpr uint8 Front = 1, Rear = 2, Left = 4, Right = 8, All = 15;
	}

	/** One moulding along the chosen sides of a box W by D; it runs on past the corners by its own depth so that it closes around them. */
	void Around(const FSurPlace& P, FName Name, double Deep, double W, double D, double LX, double LY, double LZ, uint8 Sides)
	{
		const FVector Across(W + 2 * Deep, 1, 1), Along(D + 2 * Deep, 1, 1);
		if (Sides & ESide::Front) { P.Piece(Name, LX, LY, LZ + D / 2, 0, Across); }
		if (Sides & ESide::Rear) { P.Piece(Name, LX, LY, LZ - D / 2, Back, Across); }
		if (Sides & ESide::Right) { P.Piece(Name, LX + W / 2, LY, LZ, ToRight, Along); }
		if (Sides & ESide::Left) { P.Piece(Name, LX - W / 2, LY, LZ, -ToRight, Along); }
	}

	void Cornice(const FSurPlace& P, double W, double D, double LX, double Top, double LZ, uint8 Sides = ESide::All)
	{
		Around(P, SurPart::Cornice, 0.165, W, D, LX, Top - 0.26, LZ, Sides);
	}

	void Plinth(const FSurPlace& P, double W, double D, double LX, double LZ, uint8 Sides = ESide::All)
	{
		Around(P, SurPart::Plinth, 0.1, W, D, LX, 0, LZ, Sides);
	}

	/** Corner stones up the edge at LX/LZ of a wall H high. SX and SZ say which way the corner points. */
	void Quoins(const FSurPlace& P, double LX, double LZ, int32 SX, int32 SZ, double H, double Base = 0)
	{
		const int32 Count = FMath::Max(1, FMath::RoundToInt32(H / SurPart::QuoinHeight));
		const double Tall = H / Count;
		const double Ry = SX > 0 ? (SZ > 0 ? 0 : UE_HALF_PI) : (SZ > 0 ? -UE_HALF_PI : UE_PI);
		for (int32 I = 0; I < Count; ++I)
		{
			P.Piece(SurPart::Quoin, LX, Base + I * Tall, LZ, Ry, FVector(1, 1, Tall / SurPart::QuoinHeight));
		}
	}

	void BarredWindow(const FSurPlace& P, double LX, double LY, double LZ, double Ry)
	{
		P.Piece(SurPart::Window, LX, LY, LZ, Ry);
		P.Piece(SurPart::WindowBars, LX, LY, LZ, Ry);
	}

	/** Stones around the head of an opening Arches() made with the same width and height. LZ is the face of the wall. */
	void Ring(const FSurPlace& P, double ArchW, double ArchH, double LX, double LY, double LZ, double Ry = 0)
	{
		P.Piece(SurPart::ArchRing, LX, LY + ArchH - ArchW * SurPart::ArchRise, LZ, Ry, FVector(ArchW, 1, ArchW));
	}

	/**
	 * Flat roof of beaten earth over walls W by D that end at LY. One that is climbed to keeps a level deck
	 * to walk on, and only a skin of earth over it. Returns the height of its top.
	 */
	double EarthRoof(const FSurPlace& P, double W, double D, double LX, double LY, double LZ, bool bWalked)
	{
		if (bWalked)
		{
			P.Deck(W + 0.2, 0.35, D + 0.2, Mat::Earth, LX, LY, LZ);
			P.Piece(SurPart::EarthRoof, LX, LY + 0.33, LZ, 0, FVector(W + 0.16, D + 0.16, 0.35));
			return LY + 0.35;
		}
		P.Box(W + 0.2, 0.2, D + 0.2, Mat::Earth, LX, LY, LZ);
		P.Piece(SurPart::EarthRoof, LX, LY + 0.17, LZ, 0, FVector(W + 0.34, D + 0.34, 1.3));
		return LY + 0.3;
	}

	/** Low wall with a stone coping around a flat roof W by D whose top is at LY: people sleep up here in summer. */
	void Parapet(const FSurPlace& P, double W, double D, FName Material, double LX, double LY, double LZ)
	{
		constexpr double High = 0.6, Thick = 0.24;
		for (const int32 S : {-1, 1})
		{
			P.Box(W, High, Thick, Material, LX, LY, LZ + S * (D / 2 - Thick / 2));
			P.Box(Thick, High, D - 2 * Thick, Material, LX + S * (W / 2 - Thick / 2), LY, LZ);
			P.Row(SurPart::Coping, W + 0.1, LX, LY + High, LZ + S * (D / 2 - Thick / 2), 0, 0.36);
			P.Row(SurPart::Coping, D - 2 * Thick - 0.1, LX + S * (W / 2 - Thick / 2), LY + High, LZ, UE_HALF_PI, 0.36);
		}
	}

	/**
	 * Kabalti: a room built over a passage Gap wide between two houses, on side walls and a pointed
	 * arch at each end. Local X runs across the passage and LZ is the middle of the room.
	 */
	void Kabalti(const FSurPlace& P, double Gap, double LZ)
	{
		constexpr double Clear = 3.0, Depth = 3.6, Room = 2.5, ArchH = 2.6;
		for (const int32 S : {-1, 1})
		{
			// Two centimetres into the passage, so the wall never shares a face with the house behind it
			P.Box(0.3, Clear, Depth, Mat::CutBasalt, S * (Gap / 2 + 0.13), 0, LZ);
			// Between the side walls, not through them: the arch would flicker against their ends
			P.Arches(Gap - 0.04, Clear, 0.4, Gap - 0.5, ArchH, 1, Mat::CutBasalt, 0, 0, LZ + S * (Depth / 2 - 0.2));
			Ring(P, Gap - 0.5, ArchH, 0, 0, LZ + S * Depth / 2, S > 0 ? 0 : Back);
		}
		// Beams show under the room, as the timber floor they carry would
		for (const double Z : {-1.15, -0.4, 0.4, 1.15})
		{
			P.Box(Gap + 0.3, 0.17, 0.15, Mat::Wood, 0, Clear - 0.17, LZ + Z);
		}
		P.Box(Gap - 0.02, 0.04, Depth - 0.84, Mat::Wood, 0, Clear - 0.03, LZ);
		P.Box(Gap + 0.56, Room, Depth, Mat::CutBasalt, 0, Clear, LZ);
		Cornice(P, Gap + 0.56, Depth, 0, Clear + Room, LZ, ESide::Front | ESide::Rear);
		EarthRoof(P, Gap + 0.56, Depth, 0, Clear + Room, LZ, false);
		for (const int32 S : {-1, 1})
		{
			BarredWindow(P, 0, Clear + 0.45, LZ + S * Depth / 2, S > 0 ? 0 : Back);
		}
	}

	/** Street fountain: a slab of cut stone with an arched niche, a spout and a trough to drink from. */
	void Fountain(const FSurPlace& P)
	{
		P.Box(2.6, 2.8, 0.5, Mat::CutBasalt, 0, 0, 0);
		P.Piece(SurPart::Fountain, 0, 0, 0);
		P.Blocker(2.3, 0.56, 0.95, 0, 0, 0.73);
		P.Blocker(2.6, 0.1, 0.65, 0, 0, 1.53);
	}

	// --- Building parts (local +Z is the front) ---

	/** Which order a column's capital follows. */
	enum class ECapital : uint8 { Muqarnas, Leaf };

	/** Stone column with its base and capital, H from the ground to the top of the capital; its shaft blocks. */
	void Column(const FSurPlace& P, double R, double H, double LX, double LY, double LZ, ECapital Capital = ECapital::Muqarnas, FName Shaft = Mat::Carved)
	{
		const double Foot = 1.05 * R, Head = (Capital == ECapital::Leaf ? 2.15 : 1.5) * R;
		P.Piece(SurPart::ColumnBase, LX, LY, LZ, 0, FVector(R));
		P.Cyl(R, H - Foot - Head + 0.02, Shaft, LX, LY + Foot - 0.01, LZ);
		P.Piece(Capital == ECapital::Leaf ? SurPart::ColumnLeafCapital : SurPart::ColumnCapital, LX, LY + H - Head, LZ, 0, FVector(R));
	}

	/** Arches() with two-coloured stones around each opening, on the front and, if it is seen, on the back. */
	void Arcade(const FSurPlace& P, double Width, double Height, double Depth, double ArchW, double ArchH, int32 Count, FName Material,
		double LX, double LY, double LZ, double Ry = 0, bool bBack = true)
	{
		P.Arches(Width, Height, Depth, ArchW, ArchH, Count, Material, LX, LY, LZ, Ry);
		const double C = FMath::Cos(Ry), S = FMath::Sin(Ry);
		for (int32 I = 0; I < Count; ++I)
		{
			const double Along = (I + 0.5) * Width / Count - Width / 2;
			for (const int32 Side : {-1, 1})
			{
				if (Side > 0 || bBack)
				{
					const double Out = Side * Depth / 2;
					Ring(P, ArchW, ArchH, LX + Along * C + Out * S, LY, LZ - Along * S + Out * C, Side > 0 ? Ry : Ry + Back);
				}
			}
		}
	}

	/** Arcade whose arches spring from columns instead of from piers that reach the ground. */
	void Colonnade(const FSurPlace& P, double Width, double Height, double Depth, int32 Count, double ColumnH, double R, FName Material,
		double LX, double LZ, ECapital Capital = ECapital::Muqarnas)
	{
		const double Bay = Width / Count, ArchW = Bay - 2.4 * R;
		Arcade(P, Width, Height - ColumnH, Depth, ArchW, FMath::Min(ArchW * SurPart::ArchRise + 0.25, Height - ColumnH - 0.4), Count, Material, LX, ColumnH, LZ);
		for (int32 I = 0; I <= Count; ++I)
		{
			const double Edge = I == 0 ? 1.3 * R : I == Count ? -1.3 * R : 0;
			Column(P, R, ColumnH, LX + I * Bay - Width / 2 + Edge, 0, LZ, Capital);
		}
	}

	/** Eight columns on a circle of radius R around LX/LZ, joined by lintels on top: what the roof of a court's fountain stands on. */
	void EightColumns(const FSurPlace& P, double R, double Shaft, double H, double LX, double LZ)
	{
		const double Side = R * FMath::Cos(UE_PI / 8), Width = 2 * R * FMath::Sin(UE_PI / 8) + 0.1;
		for (int32 I = 0; I < 8; ++I)
		{
			const double A = (I + 0.5) * UE_TWO_PI / 8, B = I * UE_TWO_PI / 8;
			Column(P, Shaft, H, LX + FMath::Cos(A) * R, 0, LZ + FMath::Sin(A) * R);
			P.Box(Width, 0.35, 0.34, Mat::CutLimestone, LX + FMath::Sin(B) * Side, H, LZ + FMath::Cos(B) * Side, B);
		}
	}

	/**
	 * Count of one piece at even steps along a wall Width wide, their feet at LY. Axis is the wall's distance from LX/LZ,
	 * negative for a wall that faces the centre across a court. Skip leaves out those nearer than that to the middle.
	 */
	void Line(const FSurPlace& P, FName Name, int32 Count, double Width, double Axis, double LX, double LY, double LZ, double Ry, double Skip = 0)
	{
		const double C = FMath::Cos(Ry), S = FMath::Sin(Ry);
		for (int32 I = 0; I < Count; ++I)
		{
			const double At = (I + 0.5) * Width / Count - Width / 2;
			if (FMath::Abs(At) >= Skip)
			{
				P.Piece(Name, LX + At * C + Axis * S, LY, LZ - At * S + Axis * C, Ry);
			}
		}
	}

	/** Merlons along the edges of a flat roof W by D whose top is at LY. */
	void Battlement(const FSurPlace& P, double W, double D, double LX, double LY, double LZ)
	{
		constexpr double Wide = 0.8, Thick = 0.5, Step = 1.5;
		const auto Edge = [&](double Length, double Axis, double Ry)
		{
			const int32 Count = FMath::Max(2, FMath::RoundToInt32(Length / Step));
			for (int32 I = 0; I < Count; ++I)
			{
				const double At = (Length - Wide) * (I / double(Count - 1) - 0.5);
				P.Piece(SurPart::Merlon, LX + At * FMath::Cos(Ry) + Axis * FMath::Sin(Ry), LY, LZ - At * FMath::Sin(Ry) + Axis * FMath::Cos(Ry), Ry, FVector(Wide, Thick, 0.95));
			}
		};
		for (const int32 S : {-1, 1})
		{
			Edge(W, S * (D / 2 - Thick / 2), 0);
			Edge(D - 2 * Step, S * (W / 2 - Thick / 2), UE_HALF_PI);
		}
	}

	/** Flat earth roof in four strips over wings Deep deep around a court, walls W by D outside that end at LY. */
	void CourtRoof(const FSurPlace& P, double W, double D, double Deep, double LY)
	{
		for (const int32 S : {-1, 1})
		{
			EarthRoof(P, W, Deep, 0, LY, S * (D / 2 - Deep / 2), false);
			EarthRoof(P, Deep, D - 2 * Deep - 0.2, S * (W / 2 - Deep / 2), LY, 0, false);
		}
	}

	/** Quoins on the four corners of a box W by D. */
	void AllQuoins(const FSurPlace& P, double W, double D, double LX, double LZ, double H, double Base = 0)
	{
		for (const FVector2D S : {FVector2D(1, 1), FVector2D(-1, 1), FVector2D(1, -1), FVector2D(-1, -1)})
		{
			Quoins(P, LX + S.X * W / 2, LZ + S.Y * D / 2, int32(S.X), int32(S.Y), H, Base);
		}
	}

	/** One side's windows in two rows: barred ones below, pierced stone ones under the cornice. Axis is the wall's distance from LX/LZ. */
	void WindowRows(const FSurPlace& P, double Width, double Axis, int32 Count, double High, double LX, double LZ, double Ry, bool bLow = true, double Skip = 0)
	{
		const double C = FMath::Cos(Ry), S = FMath::Sin(Ry);
		for (int32 I = 0; I < Count; ++I)
		{
			const double Along = (I + 0.5) * Width / Count - Width / 2;
			if (FMath::Abs(Along) < Skip)
			{
				continue;
			}
			const double X = LX + Along * C + Axis * S, Z = LZ - Along * S + Axis * C;
			if (bLow)
			{
				P.Piece(SurPart::MosqueWindow, X, 1.3, Z, Ry);
			}
			if (High > 0)
			{
				P.Piece(SurPart::MosqueWindowHigh, X, High, Z, Ry);
			}
		}
	}

	/** Square stone minaret of the Artuqids: a plain shaft parted by thin mouldings, a railed balcony on corbels, a kiosk under a small pyramid. */
	void SquareMinaret(const FSurPlace& P, double LX, double LZ, double W, double H, FName Body = Mat::CutBasalt)
	{
		P.Box(W, H, W, Body, LX, 0, LZ);
		Plinth(P, W, W, LX, LZ);
		const auto Sides = [&P, LX, LZ](FName Name, double Out, double LY)
		{
			for (const double Ry : {0.0, ToRight, Back, -ToRight})
			{
				P.Piece(Name, LX + FMath::Sin(Ry) * Out, LY, LZ + FMath::Cos(Ry) * Out, Ry);
			}
		};
		int32 Storey = 0;
		for (const double F : {0.24, 0.47, 0.68, 0.86})
		{
			Around(P, SurPart::Cornice, 0.165, W, W, LX, H * F, LZ, ESide::All);
			if (Storey < 3)
			{
				Sides(Storey == 2 ? SurPart::MosqueWindowHigh : SurPart::WindowSlit, W / 2, H * (F + 0.08));
			}
			++Storey;
		}
		// The balcony: a slab on corbels with a pierced parapet
		constexpr double Reach = 0.55;
		const double Wide = W + 2 * Reach;
		for (const double Step : {0.0, 1.0})
		{
			const double Out = W + Step * 0.4;
			P.Box(Out, 0.32, Out, Mat::CutBasalt, LX, H - 0.64 + Step * 0.32, LZ);
			for (const double Ry : {0.0, ToRight, Back, -ToRight})
			{
				P.Row(SurPart::Corbels, Out, LX + FMath::Sin(Ry) * Out / 2, H - 0.64 + Step * 0.32, LZ + FMath::Cos(Ry) * Out / 2, Ry);
			}
		}
		P.Box(Wide, 0.25, Wide, Mat::CutLimestone, LX, H, LZ);
		for (const double Ry : {0.0, ToRight, Back, -ToRight})
		{
			P.Row(SurPart::StoneRail, Wide - 0.1, LX + FMath::Sin(Ry) * (Wide / 2 - 0.1), H + 0.25, LZ + FMath::Cos(Ry) * (Wide / 2 - 0.1), Ry);
		}
		// The kiosk
		const double K = W * 0.62, KioskH = 3.4;
		P.Box(K, KioskH, K, Body, LX, H + 0.25, LZ);
		for (const double Ry : {0.0, ToRight, Back, -ToRight})
		{
			const double Out = K / 2;
			P.Piece(SurPart::MosqueWindowHigh, LX + FMath::Sin(Ry) * Out, H + 0.75, LZ + FMath::Cos(Ry) * Out, Ry);
		}
		Cornice(P, K, K, LX, H + 0.25 + KioskH, LZ);
		P.Pyramid(K + 0.3, K * 0.75, Mat::CutBasalt, LX, H + 0.25 + KioskH, LZ);
		P.Piece(SurPart::Finial, LX, H + 0.2 + KioskH + K * 0.75, LZ, 0, FVector(1.2));
	}

	/** Ottoman round minaret: a square foot, a striped shaft, a balcony on muqarnas and a lead-clad spire. */
	void RoundMinaret(const FSurPlace& P, double LX, double LZ, double R, double H, FName Body = NAME_None)
	{
		constexpr double Foot = 4.6, Neck = 1.3;
		P.Box(R * 2.6, Foot, R * 2.6, Mat::CutBasalt, LX, 0, LZ);
		Plinth(P, R * 2.6, R * 2.6, LX, LZ);
		Cornice(P, R * 2.6, R * 2.6, LX, Foot, LZ);
		P.Piece(SurPart::MinaretFoot, LX, Foot, LZ, 0, FVector(R, R, 1));
		const double Balcony = Foot + Neck + (H - 6 - Foot) * 0.74, Top = H - 0.4;
		const auto Shaft = [&](double Radius, double From, double To)
		{
			const int32 Count = FMath::Max(1, FMath::RoundToInt32((To - From) / SurPart::QuoinHeight));
			for (int32 I = 0; I < Count; ++I)
			{
				P.Piece(SurPart::MinaretShaft, LX, From + I * (To - From) / Count, LZ, 0, FVector(Radius, Radius, (To - From) / Count / SurPart::QuoinHeight), Body);
			}
			P.Kit.Block(FTransform(FRotator::ZeroRotator, P.At(LX, (From + To) / 2, LZ), FVector(Radius * 1.6, Radius * 1.6, To - From)));
		};
		Shaft(R, Foot + Neck, Balcony + 0.1);
		for (const double F : {0.3, 0.62})
		{
			P.Piece(SurPart::WindowSlit, LX, Foot + (Balcony - Foot) * F, LZ + R * 0.98, 0);
		}
		P.Piece(SurPart::MinaretBalcony, LX, Balcony, LZ, 0, FVector(R));
		Shaft(R * 0.84, Balcony + R, Top);
		P.Piece(SurPart::MinaretCap, LX, Top, LZ, 0, FVector(R * 0.86));
		P.Piece(SurPart::Finial, LX, Top + R * 0.86 * 4.12, LZ, 0, FVector(1.6));
	}

	/** Lead-covered dome; a tall drum carries windows, a low one is a plain ring. The finial ends in a crescent, so a church goes without. */
	void Dome(const FSurPlace& P, double LX, double LY, double LZ, double R, double DrumH = 1.6, bool bFinial = true)
	{
		if (DrumH > 1.0)
		{
			P.Cyl(R * 0.97, DrumH, Mat::CutBasalt, LX, LY, LZ);
			P.Piece(SurPart::DomeDrum, LX, LY, LZ, 0, FVector(R * 1.02, R * 1.02, DrumH));
		}
		else
		{
			P.Cyl(R * 1.03, DrumH, Mat::CutLimestone, LX, LY, LZ);
		}
		P.Piece(SurPart::DomeShell, LX, LY + DrumH, LZ, 0, FVector(R));
		if (bFinial)
		{
			P.Piece(SurPart::Finial, LX, LY + DrumH + R * 0.985, LZ, 0, FVector(FMath::Clamp(R * 0.3, 0.6, 2.2)));
		}
	}

	/** Ottoman domed mosque (Behram Pasa, Fatih Pasa, Melek Ahmet Pasa, Iskender Pasa). */
	void OttomanMosque(const FSurPlace& P, double W, double H, double DomeR, double MinaretH, bool bStriped)
	{
		P.Box(W, H, W, bStriped ? Mat::CutAblak : Mat::CutBasalt, 0, 0, 0);
		Plinth(P, W, W, 0, 0, ESide::Rear | ESide::Left | ESide::Right);
		Cornice(P, W, W, 0, H, 0);
		// The square turns into the drum over a low lead-covered step
		P.Box(W - 0.8, 0.7, W - 0.8, Mat::CutLimestone, 0, H, 0);
		P.Pyramid(W - 0.6, W * 0.16, Mat::LeadSheet, 0, H + 0.7, 0);
		Dome(P, 0, H + 0.7, 0, DomeR, FMath::Max(2.6, DomeR * 0.4));
		for (const FVector2D S : {FVector2D(1, 1), FVector2D(-1, 1), FVector2D(1, -1), FVector2D(-1, -1)})
		{
			const double X = S.X * (W / 2 - 0.9), Z = S.Y * (W / 2 - 0.9);
			P.Piece(SurPart::MinaretShaft, X, H, Z, 0, FVector(0.6, 0.6, 1.3));
			P.Piece(SurPart::MinaretCap, X, H + 2.65, Z, 0, FVector(0.6, 0.6, 0.34));
		}
		const double High = H - 3.1;
		for (const double Ry : {ToRight, Back, -ToRight})
		{
			WindowRows(P, W * 0.86, W / 2, 3, High, 0, 0, Ry);
		}
		WindowRows(P, W * 0.86, W / 2, 3, 0, 0, 0, 0, true, 2.5);
		P.Piece(SurPart::Portal, 0, 0, W / 2);
		P.Blocker(0.9, 5.5, 0.7, -1.75, 0, W / 2 + 0.35);
		P.Blocker(0.9, 5.5, 0.7, 1.75, 0, W / 2 + 0.35);
		// Five-arched porch on slender columns, a small dome over each bay, facing local +Z
		constexpr double Porch = 6, PorchH = 6.9;
		Colonnade(P, W, PorchH, 0.7, 5, 3.9, 0.27, Mat::CutAblak, 0, W / 2 + Porch);
		for (const int32 S : {-1, 1})
		{
			// Its ends are open too
			Arcade(P, Porch - 0.4, PorchH - 3.9, 0.6, Porch - 1.8, 2.6, 1, Mat::CutAblak, S * (W / 2 - 0.3), 3.9, W / 2 + Porch / 2 - 0.15, UE_HALF_PI);
		}
		P.Box(W, 0.4, Porch + 0.7, Mat::CutBasalt, 0, PorchH, W / 2 + Porch / 2);
		P.Row(SurPart::Eave, W, 0, PorchH + 0.05, W / 2 + Porch + 0.35);
		for (int32 I = 0; I < 5; ++I)
		{
			Dome(P, -W / 2 + W / 5 * (I + 0.5), PorchH + 0.4, W / 2 + Porch / 2, FMath::Min(W / 11, 2.4), 0.45);
		}
		RoundMinaret(P, W / 2 + 2.6, -W / 2 + 2.2, 1.4, MinaretH, bStriped ? NAME_None : Mat::CutBasalt);
	}

	/**
	 * A band of wall standing on LY with Count pointed windows right through it, each behind a pierced stone screen on
	 * the outer face. LX/LZ is the middle of the wall, Ry turns its front outwards; End is left solid at both ends.
	 */
	void LitWall(const FSurPlace& P, double Width, double End, double LY, double Height, double Depth, int32 Count, FName Material, double LX, double LZ, double Ry)
	{
		constexpr double OpenW = 1.1, OpenH = 2.0;
		const double C = FMath::Cos(Ry), S = FMath::Sin(Ry), Pierced = Width - 2 * End;
		P.Arches(Pierced, Height, Depth, OpenW, OpenH, Count, Material, LX, LY, LZ, Ry);
		for (const int32 Side : {-1, 1})
		{
			if (End > 0)
			{
				const double Along = Side * (Width - End) / 2;
				P.Box(End, Height, Depth, Material, LX + Along * C, LY, LZ - Along * S, Ry);
			}
		}
		for (int32 I = 0; I < Count; ++I)
		{
			const double Along = (I + 0.5) * Pierced / Count - Pierced / 2, X = LX + Along * C, Z = LZ - Along * S;
			P.Piece(SurPart::WindowScreen, X + S * Depth / 2, LY, Z + C * Depth / 2, Ry);
			Ring(P, OpenW, OpenH, X - S * Depth / 2, LY, Z - C * Depth / 2, Ry + Back);
			P.Box(OpenW + 0.3, 0.1, 0.22, Mat::CutLimestone, X - S * (Depth / 2 + 0.02), LY - 0.1, Z - C * (Depth / 2 + 0.02), Ry);
		}
	}

	/** A carpet on the floor. */
	void Carpet(const FSurPlace& P, double W, double D, double LX, double LZ)
	{
		P.Box(W, 0.05, D, Mat::Kilim, LX, 0.03, LZ);
	}

	/** A lamp on a chain from a ceiling at Ceiling, its foot at Y. Reach is how far its light carries; 0 for a lamp that only glows. */
	void HangingLamp(const FSurPlace& P, double LX, double LZ, double Y, double Ceiling, double Reach = 0)
	{
		if (Reach > 0)
		{
			P.Kit.Light(P.At(LX, Y - 0.3, LZ), Reach, 90.0);
		}
		P.Cyl(0.025, Ceiling - Y - 0.45, Mat::Iron, LX, Y + 0.45, LZ);
		P.Box(0.36, 0.45, 0.36, Mat::Lamp, LX, Y, LZ);
		P.Box(0.5, 0.05, 0.5, Mat::Copper, LX, Y + 0.45, LZ);
	}

	/**
	 * The Great Mosque: a prayer hall to the south with its raised central hall, a court with two-storey
	 * columned fronts to east and west, the square minaret behind the hall, two fountains. The hall is open:
	 * three aisles in each wing, the mihrab and the minbar on the qibla wall.
	 */
	void UluCami(const FSurPlace& P)
	{
		constexpr double W = 60;
		// The prayer hall is a shell you walk into: local Z from HallNorth to HallSouth, the qibla wall
		constexpr double HallH = 13, HallNorth = 14.1, HallSouth = 30, HallMid = 22, Wall = 1.0;
		constexpr int32 Bays = 9;
		constexpr double Nave = 14, NaveH = 17, DoorW = 2.0, DoorH = 3.3;
		// The upper windows are openings, so that the sun reaches the carpets through their pierced screens
		constexpr double Sill = 8.4, Band = 2.6;
		P.Box(W, Sill, Wall, Mat::CutBasalt, 0, 0, HallSouth - Wall / 2);
		LitWall(P, W, 2, Sill, Band, Wall, 9, Mat::CutBasalt, 0, HallSouth - Wall / 2, 0);
		P.Box(W, HallH - Sill - Band, Wall, Mat::CutBasalt, 0, Sill + Band, HallSouth - Wall / 2);
		for (const int32 S : {-1, 1})
		{
			const double Side = HallSouth - HallNorth - Wall, SideMid = (HallNorth + HallSouth - Wall) / 2;
			P.Box(Wall, Sill, Side, Mat::CutBasalt, S * (W / 2 - Wall / 2), 0, SideMid);
			LitWall(P, Side, 0, Sill, Band, Wall, 3, Mat::CutBasalt, S * (W / 2 - Wall / 2), SideMid, S * ToRight);
			P.Box(Wall, HallH - Sill - Band, Side, Mat::CutBasalt, S * (W / 2 - Wall / 2), Sill + Band, SideMid);
			// Each wing keeps its own roof, so the central hall stays open up to its beams
			const double Wing = (W + 0.6 - Nave) / 2;
			P.Gable(17.2, 5.4, Wing, Mat::LeadSheet, S * (Nave / 2 + Wing / 2), HallH, HallMid, UE_HALF_PI);
		}
		// Prayer hall facade: ablak arcade with the raised central hall in the middle
		Arcade(P, W, 12, 1, 3.6, 8.2, Bays, Mat::CutAblak, 0, 0, 13.6);
		Arcade(P, Nave, NaveH, 2.5, 3.6, 7.0, 1, Mat::CutAblak, 0, 0, 13.4);
		Arcade(P, 10, 14, 0.6, 6, 11, 1, Mat::CutLimestone, 0, 0, 12);
		// The central hall stands above the wings and carries its own roof across theirs
		P.Gable(Nave + 0.8, 4.6, 19.6, Mat::LeadSheet, 0, NaveH, 21.4);
		P.Box(Nave, NaveH - HallH, Wall, Mat::CutBasalt, 0, HallH, HallSouth - Wall / 2);
		for (const int32 S : {-1, 1})
		{
			const double Inner = HallSouth - Wall - HallNorth - Wall;
			Arcade(P, Inner, NaveH, Wall, 3.4, 8.5, 3, Mat::CutBasalt, S * (Nave / 2 - Wall / 2), 0, HallNorth + Wall + Inner / 2, UE_HALF_PI);
			// Three aisles in each wing: two rows of piers and arches that run along the qibla wall
			const double Aisles = W / 2 - Wall - Nave / 2;
			for (const double Z : {19.4, 24.6})
			{
				Arcade(P, Aisles, HallH, 0.9, 4.0, 7.5, 4, Mat::CutBasalt, S * (Nave / 2 + Aisles / 2), 0, Z);
			}
			// A board ceiling on round beams hides the back of the lead roof
			P.Box(Aisles, 0.1, HallSouth - Wall - HallNorth, Mat::Wood, S * (Nave / 2 + Aisles / 2), HallH - 0.1, (HallNorth + HallSouth - Wall) / 2);
			constexpr int32 Beams = 15;
			for (int32 I = 0; I < Beams; ++I)
			{
				P.Box(0.22, 0.26, HallSouth - Wall - HallNorth, Mat::Wood, S * (Nave / 2 + Aisles * (I + 0.5) / Beams), HallH - 0.36, (HallNorth + HallSouth - Wall) / 2);
			}
			// Carpets in pieces: the kilim pattern is drawn once across each
			for (const double Z : {17.0, 22.0, 27.0})
			{
				for (int32 I = 0; I < 4; ++I)
				{
					Carpet(P, Aisles / 4 - 0.5, 3.4, S * (Nave / 2 + Aisles * (I + 0.5) / 4), Z);
				}
			}
			for (int32 I = 0; I < 4; ++I)
			{
				// Every other lamp gives light: a phone draws only a few lights on one surface
				HangingLamp(P, S * (Nave / 2 + Aisles * (I + 0.5) / 4), HallMid, 5.4, HallH, I % 2 ? 11.0 : 0.0);
			}
		}
		for (const int32 S : {-1, 1})
		{
			for (const double Z : {18.2, 22.4, 26.6})
			{
				Carpet(P, Nave / 2 - 1.6, 3.8, S * (Nave / 4 - 0.35), Z);
			}
		}
		for (const double Z : {16.5, 19.0, 21.5, 24.0, 26.5})
		{
			P.Box(Nave - Wall, 0.35, 0.35, Mat::Wood, 0, 15.6, Z);
		}
		P.Box(Nave - Wall, 0.1, HallSouth - Wall - HallNorth, Mat::Wood, 0, NaveH - 0.1, (HallNorth + HallSouth - Wall) / 2);
		P.Interior(W - 2 * Wall, HallH, HallSouth - Wall - HallNorth, 0, 0, (HallNorth + HallSouth - Wall) / 2, 2.6);
		for (const double Z : {18.0, 22.0, 26.0})
		{
			HangingLamp(P, 0, Z, 7.0, 15.6, Z == 22.0 ? 0.0 : 13.0);
		}
		// Paving from the court to the qibla wall; the carpets lie on it
		P.Box(W - 2 * Wall, 0.05, HallSouth - Wall - 11, Mat::CutLimestone, 0, -0.02, (HallSouth - Wall + 11) / 2);
		// Mihrab in the qibla wall, and the minbar to its right as one faces it
		const double Qibla = HallSouth - Wall;
		P.Piece(SurPart::Mihrab, 0, 0, Qibla, Back);
		for (const int32 S : {-1, 1})
		{
			P.Blocker(0.9, 5.2, 0.66, S * 1.3, 0, Qibla - 0.33);
		}
		constexpr int32 Steps = 7;
		constexpr double Rise = 0.4, Run = 0.5, MinbarX = -4.4, Stand = 1.25;
		P.Piece(SurPart::Minbar, MinbarX, 0, Qibla, Back);
		P.Blocker(1.16, Rise * Steps, Stand, MinbarX, 0, Qibla - Stand / 2);
		for (int32 I = 0; I < Steps; ++I)
		{
			P.Blocker(1.16, Rise * (Steps - I), Run, MinbarX, 0, Qibla - Stand - Run * (I + 0.5));
		}
		WindowRows(P, W - 4, HallSouth, 9, 0, 0, 0, 0);
		for (const int32 S : {-1, 1})
		{
			WindowRows(P, HallSouth - HallNorth - Wall, W / 2, 3, 0, 0, (HallNorth + HallSouth - Wall) / 2, S * ToRight);
		}
		// The court side of the hall, behind the arcade: a doorway in each bay of the wings
		for (const int32 S : {-1, 1})
		{
			const double Gap = W / Bays * 1.5 - Nave / 2;
			P.Box(Gap, HallH, Wall, Mat::CutBasalt, S * (Nave / 2 + Gap / 2), 0, HallNorth + Wall / 2);
		}
		// A door and a window in each bay of the wings, and the two inscription bands that run along the front
		for (int32 Bay = 0; Bay < Bays; ++Bay)
		{
			const double X = (Bay + 0.5 - Bays / 2.0) * W / Bays;
			if (FMath::Abs(X) < Nave / 2 + 1.8)
			{
				continue;
			}
			const double Side = (W / Bays - DoorW) / 2;
			for (const int32 S : {-1, 1})
			{
				P.Box(Side, HallH, Wall, Mat::CutBasalt, X + S * (DoorW / 2 + Side / 2), 0, HallNorth + Wall / 2);
			}
			P.Box(DoorW, HallH - DoorH, Wall, Mat::CutBasalt, X, DoorH, HallNorth + Wall / 2);
			P.Box(DoorW + 0.5, 0.3, 0.3, Mat::CutLimestone, X, DoorH, 13.95);
			P.Piece(SurPart::MosqueWindowHigh, X, 4.6, HallNorth, Back);
		}
		for (const int32 S : {-1, 1})
		{
			const double Wing = (W - Nave) / 2;
			for (const double Y : {9.1, 11.2})
			{
				P.Box(Wing, 0.45, 0.14, Mat::CutLimestone, S * (Nave / 2 + Wing / 2), Y, 13.06);
			}
		}
		for (const int32 S : {-1, 1})
		{
			const double X = S * (W / 2 - 1);
			Arcade(P, 34, 6.5, 1.4, 3.2, 5.2, 7, Mat::CutAblak, X, 0, -6, UE_HALF_PI);
			Arcade(P, 34, 6, 1.4, 2.6, 4.4, 9, Mat::CutAblak, X, 6.5, -6, UE_HALF_PI);
			P.Box(5, 12.5, 34, Mat::CutBasalt, X + S * 3.2, 0, -6);
			Cornice(P, 6.4, 34, X + S * 2.5, 12.5, -6);
			P.Box(6.7, 0.15, 34.3, Mat::CutLimestone, X + S * 2.5, 12.5, -6);
			P.Box(0.6, 6.5, 34, Mat::CutBasalt, X - S * 0.2, 0, -6);
			// The columns of the court fronts: one before each pier on both storeys, with a leaf capital
			const double Front = X - S * 1.15;
			const struct { int32 Count; double Base, H, R; } Storeys[] = {{7, 0, 5.75, 0.3}, {9, 6.5, 4.7, 0.24}};
			for (const auto& Storey : Storeys)
			{
				for (int32 I = 0; I <= Storey.Count; ++I)
				{
					Column(P, Storey.R, Storey.H, Front, Storey.Base, -6 - 17 + 34.0 * I / Storey.Count, ECapital::Leaf);
				}
			}
			for (const double Y : {5.75, 11.2})
			{
				P.Box(0.9, 0.4, 34.9, Mat::CutLimestone, Front, Y, -6);
				P.Piece(SurPart::Cornice, Front - S * 0.45, Y + 0.38, -6, S > 0 ? -ToRight : ToRight, FVector(34.9, 1, 1));
				P.Box(1.0, 0.06, 35.0, Mat::CutLimestone, Front, Y + 0.6, -6);
			}
		}
		// North wall and main gate
		Arcade(P, W, 9, 1.6, 5, 7.4, 1, Mat::CutBasalt, 0, 0, -24);
		P.Box(8, 3, 2, Mat::CutLimestone, 0, 8.5, -24);
		Cornice(P, 8, 2, 0, 11.5, -24);
		for (const int32 S : {-1, 1})
		{
			P.Row(SurPart::Coping, W / 2 - 4, S * (W / 4 + 2), 9, -24, 0, 1.9);
		}
		// The minaret stands against the hall's south wall
		SquareMinaret(P, W / 2 - 9, 30 + 2.5, 5, 30);
		for (const int32 S : {-1, 1})
		{
			const double X = S * 12;
			P.Cyl(2.1, 0.9, Mat::CutLimestone, X, 0, -6);
			P.Piece(SurPart::Ablution, X, 0, -6, 0, FVector(2.35));
			P.Blocker(4.2, 0.95, 4.2, X, 0, -6);
			EightColumns(P, 3.2, 0.17, 3.7, X, -6);
			P.Piece(SurPart::AblutionRoof, X, 4.05, -6, UE_PI / 8, FVector(4.3, 4.3, 3.6));
			P.Piece(SurPart::Finial, X, 4.05 + 3.6 * 0.74, -6, 0, FVector(0.9));
		}
		P.Box(W - 10, 0.08, 34, Mat::CutLimestone, 0, 0.06, -6);
	}

	/**
	 * A round stone basin with water in it. What stops the player is a ring of blocks inside the stone one: the kit's
	 * cylinder is capped, so water set inside one would be shut in under its lid.
	 */
	void Basin(const FSurPlace& P, double R, double RimH, double WaterY, double LX, double LZ)
	{
		constexpr int32 Blocks = 12;
		const double Mid = R * 0.845;
		for (int32 I = 0; I < Blocks; ++I)
		{
			const double Angle = I * UE_TWO_PI / Blocks;
			P.Box(2 * Mid * FMath::Tan(UE_PI / Blocks) + 0.05, RimH * 0.97, R * 0.11, Mat::CutBasalt, LX + FMath::Sin(Angle) * Mid, 0, LZ + FMath::Cos(Angle) * Mid, Angle);
		}
		P.Piece(SurPart::StoneRing, LX, 0, LZ, 0, FVector(R, R, RimH));
		P.Cyl(R * 0.8, 0.05, Mat::Water, LX, WaterY, LZ);
	}

	/** A low seat along a wall, kilims over its cushions. LX, LZ is its middle, 0.4 out from the wall. */
	void Divan(const FSurPlace& P, double Long, double LX, double LY, double LZ, double Ry)
	{
		const double C = FMath::Cos(Ry), S = FMath::Sin(Ry);
		const auto Behind = [&](double Along, double Out) { return FVector2D(LX + Along * C + Out * S, LZ - Along * S + Out * C); };
		const FVector2D Wall = Behind(0, -0.4);
		P.Row(SurPart::DivanSeat, Long, Wall.X, LY, Wall.Y, Ry);
		const int32 Cushions = FMath::Max(1, FMath::FloorToInt32(Long / 0.86));
		for (int32 I = 0; I < Cushions; ++I)
		{
			const FVector2D At = Behind((I + 0.5) * Long / Cushions - Long / 2, -0.4);
			P.Piece(SurPart::Cushion, At.X, LY + 0.40, At.Y, Ry);
		}
		P.Blocker(Long, 0.45, 0.78, LX, LY, LZ, Ry);
	}

	/** A copper tray on a low stand, with a jug and cups. */
	void Tray(const FSurPlace& P, double LX, double LY, double LZ)
	{
		P.Piece(SurPart::CoffeeTray, LX, LY, LZ, LX);
		P.Blocker(0.7, 0.45, 0.7, LX, LY, LZ);
	}

	/**
	 * The upper floor behind a han's rear gallery: a guest room, the coffee room and a merchant's room, each open to the
	 * gallery, and a locked one at either end. Local Z from the outer wall's face at Outer to the gallery at Outer + T.
	 */
	void HanRooms(const FSurPlace& P, double W, double Outer, double T, double Floor, double H, int32 Bays, double Bay)
	{
		constexpr double Shell = 0.7, Inner = 0.5, Part = 0.3, Ceiling = 3.9, DoorW = 1.5, DoorH = 2.7, Sill = 1.1;
		const double Tall = H - Floor, Open = Bay * (Bays - 2), Front = Outer + T, Deep = T - Shell - Inner, Mid = Outer + Shell + Deep / 2;
		const double Ends = (W - Open) / 2;
		for (const int32 S : {-1, 1})
		{
			P.Box(Ends, Tall, T, Mat::CutAblak, S * (Open / 2 + Ends / 2), Floor, Outer + T / 2);
			P.Blocker(Ends, Tall, T, S * (Open / 2 + Ends / 2), Floor, Outer + T / 2);
		}
		// Outer wall: a window through it behind each bay
		P.Box(Open, Sill, Shell, Mat::CutAblak, 0, Floor, Outer + Shell / 2);
		LitWall(P, Open, 0, Floor + Sill, 2.4, Shell, Bays - 2, Mat::CutAblak, 0, Outer + Shell / 2, Back);
		P.Box(Open, Tall - Sill - 2.4, Shell, Mat::CutAblak, 0, Floor + Sill + 2.4, Outer + Shell / 2);
		P.Blocker(Open, Tall, Shell, 0, Floor, Outer + Shell / 2);
		// Ceiling on beams, board floor
		P.Box(Open, 0.1, Deep, Mat::Wood, 0, Floor + Ceiling, Mid);
		for (int32 I = 0; I < 3 * (Bays - 2); ++I)
		{
			P.Box(0.16, 0.2, Deep, Mat::Wood, (I + 0.5) * Bay / 3 - Open / 2, Floor + Ceiling - 0.2, Mid);
		}
		P.Deck(Open, 0.05, T - Shell, Mat::Wood, 0, Floor, Outer + Shell + (T - Shell) / 2);

		// Rooms by the bays they span; the wall to the gallery has a doorway in the middle of each
		const double Wide = Open / 2 - Bay;
		const struct { double X, Width; } Rooms[] = {{-Open / 2 + Bay / 2, Bay}, {0, 2 * Wide}, {Open / 2 - Bay / 2, Bay}};
		for (const auto& Room : Rooms)
		{
			P.Arches(Room.Width, Tall, Inner, DoorW, DoorH + 0.05, 1, Mat::CutAblak, Room.X, Floor, Front - Inner / 2);
			P.Piece(SurPart::DoorFrame, Room.X, Floor + 0.05, Front);
			// Both wings of the door are folded back against the wall
			for (const int32 S : {-1, 1})
			{
				P.Piece(SurPart::DoorWing, Room.X + S * (DoorW / 2 + 0.37), Floor + 0.06, Front - Inner - 0.01, Back);
			}
			for (const int32 S : {-1, 1})
			{
				const double Jamb = (Room.Width - DoorW) / 2;
				P.Blocker(Jamb, Tall, Inner, Room.X + S * (DoorW + Jamb) / 2, Floor, Front - Inner / 2);
			}
			P.Interior(Room.Width, Ceiling, Deep, Room.X, Floor, Mid, 0.5);
		}
		for (const int32 S : {-1, 1})
		{
			P.Box(Part, Ceiling, Deep, Mat::Plaster, S * Wide, Floor, Mid);
			P.Blocker(Part, Ceiling, Deep, S * Wide, Floor, Mid);
		}

		const double Y = Floor + 0.05, Rear = Outer + Shell;
		// The guest room: a bed, a chest, a kilim
		{
			const double X = Rooms[0].X, Half = Bay / 2;
			P.Piece(SurPart::RoofBed, X - Half + 0.95, Y, Rear + 1.12, -UE_HALF_PI);
			P.Blocker(1.5, 0.7, 2.2, X - Half + 0.95, Y, Rear + 1.12);
			P.Piece(SurPart::Chest, X + Half - 0.75, Y, Rear + 0.06);
			P.Blocker(0.9, 0.5, 0.55, X + Half - 0.75, Y, Rear + 0.32);
			P.Box(1.1, 0.02, 1.9, Mat::Kilim, X + 0.75, Y, Rear + 1.9);
			HangingLamp(P, X + 0.3, Mid, Floor + 2.5, Floor + Ceiling, 5.0);
		}
		// The coffee room: divans around the walls, kilims, trays
		{
			for (const int32 S : {-1, 1})
			{
				Divan(P, Deep - 0.5, S * (Wide - Part / 2 - 0.42), Y, Mid - 0.2, -S * ToRight);
				P.Box(2.6, 0.02, 1.7, Mat::Kilim, S * Wide * 0.48, Y, Mid + 0.25);
				P.Box(0.02, 1.35, 2.1, Mat::Kilim, S * (Wide - Part / 2 - 0.01), Y + 1.3, Mid - 0.2);
				Tray(P, S * Wide * 0.48, Y + 0.02, Mid + 0.2);
				HangingLamp(P, S * Wide * 0.5, Mid, Floor + 2.5, Floor + Ceiling, 6.0);
			}
			Divan(P, 2 * Wide - 2.2, 0, Y, Rear + 0.42, 0);
		}
		// The merchant's room: copper on the shelf, sacks, his seat
		{
			const double X = Rooms[2].X, Half = Bay / 2;
			P.Piece(SurPart::CopperShelf, X + Half - 0.02, Y, Mid - 0.1, -ToRight, FVector(FMath::Min(1.0, (Deep - 0.3) / 3.2), 1, 1));
			P.Blocker(0.5, 2.0, Deep - 0.3, X + Half - 0.27, Y, Mid - 0.1);
			for (const FVector2D At : {FVector2D(-Half + 0.6, 0.5), FVector2D(-Half + 1.25, 0.45), FVector2D(-Half + 0.62, 1.15)})
			{
				P.Piece(SurPart::Sack, X + At.X, Y, Rear + At.Y, At.Y * 2.3);
			}
			P.Blocker(1.3, 0.8, 1.2, X - Half + 0.85, Y, Rear + 0.75);
			P.Box(1.3, 0.02, 1.8, Mat::Kilim, X - 0.35, Y, Rear + 2.2);
			HangingLamp(P, X - 0.2, Mid, Floor + 2.5, Floor + Ceiling, 5.0);
		}
	}

	/**
	 * Two-storey caravanserai (Hasan Pasa, Deliller): rooms behind a gallery on all four sides of a court you can
	 * walk into, striped walls, a domed fountain in the middle. With bRooms a stair in the left-hand gallery leads up, and
	 * the rooms at the rear can be entered.
	 */
	void Han(const FSurPlace& P, double W, double D, bool bRooms = false)
	{
		const double T = bRooms ? 4.6 : 3;
		constexpr double H = 11, Floor = 5.2, Gallery = 3, Arcades = 0.9, Gate = 4.4;
		P.Box(W, bRooms ? Floor : H, T, Mat::CutAblak, 0, 0, -D / 2 + T / 2);
		for (const int32 S : {-1, 1})
		{
			P.Box(T, H, D - 2 * T, Mat::CutAblak, S * (W / 2 - T / 2), 0, 0);
		}
		Arcade(P, W, H, T, Gate, 6.5, 1, Mat::CutAblak, 0, 0, D / 2 - T / 2);
		Plinth(P, W, D, 0, 0, ESide::Rear | ESide::Left | ESide::Right);
		Cornice(P, W, D, 0, H, 0);
		// The street front: a tall window row, barred shop windows, columns beside the gate
		Line(P, SurPart::WindowTall, 2 * FMath::FloorToInt32(W / 6) + 1, W * 0.94, D / 2, 0, 7.1, 0, 0, 1);
		Line(P, SurPart::MosqueWindowHigh, 1, 1, D / 2, 0, 7.5, 0, 0);
		for (const double Ry : {ToRight, Back, -ToRight})
		{
			const bool bSide = Ry != Back;
			if (bRooms && !bSide)
			{
				continue;
			}
			Line(P, SurPart::WindowTall, FMath::RoundToInt32((bSide ? D : W) / 5), (bSide ? D : W) * 0.94, (bSide ? W : D) / 2, 0, 7.1, 0, Ry);
		}
		for (const int32 S : {-1, 1})
		{
			Column(P, 0.27, 4.0, S * (Gate / 2 + 0.95), 0, D / 2 + 0.42);
			P.Box(0.9, 0.3, 0.9, Mat::CutLimestone, S * (Gate / 2 + 0.95), 4.0, D / 2 + 0.3);
			for (const double X : {0.3, 0.42})
			{
				BarredWindow(P, S * X * W, 1.4, D / 2, 0);
			}
		}
		const double IW = W - 2 * (T + Gallery), ID = D - 2 * (T + Gallery);
		// The stair: a straight flight along the left-hand rooms, rising towards the rear
		constexpr int32 Steps = 20;
		constexpr double Run = 0.34, StairW = 1.2, StairFoot = Steps * Run / 2, StairHead = -StairFoot;
		const struct { double Length, Axis, RoomAxis, Ry; } Sides[] = {
			{IW, ID / 2, D / 2 - T, 0}, {ID, IW / 2, W / 2 - T, ToRight}, {IW, ID / 2, D / 2 - T, Back}, {ID, IW / 2, W / 2 - T, -ToRight}};
		for (const auto& S : Sides)
		{
			// An odd count, so that the gate looks into an arch and not at a pier
			const int32 Bays = FMath::Max(3, 2 * FMath::FloorToInt32(S.Length / 8) + 1);
			const double X = -S.Axis * FMath::Sin(S.Ry), Z = -S.Axis * FMath::Cos(S.Ry), Bay = S.Length / Bays;
			const bool bGate = S.Ry == Back;
			Arcade(P, S.Length + Arcades, Floor, Arcades, Bay * 0.66, 4.4, Bays, Mat::CutAblak, X, 0, Z, S.Ry, false);
			Arcade(P, S.Length + Arcades, H - Floor, Arcades, Bay * 0.6, 4.1, Bays, Mat::CutAblak, X, Floor, Z, S.Ry, false);
			P.Row(SurPart::StoneRail, S.Length - 0.6, X, Floor, Z, S.Ry);
			P.Piece(SurPart::Cornice, X + Arcades / 2 * FMath::Sin(S.Ry), Floor - 0.26, Z + Arcades / 2 * FMath::Cos(S.Ry), S.Ry, FVector(S.Length - Arcades, 1, 1));
			P.Piece(SurPart::Cornice, X + Arcades / 2 * FMath::Sin(S.Ry), H - 0.26, Z + Arcades / 2 * FMath::Cos(S.Ry), S.Ry, FVector(S.Length - Arcades, 1, 1));
			// The rooms' doors under and on the gallery
			if (bRooms && S.Ry == 0)
			{
				HanRooms(P, W, -D / 2, T, Floor, H, Bays, Bay);
				Line(P, SurPart::DoorSmall, Bays, S.Length, -S.RoomAxis, 0, 0, 0, S.Ry);
				Line(P, SurPart::DoorSmall, Bays, S.Length, -S.RoomAxis, 0, Floor + 0.05, 0, S.Ry, S.Length / 2 - Bay);
			}
			else if (bRooms && S.Ry == ToRight)
			{
				// None where the stair runs up in front of them
				for (int32 I = 0; I < Bays; ++I)
				{
					const double At = S.Length / 2 - (I + 0.5) * Bay;
					for (const double Y : {0.0, Floor + 0.05})
					{
						if (At > StairFoot + 0.8 || At < StairHead - 0.8)
						{
							P.Piece(SurPart::DoorSmall, -S.RoomAxis, Y, At, S.Ry);
						}
					}
				}
			}
			else
			{
				Line(P, SurPart::DoorSmall, Bays, S.Length, -S.RoomAxis, 0, 0, 0, S.Ry, bGate ? 1 : 0);
				Line(P, SurPart::DoorSmall, Bays, S.Length, -S.RoomAxis, 0, Floor + 0.05, 0, S.Ry, bGate ? 1 : 0);
			}
			if (bRooms)
			{
				P.Blocker(S.Length, 1.15, 0.3, X, Floor, Z, S.Ry);
			}
		}
		// The gallery's floor; over the gate's passage it stays open
		const double Deep = Gallery - Arcades / 2, Across = D / 2 - T - Deep / 2, Side = W / 2 - T - Deep / 2;
		const auto Slab = [&](double SlabW, double SlabD, double LX, double LZ)
		{
			if (bRooms)
			{
				P.Deck(SlabW, 0.28, SlabD, Mat::CutLimestone, LX, Floor - 0.24, LZ);
			}
			else
			{
				P.Box(SlabW, 0.28, SlabD, Mat::CutLimestone, LX, Floor - 0.24, LZ);
			}
		};
		Slab(W - 2 * T, Deep, 0, -Across);
		for (const int32 S : {-1, 1})
		{
			Slab((W - 2 * T - Gate - 0.4) / 2, Deep, S * (W / 2 - T + Gate / 2 + 0.2) / 2, Across);
			if (bRooms)
			{
				// A rail where the gallery stops over the gate's passage
				const double Edge = S * (Gate / 2 + 0.34);
				P.Row(SurPart::StoneRail, Deep, Edge, Floor, Across, UE_HALF_PI);
				P.Blocker(0.25, 1.15, Deep, Edge, Floor, Across);
			}
			if (!bRooms || S > 0)
			{
				Slab(Deep, ID + Arcades, S * Side, 0);
			}
		}
		if (bRooms)
		{
			const double WallX = -(W / 2 - T), Half = (ID + Arcades) / 2, Rail = WallX + StairW + 0.1;
			// The gallery's floor leaves the stair open
			Slab(Deep, Half - StairFoot, -Side, (Half + StairFoot) / 2);
			Slab(Deep, Half + StairHead, -Side, (-Half + StairHead) / 2);
			Slab(Deep - StairW, StairFoot - StairHead, WallX + StairW + (Deep - StairW) / 2, 0);
			for (int32 I = 0; I < Steps; ++I)
			{
				const double Top = (Floor + 0.04) * (I + 1) / Steps, Z = StairFoot - (I + 0.5) * Run;
				P.Box(StairW, Top, Run + 0.01, Mat::CutLimestone, WallX + StairW / 2, 0, Z);
				if (I % 2 == 0)
				{
					// Its outer wall climbs with it in low steps and ends under the gallery's floor
					P.Box(0.18, FMath::Min(Top + 1.0, Floor - 0.24), 2 * Run, Mat::CutBasalt, WallX + StairW + 0.09, 0, Z - Run / 2);
				}
			}
			P.Row(SurPart::StoneRail, StairFoot - StairHead, Rail, Floor + 0.04, 0, UE_HALF_PI);
			P.Blocker(0.25, 1.15, StairFoot - StairHead, Rail, Floor, 0);
			P.Row(SurPart::StoneRail, StairW, WallX + StairW / 2, Floor + 0.04, StairFoot + 0.12);
			P.Blocker(StairW, 1.15, 0.25, WallX + StairW / 2, Floor, StairFoot + 0.12);
		}
		CourtRoof(P, W, D, T + Gallery + Arcades / 2, H);
		P.Box(IW - 1, 0.08, ID - 1, Mat::CutLimestone, 0, 0.06, 0);
		Basin(P, 2.3, 0.7, 0.5, 0, 0);
		EightColumns(P, 3.1, 0.18, 3.5, 0, 0);
		Dome(P, 0, 3.85, 0, 3.2, 0.4, false);
	}

	/** Single-storey medrese around a court with arcades, a great iwan across from the gate and a domed room beside it (Mesudiye, Zinciriye). */
	void Medrese(const FSurPlace& P, double W, double D)
	{
		constexpr double H = 8, T = 3, Room = 7;
		const double IwanW = W * 0.28, IwanBlock = W * 0.45, Rest = (W - IwanBlock) / 2;
		for (const int32 S : {-1, 1})
		{
			P.Box(Rest, H, T, Mat::CutBasalt, S * (W / 2 - Rest / 2), 0, -D / 2 + T / 2);
			P.Piece(SurPart::WindowTall, S * (W / 2 - Rest / 2), 3.6, -D / 2, Back);
			// Up to the striped front wall, not through it: two stones in one place flicker
			P.Box(T, H, D - 2 * T, Mat::CutBasalt, S * (W / 2 - T / 2), 0, 0);
			Line(P, SurPart::WindowTall, 3, D * 0.8, W / 2, 0, 3.6, 0, S * ToRight);
		}
		Arcade(P, W, H, T, 3.6, 5.6, 1, Mat::CutAblak, 0, 0, D / 2 - T / 2);
		Plinth(P, W, D, 0, 0, ESide::Rear | ESide::Left | ESide::Right);
		Cornice(P, W, D, 0, H, 0);
		for (const int32 S : {-1, 1})
		{
			P.Piece(SurPart::MosqueWindow, S * W * 0.33, 1.3, D / 2);
			Column(P, 0.25, 3.5, S * 2.7, 0, D / 2 + 0.4);
			P.Box(0.85, 0.28, 0.85, Mat::CutLimestone, S * 2.7, 3.5, D / 2 + 0.28);
		}
		// The iwan: a room open to the court under one tall arch, its own roof above the others
		const double IwanZ = -D / 2 + 2.4;
		P.Box(IwanBlock, H + 3, 0.9, Mat::CutBasalt, 0, 0, -D / 2 + 0.45);
		Arcade(P, IwanBlock, H + 3, 3, IwanW, H + 0.5, 1, Mat::CutAblak, 0, 0, IwanZ, 0, false);
		Cornice(P, IwanBlock, 3.9, 0, H + 3, -D / 2 + 1.95);
		EarthRoof(P, IwanBlock, 3.9, 0, H + 3, -D / 2 + 1.95, false);
		P.Piece(SurPart::MosqueWindowHigh, 0, 3.4, -D / 2 + 0.9);
		P.Piece(SurPart::Bench, 0, 0, -D / 2 + 1.5);
		// The domed room in the corner next to it
		const double RoomX = W / 2 - Room / 2, RoomZ = -D / 2 + Room / 2;
		P.Box(Room, H, Room, Mat::CutBasalt, RoomX, 0, RoomZ);
		Dome(P, RoomX, H + 0.3, RoomZ, 3.1, 1.9);
		P.Piece(SurPart::DoorSmall, RoomX, 0, RoomZ + Room / 2);
		// The side arcades; the right one starts at the domed room
		for (const int32 S : {-1, 1})
		{
			const double From = S > 0 ? -D / 2 + Room : -D / 2 + T, To = D / 2 - T, Length = To - From, Mid = (From + To) / 2;
			const int32 Bays = FMath::RoundToInt32(Length / 3.4);
			const double X = S * (W / 2 - 4.9);
			Arcade(P, Length, 5.4, 0.8, 2.4, 4.1, Bays, Mat::CutAblak, X, 0, Mid, -S * ToRight, false);
			P.Piece(SurPart::Cornice, X - S * 0.4, 5.14, Mid, -S * ToRight, FVector(Length, 1, 1));
			EarthRoof(P, 2.3, Length, S * (W / 2 - T - 1.15), 5.4, Mid, false);
			// The students' cells behind them
			Line(P, SurPart::DoorSmall, Bays, Length, -(W / 2 - T), 0, 0, Mid, -S * ToRight);
		}
		for (const int32 S : {-1, 1})
		{
			EarthRoof(P, T, D - 2 * T - 0.2, S * (W / 2 - T / 2), H, 0, false);
		}
		EarthRoof(P, W, T, 0, H, D / 2 - T / 2, false);
		EarthRoof(P, Rest, T, -(W / 2 - Rest / 2), H, -D / 2 + T / 2, false);
		EarthRoof(P, Room, Room, RoomX, H, RoomZ, false);
		P.Box(W - 7, 0.08, D - 7, Mat::CutLimestone, 0, 0.06, 0);
	}

	/** A cross of wrought iron, 1.6 m, standing at LY. */
	void Cross(const FSurPlace& P, double LX, double LY, double LZ)
	{
		P.Box(0.18, 1.6, 0.18, Mat::Iron, LX, LY, LZ);
		P.Box(0.9, 0.16, 0.18, Mat::Iron, LX, LY + 1.02, LZ);
	}

	/** What covers a church's nave. */
	enum class EChurchRoof : uint8 { Pitched, Flat };

	/** Basalt basilica, apses to the east, with a bell tower and a walled court. A flat-roofed one has an arched porch before its door. */
	void Church(const FSurPlace& P, double W, double D, double H, double Tower, int32 Apses, bool bCourt = true, EChurchRoof Roof = EChurchRoof::Pitched)
	{
		P.Box(W, H, D, Mat::CutBasalt, 0, 0, 0);
		Plinth(P, W, D, 0, 0, ESide::Left | ESide::Right | ESide::Front);
		Cornice(P, W, D, 0, H, 0);
		AllQuoins(P, W, D, 0, 0, H - 0.26);
		if (Roof == EChurchRoof::Flat)
		{
			EarthRoof(P, W, D, 0, H, 0, false);
		}
		else
		{
			// The stone gable shows a hand's breadth outside the lead
			P.Gable(W + 1, W * 0.32, D + 0.8, Mat::LeadSheet, 0, H, 0);
			P.Gable(W - 0.5, W * 0.32 - 0.35, D + 0.9, Mat::CutBasalt, 0, H, 0);
			P.Piece(SurPart::WindowTall, 0, H + 0.6, D / 2 + 0.45, 0, FVector(0.8, 1, 0.8));
		}
		for (int32 I = 0; I < Apses; ++I)
		{
			const double X = Apses == 1 ? 0 : -W / 2 + W / Apses * (I + 0.5);
			const double R = Apses == 1 ? W * 0.3 : W / Apses * 0.42;
			P.Cyl(R, H * 0.8, Mat::CutBasalt, X, 0, -D / 2);
			P.Cyl(R + 0.14, 0.24, Mat::CutLimestone, X, H * 0.8 - 0.24, -D / 2);
			P.Piece(SurPart::DomeShell, X, H * 0.8, -D / 2, 0, FVector(R));
			P.Piece(SurPart::WindowSlit, X, H * 0.35, -D / 2 - R, Back, FVector(1.6, 1, 1.6));
		}
		// The door under its arch, a window on each side
		constexpr double DoorScale = 1.45;
		P.Box(3.7, 4.7, 0.16, Mat::CutAblak, 0, 0, D / 2);
		P.Piece(SurPart::Door, 0, 0, D / 2 + 0.08, 0, FVector(DoorScale, 1, DoorScale));
		for (const int32 Side : {-1, 1})
		{
			P.Piece(SurPart::WindowTall, Side * W * 0.3, 1.5, D / 2);
			P.Piece(SurPart::WindowTall, Side * W * 0.3, H * 0.62, D / 2);
			Line(P, SurPart::WindowTall, FMath::RoundToInt32(D / 5), D * 0.9, W / 2, 0, H * 0.45, 0, Side * ToRight);
		}
		P.Piece(SurPart::WindowTall, 0, H * 0.62, D / 2);
		if (Roof == EChurchRoof::Flat)
		{
			constexpr double Porch = 4.2, PorchH = 6.0;
			Colonnade(P, W * 0.8, PorchH, 0.6, 5, 3.3, 0.26, Mat::CutAblak, 0, D / 2 + Porch);
			P.Box(W * 0.8 + 0.3, 0.3, Porch + 0.5, Mat::CutBasalt, 0, PorchH, D / 2 + Porch / 2 + 0.1);
			P.Row(SurPart::Eave, W * 0.8, 0, PorchH + 0.05, D / 2 + Porch + 0.35);
		}
		for (const int32 Side : {-1, 1})
		{
			if (!bCourt)
			{
				break;
			}
			// Courtyard wall: a 10 m gap in front of the door, closed at the corners
			const double Long = W / 2 + 2.5, X = Side * (W / 4 + 6.25), WallX = Side * (W / 2 + 7);
			P.Box(Long, 3, 1, Mat::CutBasalt, X, 0, D / 2 + 9);
			P.Row(SurPart::Coping, Long + 0.1, X, 3, D / 2 + 9, 0, 1.25);
			P.Box(1, 3, 14, Mat::CutBasalt, WallX, 0, D / 2 + 2);
			P.Row(SurPart::Coping, 13, WallX, 3, D / 2 + 2, UE_HALF_PI, 1.25);
			Quoins(P, Side * 5, D / 2 + 9.5, -Side, 1, 3);
		}
		if (Tower <= 0)
		{
			return;
		}
		// The belfry stands open on all four sides, its bell on a beam
		constexpr double TW = 4.6, Belfry = 3.8, Pier = 0.8;
		const double TX = W / 2 + 2.6, TZ = D / 2 - 2.6, Body = Tower - Belfry;
		P.Box(TW, Body, TW, Mat::CutBasalt, TX, 0, TZ);
		Plinth(P, TW, TW, TX, TZ);
		AllQuoins(P, TW, TW, TX, TZ, Body - 0.3);
		for (const double F : {0.36, 0.68, 1.0})
		{
			Around(P, SurPart::Cornice, 0.165, TW, TW, TX, Body * F - 0.26, TZ, ESide::All);
		}
		for (const double Ry : {0.0, ToRight, Back, -ToRight})
		{
			P.Piece(SurPart::WindowSlit, TX + FMath::Sin(Ry) * TW / 2, Body * 0.47, TZ + FMath::Cos(Ry) * TW / 2, Ry);
			P.Piece(SurPart::WindowSlit, TX + FMath::Sin(Ry) * TW / 2, Body * 0.8, TZ + FMath::Cos(Ry) * TW / 2, Ry);
			const double Out = (TW - Pier) / 2;
			Arcade(P, TW, Belfry, Pier, 2.0, 3.0, 1, Mat::CutLimestone, TX + FMath::Sin(Ry) * Out, Body, TZ + FMath::Cos(Ry) * Out, Ry, false);
		}
		P.Box(TW - Pier, 0.2, 0.2, Mat::Wood, TX, Tower - 0.75, TZ);
		P.Piece(SurPart::Bell, TX, Tower - 1.75, TZ, 0, FVector(1.1));
		Cornice(P, TW, TW, TX, Tower, TZ);
		P.Pyramid(TW + 0.3, 3.2, Mat::LeadSheet, TX, Tower, TZ);
		Cross(P, TX, Tower + 3.1, TZ);
	}

	/** Small mosque under a single dome with a front of four arches: walls 14 by 12 around LX, its front towards local +Z. */
	void SmallMosque(const FSurPlace& P, double LX)
	{
		constexpr double W = 14, D = 12, H = 8;
		P.Box(W, H, D, Mat::CutBasalt, LX, 0, 0);
		Plinth(P, W, D, LX, 0);
		for (const FVector2D S : {FVector2D(1, 1), FVector2D(-1, 1), FVector2D(1, -1), FVector2D(-1, -1)})
		{
			Quoins(P, LX + S.X * W / 2, S.Y * D / 2, int32(S.X), int32(S.Y), H - 0.26);
		}
		Cornice(P, W, D, LX, H, 0);
		P.Box(W + 0.1, 0.25, D + 0.1, Mat::CutLimestone, LX, H, 0);
		P.Pyramid(D - 0.4, 1.4, Mat::LeadSheet, LX, H + 0.25, 0);
		Dome(P, LX, H + 0.25, 0, 4.6, 1.9);
		Arcade(P, W, 6, 0.5, 2.2, 4.4, 4, Mat::CutAblak, LX, 0, D / 2 + 0.2, 0, false);
		for (const int32 I : {0, 2, 3})
		{
			P.Piece(SurPart::MosqueWindow, LX - W / 2 + (I + 0.5) * W / 4, 0.95, D / 2);
		}
		P.Piece(SurPart::DoorSmall, LX - W / 8, 0, D / 2);
		WindowRows(P, D * 0.9, W / 2, 3, 5.0, LX, 0, ToRight);
		WindowRows(P, D * 0.9, W / 2, 3, 5.0, LX, 0, -ToRight);
		WindowRows(P, W * 0.9, D / 2, 3, 5.0, LX, 0, Back);
	}

	/** The Four-Legged Minaret on its basalt columns, with the mosque beside it. */
	void DortAyakli(const FSurPlace& P)
	{
		SmallMosque(P, -9);
		// Each leg is one piece of basalt with a plain capital
		for (const FVector2D S : {FVector2D(1, 1), FVector2D(-1, 1), FVector2D(1, -1), FVector2D(-1, -1)})
		{
			Column(P, 0.36, 3.0, S.X * 1.4, 0, S.Y * 1.4, ECapital::Muqarnas, Mat::CutBasalt);
		}
		P.Box(4, 0.6, 4, Mat::CutBasalt, 0, 3, 0);
		Around(P, SurPart::Cornice, 0.165, 4, 4, 0, 3.34, 0, ESide::All);
		const FSurPlace Up{P.Kit, P.X, P.Z, P.Rot, P.Y + 3.6};
		SquareMinaret(Up, 0, 0, 3.6, 15);
	}

	/**
	 * Hz. Suleyman (Nasuhiye) Mosque: a long prayer hall behind a walled court, the tall slim minaret, and the
	 * martyrs' tomb, low and broad under a lead roof, with large grilled windows.
	 */
	void SuleymanMosque(const FSurPlace& P)
	{
		constexpr double W = 34, HallH = 10, HallD = 11, HallZ = 10, WallH = 5;
		P.Box(W, HallH, HallD, Mat::CutBasalt, 0, 0, HallZ);
		Cornice(P, W, HallD, 0, HallH, HallZ);
		P.Gable(HallD + 0.9, 2.6, W + 0.9, Mat::LeadSheet, 0, HallH, HallZ, UE_HALF_PI);
		for (const int32 S : {-1, 1})
		{
			for (const int32 F : {-1, 1})
			{
				Quoins(P, S * W / 2, HallZ + F * HallD / 2, S, F, HallH - 0.26);
			}
			WindowRows(P, HallD * 0.9, W / 2, 2, 6.2, 0, HallZ, S * ToRight);
		}
		WindowRows(P, W * 0.92, HallD / 2, 7, 6.2, 0, HallZ, 0);
		// The hall's front on the court: seven arches, the door behind the middle one
		Arcade(P, W, 9, 0.8, 3, 6.4, 7, Mat::CutAblak, 0, 0, 4.2, 0, true);
		P.Piece(SurPart::Cornice, 0, 8.74, 3.8, Back, FVector(W, 1, 1));
		for (int32 I = 0; I < 7; ++I)
		{
			const double X = (I - 3) * W / 7;
			if (I == 3)
			{
				P.Piece(SurPart::Door, X, 0, HallZ - HallD / 2, Back);
			}
			else
			{
				P.Piece(SurPart::MosqueWindow, X, 1.2, HallZ - HallD / 2, Back);
			}
		}
		// The court is walled on three sides and closed by the hall on the fourth, so its way in is a door in the back wall
		Arcade(P, W, WallH, 1.2, 2.4, 3.6, 1, Mat::CutBasalt, 0, 0, -12);
		P.Row(SurPart::Coping, W + 0.2, 0, WallH, -12, 0, 1.45);
		for (const int32 S : {-1, 1})
		{
			P.Box(1.2, WallH, 20, Mat::CutBasalt, S * 17, 0, -2);
			P.Row(SurPart::Coping, 17.8, S * 17, WallH, -2.5, UE_HALF_PI, 1.45);
			Quoins(P, S * 17.6, -12.6, S, -1, WallH);
		}
		SquareMinaret(P, -15, -9, 4.6, 34);
		// The tomb of the martyrs
		constexpr double TombX = 12, TombZ = -6, TombW = 7, TombH = 4.5;
		P.Box(TombW, TombH, TombW, Mat::CutBasalt, TombX, 0, TombZ);
		Plinth(P, TombW, TombW, TombX, TombZ);
		Cornice(P, TombW, TombW, TombX, TombH, TombZ);
		P.Pyramid(TombW + 0.7, 2.6, Mat::LeadSheet, TombX, TombH, TombZ);
		P.Piece(SurPart::Finial, TombX, TombH + 2.5, TombZ, 0, FVector(1.1));
		for (const int32 S : {-1, 1})
		{
			P.Piece(SurPart::MosqueWindow, TombX + S * 2.1, 0.75, TombZ + TombW / 2);
			P.Piece(SurPart::MosqueWindow, TombX - TombW / 2, 0.75, TombZ + S * 1.7, -ToRight);
			P.Piece(SurPart::MosqueWindow, TombX + TombW / 2, 0.75, TombZ + S * 1.7, ToRight);
		}
		P.Piece(SurPart::DoorSmall, TombX, 0, TombZ + TombW / 2);
		P.Box(30, 0.08, 18, Mat::CutLimestone, 0, 0.06, -2);
	}

	/** The Artuqid palace: a hall on a terrace with a great arch before it, a square tower beside it. Base is the height of the mound under them. */
	void ArtuqidPalace(const FSurPlace& P, double Base)
	{
		constexpr double Terrace = 1.2, HallW = 22, HallH = 10, HallD = 11, HallZ = -1, TowerX = 14.5, TowerZ = -2, TowerW = 5, TowerH = 22;
		// The mound falls away under the terrace's corners and the tower, so both stand on masonry that goes down to the ground
		P.Box(26, Terrace + Base, 17, Mat::CutBasalt, 0, -Base, 0);
		Cornice(P, 26, 17, 0, Terrace, 0);
		P.Box(25.8, 0.06, 16.8, Mat::CutLimestone, 0, Terrace, 0);
		P.Box(TowerW, TowerH + Base, TowerW, Mat::CutAblak, TowerX, -Base, TowerZ);

		P.Box(HallW, HallH, HallD, Mat::CutAblak, 0, Terrace, HallZ);
		const double Top = Terrace + HallH, Front = HallZ + HallD / 2;
		Cornice(P, HallW, HallD, 0, Top, HallZ);
		P.Box(HallW, 0.2, HallD, Mat::CutLimestone, 0, Top, HallZ);
		Battlement(P, HallW, HallD, 0, Top + 0.2, HallZ);
		for (const double Ry : {ToRight, Back, -ToRight})
		{
			const bool bSide = Ry != Back;
			Line(P, SurPart::WindowTall, bSide ? 3 : 6, (bSide ? HallD : HallW) * 0.92, (bSide ? HallW : HallD) / 2, 0, Terrace + 5.6, HallZ, Ry);
		}
		// The front wall with its great arch, a door and two rows of windows behind it
		constexpr double FrontH = 12, ArchW = 6.5, ArchH = 9.5, FrontZ = 5.2, FrontD = 1.4;
		Arcade(P, HallW, FrontH, FrontD, ArchW, ArchH, 1, Mat::CutLimestone, 0, Terrace, FrontZ, 0, false);
		Cornice(P, HallW, FrontD, 0, Terrace + FrontH, FrontZ);
		for (int32 I = 0; I < 14; ++I)
		{
			P.Piece(SurPart::Merlon, (I / 13.0 - 0.5) * (HallW - 0.9), Terrace + FrontH, FrontZ, 0, FVector(0.85, 0.6, 1.0));
		}
		P.Piece(SurPart::Door, 0, Terrace, Front, 0, FVector(1.6, 1, 1.6));
		P.Piece(SurPart::MosqueWindowHigh, 0, Terrace + 6.2, Front);
		for (const int32 S : {-1, 1})
		{
			for (const double X : {5.2, 9.2})
			{
				P.Piece(SurPart::MosqueWindow, S * X, Terrace + 1.2, FrontZ + FrontD / 2);
				P.Piece(SurPart::WindowTall, S * X, Terrace + 6.6, FrontZ + FrontD / 2);
			}
			// A thread of gold under the cornice is all the splendour the king shows outside
			P.Box((HallW - ArchW) / 2 - 1.4, 0.14, 0.08, Mat::Gold, S * (HallW + ArchW + 2.8) / 4, Terrace + FrontH - 0.75, FrontZ + FrontD / 2 + 0.02);
		}
		for (const double X : {-8.0, -4.8, 4.8, 8.0})
		{
			Column(P, 0.42, 9.6, X, Terrace, 7.2);
		}
		P.Box(3.9, 0.45, 1.5, Mat::CutLimestone, -6.4, Terrace + 9.6, 6.95);
		P.Box(3.9, 0.45, 1.5, Mat::CutLimestone, 6.4, Terrace + 9.6, 6.95);
		// The upper hall
		P.Box(15, 4.5, 8, Mat::CutBasalt, 0, Top, -2);
		AllQuoins(P, 15, 8, 0, -2, 4.24, Top);
		Cornice(P, 15, 8, 0, Top + 4.5, -2);
		Battlement(P, 15, 8, 0, Top + 4.5, -2);
		for (const double Ry : {0.0, ToRight, Back, -ToRight})
		{
			const bool bSide = Ry != 0 && Ry != Back;
			Line(P, SurPart::WindowTall, bSide ? 2 : 4, (bSide ? 8 : 15) * 0.9, (bSide ? 15 : 8) / 2.0, 0, Top + 1.0, -2, Ry);
		}
		// The tower
		for (const double F : {0.3, 0.55, 0.8, 1.0})
		{
			Around(P, SurPart::Cornice, 0.165, TowerW, TowerW, TowerX, TowerH * F - 0.26, TowerZ, ESide::All);
		}
		for (const double Ry : {0.0, ToRight, Back, -ToRight})
		{
			const double X = TowerX + FMath::Sin(Ry) * TowerW / 2, Z = TowerZ + FMath::Cos(Ry) * TowerW / 2;
			P.Piece(SurPart::WindowSlit, X, TowerH * 0.4, Z, Ry);
			P.Piece(SurPart::WindowSlit, X, TowerH * 0.65, Z, Ry);
			P.Piece(SurPart::WindowTall, X, TowerH * 0.83, Z, Ry, FVector(1, 1, 0.9));
		}
		Battlement(P, TowerW, TowerW, TowerX, TowerH, TowerZ);
		P.Pyramid(TowerW - 1.1, 4.5, Mat::LeadSheet, TowerX, TowerH, TowerZ);
		// The king's braziers
		for (const double X : {-6.0, 6.0})
		{
			Column(P, 0.3, 1.5, X, 0, 11);
			P.Cyl(0.6, 0.3, Mat::Gold, X, 1.5, 11);
		}
	}

	/** Traditional two-storey house around a court, which you can visit (the museum houses). */
	void Konak(const FSurPlace& P, double W, double D, double H)
	{
		// The rear wing: an iwan open to the court, a room over it, rooms on both sides
		constexpr double Wing = 5, IwanW = 4.4, IwanH = 5.6, Left = 4.5;
		const double Court = -D / 2 + Wing, IwanX = W * 0.05, LeftW = W / 2 + IwanX - IwanW / 2, RightW = W - LeftW - IwanW;
		const double LeftX = -W / 2 + LeftW / 2, RightX = W / 2 - RightW / 2, LeftH = H * 0.8;
		P.Box(LeftW, H, Wing, Mat::CutBasalt, LeftX, 0, Court - Wing / 2);
		P.Box(RightW, H, Wing, Mat::CutBasalt, RightX, 0, Court - Wing / 2);
		P.Box(IwanW, H, 1.2, Mat::CutBasalt, IwanX, 0, -D / 2 + 0.6);
		P.Box(IwanW, H - IwanH, Wing - 1.8, Mat::CutBasalt, IwanX, IwanH, -D / 2 + 1.2 + (Wing - 1.8) / 2);
		Arcade(P, IwanW, H, 0.6, IwanW - 0.8, IwanH - 0.4, 1, Mat::CutAblak, IwanX, 0, Court - 0.3, 0, false);
		P.Piece(SurPart::Bench, IwanX, 0, -D / 2 + 1.75);
		P.Piece(SurPart::Window, IwanX, 2.3, -D / 2 + 1.2);
		Plinth(P, W, Wing, 0, Court - Wing / 2, ESide::Rear | ESide::Left | ESide::Right);
		Cornice(P, W, Wing, 0, H, Court - Wing / 2);
		AllQuoins(P, W, Wing, 0, Court - Wing / 2, H - 0.26);
		EarthRoof(P, W, Wing, 0, H, Court - Wing / 2, false);
		P.Piece(SurPart::BayWindow, RightX, H * 0.52, Court);
		P.Piece(SurPart::DoorSmall, RightX - 1.1, 0, Court);
		BarredWindow(P, RightX + 1.1, 0.95, Court, 0);
		const double Seen = (-W / 2 + Left + IwanX - IwanW / 2) / 2;
		P.Piece(SurPart::DoorSmall, Seen, 0, Court);
		P.Piece(SurPart::WindowTall, Seen, H * 0.55, Court);
		Line(P, SurPart::WindowTall, 4, W * 0.9, D / 2, 0, H * 0.55, 0, Back);
		P.Piece(SurPart::Chimney, W * 0.36, H + 0.2, -D / 2 + 1.1);
		P.Piece(SurPart::RoofRoller, -W * 0.2, H + 0.3, Court - Wing / 2);

		// The left wing, lower
		const double Long = D - Wing, LeftZ = Court + Long / 2;
		P.Box(Left, LeftH, Long, Mat::CutBasalt, -W / 2 + Left / 2, 0, LeftZ);
		Cornice(P, Left, Long, -W / 2 + Left / 2, LeftH, LeftZ, ESide::Front | ESide::Left | ESide::Right);
		Plinth(P, Left, Long, -W / 2 + Left / 2, LeftZ, ESide::Front | ESide::Left);
		EarthRoof(P, Left, Long - 0.2, -W / 2 + Left / 2, LeftH, LeftZ + 0.1, false);
		Quoins(P, -W / 2, D / 2, -1, 1, LeftH - 0.26);
		for (const double Side : {ToRight, -ToRight})
		{
			Line(P, SurPart::WindowTall, 3, Long * 0.9, Left / 2, -W / 2 + Left / 2, H * 0.43, LeftZ, Side);
			Line(P, SurPart::WindowSmall, 3, Long * 0.9, Left / 2, -W / 2 + Left / 2, 1.3, LeftZ, Side);
		}
		P.Piece(SurPart::WindowTall, -W / 2 + Left / 2, H * 0.43, D / 2);

		// The court wall; you come in through the gate on the right
		constexpr double WallH = 3.6, Thick = 0.8;
		const double FrontX = Left / 2, FrontW = W - Left;
		P.Box(FrontW, WallH, Thick, Mat::CutBasalt, FrontX, 0, D / 2 - Thick / 2);
		P.Row(SurPart::Coping, FrontW, FrontX, WallH, D / 2 - Thick / 2, 0, 1.0);
		P.Piece(SurPart::Door, FrontX, 0, D / 2);
		Arcade(P, Long - Thick, WallH, Thick, 2.4, 3.0, 1, Mat::CutBasalt, W / 2 - Thick / 2, 0, LeftZ - Thick / 2, UE_HALF_PI);
		P.Row(SurPart::Coping, Long - Thick - 0.1, W / 2 - Thick / 2, WallH, LeftZ - Thick / 2, UE_HALF_PI, 1.0);
		Quoins(P, W / 2, D / 2, 1, 1, WallH);
		P.Box(W - Left - Thick, 0.08, Long - Thick, Mat::CutLimestone, (Left - Thick) / 2, 0.06, LeftZ - Thick / 2);
		Basin(P, 1.3, 0.6, 0.4, 2, 3);
	}

	/** Two-storey arcaded Ottoman courthouse under a tiled roof. */
	void Adliye(const FSurPlace& P, double W, double D)
	{
		constexpr double H = 11, Floor = 5.5, Deep = 1.0;
		const int32 Bays = FMath::RoundToInt32(W / 3.6);
		const double Front = D / 2 + 0.45;
		P.Box(W, H, D, Mat::CutBasalt, 0, 0, 0);
		Arcade(P, W, Floor, Deep, 2.6, 4.4, Bays, Mat::CutAblak, 0, 0, Front, 0, false);
		Arcade(P, W, H - Floor, Deep, 2.2, 4.2, Bays, Mat::CutAblak, 0, Floor, Front, 0, false);
		for (int32 I = 0; I < Bays; ++I)
		{
			const double X = (I + 0.5) * W / Bays - W / 2;
			P.Piece(FMath::Abs(X) < W / Bays ? SurPart::Door : SurPart::WindowTall, X, FMath::Abs(X) < W / Bays ? 0 : 1.0, D / 2);
			P.Piece(SurPart::WindowTall, X, Floor + 1.0, D / 2);
		}
		P.Row(SurPart::StoneRail, W - 0.4, 0, Floor + 0.02, Front + 0.2);
		P.Piece(SurPart::Cornice, 0, Floor - 0.26, Front + Deep / 2, 0, FVector(W, 1, 1));
		Cornice(P, W, D + Deep, 0, H, Deep / 2 - 0.05);
		Plinth(P, W, D, 0, 0, ESide::Rear | ESide::Left | ESide::Right);
		for (const double Ry : {ToRight, Back, -ToRight})
		{
			const bool bSide = Ry != Back;
			for (const double Y : {1.3, Floor + 1.2})
			{
				Line(P, SurPart::WindowTall, bSide ? 4 : 8, (bSide ? D : W) * 0.94, (bSide ? W : D) / 2, 0, Y, 0, Ry);
			}
		}
		for (const int32 S : {-1, 1})
		{
			Quoins(P, S * W / 2, -D / 2, S, -1, H - 0.26);
		}
		P.Gable(D + 2.6, 3.6, W + 1.2, Mat::RoofTile, 0, H, 0.3, UE_HALF_PI);
		P.Gable(D + 1.6, 3.3, W + 1.3, Mat::CutBasalt, 0, H, 0.3, UE_HALF_PI);
		for (const int32 S : {-1, 1})
		{
			P.Piece(SurPart::Chimney, S * W * 0.3, H + 2.0, -D * 0.2, 0, FVector(1.2, 1.2, 1.3));
		}
	}
}

ASurCity::ASurCity()
{
	PrimaryActorTick.bCanEverTick = false;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	// Static instance components can only attach to a static parent
	RootComponent->SetMobility(EComponentMobility::Static);
}

void ASurCity::Rebuild()
{
	Modify();
	FSurKit Builder(this, Kit);
	FRandom Rand(1984);
	auto Place = [&Builder](const FVector2D& At, double Rot = 0, double Y = 0) { return FSurPlace{Builder, At.X, At.Y, Rot, Y}; };
	auto Spot = [this](const TCHAR* Name)
	{
		const FVector2D* Found = Plan.Places.Find(FName(Name));
		if (!Found)
		{
			UE_LOG(LogTemp, Warning, TEXT("%s: the plan has no place called %s"), *GetName(), Name);
		}
		return Found ? *Found : FVector2D::ZeroVector;
	};
	TArray<FReserved> Reserved;
	// Monuments larger than the circle kept clear for them, as rectangles in the plan (centre, half size).
	// A house whose lot reaches one is left out rather than moved: turning a lot down changes every random
	// draw after it, and with them every house built later.
	struct FFootprint
	{
		FVector2D At;
		FVector2D Half;
	};
	TArray<FFootprint> Footprints;
	int32 LeftOut = 0;
	auto AgainstMonument = [&Footprints](const FVector2D& P, double R)
	{
		return Footprints.ContainsByPredicate([&P, R](const FFootprint& F)
		{
			const FVector2D Away = ((P - F.At).GetAbs() - F.Half).ComponentMax(FVector2D::ZeroVector);
			return Away.Size() < R;
		});
	};
	auto Reserve = [&Reserved](const FVector2D& At, double R) { Reserved.Add({At, R}); };
	const FSurPlace Ground = Place(FVector2D::ZeroVector);

	const FVector2D DortYol = Spot(TEXT("dortYol"));
	Reserve(DortYol, 20);

	// ================= CITADEL =================
	// The Artuqid palace, Dehak's palace, on top of the mound
	{
		const FSurPlace S = Place(Spot(TEXT("saray")), 0, Plan.MoundHeight);
		ArtuqidPalace(S, Plan.MoundHeight);
	}

	// Hz. Suleyman Mosque: long prayer hall, court, tall square minaret, tomb
	{
		const FVector2D At = Spot(TEXT("suleymanCamii"));
		const FSurPlace S = Place(At);
		SuleymanMosque(S);
		Reserve(At, 24);
	}

	const FVector2D Aziz = Spot(TEXT("aziz"));
	// No courtyard wall: the avenue from Dag Kapi runs past its door
	Church(Place(Aziz, -UE_HALF_PI), 13, 20, 10, 0, 1, false);
	Dome(Place(Aziz), 0, 10, 0, 4, 1.5, false);
	Reserve(Aziz, 16);
	Adliye(Place(Spot(TEXT("adliye"))), 30, 13);
	Reserve(Spot(TEXT("adliye")), 18);

	// ================= CENTRE =================
	UluCami(Place(Spot(TEXT("uluCami"))));
	Reserve(Spot(TEXT("uluCami")) + FVector2D(0, 3), 42);
	const FVector2D Mesudiye = Spot(TEXT("mesudiye"));
	Medrese(Place(Mesudiye + FVector2D(12, -4), -UE_HALF_PI), 22, 24);
	Footprints.Add({Mesudiye + FVector2D(12, -4), FVector2D(12, 11)});
	Reserve(Mesudiye + FVector2D(12, 0), 16);
	Medrese(Place(Spot(TEXT("zinciriye")), UE_PI), 18, 20);
	Reserve(Spot(TEXT("zinciriye")), 14);
	Han(Place(Spot(TEXT("hasanPasa")), UE_HALF_PI), 40, 36, true);
	Reserve(Spot(TEXT("hasanPasa")), 28);
	DortAyakli(Place(Spot(TEXT("dortAyakli"))));
	Reserve(Spot(TEXT("dortAyakli")) + FVector2D(-4, 0), 16);

	// Churches, apses to the east
	Church(Place(Spot(TEXT("surpGiragos")), -UE_HALF_PI), 24, 38, 13, 22, 5, true, EChurchRoof::Flat);
	Reserve(Spot(TEXT("surpGiragos")), 30);
	Church(Place(Spot(TEXT("meryemAna")), -UE_HALF_PI), 15, 24, 10, 16, 3);
	Reserve(Spot(TEXT("meryemAna")), 22);

	// Ottoman mosques, porches to the north
	const struct { const TCHAR* Name; double W, H, DomeR, MinaretH, Clear; bool bStriped; } Mosques[] = {
		{TEXT("behramPasa"), 18, 10, 8, 32, 22, true},
		{TEXT("fatihPasa"), 16, 9, 7, 28, 20, true},
		{TEXT("melekAhmet"), 14, 9, 6, 26, 18, true},
		{TEXT("iskenderPasa"), 14, 9, 6, 26, 18, false},
	};
	for (const auto& M : Mosques)
	{
		OttomanMosque(Place(Spot(M.Name), UE_PI), M.W, M.H, M.DomeR, M.MinaretH, M.bStriped);
		Reserve(Spot(M.Name), M.Clear);
	}

	// Nebi Mosque at Dag Kapi, with its ablak square minaret
	{
		const FVector2D At = Spot(TEXT("nebiCamii"));
		const FSurPlace S = Place(At, UE_HALF_PI);
		SmallMosque(S, 0);
		SquareMinaret(S, -9, -4, 4.2, 24, Mat::CutAblak);
		Reserve(At, 16);
	}

	Han(Place(Spot(TEXT("deliller")), UE_HALF_PI), 34, 30);
	Footprints.Add({Spot(TEXT("deliller")), FVector2D(15, 17)});
	Reserve(Spot(TEXT("deliller")), 24);
	// On the plan the Dengbej house backs into Hasan Pasa Hani; set forward, a lane runs between them
	const struct { const TCHAR* Name; FVector2D Shift; } Konaks[] = {
		{TEXT("dengbej"), FVector2D(0, 3.5)},
		{TEXT("cahitSitki"), FVector2D::ZeroVector},
		{TEXT("ziyaGokalp"), FVector2D::ZeroVector},
	};
	for (const auto& K : Konaks)
	{
		const FVector2D At = Spot(K.Name) + K.Shift;
		Konak(Place(At), 16, 16, 8);
		Reserve(At, 12);
	}

	auto NearRoad = [this](const FVector2D& P, double Margin, const FSurRoad* Except = nullptr)
	{
		for (const FSurRoad& Road : Plan.Roads)
		{
			if (&Road != Except && SegmentDistance(P, Road.From, Road.To) < Road.Width / 2 + Margin)
			{
				return true;
			}
		}
		return false;
	};
	// ================= COPPERSMITHS' STREET AND THE DEMIRHANE =================
	{
		const FVector2D At = Spot(TEXT("demirhane"));
		const FSurPlace D = Place(At);
		// A shop on the street is a stone room open to it: back wall, side walls with corner stones, earth roof
		auto ShopWalls = [](const FSurPlace& P, double H)
		{
			P.Box(10, H, 0.8, Mat::CutBasalt, 0, 0, -3.6);
			for (const int32 S : {-1, 1})
			{
				P.Box(0.8, H, 6.4, Mat::CutBasalt, S * 4.6, 0, 0.4);
				Quoins(P, S * 5, 3.6, S, 1, H);
				Quoins(P, S * 5, -4, S, -1, H);
				P.Piece(SurPart::Plinth, S * 5, 0, -0.2, S * ToRight, FVector(7.6, 1, 1));
			}
			P.Piece(SurPart::Plinth, 0, 0, -4, Back, FVector(10.2, 1, 1));
			Cornice(P, 10, 7.6, 0, H, -0.2, ESide::Rear | ESide::Left | ESide::Right);
			P.Box(10.4, 0.25, 8, Mat::Earth, 0, H, 0);
			P.Piece(SurPart::EarthRoof, 0, H + 0.22, 0, 0, FVector(10.5, 8.1, 1.4));
			P.Row(SurPart::Eave, 10.4, 0, H, 3.6);
			// The beam that carries the roof over the open front
			P.Box(8.4, 0.34, 0.3, Mat::Wood, 0, H - 0.34, 3.4);
			// A boarded ceiling on poles, seen from under it
			P.Box(8.4, 0.05, 6.8, Mat::Wood, 0, H - 0.06, 0.1);
			for (int32 I = 0; I < 9; ++I)
			{
				P.Box(0.14, 0.16, 6.5, Mat::Wood, -3.8 + I * 0.95, H - 0.22, 0);
			}
		};
		ShopWalls(D, 5.5);
		// Forge, glowing coals and chimney
		D.Box(2.4, 1.6, 1.8, Mat::CutBasalt, -2.4, 0, -2.4);
		D.Box(1.6, 0.25, 1.2, Mat::Ember, -2.4, 1.4, -2.3);
		D.Box(1.1, 6, 1.1, Mat::CutBasalt, -2.4, 1.6, -2.9);
		// Kawa's anvil on its stump
		const FVector2D Anvil = Spot(TEXT("ors"));
		Ground.Cyl(0.45, 0.6, Mat::Wood, Anvil.X, 0, Anvil.Y);
		Ground.Box(0.9, 0.32, 0.38, Mat::Iron, Anvil.X, 0.6, Anvil.Y);
		D.Cyl(0.5, 0.9, Mat::Wood, 2.6, 0, -1.8);
		for (int32 I = 0; I < 7; ++I)
		{
			const double R = 0.16 + (I % 3) * 0.05;
			D.Ball(R * 2, R * 1.6, R * 2, Mat::Copper, -3.6 + I * 1.15, 3.6 - (I % 2) * 0.3, -3.0);
		}
		D.Box(2.6, 0.9, 1.1, Mat::Wood, 2.6, 0, 0.6);
		for (int32 I = 1; I <= 4; ++I)
		{
			for (const int32 S : {-1, 1})
			{
				const FVector2D ShopAt = At + FVector2D(S * I * 11, 0);
				// The row runs across Gazi Caddesi and into the Dort Ayakli mosque; the avenue stays open, the mosque stays whole
				if (NearRoad(ShopAt, 5) || Reserved.ContainsByPredicate([&ShopAt](const FReserved& Q) { return FVector2D::Distance(ShopAt, Q.At) < Q.R; }))
				{
					continue;
				}
				const FSurPlace Shop = Place(ShopAt);
				ShopWalls(Shop, 5);
				for (const int32 E : {-1, 1})
				{
					Shop.Piece(SurPart::CopperShelf, E * 2, 0, -3.2);
					// Shutters folded back against the side walls
					Shop.Piece(SurPart::DoorLeaf, E * 4.2, 0.05, 2.4, -E * ToRight);
				}
				Shop.Piece(SurPart::Counter, 0, 0, 1);
				Shop.Blocker(3.1, 0.86, 1, 0, 0, 1);
				Shop.Piece(SurPart::Sack, 2.3, 0, 0.9, I);
				Shop.Piece(SurPart::Sack, 2.9, 0, 0.3, I + 2, FVector(0.9));
			}
		}
		Reserve(At, 52);
	}

	// ================= SAHMARAN'S WELL =================
	const FVector2D Well = Spot(TEXT("kuyu"));
	Basin(Ground, 2.4, 1, 0.6, Well.X, Well.Y);
	for (const int32 S : {-1, 1})
	{
		Ground.Cyl(0.15, 3.4, Mat::Wood, Well.X + S * 2.1, 0.4, Well.Y);
	}
	Ground.Box(4.6, 0.3, 0.3, Mat::Wood, Well.X, 3.55, Well.Y);
	Reserve(Well, 14);

	// ================= COURTYARD HOUSES AND NARROW LANES =================
	auto WallDistance = [this](const FVector2D& P)
	{
		double Best = TNumericLimits<double>::Max();
		for (int32 I = 0; I < Plan.OuterWall.Num(); ++I)
		{
			Best = FMath::Min(Best, SegmentDistance(P, Plan.OuterWall[I], Plan.OuterWall[(I + 1) % Plan.OuterWall.Num()]));
		}
		return Best;
	};
	auto Clear = [&Reserved](const FVector2D& P, double R)
	{
		for (const FReserved& Q : Reserved)
		{
			if (FVector2D::Distance(P, Q.At) <= Q.R + R)
			{
				return false;
			}
		}
		return true;
	};
	// The citadel wall is half as thick as the outer one and has no wall walk to shelter; a lane's width is enough
	auto CitadelDistance = [this](const FVector2D& P)
	{
		double Best = TNumericLimits<double>::Max();
		for (int32 I = 0; I + 1 < Plan.CitadelWall.Num(); ++I)
		{
			Best = FMath::Min(Best, SegmentDistance(P, Plan.CitadelWall[I], Plan.CitadelWall[I + 1]));
		}
		return Best;
	};
	// Corner towers stand on the wall line and reach further into the city than the wall does
	auto OffTowers = [this](const FVector2D& P, double R)
	{
		for (int32 I = 0; I < Plan.OuterWall.Num(); ++I)
		{
			const double Foot = (Plan.MajorTowers.Contains(I) ? SurWall::MajorTowerRadius : SurWall::CornerTowerRadius) * SurWall::TowerFootScale;
			if (FVector2D::Distance(P, Plan.OuterWall[I]) < Foot + R + 2.5)
			{
				return false;
			}
		}
		return true;
	};
	auto Free = [&](const FVector2D& P, double R)
	{
		return InPolygon(P, Plan.OuterWall) && WallDistance(P) > 8 + R && OffTowers(P, R) && !InPolygon(P, Plan.CitadelArea) && CitadelDistance(P) > 5 + R
			&& !NearRoad(P, R + 1) && Clear(P, R);
	};
	TArray<FReserved> Occupied;
	auto Filled = [&Occupied](const FVector2D& P)
	{
		for (const FReserved& O : Occupied)
		{
			if (FMath::Abs(P.X - O.At.X) < O.R + 3 && FMath::Abs(P.Y - O.At.Y) < O.R + 3 && FVector2D::Distance(P, O.At) < O.R + 4.4)
			{
				return true;
			}
		}
		return false;
	};

	// Details draw from their own sequence, so adding one never moves a house
	FRandom Detail(1071);
	// Trees draw from a stream of their own for the same reason
	FRandom Leafy(2203);
	// And so does what people keep in their courtyards
	FRandom Life(3391);
	// And the finish of the stone work
	FRandom Trim(4711);
	int32 Kabaltis = 0;
	int32 Trees = 0;
	int32 OpenCourts = 0;
	int32 Stairs = 0;

	auto House = [&](const FVector2D& At, double W, double D, double Rot)
	{
		const double H = 5 + Rand() * 4;
		const FSurPlace HP = Place(At, Rot);
		const bool bStone = Rand() >= 0.2;
		const FName Body = bStone ? Mat::CutBasalt : Mat::Render;
		// The web version draws its window glow variant here; drawing it keeps the sequence in step
		Rand();
		const int32 Side = Rand() < 0.5 ? -1 : 1;
		const double H2 = H * (0.6 + Rand() * 0.3);
		// Every house draws the same numbers, whether it uses them or not, so one house's luck never shifts the next one's
		const double Luck[] = {Life(), Life(), Life(), Life(), Life(), Life()};
		const double Look[] = {Trim(), Trim(), Trim(), Trim(), Trim(), Trim()};
		// Three courtyards in ten stand open to the lane
		const bool bOpen = Luck[0] < 0.3;
		constexpr double Rise = 0.3;
		// An outside stair needs a side wing low enough to reach within its own length; mostly where someone can get in to climb it
		const bool bStair = H2 + 0.35 <= D - 5.5 && Luck[1] < (bOpen ? 0.8 : 0.25);

		// Back wing, two storeys. The iwan is a room cut into its court side: solid behind, and walls left, right and above
		const double Rear0 = -D / 2, Court0 = Rear0 + 4.4;
		constexpr double IwanW = 3.0, IwanDeep = 2.4, IwanArch = 2.4;
		const double IwanX = -Side * W * 0.15;
		const double IwanArchH = FMath::Clamp(H * 0.52, 2.7, 3.8), IwanH = IwanArchH + 0.15;
		HP.Box(W, H, 4.4 - IwanDeep, Body, 0, 0, Rear0 + (4.4 - IwanDeep) / 2);
		const double WestOfIwan = IwanX - IwanW / 2 + W / 2, EastOfIwan = W / 2 - IwanX - IwanW / 2;
		HP.Box(WestOfIwan, H, IwanDeep, Body, -W / 2 + WestOfIwan / 2, 0, Court0 - IwanDeep / 2);
		HP.Box(EastOfIwan, H, IwanDeep, Body, W / 2 - EastOfIwan / 2, 0, Court0 - IwanDeep / 2);
		HP.Box(IwanW, H - IwanH, IwanDeep, Body, IwanX, IwanH, Court0 - IwanDeep / 2);
		HP.Arches(IwanW + 0.3, IwanH + 0.15, 0.4, IwanArch, IwanArchH, 1, Mat::CutBasalt, IwanX, 0, Court0 - 0.12);
		Ring(HP, IwanArch, IwanArchH, IwanX, 0, Court0 + 0.08);

		// Side wing, and the roofs of both
		const double WingX = Side * (W / 2 - 1.8), WingFace = Side * (W / 2 - 3.6), WingEnd = D / 2 - 2.2;
		HP.Box(3.6, H2, D - 5.2, Body, WingX, 0, 0.4);
		const double Top = EarthRoof(HP, W, 4.4, 0, H, Rear0 + 2.2, bStair);
		EarthRoof(HP, 3.6, D - 5.2, WingX, H2, 0.4, bStair);
		if (bStair)
		{
			// Along the court face of the side wing, rising towards the back. Every step stands on the ground, so each can be walked up.
			for (int32 I = 0; I * Rise < H2 + 0.35; ++I)
			{
				HP.Box(0.9, FMath::Min((I + 1) * Rise, H2 + 0.35), Rise, Mat::CutLimestone, Side * (W / 2 - 4.05), 0, D / 2 - 2.35 - I * Rise);
			}
			++Stairs;
		}
		const bool bStreetTall = Rand() < 0.35;
		const double StreetH = bStreetTall ? H * 0.9 : 3.6;
		const double Door = -Side * W * 0.2;
		if (bOpen)
		{
			// The street wall in three pieces around a doorway with a pointed head, in place of one block
			const double Jamb = 0.75;
			HP.Box(W / 2 + Door - Jamb, StreetH, 0.7, Body, (-W / 2 + Door - Jamb) / 2, 0, D / 2 - 0.35);
			HP.Box(W / 2 - Door - Jamb, StreetH, 0.7, Body, (W / 2 + Door + Jamb) / 2, 0, D / 2 - 0.35);
			HP.Arches(2 * Jamb, StreetH, 0.7, 2 * Jamb, 2.7, 1, Body, Door, 0, D / 2 - 0.35);
			HP.Piece(SurPart::DoorFrame, Door, 0, D / 2);
			// The leaf stands swung right back against the inside of the wall, on the side wing's side
			HP.Piece(SurPart::DoorLeaf, Door + Side * 1.55, 0.05, D / 2 - 0.7, Back);
			++OpenCourts;
		}
		else
		{
			HP.Box(W, StreetH, 0.7, Body, 0, 0, D / 2 - 0.35);
			HP.Piece(SurPart::Door, Door, 0, D / 2);
		}

		// The court's own wall, on the side that has no wing: from the back wing to the street wall
		const double YardX = -Side * (W / 2 - 0.25), YardLong = D / 2 - 0.7 - Court0;
		HP.Box(0.45, 3.0, YardLong, Body, YardX, 0, Court0 + YardLong / 2);
		HP.Row(SurPart::Coping, YardLong, YardX, 3.0, Court0 + YardLong / 2, UE_HALF_PI, 0.6);

		// Stone work: corners, a sloping foot along the lane, mouldings under the roofs, a coping on the street wall
		for (const int32 S : {-1, 1})
		{
			Quoins(HP, S * W / 2, Rear0, S, -1, H);
			Quoins(HP, S * W / 2, D / 2, S, 1, StreetH);
			// The side wing covers the lower part of the court corner on its side
			const double Base = S == Side ? H2 + 0.3 : 0;
			Quoins(HP, S * W / 2, Court0, S, 1, H - Base, Base);
			HP.Piece(SurPart::Plinth, S * W / 2, 0, Rear0 + 2.2, S * ToRight, FVector(4.6, 1, 1));
			// Either side of the door
			const double Run = W / 2 - S * Door - 1.14;
			HP.Piece(SurPart::Plinth, S * (W / 2 + 0.1 - Run / 2), 0, D / 2, 0, FVector(Run, 1, 1));
		}
		Quoins(HP, WingFace, WingEnd, -Side, 1, H2);
		Quoins(HP, Side * W / 2, WingEnd, Side, 1, H2);
		HP.Piece(SurPart::Plinth, 0, 0, Rear0, Back, FVector(W + 0.2, 1, 1));
		HP.Piece(SurPart::Plinth, Side * W / 2, 0, 0.9, Side * ToRight, FVector(D - 6.2, 1, 1));
		if (bStone)
		{
			Cornice(HP, W, 4.4, 0, H, Rear0 + 2.2, ESide::Front | ESide::Left | ESide::Right);
			Cornice(HP, 3.6, D - 5.2, WingX, H2, 0.4, ESide::Front | ESide::Left | ESide::Right);
		}
		else
		{
			// A rendered house shelters its court front as well
			HP.Row(SurPart::Eave, W + 0.2, 0, H, Court0);
		}
		HP.Row(SurPart::Eave, W + 0.2, 0, H, Rear0, Back);
		HP.Row(SurPart::Coping, W + 0.12, 0, StreetH, D / 2 - 0.35, 0, 0.92);

		// Towards the lanes only small high windows with bars
		for (const int32 S : {-1, 1})
		{
			if (H > 6.5 && Look[0] < 0.4)
			{
				BarredWindow(HP, S * W * 0.25, H - 2.5, Rear0, Back);
			}
			else
			{
				HP.Piece(SurPart::WindowSmall, S * W * 0.25, H * 0.62, Rear0, Back);
			}
			if (Look[S > 0 ? 1 : 2] < 0.6)
			{
				HP.Piece(SurPart::WindowSmall, S * W / 2, H * 0.62, Rear0 + 2.2, S * ToRight);
			}
			HP.Piece(SurPart::Spout, S * W * 0.42, H + 0.13, Rear0, Back);
		}
		const bool bParapet = Detail() < 0.5;
		if (bParapet)
		{
			Parapet(HP, W + 0.2, 4.6, Body, 0, H + (bStair ? 0.35 : 0.2), Rear0 + 2.2);
		}
		if (Look[3] < 0.55)
		{
			HP.Piece(SurPart::Chimney, -Side * W * 0.34, Top - 0.12, Rear0 + 1.1);
			if (bStair)
			{
				HP.Blocker(0.62, 1.4, 0.54, -Side * W * 0.34, Top, Rear0 + 1.1);
			}
		}
		if (Look[4] < 0.45)
		{
			HP.Piece(SurPart::RoofRoller, -Side * W * 0.1, Top - 0.02, Rear0 + 2.3, Look[5] * UE_TWO_PI);
		}

		// What a household keeps outside. Each has its own corner of the court, clear of the door, the stair and the tree.
		if (Luck[2] < 0.45)
		{
			// Tandir: a clay oven by the back wall, its mouth black with soot
			const double TX = -Side * (W / 2 - 1.0), TZ = Rear0 + 5.4;
			HP.Piece(SurPart::Tandir, TX, 0, TZ, 0, FVector(0.9));
			HP.Blocker(0.9, 0.55, 0.9, TX, 0, TZ);
		}
		if (Luck[3] < 0.4)
		{
			// The courtyard well
			const double WX = -Side * (W / 2 - 1.1), WZ = D / 2 - 1.6;
			HP.Piece(SurPart::CourtWell, WX, 0, WZ);
			HP.Blocker(0.96, 0.7, 0.96, WX, 0, WZ);
		}
		if (Luck[4] < 0.5)
		{
			// Sedir: the bench in the iwan, with a kilim over it
			HP.Piece(SurPart::Bench, IwanX, 0, Court0 - IwanDeep + 0.5);
			HP.Blocker(2.4, 0.45, 0.8, IwanX, 0, Court0 - IwanDeep + 0.5);
		}
		if (Luck[5] < 0.35)
		{
			// The summer bed: a wooden platform up on the roof, where the family sleeps through the hot months
			HP.Piece(SurPart::RoofBed, Side * W * 0.22, Top - 0.03, Rear0 + 2.2);
			if (bStair)
			{
				HP.Blocker(2.2, 0.5, 1.5, Side * W * 0.22, Top, Rear0 + 2.2);
			}
		}
		// Courtyard, paved in the same basalt
		HP.Box(W - 3.8, 0.06, D - 5, Mat::CutBasalt, -Side * 1.8, -0.02, 0.6);
		// The court is where a house shows its tall windows: both on the stretch of the back wing that faces it
		for (const double X : {-Side * (W * 0.32 + 0.8), Side * (W / 2 - 4.5)})
		{
			if (H > 6.1)
			{
				HP.Piece(SurPart::WindowTall, X, H - 2.85, Court0);
			}
			else
			{
				HP.Piece(SurPart::WindowSmall, X, H - 1.5, Court0);
			}
		}
		if (!bStair)
		{
			// The side wing's own door, and a window beside it or above it where there is room
			const double Long = D - 6.6, Mid = (Court0 + WingEnd) / 2;
			const bool bBeside = Long > 4.0;
			const double Ry = -Side * ToRight;
			HP.Piece(SurPart::DoorSmall, WingFace, 0, bBeside ? Mid + 0.9 : Mid, Ry);
			if (bBeside)
			{
				HP.Piece(SurPart::WindowSmall, WingFace, 1.25, Mid - 1.1, Ry);
			}
			if (H2 > 5.2)
			{
				BarredWindow(HP, WingFace, 3.1, Mid, Ry);
			}
		}
		if (bStreetTall)
		{
			const bool bBay = Rand() < 0.6;
			for (const int32 S : {-1, 1})
			{
				// The bay covers the window on its side
				if (!bBay || S != Side)
				{
					BarredWindow(HP, S * W * 0.3, FMath::Max(StreetH - 2.1, H * 0.5), D / 2, 0);
				}
			}
			if (bBay)
			{
				// Wooden bay window over the lane, its roof under the coping
				const double Wide = W * 0.42 / 4.4, Tall = FMath::Min(1.0, (StreetH - 0.1 - H * 0.47) / 2.76);
				HP.Piece(SurPart::BayWindow, Side * W * 0.12, H * 0.47, D / 2, 0, FVector(Wide, 1, Tall));
			}
		}
		// A mulberry in the courtyard
		if (Rand() < 0.7)
		{
			// In the middle of the court and no wider than it: most crowns sit below the roofs around them,
			// and one grown past the court would stand inside the back wing
			const double Court = D - 5.3;
			const double TX = -Side * 1.8 + (Rand() - 0.5);
			const double TZ = 1.95 + (Rand() - 0.5) * 0.6;
			const double Grown = FMath::Min(0.9 + Leafy() * 0.8, (Court + 0.6) / 4.4);
			HP.Cyl(0.16 * Grown, 2.6 * Grown, Mat::Wood, TX, 0, TZ);
			HP.Crown(4.4 * Grown, 3.4 * Grown, 4.4 * Grown, Mat::Leaf, TX, 4.0 * Grown, TZ, Leafy() * UE_TWO_PI);
			++Trees;
		}
	};

	// The grid is the web version's, so every lane stays where the story expects it
	for (double GX = -215; GX <= 195; GX += 29)
	{
		for (double GZ = -150; GZ <= 172; GZ += 25)
		{
			const double CX = GX + (Fbm(GX * 0.05, GZ * 0.05) - 0.5) * 10;
			const double CZ = GZ + (Fbm(GX * 0.05 + 7, GZ * 0.05) - 0.5) * 8;
			const double Rot = (Fbm(GX * 0.02 + 3, GZ * 0.02) - 0.5) * 0.5;
			const FVector2D Right(FMath::Cos(Rot), -FMath::Sin(Rot));
			const FVector2D Forward(FMath::Sin(Rot), FMath::Cos(Rot));
			// Four courtyard houses to a block, narrow lanes between blocks
			struct FLot
			{
				FVector2D At;
				double W = 0;
				double D = 0;
				bool bLeftOut = false;
			};
			TOptional<FLot> Lots[2][2];
			for (const FIntPoint Corner : {FIntPoint(-1, -1), FIntPoint(1, -1), FIntPoint(-1, 1), FIntPoint(1, 1)})
			{
				const double W = 10 + Rand() * 2.5;
				const double D = 9.5 + Rand() * 2;
				const FVector2D Lot = FVector2D(CX, CZ) + Right * Corner.X * 6.6 + Forward * Corner.Y * 5.9;
				if (!Free(Lot, 6))
				{
					continue;
				}
				// The front faces out of the block, onto the lane
				// Out to its corners, since a lot is turned any way: a walking width beside the monument, or no house
				const bool bLeftOut = AgainstMonument(Lot, FVector2D(W, D).Size() / 2 + 1.2);
				Builder.Mute(bLeftOut);
				House(Lot, W, D, Rot + (Corner.Y > 0 ? 0 : UE_PI));
				Builder.Mute(false);
				LeftOut += bLeftOut;
				Occupied.Add({Lot, 7.2});
				Lots[Corner.Y > 0][Corner.X > 0] = FLot{Lot, W, D, bLeftOut};
			}
			// Where two houses of a row leave a passage between them, some are roofed over with a kabalti
			for (int32 Row = 0; Row < 2; ++Row)
			{
				const TOptional<FLot>& A = Lots[Row][0];
				const TOptional<FLot>& B = Lots[Row][1];
				if (!A || !B || Detail() > 0.45)
				{
					continue;
				}
				const FVector2D Edge = A->At + Right * (A->W / 2);
				const double Gap = FVector2D::DotProduct(B->At - Right * (B->W / 2) - Edge, Right);
				// Narrower and Kawa cannot pass under the arch; wider and it is a lane, not a passage
				if (Gap < 1.8 || Gap > 3.6)
				{
					continue;
				}
				// At the lane end of the passage, a hand behind the shorter of the two fronts so no face is shared with it
				// A passage needs both of its houses
				const bool bLeftOut = A->bLeftOut || B->bLeftOut;
				Builder.Mute(bLeftOut);
				Kabalti(Place(Edge + Right * (Gap / 2), Rot + (Row ? 0 : UE_PI)), Gap, FMath::Min(A->D, B->D) / 2 - 1.85);
				Builder.Mute(false);
				Kabaltis += !bLeftOut;
			}
		}
	}

	// Small one-storey houses fill what is left, keeping the lanes narrow
	for (double X = -214; X <= 194; X += 9)
	{
		for (double Z = -152; Z <= 172; Z += 8)
		{
			// Two statements: the order two arguments are evaluated in is the compiler's choice, and Windows would get another city
			const double LotX = X + (Rand() - 0.5) * 3;
			const double LotZ = Z + (Rand() - 0.5) * 3;
			const FVector2D Lot(LotX, LotZ);
			if (!Free(Lot, 4.2) || Filled(Lot))
			{
				continue;
			}
			const double Rot = (Fbm(Lot.X * 0.02 + 3, Lot.Y * 0.02) - 0.5) * 0.5;
			const double W = 6 + Rand() * 2;
			const double D = 5.5 + Rand() * 2;
			const double H = 3.6 + Rand() * 2.4;
			const FSurPlace HP = Place(Lot, Rot + (Rand() < 0.5 ? 0 : UE_HALF_PI));
			const bool bStone = Rand() >= 0.2;
			const FName Body = bStone ? Mat::CutBasalt : Mat::Render;
			const bool bLeftOut = AgainstMonument(Lot, FVector2D(W, D).Size() / 2 + 1.2);
			Builder.Mute(bLeftOut);
			LeftOut += bLeftOut;
			const double Look[] = {Trim(), Trim(), Trim(), Trim()};
			HP.Box(W, H, D, Body, 0, 0, 0);
			const double Top = EarthRoof(HP, W, D, 0, H, 0, false);
			for (const int32 S : {-1, 1})
			{
				Quoins(HP, S * W / 2, D / 2, S, 1, H);
				Quoins(HP, S * W / 2, -D / 2, S, -1, H);
				// Either side of the door
				const double Run = W / 2 - S * W * 0.2 - 0.76;
				HP.Piece(SurPart::Plinth, S * (W / 2 + 0.1 - Run / 2), 0, D / 2, 0, FVector(Run, 1, 1));
			}
			Plinth(HP, W, D, 0, 0, ESide::Rear | ESide::Left | ESide::Right);
			HP.Piece(SurPart::DoorSmall, W * 0.2, 0, D / 2);
			Rand();
			if (H > 4.1)
			{
				BarredWindow(HP, -W * 0.25, H > 5.2 ? 3.1 : H * 0.42, D / 2, 0);
			}
			else
			{
				HP.Piece(SurPart::WindowSmall, -W * 0.25, 1.6, D / 2);
			}
			// The other three sides look onto neighbours: one small high window each at most
			if (Look[0] < 0.6)
			{
				HP.Piece(SurPart::WindowSmall, 0, H - 1.6, -D / 2, Back);
			}
			if (Look[1] < 0.7)
			{
				HP.Piece(SurPart::WindowSmall, Look[1] < 0.35 ? W / 2 : -W / 2, H - 1.6, 0, Look[1] < 0.35 ? ToRight : -ToRight);
			}
			HP.Piece(SurPart::Spout, W * 0.38, H + 0.1, -D / 2, Back);
			// One house in three shades its front with an eave, one in three walls its roof
			const double Kind = Detail();
			const bool bEave = Kind < 0.33;
			if (bEave)
			{
				HP.Row(SurPart::Eave, W + 0.2, 0, H, D / 2);
			}
			else if (Kind < 0.66)
			{
				Parapet(HP, W + 0.2, D + 0.2, Body, 0, H + 0.2, 0);
			}
			if (bStone)
			{
				Cornice(HP, W, D, 0, H, 0, bEave ? ESide::Rear | ESide::Left | ESide::Right : ESide::All);
			}
			if (Look[2] < 0.5)
			{
				HP.Piece(SurPart::Chimney, -W * 0.3, Top - 0.12, -D * 0.28);
			}
			if (Look[3] < 0.3)
			{
				HP.Piece(SurPart::RoofRoller, W * 0.12, Top - 0.02, -D * 0.05, Look[3] * 20);
			}
			Builder.Mute(false);
			Occupied.Add({Lot, 4.6});
		}
	}

	// ================= MARKET STALLS =================
	// Along both sides of the two avenues, which the plan lists first
	int32 Stalls = 0;
	for (int32 I = 0; I < FMath::Min(2, Plan.Roads.Num()); ++I)
	{
		const FSurRoad& Road = Plan.Roads[I];
		const double Length = FVector2D::Distance(Road.From, Road.To);
		const FVector2D Dir = (Road.To - Road.From) / Length;
		const FVector2D Normal(-Dir.Y, Dir.X);
		for (double T = 18; T <= Length - 18; T += 10.5)
		{
			for (const int32 Side : {-1, 1})
			{
				const FVector2D At = Road.From + Dir * T + Normal * Side * (Road.Width / 2 + 3);
				if (!Clear(At, 2) || WallDistance(At) <= 14 || NearRoad(At, 2, &Road))
				{
					continue;
				}
				// Houses turned towards the avenue reach past their lot line into the stall row
				if (Occupied.ContainsByPredicate([&At](const FReserved& O) { return FVector2D::Distance(At, O.At) < O.R + 1; }))
				{
					continue;
				}
				// The counter faces the avenue
				const FVector2D Facing = -Normal * Side;
				const FSurPlace S = Place(At, FMath::Atan2(Facing.X, Facing.Y));
				S.Piece(SurPart::Awning, 0, 2.72, 0, 0, FVector::OneVector, Mat::Awnings[Stalls % 4]);
				for (const FVector2D Post : {FVector2D(-1.72, -1.15), FVector2D(1.72, -1.15), FVector2D(-1.72, 1.15), FVector2D(1.72, 1.15)})
				{
					S.Blocker(0.12, 2.6, 0.12, Post.X, 0, Post.Y);
				}
				S.Piece(SurPart::Counter, 0, 0, -0.4);
				S.Blocker(3.1, 0.86, 1, 0, 0, -0.4);
				S.Piece(SurPart::Sack, 1.25, 0, 0.5, Stalls * 1.3);
				S.Blocker(0.6, 0.6, 0.6, 1.25, 0, 0.5);
				if (Stalls % 2)
				{
					S.Piece(SurPart::Sack, 0.62, 0, 0.45, Stalls * 2.1, FVector(0.85, 0.85, 0.8));
				}
				++Stalls;
			}
		}
	}

	// ================= FOUNTAINS =================
	// After the houses, so a fountain never moves one: two on the crossroads, one on the well square,
	// and one inside each gate, off the road, the wall, the monuments and the houses
	TArray<TPair<FVector2D, FVector2D>> Fountains = {
		{DortYol + FVector2D(9.2, -9.2), DortYol}, {DortYol + FVector2D(-9.2, 9.2), DortYol}, {Well + FVector2D(6, 5.5), Well}};
	for (const int32 EdgeIndex : Plan.GateEdges)
	{
		// The plan is edited by hand in the editor; a gate on an edge that is not there builds nothing
		if (!Plan.OuterWall.IsValidIndex(EdgeIndex))
		{
			continue;
		}
		const FVector2D& From = Plan.OuterWall[EdgeIndex];
		const FVector2D& To = Plan.OuterWall[(EdgeIndex + 1) % Plan.OuterWall.Num()];
		const FVector2D Mid = (From + To) / 2;
		const FVector2D Along = (To - From).GetSafeNormal();
		const FVector2D In = FVector2D(-Along.Y, Along.X) * (InPolygon(Mid + FVector2D(-Along.Y, Along.X) * 6, Plan.OuterWall) ? 1 : -1);
		// On whichever side of the gate has room: a monument or a house may already stand on the other
		for (const int32 Side : {1, -1})
		{
			const FVector2D At = Mid + In * 7 + Along * Side * 11;
			if (InPolygon(At, Plan.OuterWall) && !NearRoad(At, 2) && Clear(At, 2) && !Filled(At))
			{
				Fountains.Add({At, At + In});
				break;
			}
		}
	}
	for (const TPair<FVector2D, FVector2D>& F : Fountains)
	{
		// Three.js turns about the vertical from +Z towards +X, and the front is local +Z
		const FVector2D Facing = F.Value - F.Key;
		Fountain(Place(F.Key, FMath::Atan2(Facing.X, Facing.Y)));
	}
	UE_LOG(LogTemp, Display, TEXT("%s: %d kabalti, %d fountains, %d trees, %d open courtyards, %d roof stairs, %d houses left out beside a monument"), *GetName(),
		Kabaltis, Fountains.Num(), Trees, OpenCourts, Stairs, LeftOut);

	// ================= STREET LAMPS =================
	TArray<FVector2D> Lamps;
	for (const FSurRoad& Road : Plan.Roads)
	{
		const double Length = FVector2D::Distance(Road.From, Road.To);
		const FVector2D Dir = (Road.To - Road.From) / Length;
		const FVector2D Normal(-Dir.Y, Dir.X);
		for (double T = 10; T < Length - 6; T += 22)
		{
			const double Side = int32(T / 22) % 2 ? 1 : -1;
			// On the kerb: buildings stand right at the edge of an avenue. None where another avenue crosses.
			const FVector2D Lamp = Road.From + Dir * T + Normal * Side * (Road.Width / 2 - 0.3);
			if (!NearRoad(Lamp, 0.5, &Road))
			{
				Lamps.Add(Lamp);
			}
		}
	}
	// By the well, and either side of the citadel gate's arch, clear of its towers and of the avenue that ends there
	Lamps.Append({Well + FVector2D(-6, -5), Plan.CitadelGate + FVector2D(-3.2, 3), Plan.CitadelGate + FVector2D(3.2, 3)});
	for (const FVector2D& L : Lamps)
	{
		Ground.Piece(SurPart::LampPost, L.X, 0, L.Y);
		Ground.Blocker(0.18, 3.4, 0.18, L.X, 0, L.Y);
	}

	Builder.Finish();
	Interiors = Builder.Interiors();
	BuiltFrom = Recipe;
	MarkPackageDirty();
}

void ASurCity::PostInitializeComponents()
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
