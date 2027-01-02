#pragma once

#include "CoreMinimal.h"
#include "SurKit.generated.h"

class UInstancedStaticMeshComponent;

class AActor;
class UMaterialInterface;
class UStaticMesh;

/** Kit parts the builders ask for. Each mesh is a metre across, so an instance's scale is its size in metres. */
namespace SurPart
{
	inline const FName Cube("Cube");
	inline const FName Cylinder("Cylinder");
	/** The curved top of a pointed arch opening: the two spandrels, a metre wide and SurPart::ArchRise tall. */
	inline const FName ArchHead("ArchHead");
	/** Round cone, its origin at mid height like the cube and the cylinder. */
	inline const FName Cone("Cone");
	inline const FName Sphere("Sphere");
	/** Square pyramid, hemisphere and triangular roof prism (ridge along Y); these three stand on their origin. */
	inline const FName Pyramid("Pyramid");
	inline const FName Dome("Dome");
	inline const FName Gable("Gable");
	/** Tree crown: a ball roughened by noise, its origin at its centre. */
	inline const FName Crown("Crown");

	/**
	 * Modelled pieces (Araclar/yapi_parcalari.py), in their real size in metres and with surfaces of their own.
	 * One that hangs on a wall has its back at local Z 0 and its front towards +Z; its opening stands on its origin.
	 */
	inline const FName Quoin("Quoin");             // eight corner stones, 2.055 m; the corner at the origin, the building towards -X and -Z
	inline const FName Cornice("Cornice");         // these three are a metre long and may be stretched along X
	inline const FName Plinth("Plinth");
	inline const FName Corbels("Corbels");
	inline const FName Coping("Coping");           // a metre along X, a metre across; laid in rows
	inline const FName Eave("Eave");               // a metre along X; laid in rows
	inline const FName ArchRing("ArchRing");       // voussoirs around an ArchHead a metre wide, standing on the springing line
	inline const FName Window("Window");           // opening 0.9 by 1.35
	inline const FName WindowBars("WindowBars");   // the grille of Window, on its own so that it can stop drawing early
	inline const FName WindowSmall("WindowSmall"); // 0.55 by 0.75, barred
	inline const FName WindowTall("WindowTall");   // 1.0 by 2.3 with its arch
	inline const FName Door("Door");               // 1.5 by 2.7, pointed, 3.2 to the top of its moulding
	inline const FName DoorFrame("DoorFrame");     // the stone of Door alone, for one that stands open
	inline const FName DoorLeaf("DoorLeaf");       // 1.4 by 2.4
	inline const FName DoorWing("DoorWing");       // 0.68 by 2.4, half of a room's double door, folded back against the wall
	inline const FName DoorSmall("DoorSmall");     // 1.1 by 2.1, 2.8 with its relieving arch
	inline const FName BayWindow("BayWindow");     // 4.4 wide, 2.8 tall, reaching 1.05 out, its brackets 0.95 below
	inline const FName Spout("Spout");
	inline const FName EarthRoof("EarthRoof");     // a metre square, stretched over the roof
	inline const FName RoofRoller("RoofRoller");
	inline const FName Chimney("Chimney");
	inline const FName RoofBed("RoofBed");
	inline const FName Bench("Bench");
	inline const FName CourtWell("CourtWell");
	inline const FName Tandir("Tandir");
	inline const FName Awning("Awning");           // 3.8 by 2.8, its cloth at the origin, its posts 2.72 down
	inline const FName Counter("Counter");
	inline const FName Sack("Sack");
	inline const FName Fountain("Fountain");
	inline const FName LampPost("LampPost");
	inline const FName CopperShelf("CopperShelf"); // 3.2 wide, for a shop's back wall

