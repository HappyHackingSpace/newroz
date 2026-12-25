#include "TavlaTable.h"

#include "Camera/CameraComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Dom/JsonObject.h"
#include "Engine/CollisionProfile.h"
#include "Engine/GameViewportClient.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "FotografModu.h"
#include "GameFramework/HUD.h"
#include "GameFramework/PlayerController.h"
#include "GeriDonus.h"
#include "KawaCharacter.h"
#include "KurmanciAdlar.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "NewrozHUD.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Styling/CoreStyle.h"
#include "UObject/ConstructorHelpers.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

DEFINE_LOG_CATEGORY_STATIC(LogTavla, Log, All);

// Named, not anonymous: file-local names of different files must not meet when the module is compiled as one unit
namespace TavlaSet
{
	// All in centimetres, in the table's own space: X away from the player, Y to the player's right
	constexpr float Top = 77.f;
	constexpr float Column = 6.6f;
	constexpr float Checker = 6.f;
	constexpr float Thick = 1.2f;
	constexpr float HalfDepth = 36.f;
	constexpr float PointLength = 28.f;
	constexpr float BarHalf = Column / 2.f;
	constexpr float Inner = 6.f * Column + BarHalf;
	constexpr float TrayWidth = 7.2f;
	constexpr float Tray = Inner + 2.f + TrayWidth / 2.f;
	constexpr float Rim = 2.5f;
	// The board is not centred on the bar: the tray for borne-off checkers is on the right
	constexpr float Middle = (Tray + TrayWidth / 2.f + Rim - Inner - Rim) / 2.f;
	constexpr float Die = 3.f;
	constexpr float FlightTime = 0.35f;
	constexpr float RivalPace = 0.85f;
	constexpr float BlockedPause = 1.9f;
	// Long enough that the key which sat the player down is not read as the one that gets up again
	constexpr float SitTime = 0.3f;
	constexpr int32 MarkCount = 16;

	const FLinearColor Gold(1.f, 0.78f, 0.3f);
	const FLinearColor Dim(1.f, 1.f, 1.f, 0.6f);

	/** What a roll is called at the table; the Persian count is the same in every language of the game. */
	const TCHAR* Call(int32 High, int32 Low)
	{
		static const TCHAR* Names[6][6] = {
			{TEXT("Hep yek"), nullptr, nullptr, nullptr, nullptr, nullptr},
			{TEXT("Yek-i dü"), TEXT("Dubara"), nullptr, nullptr, nullptr, nullptr},
			{TEXT("Se yek"), TEXT("Seba-i dü"), TEXT("Dü se"), nullptr, nullptr, nullptr},
			{TEXT("Cihar-ı yek"), TEXT("Cihar-ı dü"), TEXT("Cihar-ü se"), TEXT("Dört cihar"), nullptr, nullptr},
			{TEXT("Penc-i yek"), TEXT("Penc-i dü"), TEXT("Penc-ü se"), TEXT("Cihar-ü penc"), TEXT("Dü beş"), nullptr},
			{TEXT("Şeş-i yek"), TEXT("Şeş-i dü"), TEXT("Şeş-ü se"), TEXT("Şeş cihar"), TEXT("Şeş beş"), TEXT("Dü şeş")},
		};
		return Names[High - 1][Low - 1];
	}

	/** Open, level ground near a spot of the plan, which knows nothing of the houses that were built since. */
	bool OpenGround(UWorld& World, const FVector& Near, FVector& Out)
	{
		TArray<FVector, TInlineAllocator<32>> Level;
		double Lowest = TNumericLimits<double>::Max();
		for (int32 Ring = 0; Ring < 4; ++Ring)
		{
			for (int32 Step = 0; Step < (Ring == 0 ? 1 : 8); ++Step)
			{
				const FVector Over = Near + FRotator(0, Step * 45.f, 0).Vector() * (Ring * 250.f) + FVector(0, 0, 5000);
				FHitResult Ground;
				if (World.LineTraceSingleByChannel(Ground, Over, Over - FVector(0, 0, 10000), ECC_WorldStatic))
				{
					Lowest = FMath::Min(Lowest, Ground.ImpactPoint.Z);
					if (Ground.ImpactNormal.Z > 0.96f)
					{
						Level.Add(Ground.ImpactPoint);
					}
				}
			}
		}
		for (const FVector& Point : Level)
		{
			// A flat roof is level and open too; the street is the lowest ground around
			if (Point.Z < Lowest + 80.0
				&& !World.OverlapBlockingTestByChannel(Point + FVector(0, 0, 160), FQuat::Identity, ECC_Pawn, FCollisionShape::MakeSphere(125.f)))
			{
				Out = Point;
				return true;
			}
		}
		return false;
	}
}

