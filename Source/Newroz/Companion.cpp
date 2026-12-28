#include "Companion.h"

#include "GameFramework/PlayerController.h"
#include "Camera/PlayerCameraManager.h"
#include "AIController.h"
#include "Animation/AnimSequence.h"
#include "Combat.h"
#include "Components/CapsuleComponent.h"
#include "DewPatrol.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GorevYoneticisi.h"
#include "Halay.h"
#include "KawaCharacter.h"
#include "Kismet/GameplayStatics.h"
#include "PlanData.h"
#include "TimerManager.h"

DEFINE_LOG_CATEGORY_STATIC(LogCompanion, Log, All);

// Named, not anonymous: file-local names of different files must not meet when the module is compiled as one unit
namespace Friend
{
	// Her place: a step behind Kawa and to his right (cm)
	constexpr float Back = 180.f;
	constexpr float Aside = 110.f;
	// She rejoins this far behind the camera (cm)
	constexpr double BehindEye = 160.0;
	// Nearer than this to her place she stands
	constexpr float Near = 90.f;
	// She keeps Kawa's own pace and adds this much speed (cm/s) for every cm she is out of her place
	constexpr float CatchUp = 1.2f;
	// Faster than Kawa's run, or she would never catch up with him
	constexpr float RunSpeed = 780.f;
	// Seconds without getting a metre nearer, more than a few steps from him, before she is simply beside him again
	constexpr float StuckFor = 3.f;
	constexpr float StuckBeyond = 500.f;
	constexpr float BlowReach = 150.f;
	// Slower than the dêw's own blows, so she helps the fight without winning it alone
	constexpr float BetweenBlows = 2.4f;
	constexpr float Impact = 0.4f;
	// She tends Kawa when his health is under this, and then not again for a while (s)
	constexpr float TendBelow = 60.f;
	constexpr float BetweenMendings = 30.f;
	constexpr float TalkEveryMin = 45.f;
	constexpr float TalkEveryMax = 80.f;
}

ACompanion::ACompanion()
{
	Kit = TEXT("/Game/Karakterler/HalkKadin/halk_kadin");
	KosmaHizi = Friend::RunSpeed;
	AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;
	AIControllerClass = AAIController::StaticClass();
	// Kawa walks through her: a friend must never be what blocks a doorway
	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
}

void ACompanion::Become(const FJsonObject& Who)
{
	Ad = Who.GetStringField(TEXT("ad"));
	FString Outfit;
	if (Who.TryGetStringField(TEXT("kit"), Outfit) && Outfit != Kit)
	{
		Kit = Outfit;
		Giydir();
	}
	const TSharedPtr<FJsonObject>* Said = nullptr;
	if (Who.TryGetObjectField(TEXT("sozler"), Said))
	{
		for (const auto& Kind : (*Said)->Values)
		{
			TArray<FString>& Of = Lines.Add(FName(*Kind.Key));
			for (const TSharedPtr<FJsonValue>& Line : Kind.Value->AsArray())
			{
				Of.Add(Line->AsString());
			}
		}
	}
}

int32 ACompanion::Bond() const
{
	const UGameInstance* Game = GetGameInstance();
	const UGorevYoneticisi* Quests = Game ? Game->GetSubsystem<UGorevYoneticisi>() : nullptr;
	return Quests ? Quests->Sira() : 0;
}

FText ACompanion::EtkilesimYazisi() const
{
	return FText::FromString(FString::Printf(TEXT("%s: %s"), *Ad, bWaiting ? TEXT("yanına çağır") : TEXT("burada beklesin")));
}

void ACompanion::Etkiles(AKawaCharacter* Kawa)
{
	bWaiting = !bWaiting;
	Foe.Reset();
	if (Kawa)
	{
		Say(*Kawa, bWaiting ? TEXT("bekle") : TEXT("gel"));
	}
}

void ACompanion::Say(AKawaCharacter& Kawa, FName When)
{
	const TArray<FString>* Of = Lines.Find(When);
	if (Of && !Of->IsEmpty())
	{
		Kawa.Soyle(FText::FromString(Ad), FText::FromString((*Of)[FMath::RandRange(0, Of->Num() - 1)]), 4.f);
	}
}

