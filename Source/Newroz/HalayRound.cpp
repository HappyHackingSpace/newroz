#include "HalayRound.h"

#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "FotografModu.h"
#include "GameFramework/PlayerController.h"
#include "HalkKarakteri.h"
#include "KawaCharacter.h"
#include "Kismet/GameplayStatics.h"
#include "NewrozAtesi.h"
#include "NewrozHUD.h"
#include "Sound/SoundBase.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SConstraintCanvas.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

DEFINE_LOG_CATEGORY_STATIC(LogHalay, Log, All);

// Named, not anonymous: file-local names of different files must not meet when the module is compiled as one unit
namespace Govend
{
	// Kawa has to be this close to a lit fire for his dance to be the ring's dance (cm)
	constexpr double FireReach = 3000.0;
	// The fire calls people itself up to its own radius; joy reaches from there to this far (cm)
	constexpr double FarCall = 9000.0;
	// The fire gathers only people on its own level, so the tower's fire leaves the street below alone (cm)
	constexpr double SameLevel = 400.0;
	constexpr float StartJoy = 0.3f;
	constexpr float PerfectJoy = 0.06f;
	constexpr float GoodJoy = 0.035f;
	constexpr float MissJoy = 0.07f;
	// A step taken on no beat at all costs less than a missed one: it is a stumble, not a lost step
	constexpr float StrayJoy = 0.03f;
	// How fast the ring dances when it only shuffles, and when it is in full swing
	constexpr float SlowPace = 0.85f;
	constexpr float FastPace = 1.3f;
	constexpr float LaneWidth = 460.f;
	constexpr float TileWidth = 78.f;
	// Where on the lane a step is due; what is left of it is room for the steps just gone by
	constexpr float MarkAt = 110.f;
	const FLinearColor Gold(1.f, 0.82f, 0.35f);
	const FLinearColor Dim(0.75f, 0.75f, 0.75f);

	const TCHAR* Word(EHalayStep Step)
	{
		return Step == EHalayStep::Left ? TEXT("SOL") : Step == EHalayStep::Right ? TEXT("SAĞ") : TEXT("VUR");
	}
}

bool UHalayRound::DoesSupportWorldType(const EWorldType::Type Type) const
{
	return Type == EWorldType::Game || Type == EWorldType::PIE;
}

void UHalayRound::OnWorldBeginPlay(UWorld& World)
{
	Super::OnWorldBeginPlay(World);
	Dum = LoadObject<USoundBase>(nullptr, TEXT("/Game/Sesler/S_Dum.S_Dum"));
	Tek = LoadObject<USoundBase>(nullptr, TEXT("/Game/Sesler/S_Tek.S_Tek"));
	if (UGameViewportClient* Viewport = World.GetGameViewport())
	{
		Widget = Build();
		Viewport->AddViewportWidgetContent(Widget.ToSharedRef(), 6);
	}
}

void UHalayRound::Deinitialize()
{
	End();
	UGameViewportClient* Viewport = GetWorld() ? GetWorld()->GetGameViewport() : nullptr;
	if (Widget && Viewport)
	{
		Viewport->RemoveViewportWidgetContent(Widget.ToSharedRef());
	}
	Widget.Reset();
	Super::Deinitialize();
}

EHalayStep UHalayRound::StepAt(int32 Index)
{
	static const EHalayStep Phrase[] = {
		EHalayStep::Left, EHalayStep::Right, EHalayStep::Left, EHalayStep::Stamp,
		EHalayStep::Right, EHalayStep::Left, EHalayStep::Right, EHalayStep::Stamp,
	};
	return Phrase[((Index % 8) + 8) % 8];
}

EHalayMark UHalayRound::MarkAt(int32 Index) const
{
	const EHalayMark* Given = Marks.Find(Index);
	return Given ? *Given : EHalayMark::Open;
}