ATavlaTable::ATavlaTable()
{
	using namespace TavlaSet;
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));

	UStaticMesh* Cube = ConstructorHelpers::FObjectFinder<UStaticMesh>(TEXT("/Engine/BasicShapes/Cube.Cube")).Object;
	UStaticMesh* Cylinder = ConstructorHelpers::FObjectFinder<UStaticMesh>(TEXT("/Engine/BasicShapes/Cylinder.Cylinder")).Object;
	UStaticMesh* Cone = ConstructorHelpers::FObjectFinder<UStaticMesh>(TEXT("/Engine/BasicShapes/Cone.Cone")).Object;
	UMaterialInterface* Wood = ConstructorHelpers::FObjectFinder<UMaterialInterface>(TEXT("/Game/Malzemeler/MI_Wood.MI_Wood")).Object;
	Paint = ConstructorHelpers::FObjectFinder<UMaterialInterface>(TEXT("/Game/Malzemeler/Taslak/M_TaslakRenk.M_TaslakRenk")).Object;

	const float Depth = 2.f * (HalfDepth + Rim);
	const float Width = 2.f * (Inner + Rim) + 2.f + TrayWidth;
	UStaticMeshComponent* Tabletop = Part(TEXT("Tabletop"), Cube, FVector(0, Middle, Top - 5.f), FVector(Depth + 20.f, Width + 24.f, 4.f), Wood);
	Tabletop->SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);
	for (int32 Leg = 0; Leg < 4; ++Leg)
	{
		const FVector Corner((Leg & 1 ? 1.f : -1.f) * (Depth / 2.f + 4.f), Middle + (Leg & 2 ? 1.f : -1.f) * (Width / 2.f + 6.f), (Top - 7.f) / 2.f);
		Part(*FString::Printf(TEXT("Leg%d"), Leg), Cube, Corner, FVector(6.f, 6.f, Top - 7.f), Wood);
	}
	for (int32 Seat = 0; Seat < 2; ++Seat)
	{
		Part(*FString::Printf(TEXT("Stool%d"), Seat), Cylinder, FVector((Seat ? 1.f : -1.f) * (Depth / 2.f + 30.f), Middle, 22.f), FVector(34.f, 34.f, 44.f), Wood);
	}

	Felt = Part(TEXT("Felt"), Cube, FVector(0, Middle, Top - 1.5f), FVector(Depth, Width, 3.f));
	// Barely higher than a checker, so the near rim hides nothing from the player's side
	const float RimHeight = 4.4f;
	const float RimZ = Top - 3.f + RimHeight / 2.f;
	Part(TEXT("RimNear"), Cube, FVector(-HalfDepth - Rim / 2.f, Middle, RimZ), FVector(Rim, Width, RimHeight), Wood);
	Part(TEXT("RimFar"), Cube, FVector(HalfDepth + Rim / 2.f, Middle, RimZ), FVector(Rim, Width, RimHeight), Wood);
	Part(TEXT("RimLeft"), Cube, FVector(0, -Inner - Rim / 2.f, RimZ), FVector(2.f * HalfDepth, Rim, RimHeight), Wood);
	Part(TEXT("RimRight"), Cube, FVector(0, Tray + TrayWidth / 2.f + Rim / 2.f, RimZ), FVector(2.f * HalfDepth, Rim, RimHeight), Wood);
	Part(TEXT("TrayWall"), Cube, FVector(0, Inner + 1.f, RimZ), FVector(2.f * HalfDepth, 2.f, RimHeight), Wood);
	Part(TEXT("Bar"), Cube, FVector(0, 0, Top + 0.1f), FVector(2.f * HalfDepth, Column - 0.4f, 0.2f), Wood);

	for (int32 Point = 1; Point <= FTavlaBoard::Points; ++Point)
	{
		const bool bNear = Point <= 12;
		FVector Place = Slot(ETavlaSide::Player, Point, 0);
		Place.X = (bNear ? -1.f : 1.f) * (HalfDepth - PointLength / 2.f);
		Place.Z = Top;
		// The cone lies on its side, squashed flat: what shows above the board is the triangle of the point
		UStaticMeshComponent* Shape = Part(*FString::Printf(TEXT("Point%d"), Point), Cone, Place, FVector(0.3f, Column - 0.8f, PointLength));
		Shape->SetRelativeRotation(FRotator(bNear ? -90.f : 90.f, 0, 0));
		Shape->SetCastShadow(false);
		Points.Add(Shape);
	}
	for (int32 Index = 0; Index < FTavlaBoard::Checkers; ++Index)
	{
		Light.Add(Part(*FString::Printf(TEXT("Light%d"), Index), Cylinder, FVector::ZeroVector, FVector(Checker, Checker, Thick)));
		Dark.Add(Part(*FString::Printf(TEXT("Dark%d"), Index), Cylinder, FVector::ZeroVector, FVector(Checker, Checker, Thick)));
	}
	for (int32 Index = 0; Index < 2; ++Index)
	{
		Dice.Add(Part(*FString::Printf(TEXT("Die%d"), Index), Cube, FVector::ZeroVector, FVector(Die)));
	}
	for (int32 Index = 0; Index < 12; ++Index)
	{
		Pips.Add(Part(*FString::Printf(TEXT("Pip%d"), Index), Cylinder, FVector::ZeroVector, FVector(0.5f, 0.5f, 0.08f)));
		Pips.Last()->SetCastShadow(false);
	}
	for (int32 Index = 0; Index < MarkCount; ++Index)
	{
		Marks.Add(Part(*FString::Printf(TEXT("Mark%d"), Index), Cylinder, FVector::ZeroVector, FVector(2.f, 2.f, 0.2f)));
		Marks.Last()->SetCastShadow(false);
		Marks.Last()->SetVisibility(false);
	}

	// Too small to see from across a square, and seventy draw calls a table that a phone can do without
	for (const TArray<TObjectPtr<UStaticMeshComponent>>* Small : {&Light, &Dark, &Points, &Dice, &Pips, &Marks})
	{
		for (UStaticMeshComponent* One : *Small)
		{
			One->SetCullDistance(3500.f);
		}
	}

	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
	Camera->SetupAttachment(RootComponent);
	const FVector Eye(-54.f, Middle, Top + 158.f);
	// Aimed a little short of the middle, so the board sits clear of the lines at the foot of the screen
	Camera->SetRelativeLocationAndRotation(Eye, (FVector(-7.f, Middle, Top) - Eye).Rotation());
	Camera->SetFieldOfView(58.f);
}

UStaticMeshComponent* ATavlaTable::Part(const TCHAR* Name, UStaticMesh* Mesh, const FVector& Place, const FVector& Size, UMaterialInterface* Look)
{
	UStaticMeshComponent* Made = CreateDefaultSubobject<UStaticMeshComponent>(Name);
	Made->SetupAttachment(RootComponent);
	Made->SetStaticMesh(Mesh);
	Made->SetRelativeLocation(Place);
	// The engine's basic shapes are a metre across
	Made->SetRelativeScale3D(Size / 100.0);
	Made->SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
	Made->SetCanEverAffectNavigation(false);
	if (Look)
	{
		Made->SetMaterial(0, Look);
	}
	return Made;
}

