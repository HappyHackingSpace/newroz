#include "SpringMeadow.h"

#include "Algo/MaxElement.h"
#include "Algo/MinElement.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "DicleKiyisi.h"
#include "Dom/JsonObject.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "HevselBahceleri.h"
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
	constexpr double NearGrass = 34.0;
	/** Height and greenness are sampled on a grid across the cell and blended in between. */
	constexpr int32 Samples = 7;

	/** Plants on a full cell at the highest foliage level. */
	constexpr int32 TuftsPerCell = 760;
	constexpr int32 FlowersPerCell = 120;
	/** Share of plants kept at foliage levels 0 to 3: a weak phone draws a quarter of them. */
	constexpr double Share[] = {0.25, 0.5, 0.75, 1.0};
	/** Seven in ten tufts are only drawn close by. */
	constexpr double NearShare = 0.7;

	/** Flowers come in drifts this wide, one species to a drift. */
	constexpr double Drift = 13.0;

	/** Petal, then centre, linear. Nergis: cream petals around a yellow cup. Gelincik: red around black. */
	const float Nergis[] = {0.86f, 0.84f, 0.72f, 0.9f, 0.52f, 0.03f};
	const float Gelincik[] = {0.45f, 0.012f, 0.01f, 0.012f, 0.012f, 0.015f};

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
	Tuft = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Modeller/Doga/SM_GrassTuft.SM_GrassTuft"));
	Flower = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Modeller/Doga/SM_Flower.SM_Flower"));
	if (!Tuft || !Flower || River.Num() < 2)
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