ANewrozAtesi* UHalayRound::LitFireNear(const AActor& Who) const
{
	for (TActorIterator<ANewrozAtesi> It(GetWorld()); It; ++It)
	{
		// A fire that calls nobody (the jumping fires, #204) is not one the town dances around
		if (It->bYanik && It->CagirmaYaricapi > 0.f && FVector::Dist(It->GetActorLocation(), Who.GetActorLocation()) < Govend::FireReach)
		{
			return *It;
		}
	}
	return nullptr;
}

void UHalayRound::Begin(AKawaCharacter& Kawa, ANewrozAtesi& At)
{
	Dancer = &Kawa;
	Fire = &At;
	bDancing = true;
	Time = 0.0;
	Mood = Govend::StartJoy;
	Stroke = 0;
	Due = LeadIn;
	Run = 0;
	Marks.Reset();
	Called.Reset();
	// The arrow keys that take the steps also walk Kawa, and a walking Kawa has left the dance
	if (APlayerController* Player = Cast<APlayerController>(Kawa.GetController()))
	{
		Player->SetIgnoreMoveInput(true);
		Held = Player;
	}
	UE_LOG(LogHalay, Log, TEXT("The halay round begins"));
}

void UHalayRound::End()
{
	if (!bDancing)
	{
		return;
	}
	bDancing = false;
	if (Held.IsValid())
	{
		Held->SetIgnoreMoveInput(false);
	}
	Held.Reset();
	for (const TWeakObjectPtr<AActor>& One : Paced)
	{
		if (One.IsValid())
		{
			One->CustomTimeDilation = 1.f;
		}
	}
	Paced.Reset();
	// Whoever came for the joy goes home with it; the fire's own ring is the fire's to keep
	for (const TWeakObjectPtr<AActor>& One : Called)
	{
		if (AHalkKarakteri* Person = Cast<AHalkKarakteri>(One.Get()))
		{
			// Leaving only works from the dance itself, so one still on the way is stood in it first
			Person->HalayaKatil(true, nullptr);
			Person->HalayaKatil(false, nullptr);
		}
	}
	UE_LOG(LogHalay, Log, TEXT("The halay round ends at %.0f%% joy, %d called in"), Mood * 100.f, Called.Num());
	Called.Reset();
}

void UHalayRound::Mark(EHalayMark Given)
{
	Marks.Add(Due, Given);
	Marks.Remove(Due - 2 * InSight);
	++Due;
	Run = Given == EHalayMark::Missed ? 0 : Run + 1;
	Mood = FMath::Clamp(Mood + (Given == EHalayMark::Perfect ? Govend::PerfectJoy : Given == EHalayMark::Good ? Govend::GoodJoy : -Govend::MissJoy), 0.f, 1.f);
}

void UHalayRound::Step(EHalayStep Taken)
{
	if (!bDancing || bHidden)
	{
		return;
	}
	const float Off = FMath::Abs(float(Due * double(Beat) - Time));
	if (Off > GoodReach)
	{
		Mood = FMath::Max(0.f, Mood - Govend::StrayJoy);
		Run = 0;
		return;
	}
	Mark(StepAt(Due) != Taken ? EHalayMark::Missed : Off <= PerfectReach ? EHalayMark::Perfect : EHalayMark::Good);
}

void UHalayRound::SetPace()
{
	const float Pace = FMath::Lerp(Govend::SlowPace, Govend::FastPace, Mood);
	const FVector Middle = Fire->GetActorLocation();
	TArray<TWeakObjectPtr<AActor>> Ring;
	for (TActorIterator<AHalkKarakteri> It(GetWorld()); It; ++It)
	{
		// The same ground the fire itself gathers from: its radius, and its own level
		const FVector Away = It->GetActorLocation() - Middle;
		if ((Away.Size2D() < Fire->CagirmaYaricapi && FMath::Abs(Away.Z) < Govend::SameLevel) || Called.Contains(*It))
		{
			Ring.Add(*It);
		}
	}
	Ring.Add(Dancer.Get());
	for (const TWeakObjectPtr<AActor>& One : Paced)
	{
		if (One.IsValid() && !Ring.Contains(One))
		{
			One->CustomTimeDilation = 1.f;
		}
	}
	Paced = MoveTemp(Ring);
	for (const TWeakObjectPtr<AActor>& One : Paced)
	{
		One->CustomTimeDilation = Pace;
	}
}

