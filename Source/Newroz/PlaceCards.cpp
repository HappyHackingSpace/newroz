#include "PlaceCards.h"

#include "Dom/JsonObject.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "FotografModu.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "GorevYoneticisi.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "NewrozHUD.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SOverlay.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"

DEFINE_LOG_CATEGORY_STATIC(LogPlaceCards, Log, All);

namespace PlaceCardLook
{
	const FLinearColor Gold(1.f, 0.78f, 0.3f);
	const FLinearColor Dim(1.f, 1.f, 1.f, 0.6f);

	// A source reads better without its scheme, and the card has no room for a second line of it
	FString Short(const FString& Url)
	{
		FString Rest = Url;
		Rest.RemoveFromStart(TEXT("https://"));
		Rest.RemoveFromStart(TEXT("http://"));
		Rest.RemoveFromStart(TEXT("www."));
		return Rest;
	}
}

bool UPlaceCards::DoesSupportWorldType(const EWorldType::Type Type) const
{
	return Type == EWorldType::Game || Type == EWorldType::PIE;
}

void UPlaceCards::Load()
{
	FString Text;
	TSharedPtr<FJsonObject> Root;
	const FString File = FPaths::ProjectDir() / TEXT("Veri/hikaye.json");
	if (!FFileHelper::LoadFileToString(Text, *File) || !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), Root))
	{
		UE_LOG(LogPlaceCards, Warning, TEXT("Could not read %s, so no place has a card"), *File);
		return;
	}
	const TArray<TSharedPtr<FJsonValue>>* List = nullptr;
	if (!Root->TryGetArrayField(TEXT("yerler"), List))
	{
		return;
	}
	for (const TSharedPtr<FJsonValue>& Value : *List)
	{
		const TSharedPtr<FJsonObject>* Place = nullptr;
		const TSharedPtr<FJsonObject>* Position = nullptr;
		FPlaceCard Card;
		if (!Value->TryGetObject(Place) || !(*Place)->TryGetStringField(TEXT("kaynak"), Card.Source) || Card.Source.IsEmpty() ||
			!(*Place)->TryGetObjectField(TEXT("pos"), Position))
		{
			continue;
		}
		(*Place)->TryGetStringField(TEXT("name"), Card.Name);
		(*Place)->TryGetStringField(TEXT("desc"), Card.Text);
		(*Place)->TryGetStringField(TEXT("yil"), Card.Year);
		(*Place)->TryGetStringField(TEXT("yaptiran"), Card.Builder);
		// The plan is in metres with z running south; the world is in centimetres with Y running south
		Card.Where = FVector2D((*Position)->GetNumberField(TEXT("x")), (*Position)->GetNumberField(TEXT("z"))) * 100.0;
		Card.Radius = (*Place)->GetNumberField(TEXT("r")) * 100.0;
		Places.Add(MoveTemp(Card));
	}
	UE_LOG(LogPlaceCards, Log, TEXT("%d places have a history card"), Places.Num());
}

int32 UPlaceCards::At(const FVector& Point) const
{
	int32 Best = INDEX_NONE;
	for (int32 I = 0; I < Places.Num(); ++I)
	{
		const bool bInside = FVector2D::Distance(FVector2D(Point), Places[I].Where) <= Places[I].Radius;
		if (bInside && (Best == INDEX_NONE || Places[I].Radius < Places[Best].Radius))
		{
			Best = I;
		}
	}
	return Best;
}

void UPlaceCards::OnWorldBeginPlay(UWorld& World)
{
	Super::OnWorldBeginPlay(World);
	Load();
	UGameViewportClient* Viewport = World.GetGameViewport();
	if (Places.Num() > 0 && Viewport)
	{
		Widget = Build();
		Viewport->AddViewportWidgetContent(Widget.ToSharedRef(), 5);
	}
}

