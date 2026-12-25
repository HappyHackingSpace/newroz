#include "Forge.h"

#include "AmbientAudio.h"
#include "Camera/CameraComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/GameViewportClient.h"
#include "Engine/GameInstance.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "FotografModu.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Inventory.h"
#include "KawaCharacter.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "NewrozHUD.h"
#include "PlanData.h"
#include "PadHints.h"
#include "Sound/SoundBase.h"
#include "Styling/CoreStyle.h"
#include "UObject/ConstructorHelpers.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

DEFINE_LOG_CATEGORY_STATIC(LogForge, Log, All);

// Named, not anonymous: the game target compiles this file together with others, whose constants share these names
namespace Smithing
{
	constexpr float SettleTime = 0.25f;
	// Edge to edge of the bar: a blow each sweep is a smith's steady pace
	constexpr float Sweep = 0.85f;
	// Struck true the piece takes under half of this; blows that are only good need most of it
	constexpr float CoolTime = 16.f;
	constexpr float MissChill = 0.05f;
	constexpr float WorkNeeded = 8.f;
	constexpr int32 GoodTenths = 6;
	constexpr float GoodWork = GoodTenths / 10.f;
	// Shorter than a sweep, so every pass can be struck, but long enough that mashing the key does nothing
	constexpr float BlowRest = 0.4f;
	constexpr float ResultTime = 3.5f;
	constexpr int32 SparkCount = 28;
	constexpr float BarWidth = 520.f;
	// Top of the anvil above the ground, in centimetres
	constexpr float AnvilTop = 93.f;

	const FLinearColor Gold(1.f, 0.78f, 0.3f);
	const FLinearColor Dim(1.f, 1.f, 1.f, 0.6f);

	const TCHAR* Word(EForgeBlow Blow)
	{
		switch (Blow)
		{
		case EForgeBlow::Perfect: return TEXT("Tam yerinde!");
		case EForgeBlow::Good: return TEXT("İyi");
		case EForgeBlow::Missed: return TEXT("Kaçtı");
		default: return TEXT("");
		}
	}
}

AForge::AForge()
{
	PrimaryActorTick.bCanEverTick = true;

	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cylinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));

	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
	const auto Part = [this](const TCHAR* Name, UStaticMesh* Mesh, const FVector& Place, const FVector& Size)
	{
		UStaticMeshComponent* Made = CreateDefaultSubobject<UStaticMeshComponent>(Name);
		Made->SetupAttachment(RootComponent);
		Made->SetStaticMesh(Mesh);
		Made->SetRelativeLocation(Place);
		Made->SetRelativeScale3D(Size);
		return Made;
	};
	Stump = Part(TEXT("Stump"), Cylinder.Object, FVector(0, 0, 30), FVector(0.92, 0.92, 0.6));
	Anvil = Part(TEXT("Anvil"), Cube.Object, FVector(0, 0, 76.5), FVector(0.92, 0.4, 0.33));
	Iron = Part(TEXT("Iron"), Cube.Object, FVector(0, 0, Smithing::AnvilTop + 2.5), FVector(0.36, 0.07, 0.05));
	Iron->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Iron->SetVisibility(false);

	Glow = CreateDefaultSubobject<UPointLightComponent>(TEXT("Glow"));
	Glow->SetupAttachment(RootComponent);
	Glow->SetRelativeLocation(FVector(0, 0, Smithing::AnvilTop + 25));
	Glow->SetLightColor(FLinearColor(1.f, 0.45f, 0.12f));
	Glow->SetAttenuationRadius(450.f);
	Glow->SetIntensity(0.f);
	// A light this small is not worth a shadow pass on a phone
	Glow->SetCastShadows(false);

	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
	Camera->SetupAttachment(RootComponent);

	Sparks = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Sparks"));
	Sparks->SetupAttachment(RootComponent);
	Sparks->SetStaticMesh(Cube.Object);
	Sparks->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Sparks->SetCastShadow(false);
}