UMaterialInstanceDynamic* ATavlaTable::Colour(const FLinearColor& Tint, float Roughness)
{
	UMaterialInstanceDynamic* Made = UMaterialInstanceDynamic::Create(Paint, this);
	if (Made)
	{
		Made->SetVectorParameterValue(TEXT("Renk"), Tint);
		Made->SetScalarParameterValue(TEXT("Puruz"), Roughness);
		Paints.Add(Made);
	}
	return Made;
}

void ATavlaTable::BeginPlay()
{
	Super::BeginPlay();
	if (Paint)
	{
		const auto Dress = [](const TArray<TObjectPtr<UStaticMeshComponent>>& Parts, UMaterialInstanceDynamic* Look, int32 Every = 1, int32 First = 0)
		{
			for (int32 Index = First; Index < Parts.Num(); Index += Every)
			{
				Parts[Index]->SetMaterial(0, Look);
			}
		};
		Felt->SetMaterial(0, Colour(FLinearColor(0.1f, 0.05f, 0.022f), 0.6f));
		Dress(Points, Colour(FLinearColor(0.33f, 0.05f, 0.03f), 0.55f), 2, 0);
		Dress(Points, Colour(FLinearColor(0.72f, 0.58f, 0.36f), 0.55f), 2, 1);
		Dress(Light, Colour(FLinearColor(0.86f, 0.83f, 0.74f), 0.35f));
		Dress(Dark, Colour(FLinearColor(0.015f, 0.015f, 0.018f), 0.3f));
		Dress(Dice, Colour(FLinearColor(0.9f, 0.88f, 0.8f), 0.3f));
		Dress(Pips, Colour(FLinearColor(0.02f, 0.02f, 0.02f), 0.5f));
		Dress(Marks, Colour(FLinearColor(1.f, 0.62f, 0.08f), 0.4f));
	}

	// The one who waits at the table, beside the far stool
	const FVector Stand = GetActorTransform().TransformPosition(FVector(TavlaSet::HalfDepth + 52.f, TavlaSet::Middle + 38.f, 92.f));
	const FTransform Where(FRotator(0, (GetActorLocation() - Stand).Rotation().Yaw, 0), Stand);
	if (ASahneKisisi* Person = GetWorld()->SpawnActorDeferred<ASahneKisisi>(ASahneKisisi::StaticClass(), Where, this, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn))
	{
		Person->Kit = TEXT("/Game/Karakterler/HalkErkek/halk_erkek");
		Person->FinishSpawning(Where);
		Opponent = Person;
	}

	Match = MakeUnique<FTavlaGame>(FMath::Rand());
	Lay();
	if (UGameViewportClient* Viewport = GetWorld()->GetGameViewport())
	{
		Widget = Build();
		Viewport->AddViewportWidgetContent(Widget.ToSharedRef(), 6);
	}
}

void ATavlaTable::EndPlay(const EEndPlayReason::Type Reason)
{
	Leave();
	UGameViewportClient* Viewport = GetWorld() ? GetWorld()->GetGameViewport() : nullptr;
	if (Widget && Viewport)
	{
		Viewport->RemoveViewportWidgetContent(Widget.ToSharedRef());
	}
	Widget.Reset();
	if (Opponent)
	{
		Opponent->Destroy();
	}
	Super::EndPlay(Reason);
}

FText ATavlaTable::EtkilesimYazisi() const
{
	return FText::Format(NSLOCTEXT("Tavla", "Sit", "{0} ile tavla oyna"), RivalText());
}

FVector ATavlaTable::Slot(ETavlaSide Side, int32 Place, int32 Index)
{
	using namespace TavlaSet;
	// Each side's bar and tray are on its own half of the board
	const float Own = Side == ETavlaSide::Player ? -1.f : 1.f;
	if (Place == FTavlaBoard::Bar)
	{
		return FVector(Own * (Checker + (Index % 4) * (Checker + 0.2f)), 0, Top + 0.2f + Thick / 2.f + (Index / 4) * Thick);
	}
	if (Place == FTavlaBoard::Home)
	{
		return FVector(Own * (HalfDepth - TrayWidth / 2.f - (Index / 5) * (Checker + 0.6f)), Tray, Top + Thick / 2.f + (Index % 5) * Thick);
	}
	const int32 Seat = Side == ETavlaSide::Player ? Place : FTavlaBoard::Across(Place);
	const bool bNear = Seat <= 12;
	const int32 Across = bNear ? 12 - Seat : Seat - 13;
	const float Right = Across < 6 ? -Inner + Column / 2.f + Across * Column : BarHalf + Column / 2.f + (Across - 6) * Column;
	// Five lie flat on a point; more than that go on top of them, one fewer to a layer
	int32 Layer = 0;
	int32 Along = Index;
	for (int32 Room = 5; Along >= Room && Room > 1; --Room)
	{
		Along -= Room;
		++Layer;
	}
	const float In = Checker / 2.f + Layer * Checker / 2.f + Along * Checker;
	return FVector((bNear ? -1.f : 1.f) * (HalfDepth - In), Right, Top + Thick / 2.f + Layer * Thick);
}

int32 ATavlaTable::Pick(const FVector2D& Spot)
{
	using namespace TavlaSet;
	if (FMath::Abs(Spot.Y) > HalfDepth + Rim || Spot.X < -Inner - Rim || Spot.X > Tray + TrayWidth / 2.f + Rim)
	{
		return INDEX_NONE;
	}
	if (Spot.X > Inner)
	{
		return FTavlaBoard::Home;
	}
	if (FMath::Abs(Spot.X) <= BarHalf)
	{
		return FTavlaBoard::Bar;
	}
	const int32 Across = FMath::Clamp(Spot.X < 0 ? FMath::FloorToInt32((Spot.X + Inner) / Column) : 6 + FMath::FloorToInt32((Spot.X - BarHalf) / Column), 0, 11);
	return Spot.Y < 0 ? 12 - Across : 13 + Across;
}

