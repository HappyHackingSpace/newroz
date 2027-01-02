#include "DewPatrol.h"

#include "AIController.h"
#include "Animation/AnimSequence.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/CapsuleComponent.h"
#include "Combat.h"
#include "Components/TextRenderComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "FotografModu.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "GorevYoneticisi.h"
#include "KawaCharacter.h"
#include "NewrozHUD.h"
#include "Kismet/GameplayStatics.h"
#include "PlanData.h"
#include "Sound/SoundBase.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"

DEFINE_LOG_CATEGORY_STATIC(LogDewPatrol, Log, All);

// Named, not anonymous: file-local names of different files must not meet when the module is compiled as one unit
namespace Sentry
{
	constexpr float WalkSpeed = 170.f;
	// A little under Kawa's run (650): he gets away if he runs, and not if he walks
	constexpr float ChaseSpeed = 590.f;
	// Seconds of clear sight before a dêw is sure, right in front of it and at the edge of its sight
	constexpr float SureNear = 0.45f;
	constexpr float SureFar = 1.7f;
	constexpr float Forget = 2.5f;
	// A chase is given up this long after Kawa was last seen, or this far from the route (cm)
	constexpr float GiveUp = 5.f;
	constexpr double Leash = 7000.0;
	// On the way home it heeds Kawa again once inside this share of the leash
	constexpr double HeedAgain = 0.7;
	// Once chasing, a dêw sees farther and all around: it is looking for him now
	constexpr float ChaseSight = 2400.f;
	constexpr float RunHeard = 480.f;
	constexpr float Taller = 1.25f;
	// On top of that: the figure alone
	constexpr float Figure = 1.13f;
	constexpr float EyeHeight = 70.f;
	const FColor WaryColour(255, 200, 40);
	const FColor SureColour(230, 40, 30);
	// Seconds the screen takes to go dark and to clear again around a catch
	// Seconds between two of its blows, and where in its swing the blow comes down
	constexpr float BetweenBlows = 1.7f;
	constexpr float Impact = 0.45f;
	// Seconds after a blow of the hammer before it can strike again
	constexpr float ReelLight = 0.9f;
	constexpr float ReelHeavy = 2.2f;
	// Its blow reaches a little past where it stopped, so stepping straight back does not save Kawa; rolling does
	constexpr float BlowReach = 215.f;
	constexpr float BlowHalfArc = 60.f;
	// How far outside a refuge's edge a dêw keeps when it walks round one (cm)
	constexpr double Berth = 150.0;
	constexpr float FadeOut = 0.35f;
	constexpr float FadeIn = 0.7f;
}

ADewGuard::ADewGuard()
{
	Kit = TEXT("/Game/Karakterler/Dew/dew");
	YurumeHizi = Sentry::WalkSpeed;
	KosmaHizi = Sentry::ChaseSpeed;
	AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;
	AIControllerClass = AAIController::StaticClass();
	GetCharacterMovement()->RotationRate = FRotator(0.f, 300.f, 0.f);
	SetActorScale3D(FVector(Sentry::Taller));
	// Only the figure grows: what it bumps into and how far it strikes stay as they were
	GetMesh()->SetRelativeScale3D(FVector(Sentry::Figure));

	Mark = CreateDefaultSubobject<UTextRenderComponent>(TEXT("Mark"));
	Mark->SetupAttachment(RootComponent);
	Mark->SetRelativeLocation(FVector(0.f, 0.f, 160.f));
	Mark->SetHorizontalAlignment(EHTA_Center);
	Mark->SetWorldSize(90.f);
	Mark->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mark->SetCastShadow(false);
	Mark->SetVisibility(false);

	Pips = CreateDefaultSubobject<UTextRenderComponent>(TEXT("Pips"));
	Pips->SetupAttachment(RootComponent);
	Pips->SetRelativeLocation(FVector(0.f, 0.f, 140.f));
	Pips->SetHorizontalAlignment(EHTA_Center);
	Pips->SetWorldSize(34.f);
	Pips->SetTextRenderColor(Sentry::SureColour);
	Pips->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Pips->SetCastShadow(false);
	Pips->SetVisibility(false);

	static ConstructorHelpers::FObjectFinder<USoundBase> Stroke(TEXT("/Game/Sesler/S_Dum.S_Dum"));
	Alarm = Stroke.Object;
}

