#if WITH_DEV_AUTOMATION_TESTS

#include "Components/InstancedStaticMeshComponent.h"
#include "Dom/JsonObject.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInterface.h"
#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "SurCity.h"
#include "SurKit.h"
#include "SurPlan.h"
#include "SurWalls.h"

namespace
{
	constexpr EAutomationTestFlags TestFlags = EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter;

	/** A world of its own, so a test builds and measures without touching the open level. */
	struct FTestWorld
	{
		UWorld* World;

		FTestWorld()
			: World(UWorld::CreateWorld(EWorldType::Game, false))
		{
			GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
		}

		~FTestWorld()
		{
			GEngine->DestroyWorldContext(World);
			World->DestroyWorld(false);
		}
	};

	/** The kit as Araclar/haritayi_kur.py sets it up, without surfaces: the tests measure shapes. */
	FSurKitSettings KitSettings()
	{
		FSurKitSettings Settings;
		const TPair<FName, const TCHAR*> Meshes[] = {
			{SurPart::Cube, TEXT("/Engine/BasicShapes/Cube.Cube")},
			{SurPart::Cylinder, TEXT("/Engine/BasicShapes/Cylinder.Cylinder")},
			{SurPart::ArchHead, TEXT("/Game/Modeller/Kit/SM_ArchHead.SM_ArchHead")},
			{SurPart::Cone, TEXT("/Engine/BasicShapes/Cone.Cone")},
			{SurPart::Sphere, TEXT("/Engine/BasicShapes/Sphere.Sphere")},
			{SurPart::Pyramid, TEXT("/Game/Modeller/Kit/SM_Pyramid.SM_Pyramid")},
			{SurPart::Dome, TEXT("/Game/Modeller/Kit/SM_Dome.SM_Dome")},
			{SurPart::Gable, TEXT("/Game/Modeller/Kit/SM_Gable.SM_Gable")},
			{SurPart::Crown, TEXT("/Game/Modeller/Kit/SM_Crown.SM_Crown")},
		};
		for (const TPair<FName, const TCHAR*>& Mesh : Meshes)
		{
			Settings.Parts.Add(Mesh.Key, LoadObject<UStaticMesh>(nullptr, Mesh.Value));
		}
		return Settings;
	}