void ATavlaTable::Etkiles(AKawaCharacter* Kawa)
{
	APlayerController* Player = Kawa ? Cast<APlayerController>(Kawa->GetController()) : nullptr;
	if (!Player || Playing())
	{
		return;
	}
	Sitter = Kawa;
	Guest = Player;
	const bool bFresh = !Match || Match->Phase() == ETavlaPhase::Over || Match->Turns() == 0;
	if (bFresh)
	{
		Match = MakeUnique<FTavlaGame>(FMath::Rand());
		Plan.Reset();
		Flight.Done = 1.f;
		Say(NSLOCTEXT("Tavla", "Welcome", "Buyur, otur. Büyük atan başlar."), 5.f);
	}
	Seated = TavlaSet::SitTime;
	bFinger = true;

	// The player's own keys would walk away from the table; the table reads the keys itself
	Kawa->TuslariAc(false);
	FVector Stand = GetActorTransform().TransformPosition(FVector(-TavlaSet::HalfDepth - 52.f, TavlaSet::Middle - 38.f, 0));
	Stand.Z = Kawa->GetActorLocation().Z;
	Kawa->SetActorLocationAndRotation(Stand, FRotator(0, (GetActorLocation() - Stand).Rotation().Yaw, 0));
	Player->SetViewTargetWithBlend(this, 0.6f, VTBlend_Cubic);
	bCursorWas = Player->bShowMouseCursor;
	// A phone's sticks would lie over the board and swallow the taps on it
	Player->ActivateTouchInterface(nullptr);
	Point(true);
	bHudWas = Player->GetHUD() && Player->GetHUD()->bShowHUD;
	ShowHud(false);
	SetActorTickEnabled(true);
	Refresh();
}

void ATavlaTable::Point(bool bOn)
{
	APlayerController* Player = Guest.Get();
	if (!Player)
	{
		return;
	}
	Player->bShowMouseCursor = bOn || bCursorWas;
	if (bOn)
	{
		FInputModeGameAndUI Mode;
		Mode.SetHideCursorDuringCapture(false);
		Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
		Player->SetInputMode(Mode);
	}
	else
	{
		Player->SetInputMode(FInputModeGameOnly());
	}
}

void ATavlaTable::Leave()
{
	AKawaCharacter* Kawa = Sitter.Get();
	// Through the controller that sat down: the pawn may be gone or no longer its own
	APlayerController* Player = Guest.Get();
	ShowHud(bHudWas);
	Point(false);
	Sitter.Reset();
	Guest.Reset();
	SaidFor = 0.f;
	if (Flight.Done < 1.f)
	{
		// Nothing is left hanging over the board for the next look at it
		Flight.Done = 1.f;
		Lay();
	}
	SetActorTickEnabled(false);
	for (UStaticMeshComponent* Mark : Marks)
	{
		Mark->SetVisibility(false);
	}
	if (Kawa)
	{
		Kawa->TuslariAc(true);
	}
	if (Player)
	{
		Player->CreateTouchInterface();
		if (AActor* Back = Kawa ? Kawa : Player->GetPawn())
		{
			Player->SetViewTargetWithBlend(Back, 0.5f, VTBlend_Cubic);
		}
	}
}

void ATavlaTable::Say(const FText& Words, float Seconds)
{
	Said = Words;
	SaidFor = Seconds;
}

void ATavlaTable::ShowHud(bool bShow)
{
	const APlayerController* Player = Guest.Get();
	if (AHUD* Hud = Player ? Player->GetHUD() : nullptr)
	{
		Hud->bShowHUD = bShow;
	}
}

void ATavlaTable::Throw()
{
	Match->Roll();
	// A roll that could not be played has already passed the turn on
	Thrower = Match->Blocked() ? Other(Match->Turn()) : Match->Turn();
	Refresh();
}

void ATavlaTable::Take(const FTavlaStep& Step)
{
	const ETavlaSide Side = Match->Turn();
	const FTavlaBoard& Board = Match->Board();
	const int32 Before = Step.From == FTavlaBoard::Bar ? Board.Waiting[int32(Side)] : Board.At(Side, Step.From);
	if (!Match->Play(Step))
	{
		return;
	}
	const int32 After = Step.To == FTavlaBoard::Home ? Board.Off[int32(Side)] : Board.At(Side, Step.To);
	Flight = {Side, Slot(Side, Step.From, Before - 1), Slot(Side, Step.To, After - 1), 0.f};
	Refresh();
}

void ATavlaTable::Refresh()
{
	Allowed.Reset();
	Cursor = 0;
	bPicked = false;
	const ETavlaPhase Phase = Match->Phase();
	if (Phase == ETavlaPhase::Moving && Mine())
	{
		Match->Steps(Allowed);
		Allowed.Sort([](const FTavlaStep& One, const FTavlaStep& Two) { return One.From != Two.From ? One.From > Two.From : One.Die > Two.Die; });
	}
	else if (Phase != ETavlaPhase::Over && !Mine())
	{
		if (Phase == ETavlaPhase::Moving && Plan.IsEmpty())
		{
			Plan = Match->Choose();
		}
		Wait = Match->Blocked() ? TavlaSet::BlockedPause : TavlaSet::RivalPace;
	}
	else if (Phase == ETavlaPhase::Over)
	{
		Plan.Reset();
		const FTavlaBoard& Board = Match->Board();
		const bool bWon = Board.Won(ETavlaSide::Player);
		const bool bMars = Board.Mars(bWon ? ETavlaSide::Player : ETavlaSide::Rival);
		Say(bWon
			? (bMars ? NSLOCTEXT("Tavla", "SaidLostMars", "Mars oldum ha! Kimseye söyleme.") : NSLOCTEXT("Tavla", "SaidLost", "Eline sağlık. Bir el daha atalım mı?"))
			: (bMars ? NSLOCTEXT("Tavla", "SaidWonMars", "Mars! Çaylar senden.") : NSLOCTEXT("Tavla", "SaidWon", "Zar benden yanaydı. Bir el daha?")), 8.f);
	}
	Lay();
}

