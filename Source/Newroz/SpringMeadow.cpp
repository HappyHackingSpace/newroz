#include "SpringMeadow.h"

#include "Algo/MaxElement.h"
#include "Algo/MinElement.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "DicleKiyisi.h"
#include "Dom/JsonObject.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

DEFINE_LOG_CATEGORY_STATIC(LogMeadow, Log, All);

// Named, not anonymous: the module is compiled as one unit, and other files have helpers of the same names
namespace Meadow
{
	/** Metres. */
	constexpr double CellSize = 24.0;
	constexpr double Reach = 66.0;
	/** A cell is dropped a little further out than it is planted, so pacing on a border does not rebuild it. */
	constexpr double Keep = Reach + CellSize;
	constexpr double NearGrass = 30.0;
	/** Height and greenness are sampled on a grid across the cell and blended in between. */
	constexpr int32 Samples = 7;

	/** Plants on a full cell at the highest foliage level. */
	constexpr int32 FlowersPerCell = 120;
	/** Share of plants kept at foliage levels 0 to 3: a weak phone draws a quarter of them. */
	constexpr double Share[] = {0.25, 0.5, 0.75, 1.0};

	/**
	 * What covers the ground. The meadow by the river and on the mound is lush; the country around the walls
	 * has grass in patches, the same ones M_Terrain paints green, and stones on the bare earth between them.
	 */
	struct FSpecies
	{
		const TCHAR* Mesh;
		/** Spots tried on a full cell at the highest foliage level. */
		int32 PerCell;
		/** Chance that a spot grows one: in the lush meadow, in a green patch of open country, on bare earth. */
		float Lush, Patch, Bare;
		float Small, Large;
		/** Metres. */
		double DrawnWithin;
		/** Only what is tall enough to be missed without one. */
		bool bShadow;
	};
	const FSpecies Ground[] = {
		{TEXT("Ot1"), 680, 0.95f, 0.8f, 0.03f, 0.8f, 1.5f, NearGrass, false},
		{TEXT("Ot2"), 430, 0.9f, 0.75f, 0.04f, 1.0f, 1.9f, Keep, false},
		{TEXT("OtUzun"), 380, 0.7f, 0.65f, 0.05f, 0.9f, 1.7f, NearGrass, false},
		{TEXT("Hindiba1"), 60, 0.4f, 0.35f, 0.02f, 0.8f, 1.2f, NearGrass, false},
		{TEXT("Hindiba2"), 90, 0.4f, 0.4f, 0.06f, 0.8f, 1.3f, NearGrass, false},
		{TEXT("Yabani"), 90, 0.3f, 0.35f, 0.15f, 0.8f, 1.5f, NearGrass, false},
		{TEXT("Cakil1"), 110, 0.05f, 0.12f, 0.6f, 0.6f, 1.4f, NearGrass, false},
		{TEXT("Cakil2"), 110, 0.05f, 0.15f, 0.5f, 0.7f, 1.8f, Keep, false},
		{TEXT("Kaya1"), 26, 0.08f, 0.2f, 0.5f, 0.7f, 2.6f, Keep, true},
		{TEXT("Kaya2"), 26, 0.08f, 0.2f, 0.5f, 0.7f, 2.8f, Keep, true},
		{TEXT("Cali1"), 7, 0.1f, 0.3f, 0.1f, 0.5f, 1.1f, Keep, true},
		{TEXT("Cali2"), 9, 0.1f, 0.3f, 0.15f, 0.5f, 1.0f, Keep, true},
	};

	/** The noise M_Terrain paints its patches of grass with (TERRAIN_NOISE in Araclar/build_kit.py). */
	double Hash(double X, double Y)
	{
		FVector Q(FMath::Frac(X * 0.1031), FMath::Frac(Y * 0.1031), FMath::Frac(X * 0.1031));
		Q += FVector(Q | FVector(Q.Y + 33.33, Q.Z + 33.33, Q.X + 33.33));
		return FMath::Frac((Q.X + Q.Y) * Q.Z);
	}

