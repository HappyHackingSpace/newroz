#include "Errands.h"

#include "Camera/PlayerCameraManager.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "FotografModu.h"
#include "GameFramework/PlayerController.h"
#include "GorevYoneticisi.h"
#include "HalkKarakteri.h"
#include "Inventory.h"
#include "KawaCharacter.h"
#include "Kismet/GameplayStatics.h"
#include "NewrozHUD.h"
#include "PlanData.h"
#include "Senlik.h"
#include "Styling/CoreStyle.h"
#include "UObject/ConstructorHelpers.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

DEFINE_LOG_CATEGORY_STATIC(LogErrands, Log, All);

// Named, not anonymous: file-local names of different files must not meet when the module is compiled as one unit
namespace Errand
{
	// A place this much further than "arrived" from Kawa (cm) is far enough to carry word to
	constexpr double WordFurther = 2000.0;
	const FName Word(TEXT("haber"));
	const FName LostThing(TEXT("kayip"));
	const FName Help(TEXT("yardim"));
	// Someone who has wandered this far from Kawa (cm) before he answered no longer has an ask
	constexpr float LoseOfferBeyond = 12000.f;
	// What was dropped lies this far outside the edge of the place it is named after (cm)
	constexpr float DropNear = 300.f;
	constexpr float DropFar = 1600.f;
	constexpr double ShowDoneFor = 6.0;
	const FLinearColor Gold(1.f, 0.82f, 0.4f, 1.f);
	const FColor MarkColour(255, 200, 40);
}

AErrandItem::AErrandItem()
{
	UStaticMeshComponent* Bundle = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Bundle"));
	RootComponent = Bundle;
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Sphere(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	Bundle->SetStaticMesh(Sphere.Object);
	Bundle->SetRelativeScale3D(FVector(0.32f, 0.32f, 0.24f));
	Bundle->SetCollisionProfileName(TEXT("BlockAllDynamic"));
	Bundle->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
	Bundle->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);

	// Small on the ground and easy to walk past: a little light says where it lies
	UPointLightComponent* Glint = CreateDefaultSubobject<UPointLightComponent>(TEXT("Glint"));
	Glint->SetupAttachment(Bundle);
	Glint->SetRelativeLocation(FVector(0.f, 0.f, 120.f));
	Glint->SetIntensity(900.f);
	Glint->SetAttenuationRadius(350.f);
	Glint->SetLightColor(FLinearColor(1.f, 0.78f, 0.4f));
	Glint->SetCastShadows(false);
}

FText AErrandItem::EtkilesimYazisi() const
{
	return FText::FromString(TEXT("Emaneti al"));
}

void AErrandItem::Etkiles(AKawaCharacter* Kawa)
{
	UInventory* Bag = GetGameInstance() ? GetGameInstance()->GetSubsystem<UInventory>() : nullptr;
	if (Bag && Bag->Add(Item))
	{
		Destroy();
	}
}

bool UErrands::DoesSupportWorldType(const EWorldType::Type Type) const
{
	return Type == EWorldType::Game || Type == EWorldType::PIE;
}

AHalkKarakteri* UErrands::Giver() const
{
	return Asker.Get();
}