void UPlaceCards::Deinitialize()
{
	UGameViewportClient* Viewport = GetWorld() ? GetWorld()->GetGameViewport() : nullptr;
	if (Widget && Viewport)
	{
		Viewport->RemoveViewportWidgetContent(Widget.ToSharedRef());
	}
	Widget.Reset();
	Super::Deinitialize();
}

void UPlaceCards::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	const APlayerController* Player = GetWorld()->GetFirstPlayerController();
	const APawn* Kawa = Player ? Player->GetPawn() : nullptr;
	const int32 Now = Kawa ? At(Kawa->GetActorLocation()) : INDEX_NONE;
	if (Now != Current)
	{
		Current = Now;
		bOpen = false;
	}
	const ANewrozHUD* Hud = Player ? Cast<ANewrozHUD>(Player->GetHUD()) : nullptr;
	const UGameInstance* Game = GetWorld()->GetGameInstance();
	const UGorevYoneticisi* Quests = Game ? Game->GetSubsystem<UGorevYoneticisi>() : nullptr;
	// A cutscene, the anvil or a board game has the screen whenever the view is not the player's own; the quest list is drawn where the card is
	bHidden = (Hud && Hud->GetFotografModu() && Hud->GetFotografModu()->Acik()) || (Kawa && Player->GetViewTarget() != Kawa) || (Quests && Quests->ListeAcik());
	if (bHidden)
	{
		bOpen = false;
	}
	if (!Player || bHidden)
	{
		return;
	}
	if (Player->WasInputKeyJustPressed(EKeys::B) || Player->WasInputKeyJustPressed(EKeys::Gamepad_DPad_Left))
	{
		Toggle();
	}
	else if (bOpen && Player->WasInputKeyJustPressed(EKeys::Escape))
	{
		bOpen = false;
	}
}

