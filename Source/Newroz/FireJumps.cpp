#include "FireJumps.h"

#include "Combat.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "FotografModu.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "KawaCharacter.h"
#include "Kismet/GameplayStatics.h"
#include "NewrozAtesi.h"
#include "NewrozHUD.h"
#include "PlanData.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

DEFINE_LOG_CATEGORY_STATIC(LogFireJumps, Log, All);

// Named, not anonymous: file-local names of different files must not meet when the module is compiled as one unit
namespace Leap
{
	// Small enough to clear: the fire's blocking capsule tops out at 150 cm x this, and Kawa's jump at 138 cm
	constexpr float FireSize = 0.45f;
	constexpr double FireRadius = 65.0 * FireSize;
	// Between two fires of the row (cm): a running jump carries 6.9 m, and has to come down before the next fire
	constexpr double Spacing = 800.0;
	// The row is looked for this far from the crossroads (cm), nearest first
	constexpr double Rings[] = { 1200.0, 1600.0, 2000.0, 2600.0, 3200.0 };
	constexpr int32 Bearings = 12;
	// Free ground asked for around every fire and at both ends of the row (cm)
	constexpr float Clear = 160.f;
	// No other fire this near: quests look for "the fire near here" and must not find one of these
	constexpr double FromOtherFires = 6000.0;
	// Above a fire means this near its middle (cm); a landing this near is a landing in it
	constexpr double Above = FireRadius + 25.0;
	constexpr double InIt = FireRadius + 30.0;
	// A jump this soon after the last one carries the streak on (s)
	constexpr float Chain = 6.f;
	constexpr float Singe = 8.f;
	constexpr float BannerSeconds = 3.f;
}

bool UFireJumps::DoesSupportWorldType(const EWorldType::Type Type) const
{
	return Type == EWorldType::Game || Type == EWorldType::PIE;
}

void UFireJumps::OnWorldBeginPlay(UWorld& World)
{
	Super::OnWorldBeginPlay(World);
	if (!SetOut(World))
	{
		UE_LOG(LogFireJumps, Warning, TEXT("No clear ground near the crossroads (yerler.dortYol) for the jumping fires"));
		return;
	}
	if (UGameViewportClient* Viewport = World.GetGameViewport())
	{
		Widget = Build();
		Viewport->AddViewportWidgetContent(Widget.ToSharedRef(), 4);
	}
}

void UFireJumps::Deinitialize()
{
	UGameViewportClient* Viewport = GetWorld() ? GetWorld()->GetGameViewport() : nullptr;
	if (Widget && Viewport)
	{
		Viewport->RemoveViewportWidgetContent(Widget.ToSharedRef());
	}
	Widget.Reset();
	Super::Deinitialize();
}

bool UFireJumps::SetOut(UWorld& World)
{
	const TSharedPtr<FJsonObject> Plan = PlanData::Read(TEXT("harita.json"));
	const TSharedPtr<FJsonObject>* Places = nullptr;
	const TSharedPtr<FJsonObject>* Crossroads = nullptr;
	if (!Plan || !Plan->TryGetObjectField(TEXT("yerler"), Places) || !(*Places)->TryGetObjectField(TEXT("dortYol"), Crossroads))
	{
		return false;
	}
	const FVector Middle = PlanData::Point(**Crossroads, 0.0);
	TArray<FVector> Others;
	for (TActorIterator<ANewrozAtesi> It(&World); It; ++It)
	{
		Others.Add(It->GetActorLocation());
	}

	// Flat ground with nothing standing on it, or nothing
	const auto Ground = [&World](const FVector& At) -> TOptional<FVector>
	{
		FHitResult Hit;
		if (!World.LineTraceSingleByChannel(Hit, At + FVector(0, 0, 5000), At - FVector(0, 0, 5000), ECC_WorldStatic) || Hit.ImpactNormal.Z < 0.97)
		{
			return {};
		}
		const FVector Chest = Hit.ImpactPoint + FVector(0, 0, Leap::Clear + 40.f);
		if (World.OverlapBlockingTestByChannel(Chest, FQuat::Identity, ECC_Pawn, FCollisionShape::MakeSphere(Leap::Clear)))
		{
			return {};
		}
		return Hit.ImpactPoint;
	};

	for (const double Ring : Leap::Rings)
	{
		for (int32 Bearing = 0; Bearing < Leap::Bearings; ++Bearing)
		{
			const double Angle = 2.0 * UE_PI * Bearing / Leap::Bearings;
			const FVector Centre = Middle + FVector(FMath::Cos(Angle), FMath::Sin(Angle), 0.0) * Ring;
			if (Others.ContainsByPredicate([&Centre](const FVector& Other) { return FVector::Dist2D(Other, Centre) < Leap::FromOtherFires; }))
			{
				continue;
			}
			// The row runs across the way out from the crossroads, so it is met side on and jumped along
			const FVector Along(-FMath::Sin(Angle), FMath::Cos(Angle), 0.0);
			TArray<FVector> Spots;
			// One step past each end as well: the run up and the last landing
			for (int32 Step = -1; Step <= Row; ++Step)
			{
				const TOptional<FVector> Spot = Ground(Centre + Along * (Step - (Row - 1) * 0.5) * Leap::Spacing);
				if (!Spot || (Spots.Num() && FMath::Abs(Spot->Z - Spots[0].Z) > 40.0))
				{
					break;
				}
				Spots.Add(*Spot);
			}
			if (Spots.Num() != Row + 2)
			{
				continue;
			}
			for (int32 Index = 1; Index <= Row; ++Index)
			{
				const FTransform At(Spots[Index]);
				ANewrozAtesi* Fire = World.SpawnActorDeferred<ANewrozAtesi>(ANewrozAtesi::StaticClass(), At);
				Fire->Boyut = Leap::FireSize;
				Fire->bYanik = true;
				// These are for jumping: they do not call the town to a halay
				Fire->CagirmaYaricapi = 0.f;
				Fire->FinishSpawning(At);
				Fires.Add(Fire);
			}
			UE_LOG(LogFireJumps, Log, TEXT("%d jumping fires set out %.0f m from the crossroads"), Fires.Num(), Ring / 100.0);
			return true;
		}
	}
	return false;
}