void UErrands::OnWorldBeginPlay(UWorld& World)
{
	Super::OnWorldBeginPlay(World);
	if (const TSharedPtr<FJsonObject> Data = PlanData::Read(TEXT("yanGorevler.json")))
	{
		const TArray<TSharedPtr<FJsonValue>>* Templates = nullptr;
		if (Data->TryGetArrayField(TEXT("sablonlar"), Templates))
		{
			for (const TSharedPtr<FJsonValue>& One : *Templates)
			{
				const FJsonObject& From = *One->AsObject();
				FErrandKind& Kind = Kinds.AddDefaulted_GetRef();
				Kind.Id = FName(*From.GetStringField(TEXT("id")));
				Kind.Type = FName(*From.GetStringField(TEXT("tur")));
				Kind.Title = From.GetStringField(TEXT("baslik"));
				Kind.Ask = From.GetStringField(TEXT("istek"));
				Kind.Done = From.GetStringField(TEXT("bitis"));
				FString Item;
				if (From.TryGetStringField(TEXT("esya"), Item))
				{
					Kind.Item = FName(*Item);
				}
				From.TryGetNumberField(TEXT("sayi"), Kind.Count);
				const TArray<TSharedPtr<FJsonValue>>* At = nullptr;
				if (From.TryGetArrayField(TEXT("yerler"), At))
				{
					for (const TSharedPtr<FJsonValue>& Place : *At)
					{
						Kind.Places.Add(FName(*Place->AsString()));
					}
				}
			}
		}
	}
	if (const TSharedPtr<FJsonObject> Story = PlanData::Read(TEXT("hikaye.json")))
	{
		const TArray<TSharedPtr<FJsonValue>>* Listed = nullptr;
		if (Story->TryGetArrayField(TEXT("yerler"), Listed))
		{
			for (const TSharedPtr<FJsonValue>& One : *Listed)
			{
				const FJsonObject& Place = *One->AsObject();
				const TSharedPtr<FJsonObject>* Pos = nullptr;
				if (Place.TryGetObjectField(TEXT("pos"), Pos))
				{
					double Radius = 0.0;
					Place.TryGetNumberField(TEXT("r"), Radius);
					Places.Add(FName(*Place.GetStringField(TEXT("id"))), {PlanData::Point(**Pos, 0.0), Place.GetStringField(TEXT("name")), float(Radius * 100.0)});
				}
			}
		}
	}
	if (const USaveGame* Saved = UGameplayStatics::DoesSaveGameExist(Slot, 0) ? UGameplayStatics::LoadGameFromSlot(Slot, 0) : nullptr)
	{
		Rank = CastChecked<UErrandSave>(Saved)->Standing;
	}
	if (UGorevYoneticisi* Quests = World.GetGameInstance() ? World.GetGameInstance()->GetSubsystem<UGorevYoneticisi>() : nullptr)
	{
		RestartHook = Quests->StartedOver.AddUObject(this, &UErrands::StartOver);
	}
	if (UGameViewportClient* Viewport = World.GetGameViewport())
	{
		Widget = Build();
		Viewport->AddViewportWidgetContent(Widget.ToSharedRef(), 4);
	}
	UE_LOG(LogErrands, Log, TEXT("%d errand templates, %d places, standing %d"), Kinds.Num(), Places.Num(), Rank);
}

void UErrands::Deinitialize()
{
	UGorevYoneticisi* Quests = GetWorld() && GetWorld()->GetGameInstance() ? GetWorld()->GetGameInstance()->GetSubsystem<UGorevYoneticisi>() : nullptr;
	if (Quests)
	{
		Quests->StartedOver.Remove(RestartHook);
	}
	UGameViewportClient* Viewport = GetWorld() ? GetWorld()->GetGameViewport() : nullptr;
	if (Widget && Viewport)
	{
		Viewport->RemoveViewportWidgetContent(Widget.ToSharedRef());
	}
	Widget.Reset();
	Super::Deinitialize();
}

void UErrands::Drop()
{
	if (Mark.IsValid())
	{
		Mark->DestroyComponent();
	}
	if (Lost.IsValid())
	{
		Lost->Destroy();
	}
	Asker.Reset();
	Now = EErrandStage::None;
	Current = INDEX_NONE;
}

void UErrands::StartOver()
{
	// Whatever he was carrying for somebody went with the rest of the inventory
	Drop();
	Rank = 0;
	Last = INDEX_NONE;
	Wait = FirstAfter;
	UGameplayStatics::DeleteGameInSlot(Slot, 0);
}

