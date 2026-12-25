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
		const FName Awnings[] = {"Awning0", "Awning1", "Awning2", "Awning3"};
	}

	/** A pyramid's side for the corner radius the web version gives its four-sided cones. */
	constexpr double Diagonal = UE_SQRT_2;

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

	// --- House details (Out is +1 on a wall that faces local +Z, -1 on one that faces -Z) ---

	/** Iron bars over a window W wide and H high whose sill is at LY, on the wall face at LZ. */
	void Grille(const FSurPlace& P, double W, double H, double LX, double LY, double LZ, int32 Out)
	{
		const double Z = LZ + Out * 0.1;
		for (const int32 Bar : {-1, 0, 1})
		{
			P.Box(0.035, H + 0.12, 0.035, Mat::Iron, LX + Bar * W * 0.27, LY - 0.06, Z);
		}
		P.Box(W + 0.12, 0.035, 0.035, Mat::Iron, LX, LY + H * 0.3, Z);
		P.Box(W + 0.12, 0.035, 0.035, Mat::Iron, LX, LY + H * 0.7, Z);
	}

	/** Two iron straps and a knocker on a door W wide that stands on LY, on the wall face at LZ. */
	void DoorIron(const FSurPlace& P, double W, double LX, double LY, double LZ, int32 Out)
	{
		const double Z = LZ + Out * 0.08;
		P.Box(W - 0.1, 0.07, 0.03, Mat::Iron, LX, LY + 0.55, Z);
		P.Box(W - 0.1, 0.07, 0.03, Mat::Iron, LX, LY + 1.65, Z);
		P.Box(0.09, 0.14, 0.05, Mat::Iron, LX + W * 0.22, LY + 1.1, Z);
	}

	/** Timber eave under a roof edge at LY: a board carried on rafter ends, along a wall W long. */
	void Eave(const FSurPlace& P, double W, double LX, double LY, double LZ, int32 Out)
	{
		P.Box(W + 0.5, 0.07, 0.6, Mat::Wood, LX, LY - 0.07, LZ + Out * 0.3);
		const int32 Rafters = FMath::Max(2, FMath::RoundToInt32(W / 1.3));
		for (int32 I = 0; I < Rafters; ++I)
		{
			P.Box(0.12, 0.14, 0.55, Mat::Wood, LX - W / 2 + (I + 0.5) * W / Rafters, LY - 0.21, LZ + Out * 0.275);
		}
	}

	/** Low wall around a flat roof W by D whose top is at LY: people sleep up here in summer. */
	void Parapet(const FSurPlace& P, double W, double D, FName Material, double LX, double LY, double LZ)
	{
		for (const int32 S : {-1, 1})
		{
			P.Box(W, 0.55, 0.22, Material, LX, LY, LZ + S * (D / 2 - 0.11));
			P.Box(0.22, 0.55, D - 0.44, Material, LX + S * (W / 2 - 0.11), LY, LZ);
		}
	}

	/**
	 * Kabalti: a room built over a passage Gap wide between two houses, on side walls and a pointed
	 * arch at each end. Local X runs across the passage and LZ is the middle of the room.
	 */
	void Kabalti(const FSurPlace& P, double Gap, double LZ)
	{
		constexpr double Clear = 3.0, Depth = 3.6, Room = 2.5;
		for (const int32 S : {-1, 1})
		{
			// Two centimetres into the passage, so the wall never shares a face with the house behind it
			P.Box(0.3, Clear, Depth, Mat::Basalt, S * (Gap / 2 + 0.13), 0, LZ);
			// Between the side walls, not through them: the arch's pale stone would flicker against their ends
			P.Arches(Gap - 0.04, Clear, 0.4, Gap - 0.5, 2.6, 1, Mat::Limestone, 0, 0, LZ + S * (Depth / 2 - 0.2));
			// Beam ends show under the room, as the timber floor they carry would
			P.Box(Gap + 0.3, 0.16, 0.16, Mat::Wood, 0, Clear - 0.16, LZ + S * 0.9);
		}
		P.Box(Gap + 0.56, Room, Depth, Mat::Basalt, 0, Clear, LZ);
		P.Box(Gap + 0.64, 0.25, Depth + 0.08, Mat::Limestone, 0, Clear + Room - 0.6, LZ);
		P.Box(Gap + 0.76, 0.3, Depth + 0.2, Mat::Roof, 0, Clear + Room, LZ);
		for (const int32 S : {-1, 1})
		{
			const double Face = LZ + S * (Depth / 2 + 0.02);
			P.Box(0.7, 0.9, 0.12, Mat::Window, 0, Clear + 0.8, Face);
			Grille(P, 0.7, 0.9, 0, Clear + 0.8, Face, S);
		}
	}

	/** Street fountain: a basalt slab with an arched niche, a spout and a trough to drink from. */
	void Fountain(const FSurPlace& P)
	{
		P.Box(2.6, 3.0, 0.5, Mat::Basalt, 0, 0, 0);
		P.Box(1.3, 2.0, 0.1, Mat::DarkBasalt, 0, 0, 0.27);
		P.Arches(2.2, 2.6, 0.25, 1.3, 2.0, 1, Mat::Limestone, 0, 0, 0.36);
		P.Box(2.9, 0.22, 0.85, Mat::Limestone, 0, 3.0, 0.08);
		P.Box(0.3, 0.3, 0.05, Mat::Limestone, 0, 0.9, 0.34);
		P.Box(0.07, 0.07, 0.3, Mat::Copper, 0, 1.0, 0.5);
		// The trough is a rim around the water, not a block with water inside it, or the water would not show
		P.Box(2.2, 0.4, 0.9, Mat::Basalt, 0, 0, 0.85);
		P.Box(2.2, 0.2, 0.12, Mat::Basalt, 0, 0.4, 1.24);
		for (const int32 S : {-1, 1})
		{
			P.Box(0.12, 0.2, 0.78, Mat::Basalt, S * 1.04, 0.4, 0.79);
		}
		P.Box(1.96, 0.04, 0.78, Mat::Water, 0, 0.5, 0.79);
		P.Box(2.6, 0.12, 0.6, Mat::Limestone, 0, 0, 1.6);
	}

	// --- Building parts (local +Z is the front) ---

	/** Artuqid square stone minaret (Ulu Cami, Hz. Suleyman, Nebi). */
	void SquareMinaret(const FSurPlace& P, double LX, double LZ, double W, double H, FName Body = Mat::Basalt)
	{
		P.Box(W, H, W, Body, LX, 0, LZ);
		for (const double F : {0.3, 0.55, 0.78})
		{
			P.Box(W + 0.3, 0.5, W + 0.3, Mat::Limestone, LX, H * F, LZ);
		}
		// Balcony and the open kiosk on top
		P.Box(W + 1.2, 0.5, W + 1.2, Mat::Limestone, LX, H, LZ);
		P.Box(W * 0.75, 3.2, W * 0.75, Body, LX, H + 0.5, LZ);
		for (const FVector2D S : {FVector2D(1, 0), FVector2D(-1, 0), FVector2D(0, 1), FVector2D(0, -1)})
		{
			P.Arches(W * 0.75 + 0.02, 2.6, 0.3, W * 0.35, 2.1, 1, Mat::Limestone, LX + S.X * W * 0.375, H + 0.5, LZ + S.Y * W * 0.375, S.X != 0 ? UE_HALF_PI : 0);
		}
		P.Pyramid(W * 0.62 * Diagonal, 2.8, Mat::DarkBasalt, LX, H + 3.7, LZ);
	}

	/** Ottoman round minaret with a balcony and a lead-clad spire. */
	void RoundMinaret(const FSurPlace& P, double LX, double LZ, double R, double H, FName Body = Mat::Ablak)
	{
		P.Box(R * 2.6, 4, R * 2.6, Mat::Basalt, LX, 0, LZ);
		P.Cyl(R * 1.28, 1.6, Mat::Basalt, LX, 4, LZ);
		P.Cyl(R * 1.02, H - 6, Body, LX, 5.6, LZ);
		P.Cyl(R * 1.35, 0.8, Mat::Limestone, LX, 5.2 + (H - 6) * 0.82, LZ);
		P.Cone(R * 1.12, R * 4.2, Mat::Lead, LX, H - 0.4, LZ);
		P.Cyl(0.06, 1.4, Mat::Gold, LX, H - 0.5 + R * 4.2, LZ);
	}

	/** Lead-covered dome on a drum. */
	void Dome(const FSurPlace& P, double LX, double LY, double LZ, double R, double DrumH = 1.6)
	{
		P.Cyl(R * 1.05, DrumH, Mat::Basalt, LX, LY, LZ);
		P.Dome(R, Mat::Lead, LX, LY + DrumH, LZ);
		P.Cyl(0.07, R * 0.35, Mat::Gold, LX, LY + DrumH + R, LZ);
	}

	/** Ottoman domed mosque (Behram Pasa, Fatih Pasa, Melek Ahmet Pasa, Iskender Pasa). */
	void OttomanMosque(const FSurPlace& P, double W, double H, double DomeR, double MinaretH, FName Body = Mat::Ablak)
	{
		P.Box(W, H, W, Body, 0, 0, 0);
		P.Box(W + 0.4, 0.5, W + 0.4, Mat::Limestone, 0, H, 0);
		Dome(P, 0, H + 0.5, 0, DomeR, 2.2);
		for (const FVector2D S : {FVector2D(1, 1), FVector2D(-1, 1), FVector2D(1, -1), FVector2D(-1, -1)})
		{
			const double X = S.X * (W / 2 - 0.6), Z = S.Y * (W / 2 - 0.6);
			P.Cyl(0.6, 2.4, Mat::Basalt, X, H + 0.2, Z);
			P.Cone(0.6, 1, Mat::Lead, X, H + 2.6, Z);
		}
		for (const int32 Side : {-1, 1})
		{
			P.Arches(W * 0.9, 3, 0.2, 1.1, 2.6, 5, Mat::Limestone, 0, H * 0.45, Side * (W / 2 + 0.05));
		}
		// Five-arched porch with small domes, facing local +Z
		constexpr double Porch = 6;
		P.Arches(W, 6.5, 0.9, W / 7, 5.2, 5, Mat::Limestone, 0, 0, W / 2 + Porch);
		P.Box(W, 0.6, Porch + 0.9, Mat::Basalt, 0, 6.5, W / 2 + Porch / 2);
		for (int32 I = 0; I < 5; ++I)
		{
			Dome(P, -W / 2 + W / 5 * (I + 0.5), 7.1, W / 2 + Porch / 2, FMath::Min(W / 11, 2.4), 0.5);
		}
		P.Box(2.6, 4.2, 0.4, Mat::Wood, 0, 0, W / 2 + 0.25);
		RoundMinaret(P, W / 2 + 2.6, -W / 2 + 2.2, 1.4, MinaretH);
	}

	/** A carpet on the floor with a dark border around it. */
	void Carpet(const FSurPlace& P, double W, double D, double LX, double LZ)
	{
		P.Box(W, 0.04, D, Mat::DarkBasalt, LX, 0.02, LZ);
		P.Box(W - 0.3, 0.05, D - 0.3, Mat::Kilim, LX, 0.03, LZ);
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
		P.Box(W, HallH, Wall, Mat::Basalt, 0, 0, HallSouth - Wall / 2);
		for (const int32 S : {-1, 1})
		{
			P.Box(Wall, HallH, HallSouth - HallNorth, Mat::Basalt, S * (W / 2 - Wall / 2), 0, (HallNorth + HallSouth) / 2);
			// Each wing keeps its own roof, so the central hall stays open up to its beams
			const double Wing = (W + 0.6 - Nave) / 2;
			P.Gable(17.2, 5.4, Wing, Mat::DarkBasalt, S * (Nave / 2 + Wing / 2), HallH, HallMid, UE_HALF_PI);
		}
		// Prayer hall facade: ablak arcade with the raised central hall in the middle
		P.Arches(W, 12, 1, 3.6, 8.2, Bays, Mat::Ablak, 0, 0, 13.6);
		P.Arches(Nave, NaveH, 2.5, 3.6, 7.0, 1, Mat::Ablak, 0, 0, 13.4);
		P.Arches(10, 14, 0.6, 6, 11, 1, Mat::Limestone, 0, 0, 12);
		// The central hall stands above the wings and carries its own roof across theirs
		P.Gable(Nave + 0.8, 4.6, 19.6, Mat::DarkBasalt, 0, NaveH, 21.4);
		P.Box(Nave, NaveH - HallH, Wall, Mat::Basalt, 0, HallH, HallSouth - Wall / 2);
		for (const int32 S : {-1, 1})
		{
			const double Inner = HallSouth - Wall - HallNorth - Wall;
			P.Arches(Inner, NaveH, Wall, 3.4, 8.5, 3, Mat::Basalt, S * (Nave / 2 - Wall / 2), 0, HallNorth + Wall + Inner / 2, UE_HALF_PI);
			// Three aisles in each wing: two rows of piers and arches that run along the qibla wall
			const double Aisles = W / 2 - Wall - Nave / 2;
			for (const double Z : {19.4, 24.6})
			{
				P.Arches(Aisles, HallH, 0.9, 4.0, 7.5, 4, Mat::Basalt, S * (Nave / 2 + Aisles / 2), 0, Z);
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
		for (const double Z : {18.0, 22.0, 26.0})
		{
			HangingLamp(P, 0, Z, 7.0, 15.6, Z == 22.0 ? 0.0 : 13.0);
		}
		// Mihrab in the qibla wall, and the minbar to its right as one faces it
		const double Qibla = HallSouth - Wall;
		P.Arches(3.6, 6.4, 0.5, 2.0, 4.6, 1, Mat::Limestone, 0, 0, Qibla - 0.25);
		P.Box(2.0, 4.6, 0.1, Mat::Ablak, 0, 0, Qibla - 0.05);
		P.Box(4.2, 0.4, 0.6, Mat::Limestone, 0, 6.4, Qibla - 0.3);
		constexpr int32 Steps = 7;
		constexpr double Rise = 0.4, Run = 0.5, MinbarX = -4.4;
		for (int32 I = 0; I < Steps; ++I)
		{
			P.Box(1.1, Rise * (I + 1), Run, Mat::Wood, MinbarX, 0, Qibla - 1.4 - Run * (Steps - 1 - I));
		}
		for (const FVector2D Post : {FVector2D(-0.5, -0.5), FVector2D(0.5, -0.5), FVector2D(-0.5, 0.5), FVector2D(0.5, 0.5)})
		{
			P.Box(0.12, 2.3, 0.12, Mat::Wood, MinbarX + Post.X, Rise * Steps, Qibla - 0.75 + Post.Y * 0.9);
		}
		P.Box(1.1, Rise * Steps, 1.0, Mat::Wood, MinbarX, 0, Qibla - 0.75);
		P.Pyramid(1.4, 1.1, Mat::Wood, MinbarX, Rise * Steps + 2.3, Qibla - 0.75);
		// The court side of the hall, behind the arcade: a doorway in each bay of the wings
		for (const int32 S : {-1, 1})
		{
			const double Gap = W / Bays * 1.5 - Nave / 2;
			P.Box(Gap, HallH, Wall, Mat::Basalt, S * (Nave / 2 + Gap / 2), 0, HallNorth + Wall / 2);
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
				P.Box(Side, HallH, Wall, Mat::Basalt, X + S * (DoorW / 2 + Side / 2), 0, HallNorth + Wall / 2);
			}
			P.Box(DoorW, HallH - DoorH, Wall, Mat::Basalt, X, DoorH, HallNorth + Wall / 2);
			P.Box(DoorW + 0.5, 0.3, 0.3, Mat::Limestone, X, DoorH, 13.95);
			P.Box(1.7, 2.1, 0.12, Mat::Limestone, X, 4.9, 13.98);
			P.Box(1.3, 1.7, 0.12, Mat::Window, X, 5.1, 13.94);
		}
		for (const int32 S : {-1, 1})
		{
			const double Wing = (W - Nave) / 2;
			for (const double Y : {9.1, 11.2})
			{
				P.Box(Wing, 0.45, 0.14, Mat::Limestone, S * (Nave / 2 + Wing / 2), Y, 13.06);
			}
		}
		for (const int32 S : {-1, 1})
		{
			const double X = S * (W / 2 - 1);
			P.Arches(34, 6.5, 1.4, 3.2, 5.2, 7, Mat::Ablak, X, 0, -6, UE_HALF_PI);
			P.Arches(34, 6, 1.4, 2.6, 4.4, 9, Mat::Ablak, X, 6.5, -6, UE_HALF_PI);
			P.Box(5, 12.5, 34, Mat::Basalt, X + S * 3.2, 0, -6);
			P.Box(1.4, 0.6, 34, Mat::Limestone, X, 12.5, -6);
			P.Box(0.6, 6.5, 34, Mat::Basalt, X - S * 0.2, 0, -6);
			// The columns of the court fronts: one before each pier on both storeys, with a capital
			const double Front = X - S * 1.05;
			const struct { int32 Count; double Base, Shaft, R; } Storeys[] = {{7, 0, 4.9, 0.3}, {9, 6.5, 4.3, 0.24}};
			for (const auto& Storey : Storeys)
			{
				for (int32 I = 0; I <= Storey.Count; ++I)
				{
					const double Z = -6 - 17 + 34.0 * I / Storey.Count;
					P.Cyl(Storey.R, Storey.Shaft, Mat::Limestone, Front, Storey.Base, Z);
					P.Box(Storey.R * 3, 0.4, Storey.R * 3, Mat::Limestone, Front, Storey.Base + Storey.Shaft, Z);
				}
			}
			P.Box(0.7, 0.35, 34.6, Mat::Limestone, Front, 5.75, -6);
		}
		// North wall and main gate
		P.Arches(W, 9, 1.6, 5, 7.4, 1, Mat::Basalt, 0, 0, -24);
		P.Box(8, 3, 2, Mat::Limestone, 0, 8.5, -24);
		// The minaret stands against the hall's south wall
		SquareMinaret(P, W / 2 - 9, 30 + 2.5, 5, 30);
		for (const int32 S : {-1, 1})
		{
			const double X = S * 12;
			P.Cyl(3, 1, Mat::Limestone, X, 0, -6);
			for (int32 I = 0; I < 8; ++I)
			{
				const double A = I * UE_TWO_PI / 8;
				P.Cyl(0.18, 3.6, Mat::Limestone, X + FMath::Cos(A) * 3.2, 0, -6 + FMath::Sin(A) * 3.2);
			}
			P.Cone(4.4, 2.6, Mat::DarkBasalt, X, 3.6, -6);
		}
		P.Box(W - 10, 0.08, 34, Mat::Limestone, 0, 0.06, -6);
	}

	/**
	 * A round stone basin with water in it. The rim is a ring of blocks: the kit's cylinder is capped,
	 * so water set inside one would be shut in under its lid.
	 */
	void Basin(const FSurPlace& P, double R, double RimH, double WaterY, double LX, double LZ)
	{
		constexpr int32 Blocks = 12;
		constexpr double Thick = 0.4;
		const double Mid = R - Thick / 2;
		for (int32 I = 0; I < Blocks; ++I)
		{
			const double Angle = I * UE_TWO_PI / Blocks;
			P.Box(2 * Mid * FMath::Tan(UE_PI / Blocks) + 0.12, RimH, Thick, Mat::Basalt, LX + FMath::Sin(Angle) * Mid, 0, LZ + FMath::Cos(Angle) * Mid, Angle);
		}
		P.Cyl(R - Thick + 0.1, 0.05, Mat::Water, LX, WaterY, LZ);
	}

	/** Two-storey caravanserai with an arcaded court you can walk into (Hasan Pasa, Deliller). */
	void Han(const FSurPlace& P, double W, double D)
	{
		constexpr double T = 3, H = 11;
		P.Box(W, H, T, Mat::Ablak, 0, 0, -D / 2 + T / 2);
		for (const int32 S : {-1, 1})
		{
			P.Box(T, H, D, Mat::Ablak, S * (W / 2 - T / 2), 0, 0);
		}
		P.Arches(W, H, T, 4.4, 6.5, 1, Mat::Ablak, 0, 0, D / 2 - T / 2);
		P.Box(W + 0.4, 0.6, T + 0.4, Mat::Limestone, 0, H, -D / 2 + T / 2);
		P.Box(W + 0.4, 0.6, T + 0.4, Mat::Limestone, 0, H, D / 2 - T / 2);
		P.Box(T + 0.4, 0.6, D, Mat::Limestone, -W / 2 + T / 2, H, 0);
		P.Box(T + 0.4, 0.6, D, Mat::Limestone, W / 2 - T / 2, H, 0);
		const double IW = W - 2 * T - 6, ID = D - 2 * T - 6;
		const struct { double X, Z, Ry, Length; } Sides[] = {{0, -ID / 2, 0, IW}, {0, ID / 2, 0, IW}, {-IW / 2, 0, UE_HALF_PI, ID}, {IW / 2, 0, UE_HALF_PI, ID}};
		for (const auto& S : Sides)
		{
			const int32 Bays = FMath::Max(3, FMath::RoundToInt32(S.Length / 4));
			P.Arches(S.Length + 0.8, 5.2, 0.9, S.Length / Bays * 0.62, 4.2, Bays, Mat::Ablak, S.X, 0, S.Z, S.Ry);
			P.Arches(S.Length + 0.8, 4.6, 0.9, S.Length / Bays * 0.55, 3.6, Bays, Mat::Ablak, S.X, 5.2, S.Z, S.Ry);
		}
		P.Box(IW - 1, 0.08, ID - 1, Mat::Limestone, 0, 0.06, 0);
		Basin(P, 2.6, 0.7, 0.5, 0, 0);
	}

	/** Domed medrese with a great iwan (Mesudiye, Zinciriye). */
	void Medrese(const FSurPlace& P, double W, double D)
	{
		constexpr double H = 8;
		P.Box(W, H, 3, Mat::Basalt, 0, 0, -D / 2 + 1.5);
		for (const int32 S : {-1, 1})
		{
			// Up to the striped front wall, not through it: two stones in one place flicker
			P.Box(3, H, D - 3, Mat::Basalt, S * (W / 2 - 1.5), 0, -1.5);
		}
		P.Arches(W, H, 3, 3.6, 5.6, 1, Mat::Ablak, 0, 0, D / 2 - 1.5);
		P.Arches(W * 0.45, H + 3, 1.2, W * 0.28, H + 0.5, 1, Mat::Ablak, 0, 0, -D / 2 + 3.6);
		Dome(P, W * 0.32, H, -D / 2 + 6, 3.4, 1.2);
		for (const int32 S : {-1, 1})
		{
			P.Arches(D - 8, 5, 0.8, 2.4, 3.8, FMath::RoundToInt32((D - 8) / 3.4), Mat::Ablak, S * (W / 2 - 4.2), 0, 0, UE_HALF_PI);
		}
		P.Box(W - 7, 0.08, D - 7, Mat::Limestone, 0, 0.06, 0);
	}

	/** Basalt basilica: pitched roof, apses to the east, bell tower. */
	void Church(const FSurPlace& P, double W, double D, double H, double Tower, int32 Apses, bool bCourt = true)
	{
		P.Box(W, H, D, Mat::Basalt, 0, 0, 0);
		P.Gable(W + 1, W * 0.32, D + 0.8, Mat::DarkBasalt, 0, H, 0);
		for (int32 I = 0; I < Apses; ++I)
		{
			const double X = Apses == 1 ? 0 : -W / 2 + W / Apses * (I + 0.5);
			const double R = Apses == 1 ? W * 0.3 : W / Apses * 0.42;
			P.Cyl(R, H * 0.8, Mat::Basalt, X, 0, -D / 2);
			P.Dome(R, Mat::DarkBasalt, X, H * 0.8, -D / 2);
		}
		P.Arches(5, 6.4, 0.5, 2.6, 5, 1, Mat::Limestone, 0, 0, D / 2 + 0.2);
		for (const int32 Side : {-1, 1})
		{
			P.Arches(D * 0.8, 3.2, 0.2, 1, 2.6, FMath::RoundToInt32(D / 5), Mat::Limestone, Side * (W / 2 + 0.05), H * 0.45, 0, UE_HALF_PI);
		}
		for (const int32 Side : {-1, 1})
		{
			if (!bCourt)
			{
				break;
			}
			// Courtyard wall: a 10 m gap in front of the door, closed at the corners
			P.Box(W / 2 + 2.5, 3, 1, Mat::Basalt, Side * (W / 4 + 6.25), 0, D / 2 + 9);
			P.Box(1, 3, 14, Mat::Basalt, Side * (W / 2 + 7), 0, D / 2 + 2);
		}
		if (Tower <= 0)
		{
			return;
		}
		const double TX = W / 2 + 2.6, TZ = D / 2 - 2.6;
		P.Box(4.6, Tower, 4.6, Mat::Basalt, TX, 0, TZ);
		for (const FVector2D S : {FVector2D(1, 0), FVector2D(-1, 0), FVector2D(0, 1), FVector2D(0, -1)})
		{
			P.Arches(4.62, 3.4, 0.4, 1.8, 2.8, 1, Mat::Limestone, TX + S.X * 2.3, Tower - 3.6, TZ + S.Y * 2.3, S.X != 0 ? UE_HALF_PI : 0);
		}
		P.Pyramid(3.4 * Diagonal, 3.2, Mat::DarkBasalt, TX, Tower, TZ);
		P.Box(0.18, 1.6, 0.18, Mat::Iron, TX, Tower + 3.2, TZ);
		P.Box(0.9, 0.16, 0.18, Mat::Iron, TX, Tower + 4.22, TZ);
	}

	/** The Four-Legged Minaret on its basalt columns, with the mosque beside it. */
	void DortAyakli(const FSurPlace& P)
	{
		P.Box(14, 8, 12, Mat::Basalt, -9, 0, 0);
		P.Box(14.4, 0.5, 12.4, Mat::Limestone, -9, 8, 0);
		P.Arches(14, 6, 0.5, 2.2, 4.4, 4, Mat::Ablak, -9, 0, 6.2);
		for (const FVector2D S : {FVector2D(1, 1), FVector2D(-1, 1), FVector2D(1, -1), FVector2D(-1, -1)})
		{
			P.Cyl(0.42, 2.6, Mat::DarkBasalt, S.X * 1.4, 0, S.Y * 1.4);
			P.Box(1.1, 0.4, 1.1, Mat::Limestone, S.X * 1.4, 2.6, S.Y * 1.4);
		}
		P.Box(4, 0.6, 4, Mat::Basalt, 0, 3, 0);
		P.Box(3.6, 15, 3.6, Mat::Basalt, 0, 3.6, 0);
		for (const double F : {8.0, 13.0})
		{
			P.Box(3.9, 0.4, 3.9, Mat::Limestone, 0, F, 0);
		}
		P.Box(4.6, 0.5, 4.6, Mat::Limestone, 0, 18.6, 0);
		P.Box(2.8, 2.6, 2.8, Mat::Basalt, 0, 19.1, 0);
		P.Pyramid(2.3 * Diagonal, 2.6, Mat::DarkBasalt, 0, 21.7, 0);
	}

	/** Traditional house you can visit (the museum houses). */
	void Konak(const FSurPlace& P, double W, double D, double H)
	{
		P.Box(W, H, 5, Mat::Basalt, 0, 0, -D / 2 + 2.5);
		P.Box(4.5, H * 0.8, D - 5, Mat::Basalt, -W / 2 + 2.25, 0, 2.5);
		P.Box(W, 3.6, 0.8, Mat::Basalt, 0, 0, D / 2 - 0.4);
		P.Arches(W * 0.45, H - 0.5, 0.6, W * 0.26, H - 2.2, 1, Mat::Ablak, W * 0.05, 0, -D / 2 + 5.3);
		P.Box(W * 0.5, 2.2, 1.4, Mat::LightWood, W * 0.2, H * 0.55, -D / 2 + 5.6);
		P.Box(W - 6, 0.08, D - 7, Mat::Limestone, 1.5, 0.06, 2);
		Basin(P, 1.3, 0.6, 0.4, 2, 3);
	}

	/** Two-storey arcaded Ottoman courthouse. */
	void Adliye(const FSurPlace& P, double W, double D)
	{
		P.Box(W, 11, D, Mat::Basalt, 0, 0, 0);
		P.Arches(W, 5.5, 1, 2.6, 4.4, FMath::RoundToInt32(W / 3.6), Mat::Ablak, 0, 0, D / 2 + 0.45);
		P.Arches(W, 5.5, 1, 2.2, 3.8, FMath::RoundToInt32(W / 3.6), Mat::Ablak, 0, 5.5, D / 2 + 0.45);
		P.Gable(D + 2.4, 4, W + 1.2, Mat::Tile, 0, 11, 0, UE_HALF_PI);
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
		S.Box(26, 1.2, 17, Mat::DarkBasalt, 0, 0, 0);
		// The mound falls away under the platform's corners and the tower, so both stand on masonry that goes down to the ground
		S.Box(26, Plan.MoundHeight, 17, Mat::DarkBasalt, 0, -Plan.MoundHeight, 0);
		S.Box(5, Plan.MoundHeight, 5, Mat::Ablak, 14.5, -Plan.MoundHeight, -2);
		S.Box(22, 10, 11, Mat::Ablak, 0, 1.2, -1);
		S.Arches(22, 12, 1.4, 6.5, 9.5, 1, Mat::Limestone, 0, 1.2, 5.2);
		S.Box(15, 4.5, 8, Mat::Basalt, 0, 11.2, -2);
		S.Box(22.6, 0.5, 11.6, Mat::Gold, 0, 11.2, -1);
		for (const double X : {-8.0, -4.8, 4.8, 8.0})
		{
			S.Cyl(0.5, 9, Mat::Limestone, X, 1.2, 7.2);
			S.Box(1.4, 0.6, 1.4, Mat::Limestone, X, 10.2, 7.2);
		}
		S.Box(5, 22, 5, Mat::Ablak, 14.5, 0, -2);
		S.Pyramid(3.8 * Diagonal, 4.5, Mat::DarkBasalt, 14.5, 22, -2);
		for (const double X : {-6.0, 6.0})
		{
			S.Cyl(0.5, 1.8, Mat::Gold, X, 0, 11);
		}
	}

	// Hz. Suleyman Mosque: long prayer hall, court, tall square minaret, tomb
	{
		const FVector2D At = Spot(TEXT("suleymanCamii"));
		const FSurPlace S = Place(At);
		S.Box(34, 10, 11, Mat::Basalt, 0, 0, 10);
		S.Box(34.4, 0.5, 11.4, Mat::Limestone, 0, 10, 10);
		S.Arches(34, 9, 0.8, 3, 6.4, 7, Mat::Ablak, 0, 0, 4.2);
		// The court is walled on three sides and closed by the hall on the fourth, so its way in is a door in the back wall
		S.Arches(34, 5, 1.2, 2.4, 3.6, 1, Mat::Basalt, 0, 0, -12);
		S.Box(1.2, 5, 20, Mat::Basalt, -17, 0, -2);
		S.Box(1.2, 5, 20, Mat::Basalt, 17, 0, -2);
		SquareMinaret(S, -15, -9, 5.2, 34);
		S.Box(7, 4.5, 7, Mat::Basalt, 12, 0, -6);
		Dome(S, 12, 4.5, -6, 3.2, 0.3);
		S.Box(30, 0.08, 18, Mat::Limestone, 0, 0.06, -2);
		Reserve(At, 24);
	}

	const FVector2D Aziz = Spot(TEXT("aziz"));
	// No courtyard wall: the avenue from Dag Kapi runs past its door
	Church(Place(Aziz, -UE_HALF_PI), 13, 20, 10, 0, 1, false);
	Dome(Place(Aziz), 0, 10, 0, 4, 1.5);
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
	Han(Place(Spot(TEXT("hasanPasa")), UE_HALF_PI), 40, 36);
	Reserve(Spot(TEXT("hasanPasa")), 28);
	DortAyakli(Place(Spot(TEXT("dortAyakli"))));
	Reserve(Spot(TEXT("dortAyakli")) + FVector2D(-4, 0), 16);

	// Churches, apses to the east
	Church(Place(Spot(TEXT("surpGiragos")), -UE_HALF_PI), 24, 38, 13, 22, 5);
	Reserve(Spot(TEXT("surpGiragos")), 30);
	Church(Place(Spot(TEXT("meryemAna")), -UE_HALF_PI), 15, 24, 10, 16, 3);
	Reserve(Spot(TEXT("meryemAna")), 22);

	// Ottoman mosques, porches to the north
	const struct { const TCHAR* Name; double W, H, DomeR, MinaretH, Clear; FName Body; } Mosques[] = {
		{TEXT("behramPasa"), 18, 10, 8, 32, 22, Mat::Ablak},
		{TEXT("fatihPasa"), 16, 9, 7, 28, 20, Mat::Ablak},
		{TEXT("melekAhmet"), 14, 9, 6, 26, 18, Mat::Ablak},
		{TEXT("iskenderPasa"), 14, 9, 6, 26, 18, Mat::Basalt},
	};
	for (const auto& M : Mosques)
	{
		OttomanMosque(Place(Spot(M.Name), UE_PI), M.W, M.H, M.DomeR, M.MinaretH, M.Body);
		Reserve(Spot(M.Name), M.Clear);
	}

	// Nebi Mosque at Dag Kapi, with its ablak square minaret
	{
		const FVector2D At = Spot(TEXT("nebiCamii"));
		const FSurPlace S = Place(At, UE_HALF_PI);
		S.Box(14, 8, 12, Mat::Basalt, 0, 0, 0);
		S.Box(14.4, 0.5, 12.4, Mat::Limestone, 0, 8, 0);
		S.Arches(14, 6, 0.5, 2.2, 4.4, 4, Mat::Ablak, 0, 0, 6.2);
		SquareMinaret(S, -9, -4, 4.2, 24, Mat::Ablak);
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
		D.Box(10, 5.5, 0.8, Mat::Basalt, 0, 0, -3.6);
		for (const int32 S : {-1, 1})
		{
			D.Box(0.8, 5.5, 7.2, Mat::Basalt, S * 4.6, 0, 0);
		}
		D.Box(10.4, 0.5, 8, Mat::DarkBasalt, 0, 5.5, 0.2);
		D.Box(10.4, 0.25, 2.6, Mat::Wood, 0, 4.3, 4.9);
		// Forge, glowing coals and chimney
		D.Box(2.4, 1.6, 1.8, Mat::DarkBasalt, -2.4, 0, -2.4);
		D.Box(1.6, 0.25, 1.2, Mat::Ember, -2.4, 1.4, -2.3);
		D.Box(1.1, 6, 1.1, Mat::DarkBasalt, -2.4, 1.6, -2.9);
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
				Shop.Box(10, 5, 0.8, Mat::Basalt, 0, 0, -3.6);
				for (const int32 E : {-1, 1})
				{
					Shop.Box(0.8, 5, 7.2, Mat::Basalt, E * 4.6, 0, 0);
				}
				Shop.Box(10.4, 0.5, 8, Mat::Roof, 0, 5, 0.2);
				for (int32 K = 0; K < 6; ++K)
				{
					Shop.Ball(0.44, 0.35, 0.44, Mat::Copper, -3 + K * 1.2, 1 + (K % 2) * 0.9, -3);
				}
				Shop.Box(3, 0.9, 1, Mat::Wood, 0, 0, 1);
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
	int32 Kabaltis = 0;
	int32 Trees = 0;
	int32 OpenCourts = 0;
	int32 Stairs = 0;

	auto House = [&](const FVector2D& At, double W, double D, double Rot)
	{
		const double H = 5 + Rand() * 4;
		const FSurPlace HP = Place(At, Rot);
		const FName Body = Rand() < 0.2 ? Mat::Plaster : Mat::Basalt;
		// The web version draws its window glow variant here; drawing it keeps the sequence in step
		Rand();
		// Back wing (two storeys), side wing, street wall
		HP.Box(W, H, 4.4, Body, 0, 0, -D / 2 + 2.2);
		const int32 Side = Rand() < 0.5 ? -1 : 1;
		const double H2 = H * (0.6 + Rand() * 0.3);
		HP.Box(3.6, H2, D - 5.2, Body, Side * (W / 2 - 1.8), 0, 0.4);
		// Every house draws the same six numbers, whether it uses them or not, so one house's luck never shifts the next one's
		const double Luck[] = {Life(), Life(), Life(), Life(), Life(), Life()};
		// Three courtyards in ten stand open to the lane
		const bool bOpen = Luck[0] < 0.3;
		constexpr double Rise = 0.3;
		// An outside stair needs a side wing low enough to reach within its own length; mostly where someone can get in to climb it
		const bool bStair = H2 + 0.35 <= D - 5.5 && Luck[1] < (bOpen ? 0.8 : 0.25);
		if (bStair)
		{
			// The roof it leads to has to carry whoever climbs it, and so has the higher one a jump away
			HP.Deck(3.8, 0.35, D - 5, Mat::Roof, Side * (W / 2 - 1.8), H2, 0.4);
			HP.Deck(W + 0.2, 0.35, 4.6, Mat::Roof, 0, H, -D / 2 + 2.2);
			// Along the court face of the side wing, rising towards the back. Every step stands on the ground, so each can be walked up.
			for (int32 I = 0; I * Rise < H2 + 0.35; ++I)
			{
				HP.Box(0.9, FMath::Min((I + 1) * Rise, H2 + 0.35), Rise, Mat::Limestone, Side * (W / 2 - 4.05), 0, D / 2 - 2.35 - I * Rise);
			}
			++Stairs;
		}
		else
		{
			HP.Box(3.8, 0.35, D - 5, Mat::Roof, Side * (W / 2 - 1.8), H2, 0.4);
			HP.Box(W + 0.2, 0.35, 4.6, Mat::Roof, 0, H, -D / 2 + 2.2);
		}
		const bool bStreetTall = Rand() < 0.35;
		const double StreetH = bStreetTall ? H * 0.9 : 3.6;
		const double Door = -Side * W * 0.2;
		if (bOpen)
		{
			// The street wall in three pieces around a doorway, in place of one block
			const double Jamb = 0.75;
			HP.Box(W / 2 + Door - Jamb, StreetH, 0.7, Body, (-W / 2 + Door - Jamb) / 2, 0, D / 2 - 0.35);
			HP.Box(W / 2 - Door - Jamb, StreetH, 0.7, Body, (W / 2 + Door + Jamb) / 2, 0, D / 2 - 0.35);
			HP.Box(2 * Jamb, StreetH - 2.7, 0.7, Body, Door, 2.7, D / 2 - 0.35);
			++OpenCourts;
		}
		else
		{
			HP.Box(W, StreetH, 0.7, Body, 0, 0, D / 2 - 0.35);
		}
		// The house turns blank walls to the lane: a pale course under each roof, a coping on the street
		// wall and two small high windows at the back keep them from reading as bare boxes
		if (Body == Mat::Basalt)
		{
			HP.Box(W + 0.08, 0.3, 4.48, Mat::Limestone, 0, H - 0.8, -D / 2 + 2.2);
			HP.Box(3.68, 0.3, D - 5.12, Mat::Limestone, Side * (W / 2 - 1.8), H2 - 0.8, 0.4);
		}
		HP.Box(W + 0.1, 0.2, 0.9, Mat::Limestone, 0, StreetH, D / 2 - 0.35);
		for (const int32 S : {-1, 1})
		{
			HP.Box(0.7, 0.9, 0.12, Mat::Window, S * W * 0.25, H * 0.66, -D / 2 - 0.02);
			Grille(HP, 0.7, 0.9, S * W * 0.25, H * 0.66, -D / 2 - 0.02, -1);
		}
		Eave(HP, W, 0, H, -D / 2, -1);
		if (Detail() < 0.5)
		{
			Parapet(HP, W + 0.2, 4.6, Body, 0, H + 0.35, -D / 2 + 2.2);
		}
		// Arched wooden street door
		HP.Arches(2, 3, 0.3, 1.5, 2.7, 1, Mat::Limestone, Door, 0, D / 2 + 0.05);
		if (bOpen)
		{
			// The leaf stands swung right back against the inside of the wall, on the side wing's side
			HP.Box(1.5, 2.4, 0.12, Mat::Wood, Door + Side * 1.55, 0, D / 2 - 0.78);
		}
		else
		{
			HP.Box(1.5, 2.4, 0.12, Mat::Wood, Door, 0, D / 2 - 0.02);
			DoorIron(HP, 1.5, Door, 0, D / 2 - 0.02, 1);
		}
		// What a household keeps outside. Each has its own corner of the court, clear of the door, the stair and the tree.
		if (Luck[2] < 0.45)
		{
			// Tandir: a clay oven sunk in a low drum by the back wall, its mouth black with soot
			const double TX = -Side * (W / 2 - 1.0), TZ = -D / 2 + 5.4;
			HP.Cyl(0.45, 0.6, Mat::Plaster, TX, 0, TZ);
			HP.Cyl(0.28, 0.04, Mat::Iron, TX, 0.6, TZ);
		}
		if (Luck[3] < 0.4)
		{
			// The courtyard well, under a wooden lid
			const double WX = -Side * (W / 2 - 1.1), WZ = D / 2 - 1.6;
			HP.Cyl(0.5, 0.7, Mat::Basalt, WX, 0, WZ);
			HP.Cyl(0.42, 0.05, Mat::Wood, WX, 0.7, WZ);
		}
		if (Luck[4] < 0.5)
		{
			// Sedir: the bench under the iwan, with a kilim over it
			HP.Box(2.4, 0.4, 0.75, Mat::Wood, -Side * W * 0.15, 0, -D / 2 + 5.3);
			HP.Box(2.4, 0.1, 0.75, Mat::Kilim, -Side * W * 0.15, 0.4, -D / 2 + 5.3);
		}
		if (Luck[5] < 0.35)
		{
			// The summer bed: a wooden platform up on the roof, where the family sleeps through the hot months
			HP.Box(2.2, 0.3, 1.5, Mat::Wood, Side * W * 0.22, H + 0.35, -D / 2 + 2.2);
			HP.Box(2.0, 0.14, 1.3, Mat::Kilim, Side * W * 0.22, H + 0.65, -D / 2 + 2.2);
		}
		// Courtyard, iwan and windows
		HP.Box(W - 4, 0.06, D - 5, Mat::Limestone, -Side * 1.8, 0.05, 0.6);
		HP.Arches(W * 0.35, H * 0.62, 0.4, W * 0.2, H * 0.5, 1, Mat::Ablak, -Side * W * 0.15, 0, -D / 2 + 4.6);
		// Both on the stretch of the back wing that faces the court: the side wing covers the rest of it
		for (const double X : {-Side * (W * 0.32 + 0.8), Side * (W / 2 - 4.5)})
		{
			HP.Box(0.8, 1, 0.12, Mat::Window, X, H * 0.66, -D / 2 + 4.45);
		}
		if (bStreetTall)
		{
			const bool bBay = Rand() < 0.6;
			for (const int32 S : {-1, 1})
			{
				HP.Box(0.6, 0.8, 0.12, Mat::Window, S * W * 0.3, H * 0.6, D / 2 + 0.02);
				// The bay covers the window on its side
				if (!bBay || S != Side)
				{
					Grille(HP, 0.6, 0.8, S * W * 0.3, H * 0.6, D / 2 + 0.02, 1);
				}
			}
			if (bBay)
			{
				// Wooden bay window over the lane
				HP.Box(W * 0.42, 2, 1.1, Mat::LightWood, Side * W * 0.12, H * 0.48, D / 2 + 0.55);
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
			const FName Body = Rand() < 0.2 ? Mat::Plaster : Mat::Basalt;
			const bool bLeftOut = AgainstMonument(Lot, FVector2D(W, D).Size() / 2 + 1.2);
			Builder.Mute(bLeftOut);
			LeftOut += bLeftOut;
			HP.Box(W, H, D, Body, 0, 0, 0);
			HP.Box(W + 0.2, 0.3, D + 0.2, Mat::Roof, 0, H, 0);
			// A dark plinth and, on stone houses, one pale course under the roof: without them a house reads as a bare box
			HP.Box(W + 0.16, 0.45, D + 0.16, Mat::DarkBasalt, 0, 0, 0);
			if (Body == Mat::Basalt)
			{
				HP.Box(W + 0.08, 0.3, D + 0.08, Mat::Limestone, 0, H - 0.75, 0);
			}
			// Proud of the plinth: at the same depth the two flicker along the bottom of the door
			HP.Box(1.2, 2.2, 0.12, Mat::Wood, W * 0.2, 0, D / 2 + 0.05);
			HP.Box(1.7, 0.28, 0.2, Mat::Limestone, W * 0.2, 2.2, D / 2 + 0.05);
			DoorIron(HP, 1.2, W * 0.2, 0, D / 2 + 0.05, 1);
			Rand();
			HP.Box(0.8, 1.0, 0.12, Mat::Window, -W * 0.25, H * 0.5, D / 2 + 0.02);
			HP.Box(1.1, 0.14, 0.22, Mat::Limestone, -W * 0.25, H * 0.5 - 0.14, D / 2 + 0.02);
			Grille(HP, 0.8, 1.0, -W * 0.25, H * 0.5, D / 2 + 0.02, 1);
			// One house in three shades its front with an eave, one in three walls its roof
			const double Kind = Detail();
			if (Kind < 0.33)
			{
				Eave(HP, W, 0, H, D / 2, 1);
			}
			else if (Kind < 0.66)
			{
				Parapet(HP, W + 0.2, D + 0.2, Body, 0, H + 0.3, 0);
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
				for (const FVector2D Post : {FVector2D(-1.6, -1), FVector2D(1.6, -1), FVector2D(-1.6, 1), FVector2D(1.6, 1)})
				{
					S.Box(0.12, 2.7, 0.12, Mat::Wood, Post.X, 0, Post.Y);
				}
				S.Box(3.7, 0.05, 2.6, Mat::Awnings[Stalls++ % 4], 0, 2.72, 0);
				S.Box(3.1, 0.85, 0.95, Mat::Wood, 0, 0, -0.4);
				S.Box(1.7, 0.02, 0.95, Mat::Kilim, 0, 0.86, -0.4);
				for (int32 Pot = 0; Pot < 3; ++Pot)
				{
					S.Ball(0.44, 0.35, 0.44, Pot == 1 ? Mat::Plaster : Mat::Copper, -0.9 + Pot * 0.9, 1.02, -0.4);
				}
				S.Cyl(0.33, 0.6, Mat::Kilim, 1.25, 0, 0.5);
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
		Ground.Cyl(0.09, 3.6, Mat::Iron, L.X, 0, L.Y);
		Ground.Box(0.5, 0.08, 0.08, Mat::Iron, L.X, 3.56, L.Y);
		Ground.Box(0.34, 0.46, 0.34, Mat::Lamp, L.X, 3.12, L.Y);
	}

	Builder.Finish();
	MarkPackageDirty();
}