	TSharedPtr<FJsonObject> MapData()
	{
		FString Text;
		TSharedPtr<FJsonObject> Data;
		if (FFileHelper::LoadFileToString(Text, *(FPaths::ProjectDir() / TEXT("Veri/harita.json"))))
		{
			FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), Data);
		}
		return Data;
	}

	FVector2D Point(const TSharedPtr<FJsonValue>& Pair)
	{
		const TArray<TSharedPtr<FJsonValue>>& Values = Pair->AsArray();
		return FVector2D(Values[0]->AsNumber(), Values[1]->AsNumber());
	}

	FVector2D PlaceAt(const TSharedPtr<FJsonObject>& Place)
	{
		return FVector2D(Place->GetNumberField(TEXT("x")), Place->GetNumberField(TEXT("z")));
	}

	/** The plan the map script gives the walls and the city, read from the same file. */
	FSurPlan RealPlan(const FJsonObject& Data)
	{
		FSurPlan Plan;
		for (const TSharedPtr<FJsonValue>& Corner : Data.GetArrayField(TEXT("disSur")))
		{
			Plan.OuterWall.Add(Point(Corner));
		}
		for (const TSharedPtr<FJsonValue>& Tower : Data.GetArrayField(TEXT("buyukBurclar")))
		{
			Plan.MajorTowers.Add(int32(Tower->AsNumber()));
		}
		for (const TSharedPtr<FJsonValue>& Gate : Data.GetArrayField(TEXT("kapilar")))
		{
			Plan.GateEdges.Add(Gate->AsObject()->GetIntegerField(TEXT("edge")));
		}
		Plan.GateWidth = Data.GetNumberField(TEXT("kapiGenisligi"));
		for (const TSharedPtr<FJsonValue>& Corner : Data.GetArrayField(TEXT("ickaleSuru")))
		{
			Plan.CitadelWall.Add(Point(Corner));
		}
		const TSharedPtr<FJsonObject>& CitadelGate = Data.GetObjectField(TEXT("ickaleKapisi"));
		Plan.CitadelGate = PlaceAt(CitadelGate);
		for (const TSharedPtr<FJsonValue>& Corner : Data.GetArrayField(TEXT("ickaleAlani")))
		{
			Plan.CitadelArea.Add(Point(Corner));
		}
		Plan.MoundHeight = Data.GetObjectField(TEXT("hoyuk"))->GetNumberField(TEXT("h"));
		for (const TSharedPtr<FJsonValue>& Value : Data.GetArrayField(TEXT("yollar")))
		{
			const TSharedPtr<FJsonObject>& Road = Value->AsObject();
			FSurRoad& Added = Plan.Roads.AddDefaulted_GetRef();
			Added.From = PlaceAt(Road->GetObjectField(TEXT("from")));
			Added.To = PlaceAt(Road->GetObjectField(TEXT("to")));
			Added.Width = Road->GetNumberField(TEXT("width"));
		}
		for (const auto& Place : Data.GetObjectField(TEXT("yerler"))->Values)
		{
			Plan.Places.Add(FName(*FString(Place.Key)), PlaceAt(Place.Value->AsObject()));
		}
		return Plan;
	}

	bool Inside(const TArray<FVector2D>& Polygon, const FVector2D& P)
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

	/**
	 * The solid kit instances of an actor as boxes, and whether someone Kawa's size can stand at a
	 * spot. Measured from the instances, not traced: it holds without physics and without a frame.
	 */
	struct FSolids
	{
		struct FBox
		{
			FTransform Frame;
			FVector Half;
			/** A tower is round: taken for a square it would close a gate that runs askew past it. */
			bool bRound = false;
		};
		TArray<FBox> Boxes;

		explicit FSolids(const AActor& Actor)
		{
			TInlineComponentArray<UInstancedStaticMeshComponent*> Components(&Actor);
			for (const UInstancedStaticMeshComponent* Component : Components)
			{
				if (Component->GetCollisionEnabled() == ECollisionEnabled::NoCollision)
				{
					continue;
				}
				const bool bRound = Component->GetStaticMesh() && Component->GetStaticMesh()->GetName() == TEXT("Cylinder");
				for (int32 I = 0; I < Component->GetInstanceCount(); ++I)
				{
					FTransform Frame;
					Component->GetInstanceTransform(I, Frame, true);
					// Kit meshes are a metre across
					const FVector Half = Frame.GetScale3D().GetAbs() * 50.0;
					Frame.SetScale3D(FVector::OneVector);
					Boxes.Add({Frame, Half, bRound});
				}
			}
		}

		/** Plan position in metres. Feet is the height of the floor there, Step how far above it a solid still is a step (cm). */
		bool Blocked(const FVector2D& At, double Feet = 0, double Step = 30.0) const
		{
			constexpr double Radius = 42.0;
			const double Knee = Feet + Step, Head = Feet + 190.0;
			for (const FBox& Box : Boxes)
			{
				const FVector Local = Box.Frame.InverseTransformPosition(FSurPlan::ToWorld(At));
				const double Bottom = Box.Frame.GetLocation().Z - Box.Half.Z;
				const double Top = Box.Frame.GetLocation().Z + Box.Half.Z;
				const bool bNear = Box.bRound
					? Local.Size2D() < FMath::Max(Box.Half.X, Box.Half.Y) + Radius
					: FMath::Abs(Local.X) < Box.Half.X + Radius && FMath::Abs(Local.Y) < Box.Half.Y + Radius;
				if (Top > Knee && Bottom < Head && bNear)
				{
					return true;
				}
			}
			return false;
		}

		/** Height of the floor under a spot for someone whose feet are at Feet: the highest solid that can be stepped on, or the ground (cm). */
		double Floor(const FVector2D& At, double Feet) const
		{
			double Height = 0;
			for (const FBox& Box : Boxes)
			{
				const FVector Local = Box.Frame.InverseTransformPosition(FSurPlan::ToWorld(At));
				const double Top = Box.Frame.GetLocation().Z + Box.Half.Z;
				if (Top <= Feet + 45.0 && FMath::Abs(Local.X) < Box.Half.X && FMath::Abs(Local.Y) < Box.Half.Y)
				{
					Height = FMath::Max(Height, Top);
				}
			}
			return Height;
		}

		/** Walks through the points and returns how many of them were reached; Feet ends at the height of the last floor. */
		int32 Walk(const TArray<FVector2D>& Path, double& Feet) const
		{
			for (int32 I = 0; I + 1 < Path.Num(); ++I)
			{
				const int32 Steps = FMath::CeilToInt32(FVector2D::Distance(Path[I], Path[I + 1]) / 0.1);
				for (int32 K = 1; K <= Steps; ++K)
				{
					const FVector2D At = FMath::Lerp(Path[I], Path[I + 1], double(K) / Steps);
					const double Next = Floor(At, Feet);
					// Going up a stair, the step after the next one is already within reach of the body
					if (Next < Feet - 45.0 || Blocked(At, Next, 62.0))
					{
						return I + 1;
					}
					Feet = Next;
				}
			}
			return Path.Num();
		}

		bool BlockedBetween(const FVector2D& From, const FVector2D& To) const
		{
			const int32 Steps = FMath::CeilToInt32(FVector2D::Distance(From, To) / 0.2);
			for (int32 I = 0; I <= Steps; ++I)
			{
				if (Blocked(FMath::Lerp(From, To, double(I) / Steps)))
				{
					return true;
				}
			}
			return false;
		}
	};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSurPlaceTest, "Newroz.Sur.Place", TestFlags)