void ATavlaTable::Press(int32 Place)
{
	if (!Match || Flight.Done < 1.f)
	{
		return;
	}
	if (Match->Phase() != ETavlaPhase::Moving)
	{
		Confirm();
		return;
	}
	if (!Chosen() || Place == INDEX_NONE)
	{
		return;
	}
	if (Answer(Allowed, Cursor, bPicked, Place))
	{
		Take(FTavlaStep(Allowed[Cursor]));
		return;
	}
	Lay();
}

bool ATavlaTable::Answer(const TArray<FTavlaStep>& Among, int32& Index, bool& bByHand, int32 Place)
{
	if (!Among.IsValidIndex(Index))
	{
		return false;
	}
	const int32 From = Among[Index].From;
	const bool bStartsHere = Among.ContainsByPredicate([Place](const FTavlaStep& Step) { return Step.From == Place; });
	if (bByHand || !bStartsHere)
	{
		// Anywhere the checker in hand can go, with either die
		for (int32 Next = 0; Next < Among.Num(); ++Next)
		{
			const int32 Other = (Index + Next) % Among.Num();
			if (Among[Other].From == From && Among[Other].To == Place)
			{
				Index = Other;
				return true;
			}
		}
	}
	if (!bStartsHere)
	{
		return false;
	}
	if (Place != From)
	{
		Index = Among.IndexOfByPredicate([Place](const FTavlaStep& Step) { return Step.From == Place; });
		bByHand = true;
	}
	else
	{
		// A second press on the checker in hand puts it down again, so a point it could go to can be picked from instead
		bByHand = !bByHand;
	}
	return false;
}

void ATavlaTable::Confirm()
{
	if (!Match || Flight.Done < 1.f)
	{
		return;
	}
	switch (Match->Phase())
	{
	case ETavlaPhase::Over:
		Match = MakeUnique<FTavlaGame>(FMath::Rand());
		Plan.Reset();
		Refresh();
		break;
	case ETavlaPhase::Rolling:
		if (Mine())
		{
			Throw();
		}
		break;
	case ETavlaPhase::Moving:
		if (const FTavlaStep* Now = Chosen())
		{
			Take(FTavlaStep(*Now));
		}
		break;
	}
}

void ATavlaTable::Cycle(int32 By)
{
	if (Allowed.Num() > 1)
	{
		Cursor = (Cursor + By + Allowed.Num()) % Allowed.Num();
		bPicked = true;
		Lay();
	}
}

void ATavlaTable::Rivals(float DeltaSeconds)
{
	Wait -= DeltaSeconds;
	if (Wait > 0.f)
	{
		return;
	}
	if (Match->Phase() == ETavlaPhase::Rolling)
	{
		Throw();
		return;
	}
	if (Plan.IsEmpty())
	{
		Plan = Match->Choose();
	}
	if (!Plan.IsEmpty())
	{
		const FTavlaStep Step = Plan[0];
		Plan.RemoveAt(0);
		Take(Step);
	}
}

bool ATavlaTable::Pressed(APlayerController* Player, int32& Place)
{
	float X = 0.f;
	float Y = 0.f;
	bool bDown = false;
	Player->GetInputTouchState(ETouchIndex::Touch1, X, Y, bDown);
	const bool bTouched = bDown && !bFinger;
	bFinger = bDown;
	if (!bTouched && !(Player->WasInputKeyJustPressed(EKeys::LeftMouseButton) && Player->GetMousePosition(X, Y)))
	{
		return false;
	}
	Place = INDEX_NONE;
	FVector Origin;
	FVector Along;
	if (Player->DeprojectScreenPositionToWorld(X, Y, Origin, Along) && Along.Z < -UE_KINDA_SMALL_NUMBER)
	{
		const double Reach = (GetActorLocation().Z + TavlaSet::Top - Origin.Z) / Along.Z;
		const FVector Here = GetActorTransform().InverseTransformPosition(Origin + Along * Reach);
		Place = Pick(FVector2D(Here.Y, Here.X));
	}
	return true;
}

