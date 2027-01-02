#pragma once

#include "CoreMinimal.h"
#include "BirdDrawer.generated.h"

class UInstancedStaticMeshComponent;

/**
 * Draws every bird of one species with one instanced mesh for standing birds and one for flying ones.
 * Wings, pecking and steps are bent in the material (Araclar/kuslar/aktar.py) from the numbers in FBirdPose,
 * so a flock stays one draw call however its birds move. A bird is an index: Set it, then Flush once a frame.
 */
struct FBirdPose
{
	/** Where the bird is: its feet when it stands, the middle of its body when it flies. */
	FTransform Where;
	bool bAloft = false;
	/** Flying: 0 glides, 1 beats its wings, more for a take-off. Standing: 1 has its bill on the ground, -1 its head thrown back. */
	double Effort = 0;
	/** Standing: where the legs are in their stride, in radians; any multiple of pi has both feet together. */
	double Stride = 0;
	/** Standing: how far the head is pushed forward, in centimetres. */
	double Reach = 0;
};

USTRUCT()
struct FBirdDrawer
{
	GENERATED_BODY()

	/** Species is the middle of the mesh names in /Game/Hayvanlar/Kuslar. False, with a warning, if it has no mesh there. */
	bool Setup(AActor& Holder, const FString& Species, int32 Count);
	/** Phase, 0 to 1, keeps the birds from beating their wings together. */
	void Paint(int32 Bird, double Phase, const FLinearColor& Plumage = FLinearColor::White, float Share = 0);
	void Set(int32 Bird, const FBirdPose& Pose);
	/** Costs nothing while no bird is being Set. */
	void Flush();
	/** Another material for the standing birds: the duck beside the drake. */
	void SetStandingMaterial(const TCHAR* Path);

private:
	struct FLook
	{
		TArray<FTransform> Frames;
		/** Where they were a frame ago: without it the renderer takes a moving bird for a still one and smears it. */
		TArray<FTransform> Before;
		TArray<float> Data;
	};
	/** Standing, flying. Either is null for a species that never stands or never flies. */
	UPROPERTY()
	TObjectPtr<UInstancedStaticMeshComponent> Meshes[2];
	FLook Looks[2];
	/** Flushes still owed: one with the birds' last move, one that tells the renderer they have stopped. */
	int32 Owed = 0;
};
