#include "SurKit.h"

#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/CollisionProfile.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInterface.h"
#include "SurPlan.h"

namespace
{
	/** Marks the components a build made, so the next build replaces only those. */
	const FName KitTag("SurKit");

	/** three.js rotation about the vertical axis, on the plan. */
	FVector2D Turn(double X, double Z, double Angle)
	{
		const double C = FMath::Cos(Angle), S = FMath::Sin(Angle);
		return {X * C + Z * S, -X * S + Z * C};
	}
}

FSurKit::FSurKit(AActor* InOwner, const FSurKitSettings& InSettings)
	: Owner(InOwner)
	, Settings(InSettings)
{
	TInlineComponentArray<UInstancedStaticMeshComponent*> Existing(Owner);
	for (UInstancedStaticMeshComponent* Component : Existing)
	{
		if (Component->ComponentHasTag(KitTag))
		{
			Component->DestroyComponent();
		}
	}
}

void FSurKit::Add(FName Part, FName Material, const FTransform& Transform, bool bSolid)
{
	const FVector Location = Transform.GetLocation();
	const FIntPoint Cell(FMath::FloorToInt32(Location.X / Settings.CellSize), FMath::FloorToInt32(Location.Y / Settings.CellSize));
	const FVector Size = Transform.GetScale3D().GetAbs();
	// Thin in two directions: the middle one of the three sizes decides
	const bool bFine = Size.X + Size.Y + Size.Z - Size.GetMax() - Size.GetMin() <= SurPart::FineBelow;
	const ETier Tier = bFine ? ETier::Fine : Size.GetMax() <= 1.0 ? ETier::Detail : ETier::Body;
	Pools.FindOrAdd(FPool(Part, Material, Cell, bSolid && !bFine, Tier)).Add(Transform);
}

bool FSurKit::IsSolid(FName Part, double Base) const
{
	return Base < Settings.SolidBelow && (Part == SurPart::Cube || Part == SurPart::Cylinder);
}

void FSurKit::Finish()
{
	int32 Count[3] = {0, 0, 0};
	for (const TPair<FPool, TArray<FTransform>>& Pool : Pools)
	{
		Count[static_cast<int32>(Pool.Key.Get<4>())] += Pool.Value.Num();
	}
	UE_LOG(LogTemp, Display, TEXT("%s: %d instances in %d components, of them %d detail and %d fine"), *Owner->GetName(),
		Count[0] + Count[1] + Count[2], Pools.Num(), Count[1], Count[2]);
	for (const TPair<FPool, TArray<FTransform>>& Pool : Pools)
	{
		const auto& [Part, Material, Cell, bSolid, Tier] = Pool.Key;
		UStaticMesh* Mesh = Settings.Parts.FindRef(Part);
		if (!Mesh)
		{
			UE_LOG(LogTemp, Warning, TEXT("%s: no mesh for kit part %s, %d instances skipped"), *Owner->GetName(), *Part.ToString(), Pool.Value.Num());
			continue;
		}
		const FName Name = MakeUniqueObjectName(Owner, UInstancedStaticMeshComponent::StaticClass(), FName(*FString::Printf(TEXT("%s_%s"), *Part.ToString(), *Material.ToString())));
		auto* Component = NewObject<UInstancedStaticMeshComponent>(Owner, Name, RF_Transactional);
		Component->ComponentTags.Add(KitTag);
		Component->SetStaticMesh(Mesh);
		if (UMaterialInterface* Surface = Settings.Materials.FindRef(Material))
		{
			Component->SetMaterial(0, Surface);
		}
		Component->SetMobility(EComponentMobility::Static);
		Component->SetCollisionProfileName(bSolid ? UCollisionProfile::BlockAll_ProfileName : UCollisionProfile::NoCollision_ProfileName);
		Component->SetCanEverAffectNavigation(bSolid);
		if (Tier != ETier::Body)
		{
			Component->SetCastShadow(false);
			Component->SetCullDistances(0, FMath::RoundToInt32(Tier == ETier::Fine ? Settings.FineCullDistance : Settings.DetailCullDistance));
		}
		Component->SetupAttachment(Owner->GetRootComponent());
		Component->AddInstances(Pool.Value, false);
		// An instance component is saved with the level, like one added by hand in the editor
		Owner->AddInstanceComponent(Component);
		Component->RegisterComponent();
	}
	Pools.Reset();
}

FVector2D FSurPlace::Ground(double LX, double LZ) const
{
	return Turn(LX, LZ, Rot) + FVector2D(X, Z);
}

