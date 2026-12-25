#include "Combat.h"

#include "Animation/AnimSequence.h"
#include "DewPatrol.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "FotografModu.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/SpringArmComponent.h"
#include "KawaCharacter.h"
#include "Misc/App.h"
#include "Kismet/GameplayStatics.h"
#include "NewrozHUD.h"
#include "Sound/SoundBase.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

DEFINE_LOG_CATEGORY_STATIC(LogCombat, Log, All);

// Named, not anonymous: file-local names of different files must not meet when the module is compiled as one unit
namespace Fight
{
	// The swing is one clip for both blows; the heavy one is the same swing wound up slower
	constexpr float HeavyRate = 0.7f;
	// Where in the swing the hammer comes down, as a share of the clip
	constexpr float Impact = 0.45f;
	// Seconds without a blow before health starts coming back, and how fast it does (per second)
	constexpr float QuietBeforeMending = 6.f;
	constexpr float Mending = 10.f;
	// Seconds of a roll during which nothing reaches Kawa
	constexpr float RollSafe = 0.75f;
	constexpr float StepIn = 650.f;
	constexpr float ShakeCm = 9.f;
	// The hammer landing holds the world almost still for a moment, the heavy blow for longer (real seconds)
	constexpr float FreezeLight = 0.05f;
	constexpr float FreezeHeavy = 0.11f;
	constexpr float FreezeRate = 0.08f;
	// How red the screen goes with a blow that gets through, and how fast that clears (per second)
	constexpr float FlashOpen = 0.3f;
	constexpr float FlashGuarded = 0.1f;
	constexpr float FlashFade = 1.6f;
	constexpr float BarWidth = 240.f;
	const FLinearColor Blood(0.72f, 0.1f, 0.08f, 1.f);
	const FLinearColor Gold(1.f, 0.82f, 0.4f, 1.f);
}

bool UCombat::DoesSupportWorldType(const EWorldType::Type Type) const
{
	return Type == EWorldType::Game || Type == EWorldType::PIE;
}

void UCombat::OnWorldBeginPlay(UWorld& World)
{
	Super::OnWorldBeginPlay(World);
	Ring = LoadObject<USoundBase>(nullptr, TEXT("/Game/Sesler/S_Hammer.S_Hammer"));
	Thud = LoadObject<USoundBase>(nullptr, TEXT("/Game/Sesler/S_Dum.S_Dum"));
	Clank = LoadObject<USoundBase>(nullptr, TEXT("/Game/Sesler/S_Tek.S_Tek"));
	if (UGameViewportClient* Viewport = World.GetGameViewport())
	{
		Widget = Build();
		Viewport->AddViewportWidgetContent(Widget.ToSharedRef(), 5);
	}
}

void UCombat::Deinitialize()
{
	if (GetWorld() && FMath::IsNearlyEqual(UGameplayStatics::GetGlobalTimeDilation(this), Fight::FreezeRate))
	{
		UGameplayStatics::SetGlobalTimeDilation(this, 1.f);
	}
	UGameViewportClient* Viewport = GetWorld() ? GetWorld()->GetGameViewport() : nullptr;
	if (Widget && Viewport)
	{
		Viewport->RemoveViewportWidgetContent(Widget.ToSharedRef());
	}
	Widget.Reset();
	Super::Deinitialize();
}

bool UCombat::Clear(const AActor& From, const AActor& To)
{
	FCollisionQueryParams Skip(SCENE_QUERY_STAT(BlowPath), false, &From);
	Skip.AddIgnoredActor(&To);
	// Chest height, as the dêws' sight is traced: a low kerb or a step does not stop a blow
	const FVector Chest(0, 0, 40);
	return !From.GetWorld()->LineTraceTestByChannel(From.GetActorLocation() + Chest, To.GetActorLocation() + Chest, ECC_Visibility, Skip);
}

AKawaCharacter* UCombat::Kawa() const
{
	return Cast<AKawaCharacter>(UGameplayStatics::GetPlayerPawn(this, 0));
}

void UCombat::Press()
{
	HeldFor = 0.f;
	UpTicks = 0;
}

void UCombat::Release()
{
	if (HeldFor >= 0.f)
	{
		HeldFor = -1.f;
		Strike(false);
	}
}

void UCombat::Rolled()
{
	RollLeft = Fight::RollSafe;
	LandIn = -1.f;
}