void ADewGuard::Watch(const TArray<FVector>& Route, int32 StartAt, float Yaw)
{
	Points = Route;
	Next = FMath::Clamp(StartAt, 0, FMath::Max(0, Points.Num() - 1));
	Step = Next == 0 ? 1 : -1;
	PostYaw = Yaw;
	SetActorRotation(FRotator(0.f, Yaw, 0.f));
}

void ADewGuard::Hurt(float Damage, const AActor& From, bool bHeavy)
{
	if (!Alive())
	{
		return;
	}
	Life = FMath::Max(0.f, Life - Damage);
	LandIn = -1.f;
	// Only the player's own blow tells it where the player is: a friend's must not keep a chase alive that the player has slipped
	if (&From == UGameplayStatics::GetPlayerPawn(this, 0))
	{
		LastSeen = From.GetActorLocation();
		Unseen = 0.f;
		Doubt = 1.f;
	}
	const FVector Away = (GetActorLocation() - From.GetActorLocation()).GetSafeNormal2D();
	UE_LOG(LogDewPatrol, Log, TEXT("%s takes %.0f, %.0f left"), *GetName(), Damage, Life);
	if (Life <= 0.f)
	{
		State = EDewMind::Down;
		Mark->SetVisibility(false);
		Pips->SetVisibility(false);
		GetCharacterMovement()->DisableMovement();
		GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		TekSeferlik(TEXT("Death01"), 1.f);
		// Its own tick would stand it up again once the fall has played
		SetActorTickEnabled(false);
		SetLifeSpan(6.f);
		return;
	}
	if (State != EDewMind::Chase)
	{
		Become(EDewMind::Chase);
	}
	LaunchCharacter(Away * (bHeavy ? 520.f : 240.f) + FVector(0.f, 0.f, 110.f), true, true);
	TekSeferlik(TEXT("Hit_Chest"), bHeavy ? 0.6f : 1.2f);
	// A heavy blow leaves it reeling long enough for Kawa to recover his own swing and strike again
	Rest = FMath::Max(Rest, bHeavy ? Sentry::ReelHeavy : Sentry::ReelLight);
}

void ADewGuard::StandDown()
{
	if (!Alive())
	{
		return;
	}
	LandIn = -1.f;
	Doubt = 0.f;
	Unseen = 0.f;
	Become(State == EDewMind::Patrol ? EDewMind::Patrol : EDewMind::Return);
}

bool ADewGuard::Sees(const AKawaCharacter& Kawa) const
{
	const FVector Eye = GetActorLocation() + FVector(0.f, 0.f, Sentry::EyeHeight);
	const FVector Chest = Kawa.GetActorLocation() + FVector(0.f, 0.f, 40.f);
	const FVector To = Chest - Eye;
	const bool bLooking = State == EDewMind::Chase;
	const UDewPatrols* Patrols = GetWorld()->GetSubsystem<UDewPatrols>();
	if (To.Size() > (bLooking ? Sentry::ChaseSight : SightRange) || (Patrols && Patrols->Sheltered(Kawa.GetActorLocation())))
	{
		return false;
	}
	const float Angle = FMath::RadiansToDegrees(FMath::Acos(FVector::DotProduct(GetActorForwardVector(), To.GetSafeNormal2D())));
	if (!bLooking && Angle > SightHalfAngle)
	{
		return false;
	}
	FCollisionQueryParams Skip(SCENE_QUERY_STAT(DewSight), false, this);
	Skip.AddIgnoredActor(&Kawa);
	return !GetWorld()->LineTraceTestByChannel(Eye, Chest, ECC_Visibility, Skip);
}

void ADewGuard::Become(EDewMind Now)
{
	if (Now == EDewMind::Chase && State != EDewMind::Chase && Alarm)
	{
		UGameplayStatics::PlaySoundAtLocation(this, Alarm, GetActorLocation(), 1.f, 1.7f);
	}
	State = Now;
	Stuck = 0.f;
	Sidestep = 0.f;
	GetCharacterMovement()->MaxWalkSpeed = State == EDewMind::Chase ? Sentry::ChaseSpeed : Sentry::WalkSpeed;
}