void ATavlaTable::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	AKawaCharacter* Kawa = Sitter.Get();
	APlayerController* Player = Guest.Get();
	if (!Kawa || !Player || Kawa->GetController() != Player)
	{
		Leave();
		return;
	}
	const ANewrozHUD* Hud = Cast<ANewrozHUD>(Player->GetHUD());
	if (Hud && Hud->GetFotografModu() && Hud->GetFotografModu()->Acik())
	{
		// Photo mode reads the same keys and draws its panel on the game's own; it gives the player's keys back when it closes
		if (!bPhoto)
		{
			bPhoto = true;
			ShowHud(true);
			// Its camera turns with the mouse, which only reports while no cursor is shown
			Point(false);
		}
		return;
	}
	if (bPhoto)
	{
		bPhoto = false;
		Kawa->TuslariAc(false);
		ShowHud(false);
		Point(true);
		// The key that closed photo mode is still down this frame and is also the one that gets up
		Seated = TavlaSet::SitTime;
	}
	SaidFor -= DeltaSeconds;
	if (Flight.Done < 1.f)
	{
		Flight.Done = FMath::Min(1.f, Flight.Done + DeltaSeconds / TavlaSet::FlightTime);
		Lay();
	}
	const auto Down = [Player](std::initializer_list<FKey> Keys)
	{
		for (const FKey& Key : Keys)
		{
			if (Player->WasInputKeyJustPressed(Key))
			{
				return true;
			}
		}
		return false;
	};
	Seated -= DeltaSeconds;
	if (Seated <= 0.f && Down({EKeys::E, EKeys::Escape, EKeys::Gamepad_FaceButton_Right, EKeys::Android_Back}))
	{
		Leave();
		return;
	}
	const bool bMyMove = Mine() || Match->Phase() == ETavlaPhase::Over;
	if (Flight.Done < 1.f)
	{
		return;
	}
	if (!bMyMove)
	{
		Rivals(DeltaSeconds);
		return;
	}
	int32 Place = INDEX_NONE;
	if (Pressed(Player, Place))
	{
		Press(Place);
	}
	else if (Down({EKeys::SpaceBar, EKeys::Enter, EKeys::Gamepad_FaceButton_Bottom}))
	{
		Confirm();
	}
	else if (Down({EKeys::A, EKeys::Left, EKeys::Gamepad_DPad_Left}))
	{
		Cycle(-1);
	}
	else if (Down({EKeys::D, EKeys::Right, EKeys::Gamepad_DPad_Right}))
	{
		Cycle(1);
	}
}

void ATavlaTable::Lay()
{
	using namespace TavlaSet;
	const FTavlaBoard& Board = Match->Board();
	const float Glide = FMath::SmoothStep(0.f, 1.f, Flight.Done);
	const FVector Flying = FMath::Lerp(Flight.From, Flight.To, Glide) + FVector(0, 0, FMath::Sin(Glide * UE_PI) * 7.f);
	for (const ETavlaSide Side : {ETavlaSide::Player, ETavlaSide::Rival})
	{
		const TArray<TObjectPtr<UStaticMeshComponent>>& Pool = Side == ETavlaSide::Player ? Light : Dark;
		int32 Used = 0;
		const auto Put = [&](int32 Place, int32 Count)
		{
			for (int32 Index = 0; Index < Count && Used < Pool.Num(); ++Index)
			{
				const FVector Rest = Slot(Side, Place, Index);
				const bool bFlying = Flight.Done < 1.f && Side == Flight.Side && Rest.Equals(Flight.To, 0.01);
				Pool[Used++]->SetRelativeLocation(bFlying ? Flying : Rest);
			}
		};
		for (int32 Point = 1; Point <= FTavlaBoard::Points; ++Point)
		{
			Put(Point, Board.At(Side, Point));
		}
		Put(FTavlaBoard::Bar, Board.Waiting[int32(Side)]);
		Put(FTavlaBoard::Home, Board.Off[int32(Side)]);
	}

	// The dice lie in front of whoever threw them; one that has been played turns blank
	const FTavlaDice& Rolled = Match->Rolled();
	FTavlaDice Unused = Match->Left();
	const bool bSpending = Match->Phase() == ETavlaPhase::Moving;
	int32 Pip = 0;
	for (int32 Index = 0; Index < Dice.Num(); ++Index)
	{
		const bool bShown = Rolled.IsValidIndex(Index);
		Dice[Index]->SetVisibility(bShown);
		if (!bShown)
		{
			continue;
		}
		const int32 Value = Rolled[Index];
		const bool bDouble = Rolled[0] == Rolled[1];
		const bool bSpent = bSpending && (bDouble ? Unused.Num() <= (Index == 0 ? 0 : 2) : Unused.RemoveSingleSwap(Value) == 0);
		const float Across = (Thrower == ETavlaSide::Player ? 1.f : -1.f) * (BarHalf + 3.f * Column) + (Index ? 2.6f : -2.6f);
		const FVector Centre(Index ? 1.2f : -1.2f, Across, Top + Die / 2.f);
		Dice[Index]->SetRelativeLocation(Centre);
		static const int8 Spots[6][6][2] = {
			{{0, 0}},
			{{-1, -1}, {1, 1}},
			{{-1, -1}, {0, 0}, {1, 1}},
			{{-1, -1}, {-1, 1}, {1, -1}, {1, 1}},
			{{-1, -1}, {-1, 1}, {0, 0}, {1, -1}, {1, 1}},
			{{-1, -1}, {-1, 0}, {-1, 1}, {1, -1}, {1, 0}, {1, 1}},
		};
		for (int32 Spot = 0; Spot < Value && !bSpent && Pip < Pips.Num(); ++Spot)
		{
			Pips[Pip]->SetRelativeLocation(Centre + FVector(Spots[Value - 1][Spot][0] * 0.68f, Spots[Value - 1][Spot][1] * 0.68f, Die / 2.f + 0.03f));
			Pips[Pip++]->SetVisibility(true);
		}
	}
	for (; Pip < Pips.Num(); ++Pip)
	{
		Pips[Pip]->SetVisibility(false);
	}

	// Every checker that may move gets a small mark; the chosen one a larger, and one where it would land
	int32 Mark = 0;
	const auto Show = [&](const FVector& Place, float Size)
	{
		if (Mark < Marks.Num())
		{
			Marks[Mark]->SetRelativeLocation(Place);
			Marks[Mark]->SetRelativeScale3D(FVector(Size, Size, 0.2f) / 100.0);
			Marks[Mark++]->SetVisibility(true);
		}
	};
	if (Playing() && Flight.Done >= 1.f)
	{
		const FTavlaStep* Now = Chosen();
		int32 Last = INDEX_NONE;
		for (const FTavlaStep& Step : Allowed)
		{
			if (Step.From == Last)
			{
				continue;
			}
			Last = Step.From;
			const int32 Count = Step.From == FTavlaBoard::Bar ? Board.Waiting[0] : Board.At(ETavlaSide::Player, Step.From);
			Show(Slot(ETavlaSide::Player, Step.From, Count - 1) + FVector(0, 0, Thick / 2.f + 0.1f), Now && Now->From == Step.From ? 3.8f : 1.6f);
		}
		if (Now)
		{
			const int32 Count = Now->To == FTavlaBoard::Home ? Board.Off[0] : Board.At(ETavlaSide::Player, Now->To);
			// On top of the checker it would hit, or on the board where it would come to rest
			Show(Slot(ETavlaSide::Player, Now->To, Count) + FVector(0, 0, (Now->bHit ? Thick : 0.f) - Thick / 2.f + 0.3f), 4.6f);
		}
	}
	for (; Mark < Marks.Num(); ++Mark)
	{
		Marks[Mark]->SetVisibility(false);
	}
}