	double Noise(const FVector2D& P)
	{
		const double X = FMath::FloorToDouble(P.X), Y = FMath::FloorToDouble(P.Y);
		const double U = FMath::SmoothStep(0.0, 1.0, P.X - X), V = FMath::SmoothStep(0.0, 1.0, P.Y - Y);
		return FMath::BiLerp(Hash(X, Y), Hash(X + 1, Y), Hash(X, Y + 1), Hash(X + 1, Y + 1), U, V);
	}

	/** 1 in the middle of a green patch, 0 on bare earth. */
	double Cover(const FVector2D& Metres)
	{
		const double Value = Noise(Metres * 0.045) * 0.5 + Noise(Metres * 0.21) * 0.32 + Noise(Metres * 1.1) * 0.18;
		return FMath::SmoothStep(0.47, 0.62, Value);
	}

	/** Flowers come in drifts this wide, one species to a drift. */
	constexpr double Drift = 13.0;

	/** Petal, then centre, linear. Nergis: cream petals around a yellow cup. Gelincik: red around black. */
	const float NergisColours[] = {0.86f, 0.84f, 0.72f, 0.9f, 0.52f, 0.03f};
	const float GelincikColours[] = {0.45f, 0.012f, 0.01f, 0.012f, 0.012f, 0.015f};

	FVector2D PlanPoint(const FJsonObject& Object)
	{
		return FVector2D(Object.GetNumberField(TEXT("x")), Object.GetNumberField(TEXT("z")));
	}

	TArray<FVector2D> PlanPoints(const FJsonObject& Root, const TCHAR* Field)
	{
		TArray<FVector2D> Points;
		const TArray<TSharedPtr<FJsonValue>>* Values = nullptr;
		if (!Root.TryGetArrayField(Field, Values))
		{
			return Points;
		}
		for (const TSharedPtr<FJsonValue>& Value : *Values)
		{
			const TSharedPtr<FJsonObject>* Object = nullptr;
			const TArray<TSharedPtr<FJsonValue>>* Pair = nullptr;
			if (Value->TryGetObject(Object))
			{
				Points.Add(PlanPoint(**Object));
			}
			else if (Value->TryGetArray(Pair) && Pair->Num() == 2)
			{
				Points.Add(FVector2D((*Pair)[0]->AsNumber(), (*Pair)[1]->AsNumber()));
			}
		}
		return Points;
	}

	bool InPolygon(const FVector2D& P, const TArray<FVector2D>& Polygon)
	{
		bool bInside = false;
		for (int32 I = 0, J = Polygon.Num() - 1; I < Polygon.Num(); J = I++)
		{
			const FVector2D& A = Polygon[I];
			const FVector2D& B = Polygon[J];
			if ((A.Y > P.Y) != (B.Y > P.Y) && P.X < (B.X - A.X) * (P.Y - A.Y) / (B.Y - A.Y) + A.X)
			{
				bInside = !bInside;
			}
		}
		return bInside;
	}

	/** 0 at From, 1 at To, eased; From may be the larger of the two. */
	double Step(double From, double To, double Value)
	{
		const double T = FMath::Clamp((Value - From) / (To - From), 0.0, 1.0);
		return T * T * (3 - 2 * T);
	}

	/** The same number for the same cell every time, so the meadow does not reshuffle when the player comes back. */
	int32 Seed(const FIntPoint& Cell, int32 Salt)
	{
		return HashCombine(HashCombine(GetTypeHash(Cell.X), GetTypeHash(Cell.Y)), GetTypeHash(Salt));
	}
}