UInstancedStaticMeshComponent* USpringMeadow::Patch(UStaticMesh* Mesh, double DrawnWithin, int32 CustomFloats)
{
	UInstancedStaticMeshComponent* Component = NewObject<UInstancedStaticMeshComponent>(Holder);
	Component->SetStaticMesh(Mesh);
	Component->SetMobility(EComponentMobility::Static);
	Component->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Component->SetGenerateOverlapEvents(false);
	Component->SetCanEverAffectNavigation(false);
	// A shadow under every blade costs more than the whole meadow
	Component->SetCastShadow(false);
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
	double Heights[Meadow::Samples][Meadow::Samples] = {};
	double Greenest = 0.0;
	for (int32 X = 0; X < Meadow::Samples; ++X)
	{
		for (int32 Y = 0; Y < Meadow::Samples; ++Y)
		{
			Greens[X][Y] = Green(Origin + FVector2D(X, Y) * Spacing);
			Greenest = FMath::Max(Greenest, Greens[X][Y]);
		}
	}
	// Most cells around the city are bare: no need to look at the ground for those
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
	for (int32 X = 0; X < Meadow::Samples; ++X)
	{
		for (int32 Y = 0; Y < Meadow::Samples; ++Y)
		{
			if (Greens[X][Y] <= 0.0)
			{
				continue;
			}
			const FVector Above = FVector((Origin.X + X * Spacing) * 100, (Origin.Y + Y * Spacing) * 100, 6000);
			FHitResult Hit;
			// Only open, fairly level ground grows anything: not a roof, a wall, a street slab or a cliff
			const bool bGround = GetWorld()->LineTraceSingleByChannel(Hit, Above, Above - FVector(0, 0, 10000), ECC_WorldStatic, Query)
				&& Hit.ImpactNormal.Z > 0.75 && !Cast<UInstancedStaticMeshComponent>(Hit.GetComponent());
			Greens[X][Y] = bGround ? Greens[X][Y] : 0.0;
			Heights[X][Y] = Hit.ImpactPoint.Z;
		}
	}
	const double Kept = Meadow::Share[Quality];
	const UHevselBahceleri* Gardens = GetWorld()->GetSubsystem<UHevselBahceleri>();

	// Blends the four samples around a spot; a plant next to a sample with no ground is left out
	const auto At = [&](const FVector2D& In, double& OutGreen, double& OutHeight)
	{
		const int32 X = FMath::Min(int32(In.X / Spacing), Meadow::Samples - 2);
		const int32 Y = FMath::Min(int32(In.Y / Spacing), Meadow::Samples - 2);
		const double U = In.X / Spacing - X, V = In.Y / Spacing - Y;
		const double Lowest = FMath::Min(FMath::Min(Greens[X][Y], Greens[X + 1][Y]), FMath::Min(Greens[X][Y + 1], Greens[X + 1][Y + 1]));
		const double Corners[] = {Heights[X][Y], Heights[X + 1][Y], Heights[X][Y + 1], Heights[X + 1][Y + 1]};
		// A drop between samples (the edge of the mound) has no height in between worth blending: plants there would float or be buried
		const bool bStep = *Algo::MaxElement(Corners) - *Algo::MinElement(Corners) > Spacing * 100;
		OutGreen = Lowest <= 0.0 || bStep ? 0.0 : FMath::BiLerp(Greens[X][Y], Greens[X + 1][Y], Greens[X][Y + 1], Greens[X + 1][Y + 1], U, V);
		OutHeight = FMath::BiLerp(Heights[X][Y], Heights[X + 1][Y], Heights[X][Y + 1], Heights[X + 1][Y + 1], U, V);
		// No wild grass in the vegetable plots, the channels and the dirt roads
		OutGreen = Gardens && Gardens->Kapali(Origin + In) ? 0.0 : OutGreen;
	};
	const auto Stand = [&](FRandomStream& Random, const FVector2D& In, double Height, double Small, double Large)
	{
		const FVector Where((Origin.X + In.X) * 100, (Origin.Y + In.Y) * 100, Height);
		return FTransform(FRotator(0, Random.FRandRange(0.f, 360.f), 0), Where, FVector(Random.FRandRange(Small, Large)));
	};

	TArray<FTransform> Near, Far, Blooms;
	TArray<const float*> Colours;
	FRandomStream Grass(Meadow::Seed(Cell, 1));
	for (int32 I = 0; I < FMath::RoundToInt32(Meadow::TuftsPerCell * Kept); ++I)
	{
		const FVector2D In(Grass.FRand() * Meadow::CellSize, Grass.FRand() * Meadow::CellSize);
		const bool bNear = Grass.FRand() < Meadow::NearShare;
		const double Luck = Grass.FRand();
		double Growth, Height;
		At(In, Growth, Height);
		if (Luck < Growth && !(Bank && Bank->Kapali(Origin + In)))
		{
			(bNear ? Near : Far).Add(Stand(Grass, In, Height, 0.9, 1.7));
		}
	}
	FRandomStream Bloom(Meadow::Seed(Cell, 2));
	for (int32 I = 0; I < FMath::RoundToInt32(Meadow::FlowersPerCell * Kept); ++I)
	{
		const FVector2D In(Bloom.FRand() * Meadow::CellSize, Bloom.FRand() * Meadow::CellSize);
		const double Luck = Bloom.FRand();
		// Which drift the spot falls in decides the species; four drifts in ten have no flowers at all
		const FVector2D World = Origin + In;
		const int32 DriftSeed = Meadow::Seed(FIntPoint(FMath::FloorToInt32(World.X / Meadow::Drift), FMath::FloorToInt32(World.Y / Meadow::Drift)), 3);
		const double Kind = FRandomStream(DriftSeed).FRand();
		double Growth, Height;
		At(In, Growth, Height);
		if (Kind < 0.4 || Luck >= Growth || (Bank && Bank->Kapali(World)))
		{
			continue;
		}
		const bool bNergis = Kind < 0.72;
		Blooms.Add(Stand(Bloom, In, Height, bNergis ? 0.8 : 0.95, bNergis ? 1.15 : 1.4));
		Colours.Add(bNergis ? Meadow::Nergis : Meadow::Gelincik);
	}

	FCell Planted;
	if (Near.Num() > 0)
	{
		Planted.Near = Patch(Tuft, Meadow::NearGrass, 0);
		Planted.Near->AddInstances(Near, false, true);
	}
	if (Far.Num() > 0)
	{
		Planted.Far = Patch(Tuft, Meadow::Keep, 0);
		Planted.Far->AddInstances(Far, false, true);
	}
	if (Blooms.Num() > 0)
	{
		UInstancedStaticMeshComponent* Flowers = Patch(Flower, Meadow::Keep, 6);
		Flowers->AddInstances(Blooms, false, true);
		for (int32 I = 0; I < Colours.Num(); ++I)
		{
			Flowers->SetCustomData(I, MakeArrayView(Colours[I], 6), I == Colours.Num() - 1);
		}
		Planted.Flowers = Flowers;
	}
	return Planted;
}

void USpringMeadow::Clear(FCell& Cell)
{
	for (const TWeakObjectPtr<UInstancedStaticMeshComponent>& Patch : {Cell.Near, Cell.Far, Cell.Flowers})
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
	const FVector2D Here(Player->GetActorLocation().X / 100, Player->GetActorLocation().Y / 100);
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
		if (Planted.Near.IsValid() || Planted.Far.IsValid() || Planted.Flowers.IsValid())
		{
			break;
		}
	}
}