void UFireJumps::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	Since += DeltaTime;
	Shown = FMath::Max(0.f, Shown - DeltaTime);
	if (Run > 0 && Since > Leap::Chain)
	{
		Run = 0;
	}
	AKawaCharacter* Kawa = Cast<AKawaCharacter>(UGameplayStatics::GetPlayerPawn(this, 0));
	if (!Kawa || Fires.IsEmpty())
	{
		return;
	}
	const APlayerController* Player = Cast<APlayerController>(Kawa->GetController());
	const ANewrozHUD* Hud = Player ? Cast<ANewrozHUD>(Player->GetHUD()) : nullptr;
	bHidden = Hud && Hud->GetFotografModu() && Hud->GetFotografModu()->Acik();

	const bool bFalling = Kawa->GetCharacterMovement()->IsFalling();
	const FVector Here = Kawa->GetActorLocation();
	if (bFalling && !bInAir)
	{
		TookOff = Here;
		Over.Reset();
	}
	if (bFalling)
	{
		for (const TWeakObjectPtr<ANewrozAtesi>& Fire : Fires)
		{
			if (Fire.IsValid() && FVector::Dist2D(Fire->GetActorLocation(), Here) < Leap::Above)
			{
				Over = Fire;
			}
		}
	}
	else if (bInAir)
	{
		Landed(*Kawa);
	}
	bInAir = bFalling;
}

void UFireJumps::Landed(AKawaCharacter& Kawa)
{
	if (bThrown)
	{
		// He starts that flight inside the fire and comes down beyond it, which would read as a clean jump
		bThrown = false;
		Over.Reset();
		return;
	}
	const FVector Here = Kawa.GetActorLocation();
	for (const TWeakObjectPtr<ANewrozAtesi>& Fire : Fires)
	{
		if (!Fire.IsValid() || FVector::Dist2D(Fire->GetActorLocation(), Here) > Leap::InIt)
		{
			continue;
		}
		// Came down in the flames: out of them the way he was going, and the streak is over
		FVector Out = (Here - TookOff).GetSafeNormal2D();
		if (Out.IsNearlyZero())
		{
			Out = Kawa.GetActorForwardVector();
		}
		Kawa.LaunchCharacter(Out * 420.f + FVector(0, 0, 300.f), true, true);
		if (UCombat* Fight = GetWorld()->GetSubsystem<UCombat>())
		{
			Fight->Hurt(Leap::Singe, *Fire);
		}
		Run = 0;
		++Burns;
		bThrown = true;
		Over.Reset();
		Say(FText::FromString(TEXT("Ateş yaktı!")));
		return;
	}
	const ANewrozAtesi* Cleared = Over.Get();
	Over.Reset();
	if (!Cleared)
	{
		return;
	}
	// Over it means from one side to the other, not up and back down where he stood
	const FVector Middle = Cleared->GetActorLocation();
	if (FVector::DotProduct((TookOff - Middle).GetSafeNormal2D(), (Here - Middle).GetSafeNormal2D()) > -0.5)
	{
		return;
	}
	Run = Since <= Leap::Chain ? Run + 1 : 1;
	Since = 0.f;
	Top = FMath::Max(Top, Run);
	Say(FText::FromString(Run > 1 ? FString::Printf(TEXT("Ateşten atladın · %d üst üste"), Run) : FString(TEXT("Ateşten atladın"))));
	UE_LOG(LogFireJumps, Log, TEXT("Kawa clears a fire: %d in a row"), Run);
}

void UFireJumps::Say(const FText& What)
{
	Banner = What;
	Shown = Leap::BannerSeconds;
}

TSharedRef<SWidget> UFireJumps::Build()
{
	const TWeakObjectPtr<UFireJumps> Self(this);
	return SNew(SOverlay)
		.Visibility_Lambda([Self] { return Self.IsValid() && Self->Shown > 0.f && !Self->bHidden ? EVisibility::HitTestInvisible : EVisibility::Collapsed; })
		+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Top).Padding(FMargin(0, 150, 0, 0))
		[
			SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush")).BorderBackgroundColor(FLinearColor(0.02f, 0.02f, 0.02f, 0.6f)).Padding(FMargin(18, 8))
			[
				SNew(STextBlock)
				.Font(FCoreStyle::GetDefaultFontStyle("Bold", 16))
				.ColorAndOpacity(FLinearColor(1.f, 0.78f, 0.35f))
				.Text_Lambda([Self] { return Self.IsValid() ? Self->Banner : FText::GetEmpty(); })
			]
		];
}