	/** Pieces of the mosques (Araclar/yapi_anitlar.py). The round ones have a radius of one. */
	inline const FName DomeShell("DomeShell");         // stands on its origin
	inline const FName DomeDrum("DomeDrum");           // a metre tall, a window in each of its sixteen sides
	inline const FName Finial("Finial");               // a metre tall
	inline const FName MinaretFoot("MinaretFoot");     // from a square 2.6 wide to the round shaft in 1.3 m
	inline const FName MinaretShaft("MinaretShaft");   // eight courses, QuoinHeight tall
	inline const FName MinaretBalcony("MinaretBalcony"); // its floor one radius up
	inline const FName MinaretCap("MinaretCap");       // 4.15 tall
	inline const FName ColumnBase("ColumnBase");       // 1.05 tall
	inline const FName ColumnCapital("ColumnCapital"); // muqarnas, 1.5 tall
	inline const FName ColumnLeafCapital("ColumnLeafCapital"); // two rows of leaves, 2.15 tall
	inline const FName MosqueWindow("MosqueWindow");   // 1.2 by 2.0, barred, 3.3 to the top of its relieving arch
	inline const FName MosqueWindowHigh("MosqueWindowHigh"); // 1.1 by 2.0, pointed, a pierced stone screen
	inline const FName WindowScreen("WindowScreen");   // MosqueWindowHigh for an opening that goes through the wall: its screen can be seen from both sides, without glass
	inline const FName DivanSeat("DivanSeat");         // a metre along X, 0.8 out from the wall at Z = 0, its seat at 0.42; laid in rows
	inline const FName Cushion("Cushion");             // 0.82 wide, leaning on the wall at Z = 0
	inline const FName CoffeeTray("CoffeeTray");       // copper, 0.92 across on a folding stand, with a jug and cups
	inline const FName Chest("Chest");                 // 0.9 by 0.5, its back at Z = 0
	inline const FName WindowSlit("WindowSlit");       // 0.22 by 0.9
	inline const FName StoneRail("StoneRail");         // a metre along X, 0.95 tall; laid in rows
	inline const FName Portal("Portal");               // 4.4 by 6.0, standing 0.7 out of the wall, its niche 2.7 wide
	inline const FName Mihrab("Mihrab");               // 3.7 by 5.5, standing 0.7 out
	inline const FName Minbar("Minbar");               // 1.2 wide, its foot 4.75 from the wall, standing floor at 2.8
	inline const FName Ablution("Ablution");           // eight-sided trough with taps, 0.42 tall
	inline const FName AblutionRoof("AblutionRoof");   // eight-sided, 0.75 tall

	/** Pieces shared by the other monuments (Araclar/yapi_anitlar.py). */
	inline const FName StoneRing("StoneRing");         // rim of a basin or a well, radius one, a metre tall, hollow
	inline const FName Merlon("Merlon");               // a metre each way
	inline const FName Bell("Bell");                   // a metre tall, hanging from its top

	/** Pieces of the city walls (Araclar/yapi_anitlar.py). */
	inline const FName Batter("Batter");               // the sloping stones over their foot, a metre each way, the wall at its back
	inline const FName ArrowSlit("ArrowSlit");         // 0.2 by 1.5
	/** The meadow's tuft of grass, from Content/Modeller/Doga: it grows out of old walls as well. */
	inline const FName GrassTuft("GrassTuft");

	/** Height of one Quoin piece (m): eight courses of the cut basalt. */
	constexpr double QuoinHeight = 2.055;

	/** Height of the arch head over its width. */
	constexpr double ArchRise = 0.625;

	/** A part this thin (m) in two directions is fine detail: see FSurKitSettings::FineCullDistance. */
	constexpr double FineBelow = 0.1;
}

/** A room the player can walk into: how it sounds and how much of the outside it keeps out. */
USTRUCT()
struct NEWROZ_API FSurInterior
{
	GENERATED_BODY()

	/** The room as a unit cube around its centre, relative to the builder; its scale is the room's size in centimetres. */
	UPROPERTY()
	FTransform Room;

	/** How long a sound takes to die away (s). */
	UPROPERTY()
	float Decay = 1.f;

	bool Contains(const FVector& Point) const { return Room.InverseTransformPosition(Point).GetAbs().GetMax() <= 0.5; }
};

/** What a builder is made of: the kit meshes, the surfaces, and how its instances are grouped. */
USTRUCT(BlueprintType)
struct NEWROZ_API FSurKitSettings
{
	GENERATED_BODY()