void AForge::BeginPlay()
{
	Super::BeginPlay();
	if (UMaterialInterface* Wood = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Malzemeler/MI_Wood.MI_Wood")))
	{
		Stump->SetMaterial(0, Wood);
	}
	if (UMaterialInterface* Metal = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Efektler/Demirhane/M_HotIron.M_HotIron")))
	{
		Anvil->SetMaterial(0, Metal);
		IronLook = Iron->CreateDynamicMaterialInstance(0, Metal);
	}
	if (UMaterialInterface* Ember = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Efektler/Ates/M_Kivilcim.M_Kivilcim")))
	{
		Sparks->SetMaterial(0, Ember);
	}
	HammerSound = LoadObject<USoundBase>(nullptr, TEXT("/Game/Sesler/S_Hammer.S_Hammer"));

	Flying.SetNum(Smithing::SparkCount);
	for (int32 I = 0; I < Smithing::SparkCount; ++I)
	{
		Sparks->AddInstance(FTransform(FRotator::ZeroRotator, FVector::ZeroVector, FVector::ZeroVector));
	}
	if (UGameViewportClient* Viewport = GetWorld()->GetGameViewport())
	{
		Widget = Build();
		Viewport->AddViewportWidgetContent(Widget.ToSharedRef(), 6);
	}
}

void AForge::EndPlay(const EEndPlayReason::Type Reason)
{
	Leave();
	UGameViewportClient* Viewport = GetWorld() ? GetWorld()->GetGameViewport() : nullptr;
	if (Widget && Viewport)
	{
		Viewport->RemoveViewportWidgetContent(Widget.ToSharedRef());
	}
	Widget.Reset();
	Super::EndPlay(Reason);
}

FText AForge::EtkilesimYazisi() const
{
	return FText::FromString(TEXT("Demir döv"));
}

float AForge::Marker() const
{
	const float Turn = FMath::Fmod(Phase, 2.f);
	return Turn < 1.f ? Turn : 2.f - Turn;
}

float AForge::Shaped() const
{
	return FMath::Clamp(Work / Smithing::WorkNeeded, 0.f, 1.f);
}

void AForge::Hush(bool bHush) const
{
	if (UAmbientAudio* Audio = GetWorld()->GetSubsystem<UAmbientAudio>())
	{
		Audio->HushSmith(bHush);
	}
}

void AForge::Etkiles(AKawaCharacter* Kawa)
{
	APlayerController* Player = Kawa ? Cast<APlayerController>(Kawa->GetController()) : nullptr;
	// A blow needs his feet on the ground, so a round cannot start in the middle of a jump
	if (!Player || Playing() || Kawa->GetCharacterMovement()->IsFalling())
	{
		return;
	}
	Smith = Kawa;
	Warmth = 1.f;
	Work = 0.f;
	Blows = 0;
	Perfect = 0;
	Good = 0;
	// Short enough that a blow struck at once lands off the mark, as a blind one should
	Rest = Smithing::BlowRest * 0.5f;
	ResultIn = 0.f;
	Settle = Smithing::SettleTime;
	Phase = 0.f;
	Last = EForgeBlow::None;
	Piece.Reset();
	Iron->SetVisibility(true);

	// Kawa's own keys would walk him off and swing at nothing; the anvil reads the blows itself
	Kawa->TuslariAc(false);
	FVector Away = Kawa->GetActorLocation() - GetActorLocation();
	Away.Z = 0;
	Away = Away.GetSafeNormal(UE_SMALL_NUMBER, FVector::ForwardVector);
	// Up to the anvil from the side he came from, within reach of the iron
	FVector Stand = GetActorLocation() + Away * 85.f;
	Stand.Z = Kawa->GetActorLocation().Z;
	Kawa->SetActorLocationAndRotation(Stand, (-Away).Rotation());
	// Off to one side of him and above, so his arm does not cover the iron
	const FVector Eye = GetActorLocation() + Away.RotateAngleAxis(62.f, FVector::UpVector) * 290.f + FVector(0, 0, 215);
	const FVector Mark = GetActorLocation() + FVector(0, 0, Smithing::AnvilTop + 30.f);
	Camera->SetWorldLocationAndRotation(Eye, (Mark - Eye).Rotation());
	Player->SetViewTargetWithBlend(this, 0.6f, VTBlend_Cubic);
	Hush(true);
}

void AForge::Leave()
{
	AKawaCharacter* Kawa = Smith.Get();
	Smith.Reset();
	ResultIn = 0.f;
	Iron->SetVisibility(false);
	if (GetWorld())
	{
		Hush(false);
	}
	if (!Kawa)
	{
		return;
	}
	Kawa->TuslariAc(true);
	if (APlayerController* Player = Cast<APlayerController>(Kawa->GetController()))
	{
		Player->SetViewTargetWithBlend(Kawa, 0.5f, VTBlend_Cubic);
	}
}

void AForge::Strike()
{
	if (!Playing() || Finished() || Rest > 0.f || bPhoto)
	{
		return;
	}
	Rest = Smithing::BlowRest;
	++Blows;
	if (AKawaCharacter* Kawa = Smith.Get())
	{
		Kawa->Vur();
	}
	const float Off = FMath::Abs(Marker() - 0.5f);
	Last = Off <= PerfectReach ? EForgeBlow::Perfect : Off <= GoodReach ? EForgeBlow::Good : EForgeBlow::Missed;
	Perfect += Last == EForgeBlow::Perfect;
	Good += Last == EForgeBlow::Good;
	Work += Last == EForgeBlow::Perfect ? 1.f : Last == EForgeBlow::Good ? Smithing::GoodWork : 0.f;
	if (Last == EForgeBlow::Missed)
	{
		Warmth -= Smithing::MissChill;
	}
	else
	{
		Burst(Last == EForgeBlow::Perfect ? Smithing::SparkCount : Smithing::SparkCount / 2);
	}
	if (HammerSound)
	{
		// A blow off the mark lands flat: lower and quieter than one that rings
		const bool bRings = Last != EForgeBlow::Missed;
		UGameplayStatics::PlaySound2D(this, HammerSound, bRings ? 0.9f : 0.35f, bRings ? FMath::FRandRange(0.97f, 1.05f) : 0.7f);
	}
}

void AForge::Finish(bool bDone)
{
	ResultIn = Smithing::ResultTime;
	if (!bDone)
	{
		Piece = TEXT("Demir soğudu, yarım kaldı");
		return;
	}
	// Counted in tenths of a blow: as floats, fourteen good blows average a hair under the 0.6 they are worth
	const int32 Tenths = 10 * Perfect + Smithing::GoodTenths * Good;
	const FName Id = 2 * Tenths >= 17 * Blows ? TEXT("sancakUcu") : Tenths >= 6 * Blows ? TEXT("okUcu") : TEXT("cekicBasi");
	UInventory* Bag = GetGameInstance() ? GetGameInstance()->GetSubsystem<UInventory>() : nullptr;
	const FItemKind* Made = Bag ? Bag->Kind(Id) : nullptr;
	if (!Made || !Bag->Add(Id))
	{
		Piece = TEXT("Dövdün");
		return;
	}
	Piece = FString::Printf(TEXT("%s dövdün"), *Made->Name);
	UE_LOG(LogForge, Log, TEXT("Forged %s with %d blows: %d perfect, %d good"), *Id.ToString(), Blows, Perfect, Good);
}

void AForge::Burst(int32 Count)
{
	for (int32 I = 0; I < FMath::Min(Count, Flying.Num()); ++I)
	{
		FSpark& Spark = Flying[I];
		Spark.Place = FVector(FMath::FRandRange(-14.f, 14.f), FMath::FRandRange(-3.f, 3.f), Smithing::AnvilTop + 5.f);
		Spark.Speed = FVector(FMath::FRandRange(-170.f, 170.f), FMath::FRandRange(-170.f, 170.f), FMath::FRandRange(120.f, 330.f));
		Spark.Left = FMath::FRandRange(0.35f, 0.8f);
	}
}

void AForge::UpdateSparks(float DeltaSeconds)
{
	bool bAny = false;
	TArray<FTransform> Places;
	Places.Reserve(Flying.Num());
	for (FSpark& Spark : Flying)
	{
		const bool bWas = Spark.Left > 0.f;
		Spark.Left -= DeltaSeconds;
		bAny |= bWas;
		if (Spark.Left <= 0.f)
		{
			Places.Add(FTransform(FRotator::ZeroRotator, FVector::ZeroVector, FVector::ZeroVector));
			continue;
		}
		Spark.Speed.Z -= 980.f * DeltaSeconds;
		Spark.Place += Spark.Speed * DeltaSeconds;
		const float Size = 0.005f + 0.011f * Spark.Left;
		Places.Add(FTransform(Spark.Speed.Rotation(), Spark.Place, FVector(Size * 2.2f, Size, Size)));
	}
	// Nothing in the air means nothing to redraw
	if (bAny)
	{
		Sparks->BatchUpdateInstancesTransforms(0, Places, false, true, true);
	}
}

void AForge::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	UpdateSparks(DeltaSeconds);

	const float Shine = Playing() ? Warmth : 0.f;
	Glow->SetIntensity(6000.f * Shine * Shine);
	if (IronLook)
	{
		IronLook->SetScalarParameterValue(TEXT("Heat"), Shine);
	}
	AKawaCharacter* Kawa = Smith.Get();
	const APlayerController* Player = Kawa ? Cast<APlayerController>(Kawa->GetController()) : nullptr;
	if (!Player)
	{
		// The pawn was destroyed or unpossessed mid-round: put the world back as it was
		if (Kawa || Smith.IsStale())
		{
			Leave();
		}
		return;
	}
	const ANewrozHUD* Hud = Cast<ANewrozHUD>(Player->GetHUD());
	if (Hud && Hud->GetFotografModu() && Hud->GetFotografModu()->Acik())
	{
		// Photo mode reads the same keys, and gives Kawa his own back when it closes
		bPhoto = true;
		return;
	}
	if (bPhoto)
	{
		bPhoto = false;
		Kawa->TuslariAc(false);
		Settle = Smithing::SettleTime;
	}
	Settle -= DeltaSeconds;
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
	if (Settle <= 0.f && Pressed({EKeys::E, EKeys::Escape, EKeys::Gamepad_FaceButton_Right}))
	{
		Leave();
		return;
	}
	if (Finished())
	{
		ResultIn -= DeltaSeconds;
		if (ResultIn <= 0.f)
		{
			Leave();
		}
		return;
	}
	Rest -= DeltaSeconds;
	Phase += DeltaSeconds / Smithing::Sweep;
	Warmth -= DeltaSeconds / Smithing::CoolTime;
	// Cold comes first: a blow on iron that has just gone cold shapes nothing
	if (Warmth <= 0.f)
	{
		Warmth = 0.f;
		Finish(false);
		return;
	}
	if (Pressed({EKeys::LeftMouseButton, EKeys::SpaceBar, EKeys::Gamepad_FaceButton_Left, EKeys::Gamepad_FaceButton_Bottom}))
	{
		Strike();
	}
	if (Work >= Smithing::WorkNeeded)
	{
		Finish(true);
	}
}

TSharedRef<SWidget> AForge::Build()
{
	const TWeakObjectPtr<AForge> Self(this);
	const FSlateBrush* White = FCoreStyle::Get().GetBrush("WhiteBrush");
	const FButtonStyle* Plain = &FCoreStyle::Get().GetWidgetStyle<FButtonStyle>("NoBorder");
	const auto Fill = [White](const FLinearColor& Colour) { return SNew(SBorder).BorderImage(White).BorderBackgroundColor(Colour); };
	const auto Zone = [&Fill](float Reach, const FLinearColor& Colour)
	{
		return SNew(SBox).WidthOverride(Smithing::BarWidth * Reach * 2.f).HAlign(HAlign_Fill)[Fill(Colour)];
	};
#if PLATFORM_ANDROID || PLATFORM_IOS
	const TCHAR* Keys = TEXT("Vurmak için dokun");
	const TCHAR* PadKeys = Keys;
#else
	const TCHAR* Keys = TEXT("Sol tık / Boşluk: vur  ·  E: bırak");
	const TCHAR* PadKeys = TEXT("X / A: vur  ·  B: bırak");
#endif

	return SNew(SOverlay)
		.Visibility_Lambda([Self] { return Self.IsValid() && Self->Playing() && !Self->bPhoto ? EVisibility::Visible : EVisibility::Collapsed; })
		// The whole screen strikes on a phone, where there is no key to press
		+ SOverlay::Slot()
		[
			SNew(SButton).ButtonStyle(Plain).IsFocusable(false).OnPressed_Lambda([Self]
			{
				if (Self.IsValid())
				{
					Self->Strike();
				}
			})
		]
		+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Bottom).Padding(0, 0, 0, 36)
		[
			SNew(SBorder).BorderImage(White).BorderBackgroundColor(FLinearColor(0.f, 0.f, 0.f, 0.55f)).Padding(FMargin(26, 18))
			.Visibility(EVisibility::HitTestInvisible)
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
				[
					SNew(STextBlock).ColorAndOpacity(Smithing::Gold).Font(FCoreStyle::GetDefaultFontStyle("Bold", 22))
					.Text_Lambda([Self]
					{
						const bool bOver = Self.IsValid() && Self->Finished();
						return FText::FromString(bOver ? Self->Made() : Self.IsValid() ? Smithing::Word(Self->LastBlow()) : TEXT(""));
					})
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(0, 10, 0, 0)
				[
					SNew(SBox).WidthOverride(Smithing::BarWidth).HeightOverride(28)
					[
						SNew(SOverlay)
						+ SOverlay::Slot()[Fill(FLinearColor(1.f, 1.f, 1.f, 0.12f))]
						+ SOverlay::Slot().HAlign(HAlign_Center)[Zone(GoodReach, FLinearColor(1.f, 0.78f, 0.3f, 0.35f))]
						+ SOverlay::Slot().HAlign(HAlign_Center)[Zone(PerfectReach, Smithing::Gold)]
						+ SOverlay::Slot().HAlign(HAlign_Left)
						.Padding(TAttribute<FMargin>::CreateLambda([Self]
						{
							return FMargin((Self.IsValid() ? Self->Marker() : 0.f) * Smithing::BarWidth - 3.f, -5, 0, -5);
						}))
						[
							SNew(SBox).WidthOverride(6)[Fill(FLinearColor::White)]
						]
					]
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(0, 12, 0, 0)
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0, 0, 10, 0)
					[
						SNew(STextBlock).Text(FText::FromString(TEXT("Sıcaklık"))).Font(FCoreStyle::GetDefaultFontStyle("Regular", 12))
					]
					+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)
					[
						SNew(SBox).HeightOverride(8).HAlign(HAlign_Left)
						[
							SNew(SBox).WidthOverride_Lambda([Self] { return FOptionalSize((Self.IsValid() ? Self->Heat() : 0.f) * 190.f); })
							[
								SNew(SBorder).BorderImage(White).BorderBackgroundColor_Lambda([Self]
								{
									const float Heat = Self.IsValid() ? Self->Heat() : 0.f;
									return FSlateColor(FMath::Lerp(FLinearColor(0.35f, 0.08f, 0.04f), FLinearColor(1.f, 0.62f, 0.15f), Heat));
								})
							]
						]
					]
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(16, 0, 10, 0)
					[
						SNew(STextBlock).Text(FText::FromString(TEXT("Biçim"))).Font(FCoreStyle::GetDefaultFontStyle("Regular", 12))
					]
					+ SHorizontalBox::Slot().FillWidth(1.f).VAlign(VAlign_Center)
					[
						SNew(SBox).HeightOverride(8).HAlign(HAlign_Left)
						[
							SNew(SBox).WidthOverride_Lambda([Self] { return FOptionalSize((Self.IsValid() ? Self->Shaped() : 0.f) * 190.f); })
							[
								Fill(FLinearColor(0.85f, 0.88f, 0.92f))
							]
						]
					]
				]
				+ SVerticalBox::Slot().AutoHeight().Padding(0, 12, 0, 0).HAlign(HAlign_Center)
				[
					SNew(STextBlock).Text_Lambda([Self, Keys, PadKeys] { return FText::FromString(UPadHints::Pick(Self.Get(), Keys, PadKeys)); }).ColorAndOpacity(Smithing::Dim).Font(FCoreStyle::GetDefaultFontStyle("Regular", 12))
				]
			]
		];
}

