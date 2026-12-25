#include "SurKit.h"

#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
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
	TInlineComponentArray<USceneComponent*> Existing(Owner);
	for (USceneComponent* Component : Existing)
	{
		if (Component->ComponentHasTag(KitTag))
		{
			Component->DestroyComponent();
		}
	}
}

void FSurKit::Add(FName Part, FName Material, const FTransform& Transform, bool bSolid)
{
	if (bMuted)
	{
		return;
	}
	const FVector Location = Transform.GetLocation();
	const FIntPoint Cell(FMath::FloorToInt32(Location.X / Settings.CellSize), FMath::FloorToInt32(Location.Y / Settings.CellSize));
	const FVector Size = Transform.GetScale3D().GetAbs();
	// Thin in two directions: the middle one of the three sizes decides
	const bool bFine = Size.X + Size.Y + Size.Z - Size.GetMax() - Size.GetMin() <= SurPart::FineBelow;
	const ETier Tier = bFine ? ETier::Fine : Size.GetMax() <= 1.0 ? ETier::Detail : ETier::Body;
	FInstances& Pool = Pools.FindOrAdd(FPool(Part, Material, Cell, Tier));
	Pool.All.Add(Transform);
	if (bSolid && !bFine)
	{
		Pool.Solid.Add(Transform);
	}
}

bool FSurKit::IsSolid(FName Part, double Base) const
{
	return Base < Settings.SolidBelow && (Part == SurPart::Cube || Part == SurPart::Cylinder);
}

UInstancedStaticMeshComponent* FSurKit::Component(FName Part, const TCHAR* Suffix, const TArray<FTransform>& Instances) const
{
	UStaticMesh* Mesh = Settings.Parts.FindRef(Part);
	if (!Mesh)
	{
		UE_LOG(LogTemp, Warning, TEXT("%s: no mesh for kit part %s, %d instances skipped"), *Owner->GetName(), *Part.ToString(), Instances.Num());
		return nullptr;
	}
	const FName Name = MakeUniqueObjectName(Owner, UInstancedStaticMeshComponent::StaticClass(), FName(*FString::Printf(TEXT("%s_%s"), *Part.ToString(), Suffix)));
	auto* Made = NewObject<UInstancedStaticMeshComponent>(Owner, Name, RF_Transactional);
	Made->ComponentTags.Add(KitTag);
	Made->SetStaticMesh(Mesh);
	Made->SetMobility(EComponentMobility::Static);
	Made->SetupAttachment(Owner->GetRootComponent());
	Made->AddInstances(Instances, false);
	// An instance component is saved with the level, like one added by hand in the editor
	Owner->AddInstanceComponent(Made);
	return Made;
}

void FSurKit::Light(const FVector& At, double Reach, double Candelas)
{
	if (bMuted)
	{
		return;
	}
	Lamps.Add({At, Reach, Candelas});
}

void FSurKit::Finish()
{
	for (const FLamp& Lamp : Lamps)
	{
		auto* Made = NewObject<UPointLightComponent>(Owner, MakeUniqueObjectName(Owner, UPointLightComponent::StaticClass(), TEXT("Lamp")), RF_Transactional);
		Made->ComponentTags.Add(KitTag);
		// Without baked lighting a light has to be movable to show at all; no shadows keeps it cheap on a phone
		Made->SetMobility(EComponentMobility::Movable);
		Made->SetupAttachment(Owner->GetRootComponent());
		Made->SetRelativeLocation(Lamp.At);
		Made->SetIntensityUnits(ELightUnits::Candelas);
		Made->SetIntensity(Lamp.Candelas);
		Made->SetAttenuationRadius(Lamp.Reach * 100.0);
		Made->SetLightColor(FLinearColor(1.0f, 0.72f, 0.42f));
		Made->SetCastShadows(false);
		Owner->AddInstanceComponent(Made);
		Made->RegisterComponent();
	}
	int32 Count[3] = {0, 0, 0};
	int32 Solid = 0;
	TMap<FBlock, TArray<FTransform>> Blocks;
	for (const TPair<FPool, FInstances>& Pool : Pools)
	{
		const auto& [Part, Material, Cell, Tier] = Pool.Key;
		const FInstances& Instances = Pool.Value;
		Count[static_cast<int32>(Tier)] += Instances.All.Num();
		Solid += Instances.Solid.Num();
		const bool bBlocks = Instances.Solid.Num() == Instances.All.Num();
		if (!bBlocks && !Instances.Solid.IsEmpty())
		{
			Blocks.FindOrAdd(FBlock(Part, Cell)).Append(Instances.Solid);
		}
		UInstancedStaticMeshComponent* Drawn = Component(Part, *Material.ToString(), Instances.All);
		if (!Drawn)
		{
			continue;
		}
		if (UMaterialInterface* Surface = Settings.Materials.FindRef(Material))
		{
			Drawn->SetMaterial(0, Surface);
		}
		Drawn->SetCollisionProfileName(bBlocks ? UCollisionProfile::BlockAll_ProfileName : UCollisionProfile::NoCollision_ProfileName);
		Drawn->SetCanEverAffectNavigation(bBlocks);
		if (Tier != ETier::Body)
		{
			Drawn->SetCastShadow(false);
			Drawn->SetCullDistances(0, FMath::RoundToInt32(Tier == ETier::Fine ? Settings.FineCullDistance : Settings.DetailCullDistance));
		}
		Drawn->RegisterComponent();
	}
	int32 Hidden = 0;
	for (const TPair<FBlock, TArray<FTransform>>& Block : Blocks)
	{
		if (UInstancedStaticMeshComponent* Blocking = Component(Block.Key.Get<0>(), TEXT("Collision"), Block.Value))
		{
			Blocking->SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);
			Blocking->SetCanEverAffectNavigation(true);
			Blocking->SetVisibility(false);
			Blocking->SetCastShadow(false);
			Blocking->RegisterComponent();
			Hidden += Block.Value.Num();
		}
	}
	UE_LOG(LogTemp, Display, TEXT("%s: %d instances in %d components, of them %d detail and %d fine; %d solid, %d of them in %d collision-only components"),
		*Owner->GetName(), Count[0] + Count[1] + Count[2], Pools.Num(), Count[1], Count[2], Solid, Hidden, Blocks.Num());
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