FText ATavlaTable::Score(ETavlaSide Side) const
{
	const FText Who = Side == ETavlaSide::Player ? NSLOCTEXT("Tavla", "You", "Sen") : RivalText();
	return FText::Format(NSLOCTEXT("Tavla", "Score", "{0} · {1}"), Who, FText::AsNumber(Match ? Match->Board().Pips(Side) : 0));
}

FText ATavlaTable::Speech() const
{
	return SaidFor > 0.f ? FText::Format(NSLOCTEXT("Tavla", "Says", "{0}: {1}"), RivalText(), Said) : FText::GetEmpty();
}

FText ATavlaTable::Status() const
{
	if (!Match)
	{
		return FText::GetEmpty();
	}
	const FTavlaBoard& Board = Match->Board();
	switch (Match->Phase())
	{
	case ETavlaPhase::Over:
		if (Board.Won(ETavlaSide::Player))
		{
			return Board.Mars(ETavlaSide::Player) ? NSLOCTEXT("Tavla", "WonMars", "Mars! Oyun senin.") : NSLOCTEXT("Tavla", "Won", "Oyun senin.");
		}
		return FText::Format(Board.Mars(ETavlaSide::Rival) ? NSLOCTEXT("Tavla", "LostMars", "{0} seni mars etti.") : NSLOCTEXT("Tavla", "Lost", "Oyunu {0} aldı."), RivalText());
	case ETavlaPhase::Rolling:
		if (Match->Turns() == 0)
		{
			return NSLOCTEXT("Tavla", "Opening", "Büyük atan başlar.");
		}
		if (Mine())
		{
			return Match->Blocked() ? FText::Format(NSLOCTEXT("Tavla", "RivalBlocked", "{0} oynayamadı. Zar sende."), RivalText()) : NSLOCTEXT("Tavla", "YourRoll", "Zar sende.");
		}
		return Match->Blocked() ? NSLOCTEXT("Tavla", "Blocked", "Oynayacak hamlen yok.") : FText::Format(NSLOCTEXT("Tavla", "RivalRoll", "{0} zar atıyor."), RivalText());
	default:
		return Mine() ? NSLOCTEXT("Tavla", "YourMove", "Hamle sende.") : FText::Format(NSLOCTEXT("Tavla", "RivalMove", "{0} oynuyor."), RivalText());
	}
}

FText ATavlaTable::DiceLine() const
{
	if (!Match || Match->Rolled().Num() < 2)
	{
		return FText::GetEmpty();
	}
	const int32 High = FMath::Max(Match->Rolled()[0], Match->Rolled()[1]);
	const int32 Low = FMath::Min(Match->Rolled()[0], Match->Rolled()[1]);
	return FText::Format(NSLOCTEXT("Tavla", "Roll", "{0}  ·  {1}-{2}"), FText::FromString(TavlaSet::Call(High, Low)), FText::AsNumber(High), FText::AsNumber(Low));
}

FText ATavlaTable::Hint() const
{
	if (!Match || (!Mine() && Match->Phase() != ETavlaPhase::Over))
	{
		return FText::GetEmpty();
	}
#if PLATFORM_ANDROID || PLATFORM_IOS
	switch (Match->Phase())
	{
	case ETavlaPhase::Over: return NSLOCTEXT("Tavla", "TouchAgain", "Yeni oyun için dokun");
	case ETavlaPhase::Rolling: return NSLOCTEXT("Tavla", "TouchRoll", "Zar atmak için dokun");
	default: return NSLOCTEXT("Tavla", "TouchMove", "Pula, sonra gideceği yere dokun");
	}
#else
	switch (Match->Phase())
	{
	case ETavlaPhase::Over: return NSLOCTEXT("Tavla", "KeysAgain", "Boşluk: yeni oyun  ·  E: kalk");
	case ETavlaPhase::Rolling: return NSLOCTEXT("Tavla", "KeysRoll", "Boşluk: zar at  ·  E: kalk");
	default: return NSLOCTEXT("Tavla", "KeysMove", "Pula, sonra gideceği yere tıkla  ·  A / D: hamle seç  ·  Boşluk: oyna  ·  E: kalk");
	}
#endif
}