void ADewGuard::Go(const FVector& To, float Speed, float DeltaSeconds)
{
	GetCharacterMovement()->MaxWalkSpeed = Speed;
	// No navigation mesh in the map: walk straight, and step round whatever stops it for a moment
	Stuck = GetVelocity().Size2D() < 20.f ? Stuck + DeltaSeconds : 0.f;
	if (Stuck > 0.6f)
	{
		Stuck = 0.f;
		Sidestep = 0.9f;
		SideAngle = FMath::RandBool() ? 75.f : -75.f;
	}
	Sidestep -= DeltaSeconds;
	const UDewPatrols* Patrols = GetWorld()->GetSubsystem<UDewPatrols>();
	const FVector Aim = Patrols ? Patrols->Around(GetActorLocation(), To) : To;
	AddMovementInput((Aim - GetActorLocation()).GetSafeNormal2D().RotateAngleAxis(Sidestep > 0.f ? SideAngle : 0.f, FVector::UpVector));
}

void ADewGuard::Face(const FVector& At, float DeltaSeconds)
{
	const FRotator Want((At - GetActorLocation()).GetSafeNormal2D().Rotation());
	SetActorRotation(FMath::RInterpConstantTo(GetActorRotation(), FRotator(0.f, Want.Yaw, 0.f), DeltaSeconds, 160.f));
}

void ADewGuard::ShowMark()
{
	// Setting a text rebuilds what draws it even when nothing changed, so each is set only when it does
	const bool bSure = State == EDewMind::Chase;
	Mark->SetVisibility(bSure || Doubt > 0.05f);
	if (ShownSure != int32(bSure))
	{
		ShownSure = bSure;
		Mark->SetText(FText::FromString(bSure ? TEXT("!") : TEXT("?")));
		Mark->SetTextRenderColor(bSure ? Sentry::SureColour : Sentry::WaryColour);
	}
	// One stroke for each fifth of its health left, shown once it has been hit
	Pips->SetVisibility(Life < MaxLife);
	const int32 Strokes = FMath::CeilToInt32(Life / MaxLife * 5.f);
	if (ShownStrokes != Strokes)
	{
		ShownStrokes = Strokes;
		Pips->SetText(FText::FromString(FString::ChrN(Strokes, TEXT('I'))));
	}
	if (const APlayerCameraManager* Camera = UGameplayStatics::GetPlayerCameraManager(this, 0))
	{
		// Text reads from its +X side, so it is turned to look back at the camera
		const FRotator Back(0.f, (Camera->GetCameraLocation() - Mark->GetComponentLocation()).Rotation().Yaw, 0.f);
		Mark->SetWorldRotation(Back);
		Pips->SetWorldRotation(Back);
	}
}

