#include "SurTerrain.h"

#if WITH_EDITOR

#include "Engine/World.h"
#include "Landscape.h"
#include "LandscapeProxy.h"
#include "Materials/MaterialInterface.h"
#include "Misc/FileHelper.h"

namespace
{
	// 2 x 2 sections of 63 quads per component: the layout the editor suggests for a map this size
	constexpr int32 SectionQuads = 63;
	constexpr int32 SectionsPerComponent = 2;
}

ALandscape* USurTerrain::ImportHeightmap(UObject* WorldContext, const FString& File, int32 Size, int32 Stride, double Spacing,
	double HeightScale, double MidHeight, UMaterialInterface* Material)
{
	UWorld* World = GEngine ? GEngine->GetWorldFromContextObject(WorldContext, EGetWorldErrorMode::LogAndReturnNull) : nullptr;
	TArray<uint8> Bytes;
	if (!World || !FFileHelper::LoadFileToArray(Bytes, *File) || Bytes.Num() != Size * Size * int32(sizeof(uint16)))
	{
		UE_LOG(LogTemp, Error, TEXT("ImportHeightmap: %s does not hold %d x %d 16-bit samples"), *FPaths::GetCleanFilename(File), Size, Size);
		return nullptr;
	}
	Stride = FMath::Max(Stride, 1);
	const int32 Quads = (Size - 1) / Stride;
	if (Quads <= 0 || (Size - 1) % Stride != 0 || Quads % (SectionQuads * SectionsPerComponent) != 0)
	{
		UE_LOG(LogTemp, Error, TEXT("ImportHeightmap: every %d of %d samples a side does not divide into %d-quad components"), Stride, Size,
			SectionQuads * SectionsPerComponent);
		return nullptr;
	}

	const uint16* Samples = reinterpret_cast<const uint16*>(Bytes.GetData());
	TArray<uint16> Heights;
	Heights.Reserve((Quads + 1) * (Quads + 1));
	for (int32 Row = 0; Row < Size; Row += Stride)
	{
		for (int32 Column = 0; Column < Size; Column += Stride)
		{
			Heights.Add(Samples[Row * Size + Column]);
		}
	}

	const double Step = Spacing * Stride;
	const FVector Scale(Step, Step, HeightScale);
	const FVector Corner(-Quads * Step / 2.0, -Quads * Step / 2.0, MidHeight);
	ALandscape* Landscape = World->SpawnActor<ALandscape>(Corner, FRotator::ZeroRotator);
	Landscape->LandscapeMaterial = Material;
	Landscape->SetActorRelativeScale3D(Scale);

	TMap<FGuid, TArray<uint16>> HeightData;
	HeightData.Add(FGuid(), MoveTemp(Heights));
	TMap<FGuid, TArray<FLandscapeImportLayerInfo>> LayerData;
	LayerData.Add(FGuid(), {});
	// No file name: the Landscape would keep the full path for reimport, and with it the home folder of whoever ran this
	Landscape->Import(FGuid::NewGuid(), 0, 0, Quads, Quads, SectionsPerComponent, SectionQuads, HeightData, nullptr, LayerData,
		ELandscapeImportAlphamapType::Additive, TArrayView<const FLandscapeLayer>());
	return Landscape;
}

#endif