	/**
	 * Kit meshes by the part names in SurPart. One that is not listed comes from Content/Modeller/Yapi,
	 * and a surface that is not listed from Content/Malzemeler/Yapi, so a new one needs no change to the map.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Kit")
	TMap<FName, TObjectPtr<UStaticMesh>> Parts;

	/** Surfaces by the names the builders ask for; each builder lists its own. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Kit")
	TMap<FName, TObjectPtr<UMaterialInterface>> Materials;

	/**
	 * Instances are grouped into square cells this wide (cm). Phones cull whole components,
	 * not single instances, so one group for the whole city would always draw all of it.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Kit", meta = (ClampMin = "100"))
	double CellSize = 10000.0;

	/**
	 * Cubes and cylinders that start below this height (m) block movement; higher ones cannot be
	 * touched from the ground and get no collision. Raise it for anything the player can climb.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Kit")
	double SolidBelow = 3.5;

	/** Parts no bigger than a metre cast no shadow and stop drawing beyond this distance (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Kit")
	double DetailCullDistance = 30000.0;

	/**
	 * Bars, straps and studs, thinner than SurPart::FineBelow in two directions, stop drawing beyond
	 * this distance (cm) and never block movement: past it they are thinner than a pixel on a phone.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Kit")
	double FineCullDistance = 6000.0;
};

/**
 * Lays a structure out as instances of the kit meshes: one instanced component per part,
 * surface and cell, so a whole district costs a handful of draw calls. The components are
 * saved with the level; a builder whose recipe is newer than the saved one lays them out again on load.
 */
class NEWROZ_API FSurKit
{
public:
	/** Starts a build on Owner and removes what an earlier build left there. */
	FSurKit(AActor* InOwner, const FSurKitSettings& InSettings);

	/** Adds one instance. Transform is relative to the owner; its scale is the part's size in metres. */
	void Add(FName Part, FName Material, const FTransform& Transform, bool bSolid);

	/** Blocks movement in the unit cube under Transform without drawing anything: modelled pieces have no collision of their own. */
	void Block(const FTransform& Transform);

	/**
	 * While muted, nothing is added. A builder can leave a building out this way and still draw the same
	 * random numbers for it, so everything it builds afterwards stays where it was.
	 */
	void Mute(bool bInMuted) { bMuted = bInMuted; }

	/** Whether a part of this kind blocks movement when it starts Base metres above its place's ground. */
	bool IsSolid(FName Part, double Base) const;

	/**
	 * A warm lamp without shadows, for a room the sky does not reach. At is relative to the owner,
	 * Reach in metres. Each is a light of its own, so a room gets a few and a street none.
	 */
	void Light(const FVector& At, double Reach, double Candelas);

	/** Marks a room someone can walk into: a unit cube under Transform, in metres, where a sound dies away over Decay seconds. */
	void Interior(const FTransform& Transform, double Decay);

	/** The rooms marked so far. */
	const TArray<FSurInterior>& Interiors() const { return Rooms; }

	/** Creates the components. Call once, after everything is added. */
	void Finish();

private:
	/** How far a part is drawn and whether it casts a shadow, by its size. A piece is modelled: it casts one even when it is small. */
	enum class ETier : uint8 { Body, Piece, Detail, Fine };

	/** Part, surface, cell, tier. */
	using FPool = TTuple<FName, FName, FIntPoint, ETier>;
	/** Part, cell. */
	using FBlock = TTuple<FName, FIntPoint>;

	/** The mesh of a part: the builder's own, or the modelled piece of that name. */
	UStaticMesh* Mesh(FName Part) const;
	UMaterialInterface* Surface(FName Material) const;
	UInstancedStaticMeshComponent* Component(FName Part, const TCHAR* Suffix, const TArray<FTransform>& Instances) const;

	AActor* Owner;
	const FSurKitSettings& Settings;
	struct FInstances
	{
		TArray<FTransform> All;
		/** Those of All that block movement. */
		TArray<FTransform> Solid;
	};