void UCombat::Strike(bool bHard)
{
	AKawaCharacter* Smith = Kawa();
	if (!Smith || Smith->Mesgul() || Smith->GetCharacterMovement()->IsFalling())
	{
		return;
	}
	// The hammer stays down in a mosque or a church, as the dêws' swords do
	if (const UDewPatrols* Patrols = GetWorld()->GetSubsystem<UDewPatrols>(); Patrols && Patrols->Sheltered(Smith->GetActorLocation()))
	{
		return;
	}
	float Rate = 1.1f;
	if (bHard)
	{
		Rate = Fight::HeavyRate;
		Smith->GetCharacterMovement()->StopMovementImmediately();
		Smith->TekSeferlik(TEXT("Sword_Attack"), Rate);
	}
	else
	{
		Smith->Vur();
	}
	// A step into the blow, or anything walking away is out of reach by the time the hammer comes down
	Smith->LaunchCharacter(Smith->GetActorForwardVector() * Fight::StepIn, true, false);
	const UAnimSequence* Swing = Smith->Anim(TEXT("Sword_Attack"));
	bHeavy = bHard;
	LandIn = (Swing ? Swing->GetPlayLength() : 1.f) / Rate * Fight::Impact;
}

void UCombat::Land()
{
	AKawaCharacter* Smith = Kawa();
	if (!Smith)
	{
		return;
	}
	const FVector Here = Smith->GetActorLocation();
	const FVector Ahead = Smith->GetActorForwardVector();
	const float Edge = FMath::Cos(FMath::DegreesToRadians(HalfArc));
	// The step into the blow can carry Kawa over a refuge's edge, and a dêw can be knocked onto it
	const UDewPatrols* Patrols = GetWorld()->GetSubsystem<UDewPatrols>();
	const auto Sheltered = [Patrols](const FVector& At) { return Patrols && Patrols->Sheltered(At); };
	int32 Struck = 0;
	for (TActorIterator<ADewGuard> It(GetWorld()); It; ++It)
	{
		const FVector To = It->GetActorLocation() - Here;
		if (It->Alive() && !Sheltered(Here) && !Sheltered(It->GetActorLocation()) && To.Size2D() < Reach && FMath::Abs(To.Z) < 160.0 && FVector::DotProduct(Ahead, To.GetSafeNormal2D()) > Edge && Clear(*Smith, **It))
		{
			It->Hurt(bHeavy ? HeavyDamage : LightDamage, *Smith, bHeavy);
			++Struck;
		}
	}
	if (Struck > 0)
	{
		Hits += Struck;
		Shake = bHeavy ? 1.f : 0.55f;
		Freeze = bHeavy ? Fight::FreezeHeavy : Fight::FreezeLight;
		UGameplayStatics::SetGlobalTimeDilation(this, Fight::FreezeRate);
		if (Ring)
		{
			UGameplayStatics::PlaySoundAtLocation(this, Ring, Here + Ahead * 120.f, bHeavy ? 1.f : 0.75f, bHeavy ? 0.8f : 1.15f);
		}
	}
}

float UCombat::Hurt(float Damage, const AActor& From)
{
	AKawaCharacter* Smith = Kawa();
	if (!Smith || Life <= 0.f || Rolling())
	{
		return 0.f;
	}
	const FVector To = (From.GetActorLocation() - Smith->GetActorLocation()).GetSafeNormal2D();
	const bool bGuarded = Smith->Savunuyor() && !Smith->Mesgul() && FVector::DotProduct(Smith->GetActorForwardVector(), To) > 0.2f;
	const float Taken = bGuarded ? Damage * GuardLetsThrough : Damage;
	Life = FMath::Max(0.f, Life - Taken);
	Quiet = 0.f;
	Shake = bGuarded ? 0.35f : 0.9f;
	Flash = bGuarded ? Fight::FlashGuarded : Fight::FlashOpen;
	if (USoundBase* Sound = bGuarded ? Clank : Thud)
	{
		UGameplayStatics::PlaySoundAtLocation(this, Sound, Smith->GetActorLocation(), 1.f, bGuarded ? 0.9f : 0.7f);
	}
	if (!bGuarded)
	{
		// A blow that gets through breaks his own swing
		LandIn = -1.f;
		HeldFor = -1.f;
		Smith->TekSeferlik(TEXT("Hit_Chest"), 1.4f);
	}
	UE_LOG(LogCombat, Log, TEXT("Kawa takes %.0f (%s), %.0f left"), Taken, bGuarded ? TEXT("guarded") : TEXT("open"), Life);
	if (Life <= 0.f)
	{
		if (UDewPatrols* Patrols = GetWorld()->GetSubsystem<UDewPatrols>())
		{
			Patrols->Catch(*Smith);
		}
		// He wakes at the checkpoint whole again
		Life = FullHealth;
	}
	return Taken;
}

void UCombat::Rattle(float DeltaTime)
{
	AKawaCharacter* Smith = Kawa();
	USpringArmComponent* Arm = Smith ? Smith->FindComponentByClass<USpringArmComponent>() : nullptr;
	if (!Arm)
	{
		return;
	}
	if (!bArmKnown)
	{
		ArmRest = Arm->SocketOffset;
		bArmKnown = true;
	}
	Shake = FMath::Max(0.f, Shake - DeltaTime * 3.5f);
	Arm->SocketOffset = ArmRest + (Shake > 0.f && bShakeAndFlash ? FMath::VRand() * Shake * Shake * Fight::ShakeCm : FVector::ZeroVector);
}