void ACompanion::Go(const FVector& To, float Speed, float DeltaSeconds)
{
	GetCharacterMovement()->MaxWalkSpeed = Speed;
	// No navigation mesh in the map: walk straight, and step round whatever stops her for a moment
	Stuck = GetVelocity().Size2D() < 20.f ? Stuck + DeltaSeconds : 0.f;
	if (Stuck > 0.6f && Sidestep <= 0.f)
	{
		Sidestep = 0.9f;
		SideAngle = FMath::RandBool() ? 75.f : -75.f;
	}
	Sidestep -= DeltaSeconds;
	AddMovementInput((To - GetActorLocation()).GetSafeNormal2D().RotateAngleAxis(Sidestep > 0.f ? SideAngle : 0.f, FVector::UpVector));
}

void ACompanion::Rejoin(const AKawaCharacter& Kawa)
{
	// Her place behind Kawa is in front of the camera that follows him, so she would be seen to appear there.
	// Behind the camera first; her usual place only if nothing behind the camera is free ground.
	const FVector Usual = Kawa.GetActorLocation() - Kawa.GetActorForwardVector() * Friend::Back + Kawa.GetActorRightVector() * Friend::Aside;
	FVector At = Usual;
	const APlayerController* Player = Cast<APlayerController>(Kawa.GetController());
	if (Player && Player->PlayerCameraManager)
	{
		const FVector Eye = Player->PlayerCameraManager->GetCameraLocation();
		const FVector Back = -Player->PlayerCameraManager->GetCameraRotation().Vector().GetSafeNormal2D();
		const FVector Side = FVector::CrossProduct(FVector::UpVector, Back);
		FCollisionQueryParams Skip;
		Skip.AddIgnoredActor(this);
		Skip.AddIgnoredActor(&Kawa);
		const float HalfHeight = GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
		for (const FVector& Tried : { Eye + Back * Friend::BehindEye, Eye + Back * Friend::BehindEye + Side * 150.0, Eye + Back * Friend::BehindEye - Side * 150.0 })
		{
			FHitResult Ground;
			const FVector Level(Tried.X, Tried.Y, Kawa.GetActorLocation().Z);
			if (!GetWorld()->LineTraceSingleByChannel(Ground, Level + FVector(0, 0, 150), Level - FVector(0, 0, 400), ECC_WorldStatic, Skip))
			{
				continue;
			}
			const FVector Stand = Ground.ImpactPoint + FVector(0, 0, HalfHeight + 5.f);
			if (!GetWorld()->OverlapBlockingTestByChannel(Stand, FQuat::Identity, ECC_Pawn, GetCapsuleComponent()->GetCollisionShape(), Skip))
			{
				At = Stand;
				break;
			}
		}
	}
	SetActorLocation(At, false, nullptr, ETeleportType::TeleportPhysics);
	GetCharacterMovement()->StopMovementImmediately();
	Stuck = 0.f;
	Behind = 0.f;
	Closest = TNumericLimits<double>::Max();
	++Caught;
}

ADewGuard* ACompanion::Threat(const AKawaCharacter& Kawa) const
{
	ADewGuard* Nearest = nullptr;
	double Best = FightRange;
	for (TActorIterator<ADewGuard> It(GetWorld()); It; ++It)
	{
		const double Away = FVector::Dist2D(It->GetActorLocation(), Kawa.GetActorLocation());
		if (It->Alive() && It->Mind() == EDewMind::Chase && Away < Best)
		{
			Best = Away;
			Nearest = *It;
		}
	}
	return Nearest;
}

