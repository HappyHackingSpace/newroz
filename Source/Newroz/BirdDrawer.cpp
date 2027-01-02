#include "BirdDrawer.h"

#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInterface.h"

DEFINE_LOG_CATEGORY_STATIC(LogBirdDrawer, Log, All);

namespace BirdDrawing
{
	/** What the material reads for each bird; the order is written down in Araclar/kuslar/aktar.py. */
	constexpr int32 Phase = 0, Effort = 1, Stride = 2, Reach = 3, Plumage = 4, Share = 7, Count = 8;
	/** The mesh a bird is not using right now is drawn at no size. */
	const FTransform Hidden(FQuat::Identity, FVector::ZeroVector, FVector::ZeroVector);
}

bool FBirdDrawer::Setup(AActor& Holder, const FString& Species, int32 Count)
{
	const TCHAR* Endings[] = {TEXT("Duran"), TEXT("Ucan")};
	bool bAny = false;
	for (int32 I = 0; I < 2; ++I)
	{
		// Loaded while the game runs: Config/DefaultGame.ini has the folder cooked
		UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/Hayvanlar/Kuslar/SM_%s_%s"), *Species, Endings[I]), nullptr, LOAD_NoWarn | LOAD_Quiet);
		if (!Mesh || Count <= 0)
		{
			continue;
		}
		bAny = true;
		auto* Component = NewObject<UInstancedStaticMeshComponent>(&Holder);
		Component->SetStaticMesh(Mesh);
		Component->SetMobility(EComponentMobility::Movable);
		Component->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Component->SetCanEverAffectNavigation(false);
		Component->SetNumCustomDataFloats(BirdDrawing::Count);
		Component->SetHasPerInstancePrevTransforms(true);
		Component->SetupAttachment(Holder.GetRootComponent());
		Component->RegisterComponent();
		Looks[I].Frames.Init(BirdDrawing::Hidden, Count);
		Looks[I].Before = Looks[I].Frames;
		Looks[I].Data.Init(0, Count * BirdDrawing::Count);
		Component->AddInstances(Looks[I].Frames, false, true);
		Meshes[I] = Component;
	}
	if (!bAny && Count > 0)
	{
		UE_LOG(LogBirdDrawer, Warning, TEXT("No bird mesh for %s; run Araclar/kuslar/aktar.py"), *Species);
	}
	return bAny;
}

void FBirdDrawer::SetStandingMaterial(const TCHAR* Path)
{
	if (UMaterialInterface* Material = LoadObject<UMaterialInterface>(nullptr, Path); Material && Meshes[0])
	{
		Meshes[0]->SetMaterial(0, Material);
	}
}

void FBirdDrawer::Paint(int32 Bird, double Phase, const FLinearColor& Plumage, float Share)
{
	for (FLook& Look : Looks)
	{
		if (Look.Frames.IsValidIndex(Bird))
		{
			float* Data = &Look.Data[Bird * BirdDrawing::Count];
			Data[BirdDrawing::Phase] = static_cast<float>(Phase);
			Data[BirdDrawing::Plumage] = Plumage.R;
			Data[BirdDrawing::Plumage + 1] = Plumage.G;
			Data[BirdDrawing::Plumage + 2] = Plumage.B;
			Data[BirdDrawing::Share] = Share;
		}
	}
}

void FBirdDrawer::Set(int32 Bird, const FBirdPose& Pose)
{
	Owed = 2;
	for (int32 I = 0; I < 2; ++I)
	{
		FLook& Look = Looks[I];
		if (!Look.Frames.IsValidIndex(Bird))
		{
			continue;
		}
		const bool bShown = (I == 1) == Pose.bAloft;
		const bool bAppears = bShown && Look.Frames[Bird].GetScale3D().IsZero();
		// Hidden where the bird is, not at the middle of the world: the bounds stay with the flock
		Look.Frames[Bird] = bShown ? Pose.Where : FTransform(FQuat::Identity, Pose.Where.GetLocation(), FVector::ZeroVector);
		if (bAppears || !bShown)
		{
			Look.Before[Bird] = Look.Frames[Bird];
		}
		float* Data = &Look.Data[Bird * BirdDrawing::Count];
		Data[BirdDrawing::Effort] = static_cast<float>(Pose.Effort);
		// The material takes a sine of it: a small number keeps its precision on a phone
		Data[BirdDrawing::Stride] = static_cast<float>(FMath::Fmod(Pose.Stride, UE_DOUBLE_TWO_PI));
		Data[BirdDrawing::Reach] = static_cast<float>(Pose.Reach);
	}
}

void FBirdDrawer::Flush()
{
	if (Owed <= 0)
	{
		return;
	}
	--Owed;
	for (int32 I = 0; I < 2; ++I)
	{
		UInstancedStaticMeshComponent* Component = Meshes[I];
		if (!Component || Looks[I].Frames.IsEmpty())
		{
			continue;
		}
		// Not marking the render state dirty: the instance data goes to the renderer on its own,
		// and the mark would rebuild the component's scene proxy every frame
		Component->SetCustomData(0, Looks[I].Frames.Num() - 1, Looks[I].Data, false);
		Component->BatchUpdateInstancesTransforms(0, Looks[I].Frames, Looks[I].Before, true, false, true);
		Looks[I].Before = Looks[I].Frames;
	}
}