FVector FSurPlace::At(double LX, double LY, double LZ) const
{
	return FSurPlan::ToWorld(Ground(LX, LZ), Y + LY);
}

void FSurPlace::Part(FName Name, FName Material, const FVector& Size, double LX, double LY, double LZ, double Ry, double Lift) const
{
	// Unreal's yaw turns the other way from three.js's rotation about the vertical
	Kit.Add(Name, Material, FTransform(FRotator(0, -FMath::RadiansToDegrees(Rot + Ry), 0), At(LX, LY + Lift, LZ), Size), Kit.IsSolid(Name, LY));
}

void FSurPlace::Box(double W, double H, double D, FName Material, double LX, double LY, double LZ, double Ry) const
{
	Part(SurPart::Cube, Material, FVector(W, D, H), LX, LY, LZ, Ry, H / 2);
}

void FSurPlace::Deck(double W, double H, double D, FName Material, double LX, double LY, double LZ) const
{
	Kit.Add(SurPart::Cube, Material, FTransform(FRotator(0, -FMath::RadiansToDegrees(Rot), 0), At(LX, LY + H / 2, LZ), FVector(W, D, H)), true);
}

void FSurPlace::Cyl(double R, double H, FName Material, double LX, double LY, double LZ) const
{
	Part(SurPart::Cylinder, Material, FVector(R * 2, R * 2, H), LX, LY, LZ, 0, H / 2);
}

void FSurPlace::Cone(double R, double H, FName Material, double LX, double LY, double LZ) const
{
	Part(SurPart::Cone, Material, FVector(R * 2, R * 2, H), LX, LY, LZ, 0, H / 2);
}

void FSurPlace::Pyramid(double Side, double H, FName Material, double LX, double LY, double LZ, double Ry) const
{
	Part(SurPart::Pyramid, Material, FVector(Side, Side, H), LX, LY, LZ, Ry, 0);
}

void FSurPlace::Dome(double R, FName Material, double LX, double LY, double LZ) const
{
	Part(SurPart::Dome, Material, FVector(R * 2), LX, LY, LZ, 0, 0);
}

void FSurPlace::Gable(double Span, double H, double Length, FName Material, double LX, double LY, double LZ, double Ry) const
{
	Part(SurPart::Gable, Material, FVector(Span, Length, H), LX, LY, LZ, Ry, 0);
}

void FSurPlace::Ball(double W, double H, double D, FName Material, double LX, double LY, double LZ) const
{
	Part(SurPart::Sphere, Material, FVector(W, D, H), LX, LY, LZ, 0, 0);
}

void FSurPlace::Crown(double W, double H, double D, FName Material, double LX, double LY, double LZ, double Ry) const
{
	Part(SurPart::Crown, Material, FVector(W, D, H), LX, LY, LZ, Ry, 0);
}

void FSurPlace::Arches(double Width, double Height, double Depth, double ArchW, double ArchH, int32 Count, FName Material,
	double LX, double LY, double LZ, double Ry) const
{
	const double Bay = Width / Count;
	const double Top = FMath::Min(ArchH, Height);
	// An opening too low for the full curve gets a flatter one
	const double Head = FMath::Min(ArchW * SurPart::ArchRise, Top);
	auto Along = [&](double U)
	{
		return FVector2D(LX, LZ) + Turn(U, 0, Ry);
	};

	// Piers between the openings, up to the crown; the two end piers are half as wide
	for (int32 I = 0; I <= Count; ++I)
	{
		const double Left = I == 0 ? -Width / 2 : -Width / 2 + Bay * (I - 0.5) + ArchW / 2;
		const double Right = I == Count ? Width / 2 : -Width / 2 + Bay * (I + 0.5) - ArchW / 2;
		if (Right - Left > UE_KINDA_SMALL_NUMBER)
		{
			const FVector2D Centre = Along((Left + Right) / 2);
			Box(Right - Left, Top, Depth, Material, Centre.X, LY, Centre.Y, Ry);
		}
	}
	for (int32 I = 0; I < Count; ++I)
	{
		const FVector2D Centre = Along(-Width / 2 + Bay * (I + 0.5));
		Part(SurPart::ArchHead, Material, FVector(ArchW, Depth, Head / SurPart::ArchRise), Centre.X, LY + Top - Head, Centre.Y, Ry, 0);
	}
	if (Height - Top > UE_KINDA_SMALL_NUMBER)
	{
		Box(Width, Height - Top, Depth, Material, LX, LY + Top, LZ, Ry);
	}
}