void UErrands::Offer(AKawaCharacter& Kawa)
{
	AHalkKarakteri* Nearest = nullptr;
	AHalkKarakteri* Again = nullptr;
	double Best = AskWithin;
	for (TActorIterator<AHalkKarakteri> It(GetWorld()); It; ++It)
	{
		// Şenliğe gelenler iş vermez, şenlik bitince gidiyorlar; çocuklar da vermez
		if (It->IsA<ASenlikKisisi>() || It->Yas == EYas::Cocuk)
		{
			continue;
		}
		const double Away = FVector::Dist2D(It->GetActorLocation(), Kawa.GetActorLocation());
		if (Away < AskWithin && *It == LastAsker.Get())
		{
			Again = *It;
		}
		else if (Away < Best)
		{
			Best = Away;
			Nearest = *It;
		}
	}
	// The one who asked last time asks again only when nobody else is about
	Nearest = Nearest ? Nearest : Again;
	TArray<int32> Open;
	for (int32 I = 0; I < Kinds.Num(); ++I)
	{
		// Never the same template twice running, unless it is the only one there is
		if (I != Last || Kinds.Num() == 1)
		{
			Open.Add(I);
		}
	}
	if (!Nearest || Open.IsEmpty())
	{
		Wait = 5.f;
		return;
	}
	Current = Open[FMath::RandRange(0, Open.Num() - 1)];
	const FErrandKind& Kind = Kinds[Current];
	Where = FVector::ZeroVector;
	WhereName.Reset();
	TArray<FName> Known;
	for (const FName Id : Kind.Places)
	{
		// Word is carried somewhere else: a place Kawa already stands in would be reached the moment he says yes
		const FErrandPlace* Place = Places.Find(Id);
		if (Place && !(Kind.Type == Errand::Word && FVector::Dist2D(Kawa.GetActorLocation(), Place->At) < Place->Radius + Arrived + Errand::WordFurther))
		{
			Known.Add(Id);
		}
	}
	if (!Known.IsEmpty())
	{
		const FErrandPlace& Chosen = Places[Known[FMath::RandRange(0, Known.Num() - 1)]];
		Where = Chosen.At;
		WhereName = Chosen.Name;
		WhereRadius = Chosen.Radius;
	}
	else if (Kind.Type != Errand::Help)
	{
		UE_LOG(LogErrands, Warning, TEXT("Errand %s names no place the story data knows"), *Kind.Id.ToString());
		Current = INDEX_NONE;
		Wait = 5.f;
		return;
	}
	Line = Kind.Ask.Replace(TEXT("{yer}"), *WhereName).Replace(TEXT("{sayi}"), *FString::FromInt(Kind.Count));
	Asker = Nearest;
	Now = EErrandStage::Offered;

	UTextRenderComponent* Sign = NewObject<UTextRenderComponent>(Nearest);
	Sign->SetupAttachment(Nearest->GetRootComponent());
	Sign->SetRelativeLocation(FVector(0.f, 0.f, 104.f));
	Sign->SetHorizontalAlignment(EHTA_Center);
	Sign->SetText(FText::FromString(TEXT("!")));
	Sign->SetWorldSize(64.f);
	Sign->SetTextRenderColor(Errand::MarkColour);
	Sign->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Sign->SetCastShadow(false);
	Sign->RegisterComponent();
	Mark = Sign;
	ShownAsk = INDEX_NONE;
	UE_LOG(LogErrands, Log, TEXT("%s has an errand: %s"), *Nearest->Ad, *Kind.Id.ToString());
}

bool UErrands::Begin(AKawaCharacter& Kawa)
{
	const FErrandKind& Kind = Kinds[Current];
	Now = EErrandStage::Active;
	if (Kind.Type == Errand::LostThing)
	{
		// The bag is saved and an errand is not: a bundle picked up for an errand that ended with the session
		// would count as this one found before Kawa has looked
		if (UInventory* Bag = GetWorld()->GetGameInstance()->GetSubsystem<UInventory>())
		{
			Bag->Remove(Kind.Item, Bag->Count(Kind.Item));
		}
		// Somewhere near the place that is not inside a wall: the places are monuments, and solid
		TArray<FVector> Tried;
		double Street = TNumericLimits<double>::Max();
		for (int32 Try = 0; Try < 24; ++Try)
		{
			const FVector Over = Where + FVector(WhereRadius + FMath::FRandRange(Errand::DropNear, Errand::DropFar), 0.f, 0.f).RotateAngleAxis(FMath::FRandRange(0.f, 360.f), FVector::UpVector);
			FHitResult Ground;
			if (GetWorld()->LineTraceSingleByChannel(Ground, Over + FVector(0, 0, 6000), Over - FVector(0, 0, 6000), ECC_WorldStatic))
			{
				Tried.Add(Ground.ImpactPoint);
				Street = FMath::Min(Street, Ground.ImpactPoint.Z);
			}
		}
		// Under open sky, on ground Kawa can stand on. The lowest point found around the place is its street:
		// anything a storey above that is a roof the trace from above stopped on. (Not Kawa's own height: he may
		// have been asked down in the gardens.)
		FVector At = Where;
		bool bFound = false;
		for (const FVector& Point : Tried)
		{
			if (Point.Z < Street + 300.0
				&& !GetWorld()->OverlapBlockingTestByChannel(Point + FVector(0, 0, 130), FQuat::Identity, ECC_Pawn, FCollisionShape::MakeCapsule(60.f, 110.f)))
			{
				At = Point;
				bFound = true;
				break;
			}
		}
		if (!bFound)
		{
			// Nowhere to put it: better no errand than one that cannot be finished
			UE_LOG(LogErrands, Warning, TEXT("No open ground near %s for a lost thing; the errand is withdrawn"), *WhereName);
			Drop();
			Wait = 5.f;
			return false;
		}
		if (AErrandItem* Thing = GetWorld()->SpawnActor<AErrandItem>(AErrandItem::StaticClass(), At + FVector(0, 0, 14), FRotator::ZeroRotator))
		{
			Thing->Item = Kind.Item;
			Lost = Thing;
		}
	}
	UE_LOG(LogErrands, Log, TEXT("Kawa takes on %s"), *Kind.Id.ToString());
	return true;
}