bool FSurPlaceTest::RunTest(const FString&)
{
	FTestWorld Scene;
	const FSurKitSettings Settings = KitSettings();
	AActor* Owner = Scene.World->SpawnActor<AActor>();
	FSurKit Kit(Owner, Settings);

	const FSurPlace Straight{Kit, 10, 20, 0, 0};
	TestEqual(TEXT("local x and z add to the place"), Straight.Ground(1, 2), FVector2D(11, 22));
	TestEqual(TEXT("metres become centimetres, plan z becomes Unreal y, y becomes height"), Straight.At(1, 3, 2), FVector(1100, 2200, 300));

	const FSurPlace Turned{Kit, 10, 20, UE_HALF_PI, 0};
	TestTrue(TEXT("a quarter turn points the front (local +z) along plan +x, as three.js does"),
		Turned.Ground(0, 1).Equals(FVector2D(11, 20), 1e-6));

	TestTrue(TEXT("a cube on the ground blocks"), Kit.IsSolid(SurPart::Cube, 0));
	TestFalse(TEXT("a cube above reach does not"), Kit.IsSolid(SurPart::Cube, Settings.SolidBelow));
	TestFalse(TEXT("an arch head never does"), Kit.IsSolid(SurPart::ArchHead, 0));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSurKitPoolsTest, "Newroz.Sur.KitPools", TestFlags)