bool USpringMeadow::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void USpringMeadow::OnWorldBeginPlay(UWorld& World)
{
	Super::OnWorldBeginPlay(World);
	FString Text;
	TSharedPtr<FJsonObject> Root;
	if (!FFileHelper::LoadFileToString(Text, *(FPaths::ProjectDir() / TEXT("Veri/harita.json")))
		|| !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), Root) || !Root.IsValid())
	{
		UE_LOG(LogMeadow, Warning, TEXT("Veri/harita.json could not be read, no meadow"));
		return;
	}
	River = Meadow::PlanPoints(*Root, TEXT("dicle"));
	Wall = Meadow::PlanPoints(*Root, TEXT("disSur"));
	const TSharedPtr<FJsonObject>* Hoyuk = nullptr;
	if (Root->TryGetObjectField(TEXT("hoyuk"), Hoyuk))
	{
		Mound = Meadow::PlanPoint(**Hoyuk);
		MoundRadius = (*Hoyuk)->GetNumberField(TEXT("r"));
	}
	// Loaded here and not in the constructor: what a class default holds can never be rebuilt by
	// Araclar/build_meadow.py in the same editor session. Config/DefaultGame.ini has the folder cooked.
	for (const Meadow::FSpecies& Kind : Meadow::Ground)
	{
		Species.Add(LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/Modeller/Doga/Yer/SM_Yer%s.SM_Yer%s"), Kind.Mesh, Kind.Mesh)));
	}
	Gelincik = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Modeller/Doga/SM_Flower.SM_Flower"));
	Nergis = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Modeller/Doga/SM_Nergis.SM_Nergis"));
	if (Species.Contains(nullptr) || !Gelincik || !Nergis || River.Num() < 2)
	{
		UE_LOG(LogMeadow, Warning, TEXT("Meadow meshes or the river are missing, no meadow"));
		return;
	}
	Holder = World.SpawnActor<AActor>();
	USceneComponent* HolderRoot = NewObject<USceneComponent>(Holder);
	HolderRoot->SetMobility(EComponentMobility::Static);
	Holder->SetRootComponent(HolderRoot);
	HolderRoot->RegisterComponent();
}

double USpringMeadow::Green(const FVector2D& Metres) const
{
	if (Meadow::InPolygon(Metres, Wall))
	{
		// Inside the walls everything is stone, but for the grass on the mound
		return FVector2D::Distance(Metres, Mound) < MoundRadius + 4 ? 0.8 : 0.0;
	}
	double ToRiver = TNumericLimits<double>::Max();
	for (int32 I = 0; I + 1 < River.Num(); ++I)
	{
		ToRiver = FMath::Min(ToRiver, FVector2D::Distance(Metres, FMath::ClosestPointOnSegment2D(Metres, River[I], River[I + 1])));
	}
	// Green on the valley floor, fading up the slope; mud and water by the channel
	return Meadow::Step(150, 60, ToRiver) * Meadow::Step(24, 34, ToRiver);
}

double USpringMeadow::Open(const FVector2D& Metres) const
{
	if (Meadow::InPolygon(Metres, Wall))
	{
		return 0.0;
	}
	double ToRiver = TNumericLimits<double>::Max();
	for (int32 I = 0; I + 1 < River.Num(); ++I)
	{
		ToRiver = FMath::Min(ToRiver, FVector2D::Distance(Metres, FMath::ClosestPointOnSegment2D(Metres, River[I], River[I + 1])));
	}
	return Meadow::Step(24, 34, ToRiver);
}

UInstancedStaticMeshComponent* USpringMeadow::Patch(UStaticMesh* Mesh, double DrawnWithin, int32 CustomFloats, bool bShadow)
{
	UInstancedStaticMeshComponent* Component = NewObject<UInstancedStaticMeshComponent>(Holder);
	Component->SetStaticMesh(Mesh);
	Component->SetMobility(EComponentMobility::Static);
	Component->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Component->SetGenerateOverlapEvents(false);
	Component->SetCanEverAffectNavigation(false);
	// A shadow under every blade costs more than the whole meadow
	Component->SetCastShadow(bShadow);
	// The sway is too small to see in the shadow, and following it would redraw the shadow map every frame
	Component->ShadowCacheInvalidationBehavior = EShadowCacheInvalidationBehavior::Static;
	// Nor may blades and pebbles darken the ground around them: in the shade that reads as black stains
	Component->bAffectDistanceFieldLighting = bShadow;
	Component->bAffectDynamicIndirectLighting = bShadow;
	// Past this nobody sees the wind move a blade
	Component->SetWorldPositionOffsetDisableDistance(2200);
	Component->SetCullDistances(0, FMath::RoundToInt32(DrawnWithin * 100));
	Component->SetNumCustomDataFloats(CustomFloats);
	Component->SetupAttachment(Holder->GetRootComponent());
	Component->RegisterComponent();
	return Component;
}