void UErrands::Finish(AKawaCharacter& Kawa)
{
	const FErrandKind& Kind = Kinds[Current];
	UInventory* Bag = GetWorld()->GetGameInstance()->GetSubsystem<UInventory>();
	if (Bag && !Kind.Item.IsNone() && Kind.Type != Errand::Word)
	{
		Bag->Remove(Kind.Item, Kind.Type == Errand::Help ? Kind.Count : 1);
	}
	++Rank;
	UErrandSave* Save = NewObject<UErrandSave>();
	Save->Standing = Rank;
	UGameplayStatics::SaveGameToSlot(Save, Slot, 0);
	FinishedLine = Kind.Done;
	FinishedAt = FPlatformTime::Seconds();
	Last = Current;
	LastAsker = Asker;
	UE_LOG(LogErrands, Log, TEXT("Errand %s done, standing %d"), *Kind.Id.ToString(), Rank);
	Drop();
	Wait = Between;
}

bool UErrands::Talk(AHalkKarakteri& Person, AKawaCharacter& Kawa)
{
	if (&Person != Asker.Get() || !Kinds.IsValidIndex(Current))
	{
		return false;
	}
	const FErrandKind& Kind = Kinds[Current];
	const FText Who = FText::FromString(Person.Ad);
	if (Now == EErrandStage::Offered)
	{
		if (!Begin(Kawa))
		{
			return false;
		}
		Kawa.Soyle(Who, FText::FromString(Line), 7.f);
	}
	else if (Now == EErrandStage::Return)
	{
		Kawa.Soyle(Who, FText::FromString(TEXT("Spas, Kawa! (Sağ ol, Kawa!)")), 4.f);
		Finish(Kawa);
	}
	else
	{
		Kawa.Soyle(Who, FText::FromString(Line), 5.f);
	}
	return true;
}

void UErrands::ShowMark()
{
	if (!Mark.IsValid())
	{
		return;
	}
	Mark->SetVisibility(Now == EErrandStage::Offered || Now == EErrandStage::Return);
	// Setting a text rebuilds what draws it even when nothing changed
	const bool bAsk = Now == EErrandStage::Return;
	if (ShownAsk != int32(bAsk))
	{
		ShownAsk = bAsk;
		Mark->SetText(FText::FromString(bAsk ? TEXT("?") : TEXT("!")));
	}
	if (const APlayerCameraManager* Camera = UGameplayStatics::GetPlayerCameraManager(this, 0))
	{
		// Text reads from its +X side, so it is turned to look back at the camera
		Mark->SetWorldRotation(FRotator(0.f, (Camera->GetCameraLocation() - Mark->GetComponentLocation()).Rotation().Yaw, 0.f));
	}
}

void UErrands::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	AKawaCharacter* Kawa = Cast<AKawaCharacter>(UGameplayStatics::GetPlayerPawn(this, 0));
	if (!Kawa || Kinds.IsEmpty())
	{
		return;
	}
	const APlayerController* Player = Cast<APlayerController>(Kawa->GetController());
	const ANewrozHUD* Hud = Player ? Cast<ANewrozHUD>(Player->GetHUD()) : nullptr;
	bHidden = Hud && Hud->EkraniKapliyor();

	if (Now == EErrandStage::None)
	{
		if ((Wait -= DeltaTime) <= 0.f)
		{
			Offer(*Kawa);
		}
		return;
	}
	if (!Asker.IsValid())
	{
		// Whoever asked is gone from the world: nothing is owed
		Drop();
		Wait = 5.f;
		return;
	}
	const FErrandKind& Kind = Kinds[Current];
	const UInventory* Bag = GetWorld()->GetGameInstance()->GetSubsystem<UInventory>();
	if (Now == EErrandStage::Offered)
	{
		if (FVector::Dist2D(Asker->GetActorLocation(), Kawa->GetActorLocation()) > Errand::LoseOfferBeyond)
		{
			Drop();
			Wait = 5.f;
			return;
		}
	}
	else if (Kind.Type == Errand::Word)
	{
		if (FVector::Dist2D(Kawa->GetActorLocation(), Where) < WhereRadius + Arrived)
		{
			Finish(*Kawa);
			return;
		}
	}
	else if (Bag)
	{
		// What he carries decides it, so picking the thing up, or using the wood for a fire after all, both show at once
		Now = Bag->Count(Kind.Item) >= (Kind.Type == Errand::Help ? Kind.Count : 1) ? EErrandStage::Return : EErrandStage::Active;
	}
	ShowMark();
}

