#include "Inventory.h"

#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "FotografModu.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "GorevSatiri.h"
#include "GorevYoneticisi.h"
#include "Kismet/GameplayStatics.h"
#include "NewrozHUD.h"
#include "PadHints.h"
#include "PlanData.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SWrapBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

DEFINE_LOG_CATEGORY_STATIC(LogInventory, Log, All);

// Named, not anonymous: file-local names of different files must not meet when the module is compiled as one unit
namespace BagLook
{
	constexpr double NoticeTime = 3.5;
	constexpr float TileWidth = 230.f;
	constexpr float PanelWidth = 760.f;

	const FLinearColor Gold(1.f, 0.78f, 0.3f);
	const FLinearColor Dim(1.f, 1.f, 1.f, 0.6f);
}

void UInventory::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	UGorevYoneticisi* Quests = Collection.InitializeDependency<UGorevYoneticisi>();
	LoadKinds();
	if (const UInventorySave* Saved = UGameplayStatics::DoesSaveGameExist(Slot, 0)
		? Cast<UInventorySave>(UGameplayStatics::LoadGameFromSlot(Slot, 0)) : nullptr)
	{
		// A kind that has since left the data file is dropped rather than carried around unseen
		for (const TPair<FName, int32>& Held : Saved->Counts)
		{
			if (Kind(Held.Key) && Held.Value > 0)
			{
				Counts.Add(Held.Key, Held.Value);
			}
		}
	}
	if (Quests)
	{
		QuestHook = Quests->GorevBitti.AddUObject(this, &UInventory::QuestDone);
		RestartHook = Quests->StartedOver.AddUObject(this, &UInventory::StartOver);
	}
	UE_LOG(LogInventory, Log, TEXT("%d kinds of item, %d of them carried from the save"), All.Num(), Counts.Num());
}

void UInventory::Deinitialize()
{
	if (UGorevYoneticisi* Quests = GetGameInstance()->GetSubsystem<UGorevYoneticisi>())
	{
		Quests->GorevBitti.Remove(QuestHook);
		Quests->StartedOver.Remove(RestartHook);
	}
	Super::Deinitialize();
}

void UInventory::LoadKinds()
{
	const TSharedPtr<FJsonObject> Root = PlanData::Read(TEXT("esyalar.json"));
	const TArray<TSharedPtr<FJsonValue>>* List = nullptr;
	if (!Root || !Root->TryGetArrayField(TEXT("esyalar"), List))
	{
		UE_LOG(LogInventory, Warning, TEXT("Could not read Veri/esyalar.json, so there is nothing to carry"));
		return;
	}
	for (const TSharedPtr<FJsonValue>& Value : *List)
	{
		const TSharedPtr<FJsonObject>* Item = nullptr;
		FString Id, Quest;
		if (!Value->TryGetObject(Item) || !(*Item)->TryGetStringField(TEXT("id"), Id) || Id.IsEmpty() || Kind(*Id))
		{
			continue;
		}
		FItemKind& Made = All.AddDefaulted_GetRef();
		Made.Id = *Id;
		(*Item)->TryGetStringField(TEXT("ad"), Made.Name);
		(*Item)->TryGetStringField(TEXT("aciklama"), Made.About);
		if ((*Item)->TryGetStringField(TEXT("gorev"), Quest))
		{
			Made.Quest = *Quest;
		}
	}
}

const FItemKind* UInventory::Kind(FName Id) const
{
	return All.FindByPredicate([Id](const FItemKind& Item) { return Item.Id == Id; });
}

int32 UInventory::Count(FName Id) const
{
	const FItemKind* Item = Kind(Id);
	if (!Item)
	{
		return 0;
	}
	if (Item->Quest.IsNone())
	{
		return Counts.FindRef(Id);
	}
	const UGorevYoneticisi* Quests = GetGameInstance()->GetSubsystem<UGorevYoneticisi>();
	for (int32 I = 0; Quests && I < Quests->Sira(); ++I)
	{
		const FGorevSatiri* Row = Quests->Satir(I);
		if (Row && Row->Yer == Item->Quest)
		{
			return 1;
		}
	}
	return 0;
}