void UHalayRound::CallMore()
{
	// Below half the ring keeps to itself; above it the sound carries, farther the better it goes
	const double Reach = FMath::GetMappedRangeValueClamped(FVector2D(0.5, 1.0), FVector2D(Fire->CagirmaYaricapi, Govend::FarCall), double(Mood));
	const FVector Middle = Fire->GetActorLocation();
	for (TActorIterator<AHalkKarakteri> It(GetWorld()); It; ++It)
	{
		const FVector Away = It->GetActorLocation() - Middle;
		// One of a pair in talk stays: sent home afterwards it would take up its talk again here, alone
		if (It->bSohbetci || Called.Contains(*It) || Away.Size2D() <= Fire->CagirmaYaricapi || Away.Size2D() > Reach || FMath::Abs(Away.Z) >= Govend::SameLevel)
		{
			continue;
		}
		Called.Add(*It);
		// A second ring outside the fire's own, each on the side they came from
		It->AteseGel(Fire.Get(), Middle + Away.GetSafeNormal2D() * (Fire->CagirmaYaricapi * 0.2 + 250.0 + 60.0 * (Called.Num() % 3)));
	}
}

void UHalayRound::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	APlayerController* Player = GetWorld()->GetFirstPlayerController();
	AKawaCharacter* Kawa = Player ? Cast<AKawaCharacter>(Player->GetPawn()) : nullptr;
	const ANewrozHUD* Hud = Player ? Cast<ANewrozHUD>(Player->GetHUD()) : nullptr;
	bHidden = Hud && Hud->GetFotografModu() && Hud->GetFotografModu()->Acik();
	if (!bDancing)
	{
		ANewrozAtesi* At = Kawa && Kawa->HalayCekiyor() ? LitFireNear(*Kawa) : nullptr;
		if (At)
		{
			Begin(*Kawa, *At);
		}
		return;
	}
	if (!Kawa || Kawa != Dancer || !Kawa->HalayCekiyor() || !Fire.IsValid() || !Fire->bYanik
		|| FVector::Dist(Kawa->GetActorLocation(), Fire->GetActorLocation()) >= Govend::FireReach)
	{
		End();
		return;
	}
	if (bHidden)
	{
		return;
	}
	Time += DeltaTime;
	for (; Stroke * double(Beat) <= Time; ++Stroke)
	{
		const bool bStamp = StepAt(Stroke) == EHalayStep::Stamp;
		if (USoundBase* Skin = bStamp ? Dum : Tek)
		{
			UGameplayStatics::PlaySound2D(this, Skin, bStamp ? 0.9f : 0.5f);
		}
		if (Stroke % 8 == 0)
		{
			CallMore();
		}
	}
	while (Due * double(Beat) + GoodReach < Time)
	{
		Mark(EHalayMark::Missed);
	}
	const auto Pressed = [Player](std::initializer_list<FKey> Keys)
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
	if (Pressed({EKeys::Left, EKeys::Gamepad_LeftTrigger}))
	{
		Step(EHalayStep::Left);
	}
	if (Pressed({EKeys::Right, EKeys::Gamepad_RightTrigger}))
	{
		Step(EHalayStep::Right);
	}
	if (Pressed({EKeys::Up, EKeys::Gamepad_LeftShoulder}))
	{
		Step(EHalayStep::Stamp);
	}
	SetPace();
}