void ADewGuard::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	UDewPatrols* Patrols = GetWorld()->GetSubsystem<UDewPatrols>();
	AKawaCharacter* Kawa = Cast<AKawaCharacter>(UGameplayStatics::GetPlayerPawn(this, 0));
	if (!Kawa || Points.IsEmpty() || (Patrols && Patrols->Busy()))
	{
		// Its swing plays on while it is held, so a blow kept for later would land with no swing to see
		LandIn = -1.f;
		return;
	}
	const FVector Here = GetActorLocation();
	const bool bSafe = Patrols && Patrols->Sheltered(Kawa->GetActorLocation());
	// Pushed or fallen onto a refuge's ground itself, where it does not strike either
	const bool bHallowed = bSafe || (Patrols && Patrols->Sheltered(Here));
	Rest -= DeltaSeconds;
	if (LandIn >= 0.f && (LandIn -= DeltaSeconds) < 0.f)
	{
		const FVector To = Kawa->GetActorLocation() - Here;
		UCombat* Fight = GetWorld()->GetSubsystem<UCombat>();
		if (Fight && !bHallowed && To.Size2D() < Sentry::BlowReach && FMath::Abs(To.Z) < 150.0
			&& FVector::DotProduct(GetActorForwardVector(), To.GetSafeNormal2D()) > FMath::Cos(FMath::DegreesToRadians(Sentry::BlowHalfArc)) && UCombat::Clear(*this, *Kawa))
		{
			Fight->Hurt(StrikeDamage, *this);
		}
	}
	if (Mesgul())
	{
		// Mid-swing or staggering from a blow: it neither walks nor thinks until that is over
		ShowMark();
		return;
	}
	const bool bSeen = Sees(*Kawa);
	if (bSeen)
	{
		LastSeen = Kawa->GetActorLocation();
		Unseen = 0.f;
		const float Near = FMath::GetMappedRangeValueClamped(FVector2D(400.f, SightRange), FVector2D(Sentry::SureNear, Sentry::SureFar), FVector::Dist(Here, LastSeen));
		Doubt = FMath::Min(1.f, Doubt + DeltaSeconds / Near);
	}
	else
	{
		Unseen += DeltaSeconds;
		Doubt = FMath::Max(0.f, Doubt - DeltaSeconds / Sentry::Forget);
	}

	switch (State)
	{
	case EDewMind::Patrol:
	{
		const bool bHeard = !bSeen && !bSafe && Kawa->GetVelocity().Size2D() > Sentry::RunHeard && FVector::Dist(Here, Kawa->GetActorLocation()) < HearRange;
		if (bSeen || bHeard)
		{
			LastSeen = Kawa->GetActorLocation();
			Doubt = FMath::Max(Doubt, 0.1f);
			Become(EDewMind::Wary);
			break;
		}
		if (Points.Num() == 1)
		{
			if (FVector::Dist2D(Here, Points[0]) > 80.0)
			{
				Go(Points[0], Sentry::WalkSpeed, DeltaSeconds);
			}
			else
			{
				SetActorRotation(FMath::RInterpConstantTo(GetActorRotation(), FRotator(0.f, PostYaw, 0.f), DeltaSeconds, 90.f));
			}
			break;
		}
		if (FVector::Dist2D(Here, Points[Next]) < 80.0)
		{
			Step = Next == Points.Num() - 1 ? -1 : Next == 0 ? 1 : Step;
			Next += Step;
		}
		Go(Points[Next], Sentry::WalkSpeed, DeltaSeconds);
		break;
	}
	case EDewMind::Wary:
		Face(LastSeen, DeltaSeconds);
		if (Doubt >= 1.f)
		{
			Become(EDewMind::Chase);
			UE_LOG(LogDewPatrol, Log, TEXT("%s gives chase"), *GetName());
		}
		else if (Doubt <= 0.f)
		{
			Become(EDewMind::Patrol);
		}
		break;
	case EDewMind::Chase:
	{
		const FVector Gap = Kawa->GetActorLocation() - Here;
		if (!bHallowed && bSeen && Gap.Size2D() < StrikeReach && FMath::Abs(Gap.Z) < 150.0)
		{
			Face(Kawa->GetActorLocation(), DeltaSeconds * 3.f);
			if (Rest <= 0.f)
			{
				GetCharacterMovement()->StopMovementImmediately();
				TekSeferlik(TEXT("Sword_Attack"), 1.f);
				const UAnimSequence* Swing = Anim(TEXT("Sword_Attack"));
				LandIn = (Swing ? Swing->GetPlayLength() : 1.f) * Sentry::Impact;
				Rest = Sentry::BetweenBlows;
			}
			break;
		}
		const double Strayed = FVector::Dist2D(Here, Points[FMath::Clamp(Next, 0, Points.Num() - 1)]);
		// It turns back at the threshold: it follows nobody into a place of worship and does not cross one
		if (Unseen > Sentry::GiveUp || Strayed > Sentry::Leash || bHallowed)
		{
			Doubt = 0.f;
			Become(EDewMind::Return);
			UE_LOG(LogDewPatrol, Log, TEXT("%s gives up the chase"), *GetName());
			if (bSafe)
			{
				Kawa->Soyle(FText::FromString(TEXT("Sığınak")), FText::FromString(TEXT("Dêw'ler ibadethaneye girmez. Burada güvendesin; çekiç de burada inmez.")), 5.f);
			}
			break;
		}
		Go(LastSeen, Sentry::ChaseSpeed, DeltaSeconds);
		break;
	}
	case EDewMind::Down:
		break;
	case EDewMind::Return:
		// Not until it is well back inside its leash: at the very end of it, seeing Kawa would start a chase
		// that the leash ends at once, over and over
		if (bSeen && FVector::Dist2D(Here, Points[Next]) < Sentry::Leash * Sentry::HeedAgain)
		{
			Become(EDewMind::Wary);
		}
		else if (FVector::Dist2D(Here, Points[Next]) < 120.0)
		{
			Become(EDewMind::Patrol);
		}
		else
		{
			Go(Points[Next], Sentry::WalkSpeed, DeltaSeconds);
		}
		break;
	}
	ShowMark();
}