FString UErrands::Guide(const AKawaCharacter& Kawa) const
{
	if (!Kinds.IsValidIndex(Current) || !Asker.IsValid())
	{
		return FString();
	}
	const FErrandKind& Kind = Kinds[Current];
	const auto Metres = [&Kawa](const FVector& To) { return FMath::RoundToInt32(FVector::Dist2D(Kawa.GetActorLocation(), To) / 100.0); };
	if (Now == EErrandStage::Return)
	{
		return FString::Printf(TEXT("Götür: %s · %d m"), *Asker->Ad, Metres(Asker->GetActorLocation()));
	}
	if (Kind.Type == Errand::Word)
	{
		return FString::Printf(TEXT("%s · %d m"), *WhereName, FMath::Max(0, Metres(Where) - FMath::RoundToInt32((WhereRadius + Arrived) / 100.f)));
	}
	if (Kind.Type == Errand::LostThing)
	{
		return FString::Printf(TEXT("%s yakınında ara · %d m"), *WhereName, Metres(Lost.IsValid() ? Lost->GetActorLocation() : Where));
	}
	const UInventory* Bag = GetWorld()->GetGameInstance()->GetSubsystem<UInventory>();
	return FString::Printf(TEXT("Odun: %d / %d"), Bag ? FMath::Min(Bag->Count(Kind.Item), Kind.Count) : 0, Kind.Count);
}

TSharedRef<SWidget> UErrands::Build()
{
	const FSlateBrush* White = FCoreStyle::Get().GetBrush("WhiteBrush");
	TWeakObjectPtr<UErrands> Self(this);
	const auto Shown = [Self]
	{
		const bool bRunning = Self.IsValid() && (Self->Now == EErrandStage::Active || Self->Now == EErrandStage::Return);
		const bool bJustDone = Self.IsValid() && FPlatformTime::Seconds() - Self->FinishedAt < Errand::ShowDoneFor;
		return Self.IsValid() && !Self->bHidden && (bRunning || bJustDone);
	};
	return SNew(SOverlay)
		.Visibility_Lambda([Shown] { return Shown() ? EVisibility::HitTestInvisible : EVisibility::Collapsed; })
		+ SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Center).Padding(FMargin(0, 0, 14, 60))
		[
			SNew(SBox).WidthOverride(286.f)
			[
				SNew(SBorder).BorderImage(White).BorderBackgroundColor(FLinearColor(0.f, 0.f, 0.f, 0.55f)).Padding(FMargin(12, 9))
				[
					SNew(SVerticalBox)
					+ SVerticalBox::Slot().AutoHeight()
					[
						SNew(STextBlock).ColorAndOpacity(Errand::Gold).Font(FCoreStyle::GetDefaultFontStyle("Bold", 10))
						.Text_Lambda([Self] { return FText::FromString(FString::Printf(TEXT("YAN GÖREV  ·  itibar %d"), Self.IsValid() ? Self->Rank : 0)); })
					]
					+ SVerticalBox::Slot().AutoHeight().Padding(FMargin(0, 4, 0, 0))
					[
						SNew(STextBlock).ColorAndOpacity(FLinearColor::White).Font(FCoreStyle::GetDefaultFontStyle("Bold", 13)).AutoWrapText(true)
						.Text_Lambda([Self]
						{
							const FErrandKind* Kind = Self.IsValid() ? Self->Kind() : nullptr;
							return FText::FromString(Kind && Self->Now != EErrandStage::Offered ? Kind->Title : (Self.IsValid() ? Self->FinishedLine : FString()));
						})
					]
					+ SVerticalBox::Slot().AutoHeight().Padding(FMargin(0, 3, 0, 0))
					[
						SNew(STextBlock).ColorAndOpacity(FLinearColor(0.85f, 0.85f, 0.85f, 1.f)).Font(FCoreStyle::GetDefaultFontStyle("Regular", 11)).AutoWrapText(true)
						.Text_Lambda([Self]
						{
							const AKawaCharacter* Kawa = Self.IsValid() ? Cast<AKawaCharacter>(UGameplayStatics::GetPlayerPawn(Self.Get(), 0)) : nullptr;
							const bool bRunning = Kawa && (Self->Now == EErrandStage::Active || Self->Now == EErrandStage::Return);
							return FText::FromString(bRunning ? Self->Guide(*Kawa) : FString(TEXT("Tamamlandı")));
						})
					]
				]
			]
		];
}