void UCombat::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	// Counted in real time: DeltaTime is itself slowed while the world stands still
	Freeze -= FApp::GetDeltaTime();
	// Photo mode stops time itself and puts back what it found: only a rate that is still this one is undone,
	// and one that photo mode put back after the moment had passed is undone as well
	if (Freeze <= 0.f && FMath::IsNearlyEqual(UGameplayStatics::GetGlobalTimeDilation(this), Fight::FreezeRate))
	{
		UGameplayStatics::SetGlobalTimeDilation(this, 1.f);
	}
	Flash = FMath::Max(0.f, Flash - DeltaTime * Fight::FlashFade);
	AKawaCharacter* Smith = Kawa();
	if (!Smith)
	{
		return;
	}
	const APlayerController* Player = Cast<APlayerController>(Smith->GetController());
	const ANewrozHUD* Hud = Player ? Cast<ANewrozHUD>(Player->GetHUD()) : nullptr;
	bHidden = Hud && Hud->GetFotografModu() && Hud->GetFotografModu()->Acik();

	if (HeldFor >= 0.f)
	{
		// His keys can be switched off under a held button (photo mode, the anvil, a catch): then no release ever comes
		const bool bStillDown = Player && (Player->IsInputKeyDown(EKeys::LeftMouseButton) || Player->IsInputKeyDown(EKeys::Gamepad_FaceButton_Left));
		// A press and its release in one frame: the button already reads up here, and the release only arrives
		// next frame. One tick of patience, or the quickest clicks would never swing.
		UpTicks = bStillDown ? 0 : UpTicks + 1;
		HeldFor = UpTicks > 1 ? -1.f : HeldFor + DeltaTime;
		if (HeldFor >= HeavyHold)
		{
			HeldFor = -1.f;
			Strike(true);
		}
	}
	if (LandIn >= 0.f)
	{
		LandIn -= DeltaTime;
		if (LandIn < 0.f)
		{
			Land();
		}
	}
	RollLeft = FMath::Max(0.f, RollLeft - DeltaTime);
	Quiet += DeltaTime;
	if (Quiet > Fight::QuietBeforeMending)
	{
		Life = FMath::Min(FullHealth, Life + Fight::Mending * DeltaTime);
	}
	Rattle(DeltaTime);

	bool bDanger = false;
	for (TActorIterator<ADewGuard> It(GetWorld()); It && !bDanger; ++It)
	{
		bDanger = It->Alive() && It->Mind() == EDewMind::Chase;
	}
	bShown = Life < FullHealth || bDanger;
}

TSharedRef<SWidget> UCombat::Build()
{
	const FSlateBrush* White = FCoreStyle::Get().GetBrush("WhiteBrush");
	TWeakObjectPtr<UCombat> Self(this);
	return SNew(SOverlay)
		.Visibility_Lambda([Self] { return Self.IsValid() && Self->bShown && !Self->bHidden ? EVisibility::HitTestInvisible : EVisibility::Collapsed; })
		+ SOverlay::Slot()
		[
			SNew(SBorder).BorderImage(White)
			.Visibility_Lambda([Self] { return Self.IsValid() && Self->bShakeAndFlash && Self->Flash > 0.f ? EVisibility::HitTestInvisible : EVisibility::Collapsed; })
			.BorderBackgroundColor_Lambda([Self] { return FSlateColor(FLinearColor(0.55f, 0.f, 0.f, Self.IsValid() ? Self->Flash : 0.f)); })
		]
		+ SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Bottom).Padding(FMargin(28, 0, 0, 96))
		[
			SNew(SBorder).BorderImage(White).BorderBackgroundColor(FLinearColor(0.f, 0.f, 0.f, 0.55f)).Padding(FMargin(12, 8))
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight()
				[
					SNew(STextBlock).ColorAndOpacity(Fight::Gold).Font(FCoreStyle::GetDefaultFontStyle("Bold", 11))
					.Text_Lambda([Self]
					{
						const AKawaCharacter* Smith = Self.IsValid() ? Self->Kawa() : nullptr;
						return FText::FromString(Smith && Smith->Savunuyor() ? TEXT("KAWA · savunmada") : TEXT("KAWA"));
					})
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(FMargin(0, 5, 0, 0))
				[
					SNew(SBox).WidthOverride(Fight::BarWidth).HeightOverride(10.f)
					[
						SNew(SOverlay)
						+ SOverlay::Slot()[SNew(SBorder).BorderImage(White).BorderBackgroundColor(FLinearColor(1.f, 1.f, 1.f, 0.12f))]
						+ SOverlay::Slot().HAlign(HAlign_Left)
						[
							SNew(SBox).WidthOverride_Lambda([Self] { return FOptionalSize(Fight::BarWidth * (Self.IsValid() ? Self->Life / FullHealth : 0.f)); })
							[
								SNew(SBorder).BorderImage(White).BorderBackgroundColor(Fight::Blood)
							]
						]
					]
				]
			]
		];
}