bool FSurKitPoolsTest::RunTest(const FString&)
{
	FTestWorld Scene;
	const FSurKitSettings Settings = KitSettings();
	AActor* Owner = Scene.World->SpawnActor<AActor>();
	const auto Cube = [](double X, double Size) { return FTransform(FRotator::ZeroRotator, FVector(X, 0, 0), FVector(Size)); };
	const auto Counts = [Owner]
	{
		TArray<int32> Result;
		TInlineComponentArray<UInstancedStaticMeshComponent*> Components(Owner);
		for (const UInstancedStaticMeshComponent* Component : Components)
		{
			Result.Add(Component->GetInstanceCount());
		}
		Result.Sort();
		return Result;
	};
	{
		FSurKit Kit(Owner, Settings);
		Kit.Add(SurPart::Cube, "Basalt", Cube(100, 4), true);
		Kit.Add(SurPart::Cube, "Basalt", Cube(200, 4), true);
		// Another cell, another surface, no collision and a detail each split off a component
		Kit.Add(SurPart::Cube, "Basalt", Cube(100 + Settings.CellSize, 4), true);
		Kit.Add(SurPart::Cube, "Wood", Cube(100, 4), true);
		Kit.Add(SurPart::Cube, "Basalt", Cube(100, 4), false);
		Kit.Add(SurPart::Cube, "Basalt", Cube(100, 0.5), true);
		Kit.Finish();
	}
	// What is drawn and what blocks, not how the kit pools them: collision may sit in components of its own
	int32 Drawn = 0, Blocking = 0, Seen = 0;
	TInlineComponentArray<UInstancedStaticMeshComponent*> Components(Owner);
	for (const UInstancedStaticMeshComponent* Component : Components)
	{
		Blocking += Component->GetCollisionEnabled() != ECollisionEnabled::NoCollision ? Component->GetInstanceCount() : 0;
		if (!Component->IsVisible())
		{
			continue;
		}
		++Seen;
		Drawn += Component->GetInstanceCount();
		FTransform First;
		Component->GetInstanceTransform(0, First);
		const bool bDetail = First.GetScale3D().GetAbsMax() <= 1.0;
		TestEqual(TEXT("only details skip shadows"), Component->CastShadow != 0, !bDetail);
	}
	TestEqual(TEXT("every part is drawn once"), Drawn, 6);
	TestEqual(TEXT("every solid part blocks once"), Blocking, 5);
	TestTrue(TEXT("another cell, another surface and a detail are drawn by components of their own"), Seen >= 4);
	{
		FSurKit Kit(Owner, Settings);
		Kit.Add(SurPart::Cube, "Basalt", Cube(100, 4), true);
		Kit.Finish();
	}
	TestEqual(TEXT("a second build replaces the first"), Counts(), TArray<int32>({1}));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSurPlanDataTest, "Newroz.Sur.PlanData", TestFlags)