void ACompanion::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	AKawaCharacter* Kawa = Cast<AKawaCharacter>(UGameplayStatics::GetPlayerPawn(this, 0));
	const UDewPatrols* Patrols = GetWorld()->GetSubsystem<UDewPatrols>();
	if (!Kawa || (Patrols && Patrols->Busy()))
	{
		// As with the dêws: a blow kept through the hold would land after her swing is long over
		LandIn = -1.f;
		return;
	}
	const FVector Here = GetActorLocation();
	BlowIn -= DeltaSeconds;
	MendIn -= DeltaSeconds;
	// No blow of hers lands on a refuge's ground either, whichever of the two stands on it
	const auto Sheltered = [Patrols](const FVector& At) { return Patrols && Patrols->Sheltered(At); };
	if (LandIn >= 0.f && (LandIn -= DeltaSeconds) < 0.f && Foe.IsValid() && Foe->Alive() && !Sheltered(Here) && !Sheltered(Foe->GetActorLocation())
		&& FVector::Dist2D(Here, Foe->GetActorLocation()) < Friend::BlowReach + 60.f && FMath::Abs(Here.Z - Foe->GetActorLocation().Z) < 150.0 && UCombat::Clear(*this, *Foe))
	{
		Foe->Hurt(Damage(), *this, false);
		++Struck;
	}
	UHalayHalkasi* Ring = GetWorld()->GetSubsystem<UHalayHalkasi>();
	if (Ring && (HalayCekiyor() || Ring->Merkezi(*this)) && (!Kawa->HalayCekiyor() || bWaiting || Foe.IsValid()))
	{
		HalayiBirak();
	}
	if (Mesgul() || bWaiting)
	{
		return;
	}

	const double Apart = FVector::Dist2D(Here, Kawa->GetActorLocation());
	if (Apart > TooFar)
	{
		// Also after Kawa has fallen and woken at his checkpoint: she is there with him
		Foe.Reset();
		Rejoin(*Kawa);
		return;
	}

	ADewGuard* Dew = Threat(*Kawa);
	if (Dew && !Foe.IsValid())
	{
		Say(*Kawa, TEXT("dovus"));
	}
	Foe = Dew;
	if (Dew)
	{
		const FVector To = Dew->GetActorLocation() - Here;
		if (To.Size2D() > Friend::BlowReach)
		{
			Go(Dew->GetActorLocation(), Friend::RunSpeed, DeltaSeconds);
		}
		else
		{
			SetActorRotation(FMath::RInterpConstantTo(GetActorRotation(), FRotator(0.f, To.Rotation().Yaw, 0.f), DeltaSeconds, 400.f));
			if (BlowIn <= 0.f && !Sheltered(Here) && !Sheltered(Dew->GetActorLocation()))
			{
				const TCHAR* Clip = Anim(TEXT("Punch_Cross")) ? TEXT("Punch_Cross") : TEXT("Sword_Attack");
				TekSeferlik(Clip, 1.f);
				LandIn = Anim(Clip) ? Anim(Clip)->GetPlayLength() * Friend::Impact : 0.4f;
				BlowIn = Friend::BetweenBlows;
			}
		}
		return;
	}

	UCombat* Fight = GetWorld()->GetSubsystem<UCombat>();
	// Not while any dêw is still after him, however far: a chasing dêw sees further than she fights
	bool bHunted = false;
	for (TActorIterator<ADewGuard> It(GetWorld()); It; ++It)
	{
		bHunted |= It->Alive() && It->Mind() == EDewMind::Chase;
	}
	if (Fight && Fight->Health() < Friend::TendBelow && MendIn <= 0.f && Apart < 350.0 && !bHunted)
	{
		Fight->Mend(Mending());
		MendIn = Friend::BetweenMendings;
		++Tended;
		Say(*Kawa, TEXT("sifa"));
		UE_LOG(LogCompanion, Log, TEXT("%s tends Kawa: +%.0f, now %.0f"), *Ad, Mending(), Fight->Health());
	}

	// Kawa dances: she takes a place in his ring instead of standing behind it
	const AActor* Middle = Ring && Kawa->HalayCekiyor() ? Ring->Merkezi(*Kawa) : nullptr;
	if (Middle && !bHunted && Ring->Gir(*this, *Middle))
	{
		const FVector Spot = Ring->Yer(*this).Get(Here);
		if (!HalayCekiyor() && FVector::Dist2D(Here, Spot) > 50.0)
		{
			Go(Ring->Yol(*this), 300.f, DeltaSeconds);
		}
		else if (!HalayCekiyor())
		{
			GetCharacterMovement()->StopMovementImmediately();
			HalayaDur();
		}
		return;
	}

	const FVector Place = Kawa->GetActorLocation() - Kawa->GetActorForwardVector() * Friend::Back + Kawa->GetActorRightVector() * Friend::Aside;
	const double Off = FVector::Dist2D(Here, Place);
	// Kawa turning on the spot swings her place round him: she does not chase it until he has moved off
	if (Off > Friend::Near && Apart > Friend::Back + Friend::Aside)
	{
		const float Pace = Kawa->GetVelocity().Size2D();
		Go(Place, FMath::Clamp(Pace + (Off - Friend::Near) * Friend::CatchUp, 160.f, Friend::RunSpeed), DeltaSeconds);
		// Measured by ground gained, not by speed: sliding along a wall is moving, and gets her nowhere.
		// Only while Kawa stands: behind a running Kawa she gains no ground either, and is not stuck.
		if (Off < Closest - 100.0 || Pace > 100.f)
		{
			Closest = Off;
			Behind = 0.f;
		}
		else if ((Behind += DeltaSeconds) > Friend::StuckFor)
		{
			if (Apart > Friend::StuckBeyond)
			{
				Rejoin(*Kawa);
			}
			Closest = Off;
			Behind = 0.f;
		}
		TalkIn -= DeltaSeconds;
		if (TalkIn <= 0.f && !Kawa->KonusmaVar())
		{
			TalkIn = FMath::FRandRange(Friend::TalkEveryMin, Friend::TalkEveryMax);
			Say(*Kawa, TEXT("yolda"));
		}
	}
	else
	{
		Closest = TNumericLimits<double>::Max();
		Behind = 0.f;
	}
}