TSharedRef<SWidget> UPlaceCards::Build()
{
	const TWeakObjectPtr<UPlaceCards> Self(this);
	const auto Shown = [Self](bool bCard)
	{
		return [Self, bCard]
		{
			const bool bShow = Self.IsValid() && !Self->bHidden && Self->Here() && Self->IsOpen() == bCard;
			return bShow ? EVisibility::Visible : EVisibility::Collapsed;
		};
	};
	const auto Line = [Self](FString FPlaceCard::* Field, const TCHAR* Label)
	{
		return [Self, Field, Label]
		{
			const FPlaceCard* Card = Self.IsValid() ? Self->Here() : nullptr;
			const FString Value = Card ? Card->*Field : FString();
			return FText::FromString(Label && !Value.IsEmpty() ? FString::Printf(TEXT("%s: %s"), Label, *Value) : Value);
		};
	};
	const auto Filled = [Self](FString FPlaceCard::* Field)
	{
		return [Self, Field]
		{
			const FPlaceCard* Card = Self.IsValid() ? Self->Here() : nullptr;
			return Card && !(Card->*Field).IsEmpty() ? EVisibility::HitTestInvisible : EVisibility::Collapsed;
		};
	};
	const auto Flip = [Self]
	{
		if (Self.IsValid())
		{
			Self->Toggle();
		}
		return FReply::Handled();
	};
	const FButtonStyle* Plain = &FCoreStyle::Get().GetWidgetStyle<FButtonStyle>("NoBorder");
	const FSlateBrush* White = FCoreStyle::Get().GetBrush("WhiteBrush");
#if PLATFORM_ANDROID || PLATFORM_IOS
	const TCHAR* Open = TEXT("Tarihçe");
	const TCHAR* Close = TEXT("Kapatmak için dokun");
#else
	// The pad's own B rolls, so its key is named beside the keyboard's
	const TCHAR* Open = TEXT("[B / D-pad sol] Tarihçe");
	const TCHAR* Close = TEXT("B / D-pad sol: kapat");
#endif

	// The viewport already scales its widgets with the screen, as the HUD scales its text
	return SNew(SOverlay)
		.Visibility(EVisibility::SelfHitTestInvisible)
		+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Top).Padding(0, 96, 0, 0)
		[
			SNew(SButton).ButtonStyle(Plain).IsFocusable(false).OnClicked_Lambda(Flip).Visibility_Lambda(Shown(false))
			[
				SNew(SBorder).BorderImage(White).BorderBackgroundColor(FLinearColor(0.f, 0.f, 0.f, 0.45f)).Padding(FMargin(18, 8))
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().AutoWidth().Padding(0, 0, 10, 0)
					[
						SNew(STextBlock).Text(FText::FromString(Open)).ColorAndOpacity(PlaceCardLook::Gold).Font(FCoreStyle::GetDefaultFontStyle("Bold", 15))
					]
					+ SHorizontalBox::Slot().AutoWidth()
					[
						SNew(STextBlock).Text_Lambda(Line(&FPlaceCard::Name, nullptr)).Font(FCoreStyle::GetDefaultFontStyle("Regular", 15))
					]
				]
			]
		]
		+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)
		[
			SNew(SButton).ButtonStyle(Plain).IsFocusable(false).OnClicked_Lambda(Flip).Visibility_Lambda(Shown(true))
			[
				SNew(SBox).WidthOverride(640)
				[
					SNew(SBorder).BorderImage(White).BorderBackgroundColor(FLinearColor(0.02f, 0.02f, 0.02f, 0.86f)).Padding(FMargin(28, 22))
					[
						SNew(SVerticalBox)
						+ SVerticalBox::Slot().AutoHeight()
						[
							SNew(STextBlock).Text_Lambda(Line(&FPlaceCard::Name, nullptr)).ColorAndOpacity(PlaceCardLook::Gold)
							.Font(FCoreStyle::GetDefaultFontStyle("Bold", 24)).AutoWrapText(true)
						]
						+ SVerticalBox::Slot().AutoHeight().Padding(0, 12, 0, 0)
						[
							SNew(STextBlock).Text_Lambda(Line(&FPlaceCard::Year, TEXT("Yapım"))).Visibility_Lambda(Filled(&FPlaceCard::Year))
							.Font(FCoreStyle::GetDefaultFontStyle("Bold", 15)).AutoWrapText(true)
						]
						+ SVerticalBox::Slot().AutoHeight().Padding(0, 4, 0, 0)
						[
							SNew(STextBlock).Text_Lambda(Line(&FPlaceCard::Builder, TEXT("Yaptıran"))).Visibility_Lambda(Filled(&FPlaceCard::Builder))
							.Font(FCoreStyle::GetDefaultFontStyle("Bold", 15)).AutoWrapText(true)
						]
						+ SVerticalBox::Slot().AutoHeight().Padding(0, 14, 0, 0)
						[
							SNew(STextBlock).Text_Lambda(Line(&FPlaceCard::Text, nullptr)).Visibility_Lambda(Filled(&FPlaceCard::Text))
							.Font(FCoreStyle::GetDefaultFontStyle("Regular", 16)).AutoWrapText(true)
						]
						+ SVerticalBox::Slot().AutoHeight().Padding(0, 16, 0, 0)
						[
							SNew(STextBlock).ColorAndOpacity(PlaceCardLook::Dim).Font(FCoreStyle::GetDefaultFontStyle("Italic", 12)).AutoWrapText(true)
							.Text_Lambda([Self]
							{
								const FPlaceCard* Card = Self.IsValid() ? Self->Here() : nullptr;
								return FText::FromString(Card ? TEXT("Kaynak: ") + PlaceCardLook::Short(Card->Source) : FString());
							})
						]
						+ SVerticalBox::Slot().AutoHeight().Padding(0, 14, 0, 0).HAlign(HAlign_Right)
						[
							SNew(STextBlock).Text(FText::FromString(Close)).ColorAndOpacity(PlaceCardLook::Dim).Font(FCoreStyle::GetDefaultFontStyle("Regular", 12))
						]
					]
				]
			]
		];
}