bool FSurPlanDataTest::RunTest(const FString&)
{
	const TSharedPtr<FJsonObject> Data = MapData();
	if (!TestTrue(TEXT("Veri/harita.json parses"), Data.IsValid()))
	{
		return false;
	}
	const FSurPlan Plan = RealPlan(*Data);
	TestTrue(TEXT("the outer wall is a polygon"), Plan.OuterWall.Num() >= 3);
	TestEqual(TEXT("four gates"), Plan.GateEdges.Num(), 4);
	for (const int32 Edge : Plan.GateEdges)
	{
		TestTrue(FString::Printf(TEXT("gate edge %d is a wall edge"), Edge), Plan.OuterWall.IsValidIndex(Edge));
	}
	for (const int32 Corner : Plan.MajorTowers)
	{
		TestTrue(FString::Printf(TEXT("major tower %d is a wall corner"), Corner), Plan.OuterWall.IsValidIndex(Corner));
	}
	const TSharedPtr<FJsonObject>& Places = Data->GetObjectField(TEXT("yerler"));
	for (const TCHAR* Name : {TEXT("dortYol"), TEXT("demirhane"), TEXT("uluCami")})
	{
		if (TestTrue(FString::Printf(TEXT("the plan knows %s"), Name), Places->HasField(Name)))
		{
			const TSharedPtr<FJsonObject>& Place = Places->GetObjectField(Name);
			TestTrue(FString::Printf(TEXT("%s is inside the walls"), Name),
				Inside(Plan.OuterWall, FVector2D(Place->GetNumberField(TEXT("x")), Place->GetNumberField(TEXT("z")))));
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSurWallsTest, "Newroz.Sur.Walls", TestFlags)
bool FSurWallsTest::RunTest(const FString&)
{
	const TSharedPtr<FJsonObject> Data = MapData();
	if (!TestTrue(TEXT("Veri/harita.json parses"), Data.IsValid()))
	{
		return false;
	}
	FTestWorld Scene;
	ASurWalls* Walls = Scene.World->SpawnActor<ASurWalls>();
	Walls->Plan = RealPlan(*Data);
	Walls->Kit = KitSettings();
	Walls->Rebuild();

	const FSolids Solids(*Walls);
	TestTrue(TEXT("the walls are solid"), Solids.Boxes.Num() > 100);

	constexpr double Reach = 14.0;
	// Someone walking in a metre and a half off the middle of the arch still gets through: the gate is not a slit
	constexpr double Aside = 1.5;
	const auto Walk = [&](const TCHAR* Name, int32 Edge, const FVector2D& A, const FVector2D& B, const FVector2D* Gate)
	{
		const FVector2D Along = (B - A).GetSafeNormal();
		const FVector2D Across(-Along.Y, Along.X);
		const double Length = FVector2D::Distance(A, B);
		const double GateAt = Gate ? FVector2D::DotProduct(*Gate - A, Along) : 0.0;
		const auto Open = [&](double Metres)
		{
			const FVector2D Spot = A + Along * Metres;
			return !Solids.BlockedBetween(Spot - Across * Reach, Spot + Across * Reach);
		};
		if (Gate)
		{
			for (const double Off : {-Aside, 0.0, Aside})
			{
				TestTrue(FString::Printf(TEXT("the gate on %s edge %d can be walked through %.1f m off its middle"), Name, Edge, Off), Open(GateAt + Off));
			}
		}
		// Every step along the edge, not a few samples: a tower alone must not pass for a missing stretch of wall
		int32 Gaps = 0;
		for (double Metres = 0; Metres <= Length; Metres += 1.5)
		{
			const bool bInGate = Gate && FMath::Abs(Metres - GateAt) < Walls->Plan.GateWidth / 2 + 0.5;
			Gaps += !bInGate && Open(Metres) ? 1 : 0;
		}
		TestEqual(FString::Printf(TEXT("places where the wall on %s edge %d can be crossed"), Name, Edge), Gaps, 0);
	};
	const TArray<FVector2D>& Wall = Walls->Plan.OuterWall;
	for (int32 Edge = 0; Edge < Wall.Num(); ++Edge)
	{
		const FVector2D& A = Wall[Edge];
		const FVector2D& B = Wall[(Edge + 1) % Wall.Num()];
		const FVector2D Middle = (A + B) / 2;
		Walk(TEXT("outer"), Edge, A, B, Walls->Plan.GateEdges.Contains(Edge) ? &Middle : nullptr);
	}
	// The citadel's wall is an open line with its one gate somewhere along it
	const TArray<FVector2D>& Keep = Walls->Plan.CitadelWall;
	int32 KeepGates = 0;
	for (int32 Edge = 0; Edge + 1 < Keep.Num(); ++Edge)
	{
		const FVector2D& Gate = Walls->Plan.CitadelGate;
		const bool bGate = FVector2D::Distance(Gate, FMath::ClosestPointOnSegment2D(Gate, Keep[Edge], Keep[Edge + 1])) <= SurWall::CitadelThickness;
		KeepGates += bGate;
		Walk(TEXT("citadel"), Edge, Keep[Edge], Keep[Edge + 1], bGate ? &Gate : nullptr);
	}
	TestEqual(TEXT("gates in the citadel wall"), KeepGates, Keep.Num() > 1 ? 1 : 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSurPiecesTest, "Newroz.Sur.Pieces", TestFlags)
bool FSurPiecesTest::RunTest(const FString&)
{
	// Nothing in the map refers to these, so a missing one shows up nowhere but on the walls
	const FName Pieces[] = {SurPart::Quoin, SurPart::Cornice, SurPart::Plinth, SurPart::Corbels, SurPart::Coping, SurPart::Eave, SurPart::ArchRing,
		SurPart::Window, SurPart::WindowBars, SurPart::WindowSmall, SurPart::WindowTall, SurPart::Door, SurPart::DoorFrame, SurPart::DoorLeaf,
		SurPart::DoorSmall, SurPart::BayWindow, SurPart::Spout, SurPart::EarthRoof, SurPart::RoofRoller, SurPart::Chimney, SurPart::RoofBed,
		SurPart::Bench, SurPart::CourtWell, SurPart::Tandir, SurPart::Awning, SurPart::Counter, SurPart::Sack, SurPart::Fountain,
		SurPart::LampPost, SurPart::CopperShelf,
		SurPart::DomeShell, SurPart::DomeDrum, SurPart::Finial, SurPart::MinaretFoot, SurPart::MinaretShaft, SurPart::MinaretBalcony,
		SurPart::MinaretCap, SurPart::ColumnBase, SurPart::ColumnCapital, SurPart::ColumnLeafCapital, SurPart::MosqueWindow,
		SurPart::MosqueWindowHigh, SurPart::WindowScreen, SurPart::DivanSeat, SurPart::Cushion, SurPart::CoffeeTray, SurPart::Chest, SurPart::DoorWing, SurPart::WindowSlit, SurPart::StoneRail, SurPart::Portal, SurPart::Mihrab, SurPart::Minbar,
		SurPart::Ablution, SurPart::AblutionRoof, SurPart::StoneRing, SurPart::Merlon, SurPart::Bell, SurPart::Batter, SurPart::ArrowSlit};
	for (const FName Piece : Pieces)
	{
		const FString Name = Piece.ToString();
		const UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/Modeller/Yapi/SM_%s.SM_%s"), *Name, *Name));
		if (!TestNotNull(*FString::Printf(TEXT("the mesh of %s"), *Name), Mesh))
		{
			continue;
		}
		for (const FStaticMaterial& Slot : Mesh->GetStaticMaterials())
		{
			TestTrue(FString::Printf(TEXT("%s has a surface of the game in its slot %s"), *Name, *Slot.MaterialSlotName.ToString()),
				Slot.MaterialInterface && Slot.MaterialInterface->GetPathName().StartsWith(TEXT("/Game/")));
		}
	}
	for (const TCHAR* Name : {TEXT("CutBasalt"), TEXT("CutLimestone"), TEXT("CutAblak"), TEXT("RoofTile"), TEXT("RoundBasalt13"), TEXT("RoundBasalt18"), TEXT("RoundBasalt24"), TEXT("RoundBasalt32"), TEXT("Render"), TEXT("Earth"), TEXT("YapiSutun"), TEXT("YapiKursun")})
	{
		TestNotNull(*FString::Printf(TEXT("the surface %s"), Name),
			LoadObject<UMaterialInterface>(nullptr, *FString::Printf(TEXT("/Game/Malzemeler/Yapi/MI_%s.MI_%s"), Name, Name)));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSurCityTest, "Newroz.Sur.City", TestFlags)
bool FSurCityTest::RunTest(const FString&)
{
	const TSharedPtr<FJsonObject> Data = MapData();
	if (!TestTrue(TEXT("Veri/harita.json parses"), Data.IsValid()))
	{
		return false;
	}
	FTestWorld Scene;
	ASurCity* City = Scene.World->SpawnActor<ASurCity>();
	City->Plan = RealPlan(*Data);
	City->Kit = KitSettings();
	const auto Build = [City]
	{
		City->Rebuild();
		TMap<FString, int32> Count;
		TInlineComponentArray<UInstancedStaticMeshComponent*> Components(City);
		for (const UInstancedStaticMeshComponent* Component : Components)
		{
			Count.FindOrAdd(GetNameSafe(Component->GetStaticMesh())) += Component->GetInstanceCount();
		}
		return Count;
	};
	const TMap<FString, int32> First = Build();
	const TMap<FString, int32> Second = Build();
	TestTrue(TEXT("the same plan lays out the same city twice"), First.OrderIndependentCompareEqual(Second));
	for (const TCHAR* Piece : {TEXT("SM_Door"), TEXT("SM_DoorSmall"), TEXT("SM_Window"), TEXT("SM_Quoin"), TEXT("SM_EarthRoof"), TEXT("SM_ArchRing"), TEXT("SM_Fountain"), TEXT("SM_Counter")})
	{
		TestTrue(FString::Printf(TEXT("the city uses %s"), Piece), First.FindRef(Piece) > 0);
	}
	// The avenues are how every quest gets across the city: at each step someone has to fit past somewhere on their width
	const FSolids Solids(*City);
	for (int32 I = 0; I < City->Plan.Roads.Num(); ++I)
	{
		const FSurRoad& Road = City->Plan.Roads[I];
		const FVector2D Along = (Road.To - Road.From).GetSafeNormal();
		const FVector2D Across(-Along.Y, Along.X);
		const double Length = FVector2D::Distance(Road.From, Road.To);
		int32 Closed = 0;
		for (double Metres = 0; Metres <= Length; Metres += 1.0)
		{
			bool bOpen = false;
			for (double Off = -Road.Width / 2; !bOpen && Off <= Road.Width / 2; Off += 0.5)
			{
				bOpen = !Solids.Blocked(Road.From + Along * Metres + Across * Off);
			}
			Closed += !bOpen;
		}
		TestEqual(FString::Printf(TEXT("places where avenue %d is closed"), I), Closed, 0);
	}
	return true;
}

// The prayer hall and the upper rooms of Hasan Pasa Han can be walked into, up the stair and through their doors (#43)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSurInteriorsTest, "Newroz.Sur.Interiors", TestFlags)
bool FSurInteriorsTest::RunTest(const FString&)
{
	const TSharedPtr<FJsonObject> Data = MapData();
	if (!TestTrue(TEXT("Veri/harita.json parses"), Data.IsValid()))
	{
		return false;
	}
	FTestWorld Scene;
	ASurCity* City = Scene.World->SpawnActor<ASurCity>();
	City->Plan = RealPlan(*Data);
	City->Kit = KitSettings();
	City->Rebuild();
	const TArray<FSurInterior>& Rooms = City->GetInteriors();
	TestEqual(TEXT("rooms"), Rooms.Num(), 4);
	const FSolids Solids(*City);
	const FSurKitSettings Empty;
	FSurKit None(Scene.World->SpawnActor<ASurCity>(), Empty);

	const auto Enter = [&](const TCHAR* What, const TCHAR* PlaceName, double Rot, const TArray<FVector2D>& Local, double Height)
	{
		const FVector2D Centre = City->Plan.Places.FindRef(FName(PlaceName));
		const FSurPlace Place{None, Centre.X, Centre.Y, Rot};
		TArray<FVector2D> Path;
		for (const FVector2D& Point : Local)
		{
			Path.Add(Place.Ground(Point.X, Point.Y));
		}
		double Feet = 0;
		const int32 Reached = Solids.Walk(Path, Feet);
		TestEqual(FString::Printf(TEXT("%s: points reached"), What), Reached, Path.Num());
		TestTrue(FString::Printf(TEXT("%s: floor at %.0f cm"), What, Feet), FMath::Abs(Feet - Height) < 15.0);
		const FVector Chest = FSurPlan::ToWorld(Path.Last()) + FVector(0, 0, Feet + 90.0);
		const FVector Start = FSurPlan::ToWorld(Path[0]) + FVector(0, 0, 90.0);
		TestTrue(FString::Printf(TEXT("%s: counts as inside"), What), Rooms.ContainsByPredicate([&](const FSurInterior& Room) { return Room.Contains(Chest); }));
		TestFalse(FString::Printf(TEXT("%s: the court does not"), What), Rooms.ContainsByPredicate([&](const FSurInterior& Room) { return Room.Contains(Start); }));
	};
	Enter(TEXT("prayer hall"), TEXT("uluCami"), 0, {{20, 11.5}, {20, 16.5}, {20.7, 19.4}, {20.7, 22}}, 0);
	const TArray<FVector2D> Up = {{-8, 8.32}, {-14.8, 8.32}, {-14.8, -4.3}, {-14.1, -4.6}, {-14.1, -12.1}};
	TArray<FVector2D> Way = Up;
	Way.Append({{-7.09, -12.1}, {-7.09, -14.6}});
	Enter(TEXT("guest room"), TEXT("hasanPasa"), UE_HALF_PI, Way, 525);
	Way = Up;
	Way.Append({{0, -12.1}, {0, -15.5}});
	Enter(TEXT("coffee room"), TEXT("hasanPasa"), UE_HALF_PI, Way, 525);
	Way = Up;
	Way.Append({{7.09, -12.1}, {7.09, -14.8}});
	Enter(TEXT("merchant's room"), TEXT("hasanPasa"), UE_HALF_PI, Way, 525);
	return true;
}

#endif