TSharedRef<SWidget> UHalayRound::Build()
{
	const TWeakObjectPtr<UHalayRound> Self(this);
	const FSlateBrush* White = FCoreStyle::Get().GetBrush("WhiteBrush");
	const FButtonStyle* Plain = &FCoreStyle::Get().GetWidgetStyle<FButtonStyle>("NoBorder");
	const auto Fill = [White](const FLinearColor& Colour) { return SNew(SBorder).BorderImage(White).BorderBackgroundColor(Colour); };

	// One tile per step in sight, each bound to "the Nth step from the one now due"; they slide leftwards across the mark
	const TSharedRef<SConstraintCanvas> Lane = SNew(SConstraintCanvas);
	Lane->AddSlot().Anchors(FAnchors(0.f, 0.f, 0.f, 1.f)).Offset(FMargin(Govend::MarkAt - 2.f, 0.f, 4.f, 0.f)).Alignment(FVector2D(0.f, 0.f))[Fill(Govend::Gold)];
	for (int32 Tile = -1; Tile <= InSight; ++Tile)
	{
		const auto Index = [Self, Tile] { return Self.IsValid() ? FMath::Max(LeadIn, int32(FMath::FloorToDouble(Self->Clock() / Beat)) + Tile) : LeadIn; };
		const auto Seen = [Self, Index, Tile] { return Self.IsValid() && (Tile >= 0 || Index() > LeadIn); };
		Lane->AddSlot().Anchors(FAnchors(0.f, 0.5f)).Alignment(FVector2D(0.5f, 0.5f)).AutoSize(true)
		.Offset(TAttribute<FMargin>::CreateLambda([Self, Index]
		{
			const double Wait = Self.IsValid() ? Index() * double(Beat) - Self->Clock() : 0.0;
			return FMargin(Govend::MarkAt + float(Wait / (InSight * double(Beat))) * (Govend::LaneWidth - Govend::MarkAt - Govend::TileWidth / 2.f), 0.f, 0.f, 0.f);
		}))
		[
			SNew(SBox).WidthOverride(Govend::TileWidth - 8.f).HeightOverride(44.f)
			.Visibility_Lambda([Seen] { return Seen() ? EVisibility::HitTestInvisible : EVisibility::Hidden; })
			[
				SNew(SBorder).BorderImage(White).HAlign(HAlign_Center).VAlign(VAlign_Center)
				.BorderBackgroundColor_Lambda([Self, Index]
				{
					const EHalayMark Given = Self.IsValid() ? Self->MarkAt(Index()) : EHalayMark::Open;
					const bool bStamp = StepAt(Index()) == EHalayStep::Stamp;
					return FSlateColor(Given == EHalayMark::Perfect ? FLinearColor(0.2f, 0.6f, 0.2f, 0.95f) : Given == EHalayMark::Good ? FLinearColor(0.45f, 0.5f, 0.15f, 0.95f)
						: Given == EHalayMark::Missed ? FLinearColor(0.5f, 0.12f, 0.1f, 0.9f) : bStamp ? FLinearColor(0.55f, 0.3f, 0.05f, 0.95f) : FLinearColor(0.16f, 0.16f, 0.16f, 0.95f));
				})
				[
					SNew(STextBlock).ColorAndOpacity(FLinearColor::White).Font(FCoreStyle::GetDefaultFontStyle("Bold", 15))
					.Text_Lambda([Index] { return FText::FromString(Govend::Word(StepAt(Index()))); })
				]
			]
		];
	}

#if PLATFORM_ANDROID || PLATFORM_IOS
	const bool bTouch = true;
	const TCHAR* Keys = TEXT("Adım altın çizgiye gelince düğmesine dokun");
#else
	const bool bTouch = false;
	const TCHAR* Keys = TEXT("Yön tuşları: sol · yukarı (vur) · sağ   ·   H: bırak");
#endif
	const auto Pad = [Self, Plain, White](EHalayStep Step)
	{
		return SNew(SBox).WidthOverride(120.f).HeightOverride(64.f)
		[
			SNew(SButton).ButtonStyle(Plain).IsFocusable(false).ContentPadding(0).OnPressed_Lambda([Self, Step]
			{
				if (Self.IsValid())
				{
					Self->Step(Step);
				}
			})
			[
				SNew(SBorder).BorderImage(White).BorderBackgroundColor(FLinearColor(0.f, 0.f, 0.f, 0.6f)).HAlign(HAlign_Center).VAlign(VAlign_Center)
				[
					SNew(STextBlock).ColorAndOpacity(Govend::Gold).Font(FCoreStyle::GetDefaultFontStyle("Bold", 18)).Text(FText::FromString(Govend::Word(Step)))
				]
			]
		];
	};

	return SNew(SOverlay)
		.Visibility_Lambda([Self] { return Self.IsValid() && Self->Dancing() && !Self->bHidden ? EVisibility::SelfHitTestInvisible : EVisibility::Collapsed; })
		+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Bottom).Padding(0, 0, 0, 40)
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight()
			[
				SNew(SBorder).BorderImage(White).BorderBackgroundColor(FLinearColor(0.f, 0.f, 0.f, 0.55f)).Padding(FMargin(22, 14))
				.Visibility(EVisibility::HitTestInvisible)
				[
					SNew(SVerticalBox)
					+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
					[
						SNew(STextBlock).ColorAndOpacity(Govend::Gold).Font(FCoreStyle::GetDefaultFontStyle("Bold", 18))
						.Text_Lambda([Self]
						{
							const float Joy = Self.IsValid() ? Self->Joy() : 0.f;
							return FText::FromString(Joy >= 0.85f ? TEXT("Govend coştu!") : Joy >= 0.5f ? TEXT("Halka ısınıyor") : TEXT("Davulu dinle, adımı tuttur"));
						})
					]
					+ SVerticalBox::Slot().AutoHeight().Padding(0, 10, 0, 0)
					[
						SNew(SBox).WidthOverride(Govend::LaneWidth).HeightOverride(52.f).Clipping(EWidgetClipping::ClipToBounds)[Lane]
					]
					// How the ring feels, as a bar that fills
					+ SVerticalBox::Slot().AutoHeight().Padding(0, 10, 0, 0)
					[
						SNew(SBox).WidthOverride(Govend::LaneWidth).HeightOverride(8.f)
						[
							SNew(SOverlay)
							+ SOverlay::Slot()[Fill(FLinearColor(1.f, 1.f, 1.f, 0.15f))]
							+ SOverlay::Slot().HAlign(HAlign_Left)
							[
								SNew(SBox).WidthOverride_Lambda([Self] { return FOptionalSize(Govend::LaneWidth * (Self.IsValid() ? Self->Joy() : 0.f)); })[Fill(Govend::Gold)]
							]
						]
					]
					+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0, 8, 0, 0)
					[
						SNew(STextBlock).ColorAndOpacity(Govend::Dim).Font(FCoreStyle::GetDefaultFontStyle("Regular", 11))
						.Text_Lambda([Self, Keys]
						{
							const int32 Run = Self.IsValid() ? Self->Streak() : 0;
							return FText::FromString(Run >= 4 ? FString::Printf(TEXT("%d adım üst üste   ·   %s"), Run, Keys) : FString(Keys));
						})
					]
				]
			]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0, 10, 0, 0)
			[
				SNew(SHorizontalBox).Visibility(bTouch ? EVisibility::Visible : EVisibility::Collapsed)
				+ SHorizontalBox::Slot().AutoWidth()[Pad(EHalayStep::Left)]
				+ SHorizontalBox::Slot().AutoWidth().Padding(12, 0)[Pad(EHalayStep::Stamp)]
				+ SHorizontalBox::Slot().AutoWidth()[Pad(EHalayStep::Right)]
			]
		];
}