bool UDewPatrols::DoesSupportWorldType(const EWorldType::Type Type) const
{
	return Type == EWorldType::Game || Type == EWorldType::PIE;
}

bool UDewPatrols::Busy() const
{
	if (bCatching)
	{
		return true;
	}
	// A cutscene, the anvil or photo mode has the view: the player cannot steer, so being hunted meanwhile is unfair
	const APlayerController* Player = GetWorld()->GetFirstPlayerController();
	return Player && Player->GetPawn() && Player->GetViewTarget() != Player->GetPawn();
}

int32 UDewPatrols::Guards() const
{
	int32 Standing = 0;
	for (const TWeakObjectPtr<ADewGuard>& One : Watch)
	{
		Standing += One.IsValid() && One->Alive();
	}
	return Standing;
}

void UDewPatrols::OnWorldBeginPlay(UWorld& World)
{
	Super::OnWorldBeginPlay(World);
	UGorevYoneticisi* Quests = World.GetGameInstance() ? World.GetGameInstance()->GetSubsystem<UGorevYoneticisi>() : nullptr;
	if (Quests)
	{
		QuestHook = Quests->GorevBitti.AddUObject(this, &UDewPatrols::QuestDone);
		ResetHook = Quests->StartedOver.AddUObject(this, &UDewPatrols::StartOver);
	}
	// Kawa is not in the world yet on this call; his starting place is the first place to be sent back to
	World.GetTimerManager().SetTimer(Start, this, &UDewPatrols::Remember, 0.5f, false);
	if (Quests && Quests->HepsiBitti())
	{
		return;
	}
	SetOut();
}

void UDewPatrols::StartOver()
{
	// The story begins again, and so does Dehak's watch: also after the last quest sent the dêws away
	for (const TWeakObjectPtr<ADewGuard>& One : Watch)
	{
		if (One.IsValid())
		{
			One->Destroy();
		}
	}
	Watch.Reset();
	SetOut();
	Remember();
}

bool UDewPatrols::Sheltered(const FVector& At) const
{
	return Refuges.ContainsByPredicate([&At](const TPair<FVector2D, double>& One) { return FVector2D::Distance(FVector2D(At), One.Key) < One.Value; });
}

FVector UDewPatrols::Around(const FVector& From, const FVector& To) const
{
	const FVector2D Origin(From);
	const FVector2D Goal(To);
	for (const TPair<FVector2D, double>& One : Refuges)
	{
		const double Clear = One.Value + Sentry::Berth;
		const FVector2D Closest = FMath::ClosestPointOnSegment2D(One.Key, Origin, Goal);
		const double Pass = FVector2D::Distance(Closest, One.Key);
		const double Off = FVector2D::Distance(Origin, One.Key);
		// Someone standing right beside the edge has taken no refuge: the berth is for passing by, not for reaching him
		const bool bBeside = FVector2D::Distance(Goal, One.Key) < Clear + Sentry::Berth;
		if (Off >= One.Value && Pass >= One.Value && (Pass >= Clear || bBeside))
		{
			continue;
		}
		// From inside, which only a fall or a push does, straight out by the shortest way
		FVector2D Side = ((Off < Clear ? Origin : Closest) - One.Key).GetSafeNormal();
		if (Side.IsNearlyZero())
		{
			Side = (Goal - Origin).GetSafeNormal().GetRotated(90.f);
		}
		return FVector(One.Key + Side * (Clear + Sentry::Berth), From.Z);
	}
	return To;
}

