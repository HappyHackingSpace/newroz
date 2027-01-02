#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "SurKit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSurUndoTest, "Newroz.Sur.Undo", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

/** Ctrl+Z after the Rebuild button brings the previous build back whole, and redo the new one (#246). */
bool FSurUndoTest::RunTest(const FString&)
{
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
	GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
	ON_SCOPE_EXIT
	{
		GEngine->DestroyWorldContext(World);
		World->DestroyWorld(false);
	};

	FActorSpawnParameters Params;
	Params.ObjectFlags = RF_Transactional;
	AActor* Actor = World->SpawnActor<AActor>(Params);
	auto* Root = NewObject<USceneComponent>(Actor, NAME_None, RF_Transactional);
	Actor->SetRootComponent(Root);
	Actor->AddInstanceComponent(Root);
	Root->RegisterComponent();

	FSurKitSettings Settings;
	Settings.Parts.Add(SurPart::Cube, LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")));
	const auto Build = [&](int32 Cubes)
	{
		Actor->Modify();
		FSurKit Builder(Actor, Settings);
		for (int32 I = 0; I < Cubes; ++I)
		{
			Builder.Add(SurPart::Cube, NAME_None, FTransform(FVector(I * 300.0, 0, 0)), true);
		}
		Builder.Finish();
	};
	const auto Check = [&](const TCHAR* When, int32 Cubes)
	{
		int32 Found = 0;
		TInlineComponentArray<UInstancedStaticMeshComponent*> Parts(Actor);
		for (const UInstancedStaticMeshComponent* Part : Parts)
		{
			Found += Part->IsRegistered() ? Part->GetInstanceCount() : 0;
			TestTrue(FString::Printf(TEXT("%s: the part is saved with the level"), When), Actor->GetInstanceComponents().Contains(Part));
		}
		TestEqual(FString::Printf(TEXT("%s: cubes standing"), When), Found, Cubes);
		for (const UActorComponent* Part : Actor->GetInstanceComponents())
		{
			TestTrue(FString::Printf(TEXT("%s: nothing destroyed in the list"), When), IsValid(Part));
		}
	};

	Build(3);
	Check(TEXT("first build"), 3);
	GEngine->BeginTransaction(TEXT("Newroz"), INVTEXT("Rebuild"), Actor);
	Build(5);
	GEngine->EndTransaction();
	Check(TEXT("rebuild"), 5);
	GEngine->Exec(World, TEXT("TRANSACTION UNDO"));
	Check(TEXT("undo"), 3);
	GEngine->Exec(World, TEXT("TRANSACTION REDO"));
	Check(TEXT("redo"), 5);
	// Left undone: the next thing done in the editor clears it from the history
	GEngine->Exec(World, TEXT("TRANSACTION UNDO"));
	Check(TEXT("second undo"), 3);
	Build(4);
	Check(TEXT("rebuild after undo"), 4);
	return true;
}

#endif