TSharedRef<SWidget> ATavlaTable::Build()
{
	const TWeakObjectPtr<ATavlaTable> Self(this);
	const FSlateBrush* White = FCoreStyle::Get().GetBrush("WhiteBrush");
	const FLinearColor Shade(0.f, 0.f, 0.f, 0.55f);
	const auto Line = [Self](FText (ATavlaTable::*Read)() const, const FLinearColor& Tint, const TCHAR* Face, int32 Size)
	{
		return SNew(STextBlock).ColorAndOpacity(Tint).Font(FCoreStyle::GetDefaultFontStyle(Face, Size))
			.Text_Lambda([Self, Read] { return Self.IsValid() ? (Self.Get()->*Read)() : FText::GetEmpty(); });
	};
	const auto Tally = [Self](ETavlaSide Side)
	{
		return SNew(STextBlock).Font(FCoreStyle::GetDefaultFontStyle("Bold", 16))
			.ColorAndOpacity_Lambda([Self, Side]
			{
				const bool bTurn = Self.IsValid() && Self->Game() && Self->Game()->Phase() != ETavlaPhase::Over && Self->Game()->Turns() > 0 && Self->Game()->Turn() == Side;
				return FSlateColor(bTurn ? TavlaSet::Gold : FLinearColor::White);
			})
			.Text_Lambda([Self, Side] { return Self.IsValid() ? Self->Score(Side) : FText::GetEmpty(); });
	};

	return SNew(SOverlay)
		.Visibility_Lambda([Self] { return Self.IsValid() && Self->Playing() && !Self->bPhoto ? EVisibility::SelfHitTestInvisible : EVisibility::Collapsed; })
		+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Top).Padding(0, 18, 0, 0)
		[
			SNew(SBorder).BorderImage(White).BorderBackgroundColor(Shade).Padding(FMargin(22, 10)).Visibility(EVisibility::HitTestInvisible)
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().AutoWidth()[Tally(ETavlaSide::Rival)]
					+ SHorizontalBox::Slot().AutoWidth().Padding(36, 0, 0, 0)[Tally(ETavlaSide::Player)]
				]
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
				[
					SNew(STextBlock).Font(FCoreStyle::GetDefaultFontStyle("Italic", 14)).Margin(FMargin(0, 6, 0, 0))
					.Visibility_Lambda([Self] { return Self.IsValid() && Self->SaidFor > 0.f ? EVisibility::Visible : EVisibility::Collapsed; })
					.Text_Lambda([Self] { return Self.IsValid() ? Self->Speech() : FText::GetEmpty(); })
				]
			]
		]
		// A phone has no key to get up with
		+ SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Top).Padding(0, 24, 28, 0)
		[
			SNew(SButton).IsFocusable(false).ContentPadding(FMargin(18, 10))
			.OnClicked_Lambda([Self]
			{
				if (Self.IsValid())
				{
					Self->Leave();
				}
				return FReply::Handled();
			})
			[
				SNew(STextBlock).Text(NSLOCTEXT("Tavla", "Leave", "Kalk")).Font(FCoreStyle::GetDefaultFontStyle("Bold", 14)).ColorAndOpacity(FLinearColor::Black)
			]
		]
		+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Bottom).Padding(0, 0, 0, 18)
		[
			SNew(SBorder).BorderImage(White).BorderBackgroundColor(Shade).Padding(FMargin(26, 10)).Visibility(EVisibility::HitTestInvisible)
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[Line(&ATavlaTable::Status, TavlaSet::Gold, TEXT("Bold"), 20)]
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0, 4, 0, 0)[Line(&ATavlaTable::DiceLine, FLinearColor::White, TEXT("Regular"), 15)]
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0, 5, 0, 0)[Line(&ATavlaTable::Hint, TavlaSet::Dim, TEXT("Regular"), 12)]
			]
		];
}

bool UTavlaTables::DoesSupportWorldType(const EWorldType::Type Type) const
{
	return Type == EWorldType::Game || Type == EWorldType::PIE;
}

void UTavlaTables::OnWorldBeginPlay(UWorld& World)
{
	Super::OnWorldBeginPlay(World);
	FString Text;
	TSharedPtr<FJsonObject> Plan;
	const TSharedPtr<FJsonObject>* Tavla = nullptr;
	const TArray<TSharedPtr<FJsonValue>>* Spots = nullptr;
	if (!FFileHelper::LoadFileToString(Text, *(FPaths::ProjectDir() / TEXT("Veri/harita.json")))
		|| !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), Plan) || !Plan.IsValid()
		|| !Plan->TryGetObjectField(TEXT("tavla"), Tavla) || !(*Tavla)->TryGetArrayField(TEXT("masalar"), Spots))
	{
		UE_LOG(LogTavla, Warning, TEXT("The plan has no tavla tables (tavla.masalar), so nobody plays"));
		return;
	}
	TArray<FKurmanciAd> Names = UKurmanciAdKutuphanesi::AdlariGetir(EAdCinsiyet::Erkek);
	// Kawa is the smith, not a man at a coffeehouse table
	Names.RemoveAll([](const FKurmanciAd& Name) { return Name.Ad == TEXT("Kawa"); });
	for (const TSharedPtr<FJsonValue>& Value : *Spots)
	{
		const TSharedPtr<FJsonObject>* Spot = nullptr;
		if (!Value->TryGetObject(Spot))
		{
			continue;
		}
		// The plan is in metres, x east and z south
		const FVector Wanted((*Spot)->GetNumberField(TEXT("x")) * 100.0, (*Spot)->GetNumberField(TEXT("z")) * 100.0, 0.0);
		FVector Ground;
		if (!TavlaSet::OpenGround(World, Wanted, Ground))
		{
			UE_LOG(LogTavla, Warning, TEXT("No open ground for the tavla table at %s"), *Wanted.ToCompactString());
			continue;
		}
		double Turn = 0.0;
		(*Spot)->TryGetNumberField(TEXT("yon"), Turn);
		const FTransform Where(FRotator(0, Turn, 0), Ground);
		if (ATavlaTable* Table = World.SpawnActorDeferred<ATavlaTable>(ATavlaTable::StaticClass(), Where, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn))
		{
			// Spread through the list, so two tables do not seat the same man
			Table->RivalName = Names.IsEmpty() ? FString(TEXT("Usta")) : Names[(Set.Num() * 7 + 3) % Names.Num()].Ad;
			Table->FinishSpawning(Where);
			Set.Add(Table);
			UE_LOG(LogTavla, Log, TEXT("Tavla table set at %s, %.1f m from its spot, with %s"), *Ground.ToCompactString(), FVector::Dist2D(Ground, Wanted) / 100.0, *Table->RivalName);
		}
	}
}