void UDewPatrols::MarkRefuges(const FJsonObject& Duty)
{
	Refuges.Reset();
	const TArray<TSharedPtr<FJsonValue>>* Named = nullptr;
	const TArray<TSharedPtr<FJsonValue>>* Listed = nullptr;
	const TSharedPtr<FJsonObject> Story = PlanData::Read(TEXT("hikaye.json"));
	if (!Duty.TryGetArrayField(TEXT("siginaklar"), Named) || !Story || !Story->TryGetArrayField(TEXT("yerler"), Listed))
	{
		return;
	}
	for (const TSharedPtr<FJsonValue>& Name : *Named)
	{
		const TSharedPtr<FJsonValue>* Found = Listed->FindByPredicate([&Name](const TSharedPtr<FJsonValue>& One) { return One->AsObject()->GetStringField(TEXT("id")) == Name->AsString(); });
		const TSharedPtr<FJsonObject>* Pos = nullptr;
		double Radius = 0.0;
		if (Found && (*Found)->AsObject()->TryGetObjectField(TEXT("pos"), Pos) && (*Found)->AsObject()->TryGetNumberField(TEXT("r"), Radius))
		{
			Refuges.Emplace(FVector2D((*Pos)->GetNumberField(TEXT("x")), (*Pos)->GetNumberField(TEXT("z"))) * 100.0, Radius * 100.0);
		}
		else
		{
			UE_LOG(LogDewPatrol, Warning, TEXT("Refuge '%s' (devriye.siginaklar) is no place with a pos and r in hikaye.json"), *Name->AsString());
		}
	}
	UE_LOG(LogDewPatrol, Log, TEXT("%d places of worship are a refuge"), Refuges.Num());
}

void UDewPatrols::SetOut()
{
	UWorld& World = *GetWorld();
	const TSharedPtr<FJsonObject> Plan = PlanData::Read(TEXT("harita.json"));
	const TSharedPtr<FJsonObject>* Duty = nullptr;
	if (!Plan || !Plan->TryGetObjectField(TEXT("devriye"), Duty))
	{
		UE_LOG(LogDewPatrol, Warning, TEXT("The plan sets no watch (devriye), so no dêw patrols"));
		return;
	}
	MarkRefuges(**Duty);
	const auto Ground = [&World](double X, double Z)
	{
		// Plan metres to world centimetres, dropped onto whatever ground is there
		FVector At(X * 100.0, Z * 100.0, 0.0);
		FHitResult Hit;
		if (World.LineTraceSingleByChannel(Hit, At + FVector(0, 0, 8000), At - FVector(0, 0, 8000), ECC_WorldStatic))
		{
			At.Z = Hit.ImpactPoint.Z;
		}
		return At;
	};
	const auto Post = [this, &World](const TArray<FVector>& Route, int32 StartAt, float Yaw)
	{
		FActorSpawnParameters How;
		How.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
		if (ADewGuard* Guard = World.SpawnActor<ADewGuard>(ADewGuard::StaticClass(), Route[StartAt] + FVector(0, 0, 130), FRotator(0.f, Yaw, 0.f), How))
		{
			Guard->Watch(Route, StartAt, Yaw);
			Watch.Add(Guard);
		}
	};
	const TArray<TSharedPtr<FJsonValue>>* Routes = nullptr;
	if ((*Duty)->TryGetArrayField(TEXT("rotalar"), Routes))
	{
		for (const TSharedPtr<FJsonValue>& Line : *Routes)
		{
			TArray<FVector> Route;
			for (const TSharedPtr<FJsonValue>& Point : Line->AsArray())
			{
				const TArray<TSharedPtr<FJsonValue>>& Pair = Point->AsArray();
				if (Pair.Num() >= 2)
				{
					Route.Add(Ground(Pair[0]->AsNumber(), Pair[1]->AsNumber()));
				}
			}
			if (Route.Num() >= 2)
			{
				// One from each end, so the two cross in the middle and the route is never unwatched for long
				Post(Route, 0, (Route[1] - Route[0]).Rotation().Yaw);
				Post(Route, Route.Num() - 1, (Route[Route.Num() - 2] - Route.Last()).Rotation().Yaw);
			}
		}
	}
	const TArray<TSharedPtr<FJsonValue>>* Posts = nullptr;
	if ((*Duty)->TryGetArrayField(TEXT("nobetciler"), Posts))
	{
		for (const TSharedPtr<FJsonValue>& Place : *Posts)
		{
			const TArray<TSharedPtr<FJsonValue>>& Triple = Place->AsArray();
			if (Triple.Num() >= 3)
			{
				Post({Ground(Triple[0]->AsNumber(), Triple[1]->AsNumber())}, 0, float(Triple[2]->AsNumber()));
			}
		}
	}
	// Two on one route meet in the middle: they walk through each other instead of pushing head-on
	for (const TWeakObjectPtr<ADewGuard>& One : Watch)
	{
		for (const TWeakObjectPtr<ADewGuard>& Other : Watch)
		{
			if (One != Other)
			{
				One->GetCapsuleComponent()->IgnoreActorWhenMoving(Other.Get(), true);
			}
		}
	}
	UE_LOG(LogDewPatrol, Log, TEXT("%d dêws keep watch"), Guards());
}