bool UInventory::Add(FName Id, int32 Count)
{
	const FItemKind* Item = Kind(Id);
	if (!Item || !Item->Quest.IsNone() || Count <= 0)
	{
		UE_LOG(LogInventory, Warning, TEXT("Cannot add %d of '%s'"), Count, *Id.ToString());
		return false;
	}
	Counts.FindOrAdd(Id) += Count;
	Save();
	Announce(*Item);
	return true;
}

bool UInventory::Remove(FName Id, int32 Count)
{
	int32* Held = Counts.Find(Id);
	if (!Held || Count <= 0 || *Held < Count)
	{
		return false;
	}
	*Held -= Count;
	if (*Held == 0)
	{
		Counts.Remove(Id);
	}
	++Changes;
	Save();
	return true;
}

int32 UInventory::Revision() const
{
	// Quest rewards come and go with the quests, without anything being added here
	const UGorevYoneticisi* Quests = GetGameInstance()->GetSubsystem<UGorevYoneticisi>();
	return Changes * 64 + (Quests ? Quests->Sira() : 0);
}

void UInventory::Announce(const FItemKind& Item)
{
	NewestName = Item.Name;
	NewestAt = FPlatformTime::Seconds();
	++Changes;
}

void UInventory::QuestDone(const FGorevSatiri& Quest)
{
	if (const FItemKind* Reward = All.FindByPredicate([&Quest](const FItemKind& Item) { return Item.Quest == Quest.Yer; }))
	{
		Announce(*Reward);
	}
}

void UInventory::StartOver()
{
	// A new game starts with empty hands: what was forged or gathered belonged to the old one
	Counts.Reset();
	UGameplayStatics::DeleteGameInSlot(Slot, 0);
	++Changes;
}

void UInventory::Save() const
{
	UInventorySave* Saved = Cast<UInventorySave>(UGameplayStatics::CreateSaveGameObject(UInventorySave::StaticClass()));
	if (!Saved)
	{
		return;
	}
	Saved->Counts = Counts;
	if (!UGameplayStatics::SaveGameToSlot(Saved, Slot, 0))
	{
		UE_LOG(LogInventory, Warning, TEXT("The inventory could not be saved"));
	}
}

bool UInventoryScreen::DoesSupportWorldType(const EWorldType::Type Type) const
{
	return Type == EWorldType::Game || Type == EWorldType::PIE;
}

UInventory* UInventoryScreen::Bag() const
{
	const UGameInstance* Game = GetWorld() ? GetWorld()->GetGameInstance() : nullptr;
	return Game ? Game->GetSubsystem<UInventory>() : nullptr;
}

void UInventoryScreen::OnWorldBeginPlay(UWorld& World)
{
	Super::OnWorldBeginPlay(World);
	if (UGameViewportClient* Viewport = World.GetGameViewport())
	{
		Widget = Build();
		Viewport->AddViewportWidgetContent(Widget.ToSharedRef(), 7);
	}
}

void UInventoryScreen::Deinitialize()
{
	UGameViewportClient* Viewport = GetWorld() ? GetWorld()->GetGameViewport() : nullptr;
	if (Widget && Viewport)
	{
		Viewport->RemoveViewportWidgetContent(Widget.ToSharedRef());
	}
	Widget.Reset();
	Grid.Reset();
	Super::Deinitialize();
}