USpringMeadow::FCell USpringMeadow::Plant(const FIntPoint& Cell, const AActor* Player)
{
	const FVector2D Origin(Cell.X * Meadow::CellSize, Cell.Y * Meadow::CellSize);
	const double Spacing = Meadow::CellSize / (Meadow::Samples - 1);
	double Greens[Meadow::Samples][Meadow::Samples];
	double Opens[Meadow::Samples][Meadow::Samples];
	double Heights[Meadow::Samples][Meadow::Samples] = {};
	bool Grounds[Meadow::Samples][Meadow::Samples] = {};
	double Greenest = 0.0;
	for (int32 X = 0; X < Meadow::Samples; ++X)
	{
		for (int32 Y = 0; Y < Meadow::Samples; ++Y)
		{
			Greens[X][Y] = Green(Origin + FVector2D(X, Y) * Spacing);
			Opens[X][Y] = Open(Origin + FVector2D(X, Y) * Spacing);
			Greenest = FMath::Max3(Greenest, Greens[X][Y], Opens[X][Y]);
		}
	}
	// The city itself is paved: no need to look at the ground for those
	if (Greenest <= 0.0)
	{
		return {};
	}
	FCollisionQueryParams Query(SCENE_QUERY_STAT(Meadow), false, Player);
	// The river bank's paths and buildings are left out plant by plant: a 4 m grid is too coarse for them
	const UDicleKiyisi* Bank = GetWorld()->GetSubsystem<UDicleKiyisi>();
	if (Bank)
	{
		Query.AddIgnoredActor(Bank->Aktor());
	}
	// Only open, fairly level ground grows anything: not a roof, a wall, a street slab or a cliff
	const auto Look = [&](const FVector2D& In, double& OutHeight)
	{
		const FVector Above((Origin.X + In.X) * 100, (Origin.Y + In.Y) * 100, 6000);
		FHitResult Hit;
		const bool bGround = GetWorld()->LineTraceSingleByChannel(Hit, Above, Above - FVector(0, 0, 10000), ECC_WorldStatic, Query)
			&& Hit.ImpactNormal.Z > 0.75 && !Cast<UInstancedStaticMeshComponent>(Hit.GetComponent());
		OutHeight = Hit.ImpactPoint.Z;
		return bGround;
	};
	for (int32 X = 0; X < Meadow::Samples; ++X)
	{
		for (int32 Y = 0; Y < Meadow::Samples; ++Y)
		{
			if (Greens[X][Y] > 0.0 || Opens[X][Y] > 0.0)
			{
				Grounds[X][Y] = Look(FVector2D(X, Y) * Spacing, Heights[X][Y]);
			}
		}
	}
	const double Kept = Meadow::Share[Quality];

	struct FSpot
	{
		double Green = 0.0, Open = 0.0, Height = 0.0;
		/** All four samples around it are ground. Where only some are, at the foot of a wall, the plant has to look for itself. */
		bool bSure = false;
	};
	const auto At = [&](const FVector2D& In)
	{
		FSpot Spot;
		const int32 X = FMath::Min(int32(In.X / Spacing), Meadow::Samples - 2);
		const int32 Y = FMath::Min(int32(In.Y / Spacing), Meadow::Samples - 2);
		const double U = In.X / Spacing - X, V = In.Y / Spacing - Y;
		const int32 Found = Grounds[X][Y] + Grounds[X + 1][Y] + Grounds[X][Y + 1] + Grounds[X + 1][Y + 1];
		if (Found == 0)
		{
			return Spot;
		}
		const double Corners[] = {Heights[X][Y], Heights[X + 1][Y], Heights[X][Y + 1], Heights[X + 1][Y + 1]};
		// A drop between samples (the edge of the mound) has no height in between worth blending: plants there would float or be buried
		Spot.bSure = Found == 4 && *Algo::MaxElement(Corners) - *Algo::MinElement(Corners) <= Spacing * 100;
		Spot.Green = FMath::BiLerp(Greens[X][Y], Greens[X + 1][Y], Greens[X][Y + 1], Greens[X + 1][Y + 1], U, V);
		Spot.Open = FMath::BiLerp(Opens[X][Y], Opens[X + 1][Y], Opens[X][Y + 1], Opens[X + 1][Y + 1], U, V);
		Spot.Height = FMath::BiLerp(Heights[X][Y], Heights[X + 1][Y], Heights[X][Y + 1], Heights[X + 1][Y + 1], U, V);
		return Spot;
	};
	const auto Free = [&](const FVector2D& In, FSpot& Spot)
	{
		return !(Bank && Bank->Kapali(Origin + In)) && (Spot.bSure || Look(In, Spot.Height));
	};
	const auto Stand = [&](FRandomStream& Random, const FVector2D& In, double Height, double Small, double Large)
	{
		const FVector Where((Origin.X + In.X) * 100, (Origin.Y + In.Y) * 100, Height);
		return FTransform(FRotator(0, Random.FRandRange(0.f, 360.f), 0), Where, FVector(Random.FRandRange(Small, Large)));
	};

	FCell Planted;
	for (int32 K = 0; K < Species.Num(); ++K)
	{
		const Meadow::FSpecies& Kind = Meadow::Ground[K];
		TArray<FTransform> Places;
		FRandomStream Random(Meadow::Seed(Cell, 10 + K));
		for (int32 I = 0; I < FMath::RoundToInt32(Kind.PerCell * Kept); ++I)
		{
			const FVector2D In(Random.FRand() * Meadow::CellSize, Random.FRand() * Meadow::CellSize);
			const double Luck = Random.FRand();
			FSpot Spot = At(In);
			if (Luck >= FMath::Max3(Kind.Lush, Kind.Patch, Kind.Bare))
			{
				continue;
			}
			const double Wild = FMath::Lerp(double(Kind.Bare), double(Kind.Patch), Spot.Open > 0.0 ? Meadow::Cover(Origin + In) : 0.0) * Spot.Open;
			if (Luck < FMath::Lerp(Wild, double(Kind.Lush), Spot.Green) && Free(In, Spot))
			{
				Places.Add(Stand(Random, In, Spot.Height, Kind.Small, Kind.Large));
			}
		}
		if (Places.Num() > 0)
		{
			UInstancedStaticMeshComponent* Plants = Patch(Species[K], Kind.DrawnWithin, 0, Kind.bShadow);
			Plants->AddInstances(Places, false, true);
			Planted.Patches.Add(Plants);
		}
	}
	TArray<FTransform> Blooms[2];
	FRandomStream Bloom(Meadow::Seed(Cell, 2));
	for (int32 I = 0; I < FMath::RoundToInt32(Meadow::FlowersPerCell * Kept); ++I)
	{
		const FVector2D In(Bloom.FRand() * Meadow::CellSize, Bloom.FRand() * Meadow::CellSize);
		const double Luck = Bloom.FRand();
		// Which drift the spot falls in decides the species; four drifts in ten have no flowers at all
		const FVector2D World = Origin + In;
		const int32 DriftSeed = Meadow::Seed(FIntPoint(FMath::FloorToInt32(World.X / Meadow::Drift), FMath::FloorToInt32(World.Y / Meadow::Drift)), 3);
		const double Kind = FRandomStream(DriftSeed).FRand();
		FSpot Spot = At(In);
		// Outside the meadow they keep to the green patches, and there are fewer of them
		const double Growth = FMath::Max(Spot.Green, Spot.Open > 0.0 && Luck < 0.3 ? Spot.Open * Meadow::Cover(World) : 0.0);
		if (Kind < 0.4 || Luck >= Growth || !Free(In, Spot))
		{
			continue;
		}
		const bool bNergis = Kind < 0.72;
		Blooms[bNergis].Add(Stand(Bloom, In, Spot.Height, bNergis ? 0.8 : 0.95, bNergis ? 1.15 : 1.4));
	}

	for (const bool bNergis : {false, true})
	{
		const TArray<FTransform>& Places = Blooms[bNergis];
		if (Places.Num() == 0)
		{
			continue;
		}
		UInstancedStaticMeshComponent* Flowers = Patch(bNergis ? Nergis : Gelincik, Meadow::Keep, 6, false);
		Flowers->AddInstances(Places, false, true);
		for (int32 I = 0; I < Places.Num(); ++I)
		{
			Flowers->SetCustomData(I, MakeArrayView(bNergis ? Meadow::NergisColours : Meadow::GelincikColours, 6), I == Places.Num() - 1);
		}
		Planted.Patches.Add(Flowers);
	}
	return Planted;
}