	/**
	 * One drawn component each. Whether a part blocks is not in the key, so a wall and the trim above head
	 * height on it stay one draw group: a pool that is solid throughout blocks by itself, and the solid
	 * parts of a mixed one go to a hidden collision-only component shared by its cell.
	 */
	TMap<FPool, FInstances> Pools;
	/** Collision without a drawn part of its own. */
	TMap<FBlock, TArray<FTransform>> Blocks;
	/** Found once per build; the map's own references keep them loaded until its components hold them. */
	mutable TMap<FName, UStaticMesh*> Meshes;

	struct FLamp
	{
		FVector At;
		double Reach;
		double Candelas;
	};
	TArray<FLamp> Lamps;
	TArray<FSurInterior> Rooms;
	bool bMuted = false;
	/** Built for the mobile renderer. */
	bool bPhone = false;
};

/**
 * A local frame on the plan, as the web version's building recipes use it: lengths in metres,
 * Y up, local +Z the front of the building, Rot turning it about the vertical the way three.js does.
 */
struct NEWROZ_API FSurPlace
{
	FSurKit& Kit;
	double X = 0;
	double Z = 0;
	double Rot = 0;
	double Y = 0;

	/** Position in Unreal units, relative to the owner, of a local point. */
	FVector At(double LX, double LY, double LZ) const;
	/** Plan position of a local point. */
	FVector2D Ground(double LX, double LZ) const;

	/** Box standing on LY. */
	void Box(double W, double H, double D, FName Material, double LX, double LY, double LZ, double Ry = 0) const;
	/** Box standing on LY that is walked on however high it is: a roof someone can climb to. */
	void Deck(double W, double H, double D, FName Material, double LX, double LY, double LZ) const;
	/** Cylinder standing on LY. */
	void Cyl(double R, double H, FName Material, double LX, double LY, double LZ) const;
	/** Round cone standing on LY. */
	void Cone(double R, double H, FName Material, double LX, double LY, double LZ) const;
	/** Square pyramid standing on LY, Side along each edge of its base. */
	void Pyramid(double Side, double H, FName Material, double LX, double LY, double LZ, double Ry = 0) const;
	/** Hemisphere standing on LY. */
	void Dome(double R, FName Material, double LX, double LY, double LZ) const;
	/** Pitched roof standing on LY: Span across, Length along its ridge, which runs along local Z (turned by Ry). */
	void Gable(double Span, double H, double Length, FName Material, double LX, double LY, double LZ, double Ry = 0) const;
	/** Ellipsoid centred on LY. */
	void Ball(double W, double H, double D, FName Material, double LX, double LY, double LZ) const;
	/** Tree crown centred on LY. */
	void Crown(double W, double H, double D, FName Material, double LX, double LY, double LZ, double Ry = 0) const;
	/**
	 * Wall pierced by Count pointed arches, centred on LX/LZ, standing on LY and running
	 * along local X (turned by Ry). Each opening is ArchW wide and ArchH high.
	 */
	void Arches(double Width, double Height, double Depth, double ArchW, double ArchH, int32 Count, FName Material,
		double LX, double LY, double LZ, double Ry = 0) const;

	/** A modelled piece standing on LY, in its own surfaces; Material replaces the first of them. */
	void Piece(FName Name, double LX, double LY, double LZ, double Ry = 0, const FVector& Scale = FVector::OneVector, FName Material = NAME_None) const;
	/** Pieces a metre long side by side along local X (turned by Ry), squeezed to fill Length. Across scales them in depth. */
	void Row(FName Name, double Length, double LX, double LY, double LZ, double Ry = 0, double Across = 1) const;
	/** Invisible box standing on LY that blocks movement. */
	void Blocker(double W, double H, double D, double LX, double LY, double LZ, double Ry = 0) const;
	/** The space inside a room, standing on LY: see FSurKit::Interior. */
	void Interior(double W, double H, double D, double LX, double LY, double LZ, double Decay) const;

private:
	/** Places a part whose mesh origin sits Lift above its base. */
	void Part(FName Name, FName Material, const FVector& Size, double LX, double LY, double LZ, double Ry, double Lift) const;
};