void UInventoryScreen::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	const APlayerController* Player = GetWorld()->GetFirstPlayerController();
	const ANewrozHUD* Hud = Player ? Cast<ANewrozHUD>(Player->GetHUD()) : nullptr;
	const APawn* Pawn = Player ? Player->GetPawn() : nullptr;
	const UGameInstance* Game = GetWorld()->GetGameInstance();
	const UGorevYoneticisi* Quests = Game ? Game->GetSubsystem<UGorevYoneticisi>() : nullptr;
	// A cutscene, the anvil or a board game has the screen whenever the view is not the player's own; the quest list is drawn where this is
	bHidden = (Hud && Hud->GetFotografModu() && Hud->GetFotografModu()->Acik()) || (Pawn && Player->GetViewTarget() != Pawn) || (Quests && Quests->ListeAcik());
	if (bHidden)
	{
		bOpen = false;
	}
	if (!Player || bHidden)
	{
		return;
	}
	if (Player->WasInputKeyJustPressed(EKeys::I) || Player->WasInputKeyJustPressed(EKeys::Gamepad_RightShoulder))
	{
		Toggle();
	}
	else if (bOpen && Player->WasInputKeyJustPressed(EKeys::Escape))
	{
		bOpen = false;
	}
	const UInventory* Items = Bag();
	if (bOpen && Items && Shown != Items->Revision())
	{
		Shown = Items->Revision();
		Fill();
	}
}

void UInventoryScreen::Fill()
{
	const UInventory* Items = Bag();
	if (!Grid || !Items)
	{
		return;
	}
	const FSlateBrush* White = FCoreStyle::Get().GetBrush("WhiteBrush");
	const TSharedRef<SWrapBox> Tiles = SNew(SWrapBox).UseAllottedSize(true).InnerSlotPadding(FVector2D(10, 10));
	int32 Carried = 0;
	for (const FItemKind& Item : Items->Kinds())
	{
		const int32 Count = Items->Count(Item.Id);
		if (Count <= 0)
		{
			continue;
		}
		++Carried;
		Tiles->AddSlot()
		[
			SNew(SBox).WidthOverride(BagLook::TileWidth)
			[
				SNew(SBorder).BorderImage(White).BorderBackgroundColor(FLinearColor(1.f, 1.f, 1.f, 0.08f)).Padding(FMargin(14, 12))
				[
					SNew(SVerticalBox)
					+ SVerticalBox::Slot().AutoHeight()
					[
						SNew(SHorizontalBox)
						+ SHorizontalBox::Slot().FillWidth(1.f)
						[
							SNew(STextBlock).Text(FText::FromString(Item.Name)).ColorAndOpacity(BagLook::Gold)
							.Font(FCoreStyle::GetDefaultFontStyle("Bold", 15)).AutoWrapText(true)
						]
						+ SHorizontalBox::Slot().AutoWidth().Padding(8, 0, 0, 0)
						[
							SNew(STextBlock).Text(FText::FromString(FString::Printf(TEXT("×%d"), Count)))
							.Font(FCoreStyle::GetDefaultFontStyle("Bold", 15))
							.Visibility(Count > 1 ? EVisibility::HitTestInvisible : EVisibility::Collapsed)
						]
					]
					+ SVerticalBox::Slot().AutoHeight().Padding(0, 6, 0, 0)
					[
						SNew(STextBlock).Text(FText::FromString(Item.About)).ColorAndOpacity(BagLook::Dim)
						.Font(FCoreStyle::GetDefaultFontStyle("Regular", 12)).AutoWrapText(true)
					]
				]
			]
		];
	}
	if (Carried == 0)
	{
		Grid->SetContent(SNew(STextBlock).Text(FText::FromString(TEXT("Çantan boş. Görevler ve örs onu doldurur.")))
			.ColorAndOpacity(BagLook::Dim).Font(FCoreStyle::GetDefaultFontStyle("Regular", 15)));
		return;
	}
	Grid->SetContent(Tiles);
}