void USpringMeadow::Clear(FCell& Cell)
{
	for (const TWeakObjectPtr<UInstancedStaticMeshComponent>& Patch : Cell.Patches)
	{
		if (Patch.IsValid())
		{
			Patch->DestroyComponent();
		}
	}
}

void USpringMeadow::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	SinceLook += DeltaSeconds;
	const APlayerController* Controller = Holder ? GetWorld()->GetFirstPlayerController() : nullptr;
	const APawn* Player = Controller ? Controller->GetPawn() : nullptr;
	if (!Player || SinceLook < 0.2f)
	{
		return;
	}
	SinceLook = 0.f;
	static const IConsoleVariable* Foliage = IConsoleManager::Get().FindConsoleVariable(TEXT("sg.FoliageQuality"));
	const int32 Wanted = FMath::Clamp(Foliage ? Foliage->GetInt() : 3, 0, 3);
	if (Wanted != Quality)
	{
		// Grown at another density: everything goes and comes back a cell a look, like ground walked into
		for (TPair<FIntPoint, FCell>& Cell : Cells)
		{
			Clear(Cell.Value);
		}
		Cells.Reset();
		Quality = Wanted;
	}
	// Around the camera, not the player: a cutscene may look at a place the player is far from
	const FVector Eye = Controller->PlayerCameraManager ? Controller->PlayerCameraManager->GetCameraLocation() : Player->GetActorLocation();
	const FVector2D Here(Eye.X / 100, Eye.Y / 100);
	const auto Away = [&Here](const FIntPoint& Cell)
	{
		return FVector2D::Distance(Here, FVector2D(Cell.X + 0.5, Cell.Y + 0.5) * Meadow::CellSize);
	};
	for (auto It = Cells.CreateIterator(); It; ++It)
	{
		if (Away(It.Key()) > Meadow::Keep)
		{
			Clear(It.Value());
			It.RemoveCurrent();
		}
	}
	// One planted cell a look, the closest first: planting a ring of them in one frame would be felt.
	// Bare cells cost nothing and are all settled at once.
	const FIntPoint Home(FMath::FloorToInt32(Here.X / Meadow::CellSize), FMath::FloorToInt32(Here.Y / Meadow::CellSize));
	const int32 Ring = FMath::CeilToInt32(Meadow::Reach / Meadow::CellSize);
	TArray<FIntPoint> Missing;
	for (int32 X = -Ring; X <= Ring; ++X)
	{
		for (int32 Y = -Ring; Y <= Ring; ++Y)
		{
			const FIntPoint Cell = Home + FIntPoint(X, Y);
			if (Away(Cell) <= Meadow::Reach && !Cells.Contains(Cell))
			{
				Missing.Add(Cell);
			}
		}
	}
	Missing.Sort([&Away](const FIntPoint& A, const FIntPoint& B) { return Away(A) < Away(B); });
	for (const FIntPoint& Cell : Missing)
	{
		const FCell& Planted = Cells.Add(Cell, Plant(Cell, Player));
		if (Planted.Patches.Num() > 0)
		{
			break;
		}
	}
}