void UDewPatrols::Deinitialize()
{
	UGorevYoneticisi* Quests = GetWorld() && GetWorld()->GetGameInstance() ? GetWorld()->GetGameInstance()->GetSubsystem<UGorevYoneticisi>() : nullptr;
	if (Quests)
	{
		Quests->GorevBitti.Remove(QuestHook);
		Quests->StartedOver.Remove(ResetHook);
	}
	Super::Deinitialize();
}

void UDewPatrols::Remember()
{
	if (const APawn* Kawa = UGameplayStatics::GetPlayerPawn(this, 0))
	{
		SafePlace = Kawa->GetActorLocation();
		SafeFacing = Kawa->GetActorRotation();
	}
}

void UDewPatrols::QuestDone(const FGorevSatiri& Quest)
{
	Remember();
	const UGorevYoneticisi* Quests = GetWorld()->GetGameInstance()->GetSubsystem<UGorevYoneticisi>();
	if (Quests && Quests->HepsiBitti())
	{
		// Dehak has fallen: nobody is left to keep his watch
		for (const TWeakObjectPtr<ADewGuard>& One : Watch)
		{
			if (One.IsValid())
			{
				One->Destroy();
			}
		}
		Watch.Reset();
		UE_LOG(LogDewPatrol, Log, TEXT("Every quest is done; the dêws are gone"));
	}
}

void UDewPatrols::Catch(AKawaCharacter& Kawa)
{
	if (bCatching)
	{
		return;
	}
	bCatching = true;
	++Caught;
	Kawa.TuslariAc(false);
	Kawa.GetCharacterMovement()->StopMovementImmediately();
	if (APlayerController* Player = Cast<APlayerController>(Kawa.GetController()); Player && Player->PlayerCameraManager)
	{
		Player->PlayerCameraManager->StartCameraFade(0.f, 1.f, Sentry::FadeOut, FLinearColor::Black, false, true);
	}
	GetWorld()->GetTimerManager().SetTimer(Dark, this, &UDewPatrols::SendHome, Sentry::FadeOut + 0.15f, false);
	UE_LOG(LogDewPatrol, Log, TEXT("Kawa is caught (%d times now)"), Caught);
}

void UDewPatrols::SendHome()
{
	for (const TWeakObjectPtr<ADewGuard>& One : Watch)
	{
		if (One.IsValid())
		{
			One->StandDown();
		}
	}
	bCatching = false;
	AKawaCharacter* Kawa = Cast<AKawaCharacter>(UGameplayStatics::GetPlayerPawn(this, 0));
	if (!Kawa)
	{
		return;
	}
	Kawa->SetActorLocationAndRotation(SafePlace, SafeFacing, false, nullptr, ETeleportType::TeleportPhysics);
	// Photo mode holds his keys too while it is open, and gives them back itself when it closes
	const APlayerController* Holder = Cast<APlayerController>(Kawa->GetController());
	const ANewrozHUD* Hud = Holder ? Cast<ANewrozHUD>(Holder->GetHUD()) : nullptr;
	if (!(Hud && Hud->GetFotografModu() && Hud->GetFotografModu()->Acik()))
	{
		Kawa->TuslariAc(true);
	}
	if (APlayerController* Player = Cast<APlayerController>(Kawa->GetController()))
	{
		Player->SetControlRotation(SafeFacing);
		if (Player->PlayerCameraManager)
		{
			Player->PlayerCameraManager->StartCameraFade(1.f, 0.f, Sentry::FadeIn, FLinearColor::Black, false, false);
		}
	}
	Kawa->Soyle(FText::FromString(TEXT("Dêw")), FText::FromString(TEXT("Bisekine! (Dur!) · Dêwler seni alt etti; son güvenli yere döndün.")), 5.f);
}