TSharedRef<SWidget> UInventoryScreen::Build()
{
	const TWeakObjectPtr<UInventoryScreen> Self(this);
	const FSlateBrush* White = FCoreStyle::Get().GetBrush("WhiteBrush");
	const FButtonStyle* Plain = &FCoreStyle::Get().GetWidgetStyle<FButtonStyle>("NoBorder");
	const auto Flip = [Self]
	{
		if (Self.IsValid())
		{
			Self->Toggle();
		}
		return FReply::Handled();
	};
	const auto Seen = [Self](bool bWhenOpen)
	{
		return [Self, bWhenOpen]
		{
			const bool bShow = Self.IsValid() && !Self->bHidden && Self->bOpen == bWhenOpen;
			return bShow ? EVisibility::Visible : EVisibility::Collapsed;
		};
	};
#if PLATFORM_ANDROID || PLATFORM_IOS
	const TCHAR* Close = TEXT("Kapatmak için dokun");
	const TCHAR* PadClose = Close;
	const EVisibility Button = EVisibility::Visible;
#else
	const TCHAR* Close = TEXT("I: kapat");
	const TCHAR* PadClose = TEXT("RB: kapat");
	const EVisibility Button = EVisibility::Collapsed;
#endif

	return SNew(SOverlay)
		.Visibility(EVisibility::SelfHitTestInvisible)
		// What Kawa just got, for a few seconds; below where the HUD announces a finished quest
		+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Top).Padding(0, 262, 0, 0)
		[
			SNew(SBorder).BorderImage(White).BorderBackgroundColor(FLinearColor(0.f, 0.f, 0.f, 0.55f)).Padding(FMargin(18, 8))
			.Visibility_Lambda([Self]
			{
				const UInventory* Items = Self.IsValid() && !Self->bHidden ? Self->Bag() : nullptr;
				return Items && Items->NewestAge() < BagLook::NoticeTime ? EVisibility::HitTestInvisible : EVisibility::Collapsed;
			})
			[
				SNew(STextBlock).ColorAndOpacity(BagLook::Gold).Font(FCoreStyle::GetDefaultFontStyle("Bold", 16))
				.Text_Lambda([Self]
				{
					const UInventory* Items = Self.IsValid() ? Self->Bag() : nullptr;
					return FText::FromString(Items ? TEXT("Çantaya girdi: ") + Items->Newest() : FString());
				})
			]
		]
		// Phones have no I key
		+ SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Top).Padding(20, 70, 0, 0)
		[
			SNew(SBox).Visibility(Button)
			[
				SNew(SButton).ButtonStyle(Plain).IsFocusable(false).OnClicked_Lambda(Flip).Visibility_Lambda(Seen(false))
				[
					SNew(SBorder).BorderImage(White).BorderBackgroundColor(FLinearColor(0.f, 0.f, 0.f, 0.5f)).Padding(FMargin(20, 12))
					[
						SNew(STextBlock).Text(FText::FromString(TEXT("Çanta"))).ColorAndOpacity(BagLook::Gold)
						.Font(FCoreStyle::GetDefaultFontStyle("Bold", 15))
					]
				]
			]
		]
		+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)
		[
			SNew(SButton).ButtonStyle(Plain).IsFocusable(false).OnClicked_Lambda(Flip).Visibility_Lambda(Seen(true))
			[
				SNew(SBox).WidthOverride(BagLook::PanelWidth)
				[
					SNew(SBorder).BorderImage(White).BorderBackgroundColor(FLinearColor(0.02f, 0.02f, 0.02f, 0.86f)).Padding(FMargin(26, 22))
					[
						SNew(SVerticalBox)
						+ SVerticalBox::Slot().AutoHeight()
						[
							SNew(STextBlock).Text(FText::FromString(TEXT("Çanta"))).ColorAndOpacity(BagLook::Gold)
							.Font(FCoreStyle::GetDefaultFontStyle("Bold", 24))
						]
						+ SVerticalBox::Slot().AutoHeight().Padding(0, 16, 0, 0)
						[
							SAssignNew(Grid, SBox)
						]
						+ SVerticalBox::Slot().AutoHeight().Padding(0, 16, 0, 0).HAlign(HAlign_Right)
						[
							SNew(STextBlock).Text_Lambda([Self, Close, PadClose] { return FText::FromString(UPadHints::Pick(Self.Get(), Close, PadClose)); }).ColorAndOpacity(BagLook::Dim)
							.Font(FCoreStyle::GetDefaultFontStyle("Regular", 12))
						]
					]
				]
			]
		];
}