bool UForgeSite::DoesSupportWorldType(const EWorldType::Type Type) const
{
	return Type == EWorldType::Game || Type == EWorldType::PIE;
}

void UForgeSite::OnWorldBeginPlay(UWorld& World)
{
	Super::OnWorldBeginPlay(World);
	const TSharedPtr<FJsonObject> Plan = PlanData::Read(TEXT("harita.json"));
	const TSharedPtr<FJsonObject>* Places = nullptr;
	const TSharedPtr<FJsonObject>* Spot = nullptr;
	if (!Plan || !Plan->TryGetObjectField(TEXT("yerler"), Places) || !(*Places)->TryGetObjectField(TEXT("ors"), Spot))
	{
		UE_LOG(LogForge, Warning, TEXT("The plan has no anvil (yerler.ors), so there is no smithing"));
		return;
	}
	// The plan is flat; the anvil has to stand on whatever ground the map has there
	FVector Place = PlanData::Point(**Spot, 0.0);
	// Sampled around the spot and taking the lowest, so a bench or a wall beside it is not mistaken for the ground
	TOptional<double> Lowest;
	for (const FVector2D& Side : {FVector2D(120, 0), FVector2D(-120, 0), FVector2D(0, 120), FVector2D(0, -120)})
	{
		const FVector Over = Place + FVector(Side.X, Side.Y, 3000);
		FHitResult Ground;
		if (World.LineTraceSingleByChannel(Ground, Over, Over - FVector(0, 0, 6000), ECC_WorldStatic))
		{
			Lowest = FMath::Min(Lowest.Get(Ground.ImpactPoint.Z), Ground.ImpactPoint.Z);
		}
	}
	Place.Z = Lowest.Get(Place.Z);
	World.SpawnActor<AForge>(AForge::StaticClass(), Place, FRotator::ZeroRotator);
}