bool UCompanions::DoesSupportWorldType(const EWorldType::Type Type) const
{
	return Type == EWorldType::Game || Type == EWorldType::PIE;
}

void UCompanions::OnWorldBeginPlay(UWorld& World)
{
	Super::OnWorldBeginPlay(World);
	if (UGorevYoneticisi* Quests = World.GetGameInstance() ? World.GetGameInstance()->GetSubsystem<UGorevYoneticisi>() : nullptr)
	{
		QuestHook = Quests->GorevBitti.AddUObject(this, &UCompanions::QuestDone);
	}
	// Kawa is not in the world yet on this call
	World.GetTimerManager().SetTimer(Start, this, &UCompanions::Arrive, 0.6f, false);
}

void UCompanions::Deinitialize()
{
	UGorevYoneticisi* Quests = GetWorld() && GetWorld()->GetGameInstance() ? GetWorld()->GetGameInstance()->GetSubsystem<UGorevYoneticisi>() : nullptr;
	if (Quests)
	{
		Quests->GorevBitti.Remove(QuestHook);
	}
	Super::Deinitialize();
}

void UCompanions::Arrive()
{
	const APawn* Kawa = UGameplayStatics::GetPlayerPawn(this, 0);
	const TSharedPtr<FJsonObject> Data = PlanData::Read(TEXT("yoldaslar.json"));
	const TArray<TSharedPtr<FJsonValue>>* Who = nullptr;
	if (!Kawa || !Data || !Data->TryGetArrayField(TEXT("yoldaslar"), Who))
	{
		UE_LOG(LogCompanion, Warning, TEXT("No companions: Veri/yoldaslar.json is missing or Kawa is not in the world"));
		return;
	}
	int32 Nth = 0;
	for (const TSharedPtr<FJsonValue>& One : *Who)
	{
		const FVector At = Kawa->GetActorLocation() - Kawa->GetActorForwardVector() * 180.f + Kawa->GetActorRightVector() * (110.f + 120.f * Nth++);
		FActorSpawnParameters How;
		How.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
		if (ACompanion* Friend = GetWorld()->SpawnActor<ACompanion>(ACompanion::StaticClass(), At, Kawa->GetActorRotation(), How))
		{
			Friend->Become(*One->AsObject());
			Friends.Add(Friend);
			UE_LOG(LogCompanion, Log, TEXT("%s walks with Kawa"), *Friend->Name());
		}
	}
}

void UCompanions::QuestDone(const FGorevSatiri& Quest)
{
	AKawaCharacter* Kawa = Cast<AKawaCharacter>(UGameplayStatics::GetPlayerPawn(this, 0));
	for (const TWeakObjectPtr<ACompanion>& One : Friends)
	{
		if (One.IsValid())
		{
			if (Kawa)
			{
				One->QuestKept(*Kawa);
			}
			UE_LOG(LogCompanion, Log, TEXT("%s grows stronger: blow %.0f, mending %.0f"), *One->Name(), One->Damage(), One->Mending());
		}
	}
}
