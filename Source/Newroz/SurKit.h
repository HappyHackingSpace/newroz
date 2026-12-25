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

	/** Height of the arch head over its width. */
	constexpr double ArchRise = 0.625;

	/** A part this thin (m) in two directions is fine detail: see FSurKitSettings::FineCullDistance. */
	constexpr double FineBelow = 0.1;
}

/** What a builder is made of: the kit meshes, the surfaces, and how its instances are grouped. */
USTRUCT(BlueprintType)
struct NEWROZ_API FSurKitSettings
{
	GENERATED_BODY()

	/** Kit meshes by the part names in SurPart. */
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
 * saved with the level; nothing is generated while the game runs.
 */
class NEWROZ_API FSurKit
{
public:
	/** Starts a build on Owner and removes what an earlier build left there. */
	FSurKit(AActor* InOwner, const FSurKitSettings& InSettings);

	/** Adds one instance. Transform is relative to the owner; its scale is the part's size in metres. */
	void Add(FName Part, FName Material, const FTransform& Transform, bool bSolid);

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

	/** Creates the components. Call once, after everything is added. */
	void Finish();

private:
	/** How far a part is drawn and whether it casts a shadow, by its size. */
	enum class ETier : uint8 { Body, Detail, Fine };

	/** Part, surface, cell, tier. */
	using FPool = TTuple<FName, FName, FIntPoint, ETier>;
	/** Part, cell. */
	using FBlock = TTuple<FName, FIntPoint>;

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

	struct FLamp
	{
		FVector At;
		double Reach;
		double Candelas;
	};
	TArray<FLamp> Lamps;
	bool bMuted = false;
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

private:
	/** Places a part whose mesh origin sits Lift above its base. */
	void Part(FName Name, FName Material, const FVector& Size, double LX, double LY, double LZ, double Ry, double Lift) const;
};
