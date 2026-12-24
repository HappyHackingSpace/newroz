#include "NewrozOyuncuKontrol.h"

#include "AnaMenu.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "Engine/LocalPlayer.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "HAL/IConsoleManager.h"
#include "KawaCharacter.h"
#include "NewrozAyarlar.h"
#include "NewrozKamera.h"

namespace
{
	TAutoConsoleVariable<int32> CVarAnaMenu(
		TEXT("newroz.AnaMenu"), 1,
		TEXT("1: oyun ana menüyle açılır. 0: menü atlanır, doğrudan oynanır (geliştirirken)."));
}

ANewrozOyuncuKontrol::ANewrozOyuncuKontrol()
{
	PlayerCameraManagerClass = ANewrozKamera::StaticClass();
}

void ANewrozOyuncuKontrol::BeginPlay()
{
	Super::BeginPlay();
	if (!IsLocalController()) return;

	if (UNewrozAyarlar* Ayarlar = UNewrozAyarlar::Get())
	{
		Ayarlar->SesleriUygula(this, true);
		Ayarlar->RenkleriUygula();
		// Kawa tuşlarını bu atamalarla kurar; boş kalırsa menüdeki ilk kaydırıcı hareketi
		// tuş değişmemişken de eşlemeyi yeniden kurar.
		UygulananTuslar = Ayarlar->Tuslar;
	}

	if (CVarAnaMenu.GetValueOnGameThread() != 0)
	{
		MenuyuAc();
	}
	else
	{
		bOyunBasladi = true;
	}
}

void ANewrozOyuncuKontrol::SetupInputComponent()
{
	Super::SetupInputComponent();
	// Menü açıkken tuşları menü kendisi işler; bu bağlantılar yalnızca oyundayken çalışır.
	// Enhanced Input ile: fotoğraf modu, harita gibi üstteki bağlamlar Esc'yi kendileri kullanınca menü açılmasın
	// (eski BindKey bağlamların tükettiği tuşu yine de alıyordu)
	MenuEylemi = NewObject<UInputAction>(this, TEXT("Menu"));
	MenuEylemi->ValueType = EInputActionValueType::Boolean;
	MenuTuslari = NewObject<UInputMappingContext>(this, TEXT("MenuTuslari"));
	MenuTuslari->MapKey(MenuEylemi, EKeys::Escape);
	MenuTuslari->MapKey(MenuEylemi, EKeys::Gamepad_Special_Right);
	// Android'in geri tuşu; telefonda ayrıca sol üstte Menü düğmesi var (NewrozHUD)
	MenuTuslari->MapKey(MenuEylemi, EKeys::Android_Back);
	if (UEnhancedInputComponent* Girdi = Cast<UEnhancedInputComponent>(InputComponent))
	{
		Girdi->BindAction(MenuEylemi, ETriggerEvent::Started, this, &ANewrozOyuncuKontrol::MenuTusu);
	}
	if (UEnhancedInputLocalPlayerSubsystem* Alt = GetLocalPlayer() ? ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(GetLocalPlayer()) : nullptr)
	{
		Alt->AddMappingContext(MenuTuslari, 0);
	}
}

void ANewrozOyuncuKontrol::MenuTusu()
{
	if (!MenuAcik())
	{
		MenuyuAc();
	}
}

bool ANewrozOyuncuKontrol::MenuAcik() const
{
	return Menu && Menu->IsInViewport();
}

void ANewrozOyuncuKontrol::MenuyuAc()
{
	if (MenuAcik()) return;
	if (!Menu)
	{
		Menu = CreateWidget<UAnaMenu>(this, UAnaMenu::StaticClass(), TEXT("AnaMenu"));
		Menu->Kapaninca = [this]() { MenuyuKapat(); };
		Menu->AyarDegisince = [this]() { AyarlariUygula(); };
	}
	Menu->AddToViewport(10);
	Menu->Ac(bOyunBasladi);

	// Oyun başladıysa dünya durur; ilk açılışta şehir arkada yaşamaya devam eder.
	if (bOyunBasladi)
	{
		SetPause(true);
	}
	// Telefondaki ekran joystickleri menünün üstünde kalmasın
	ActivateTouchInterface(nullptr);

	FInputModeUIOnly Mod;
	Mod.SetWidgetToFocus(Menu->TakeWidget());
	Mod.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
	SetInputMode(Mod);
	SetShowMouseCursor(true);
	FlushPressedKeys();
	DokunmalariBirak();
}

void ANewrozOyuncuKontrol::DokunmalariBirak()
{
	if (!PlayerInput) return;
	for (int32 i = 0; i < EKeys::NUM_TOUCH_KEYS; ++i)
	{
		const ETouchIndex::Type Parmak = static_cast<ETouchIndex::Type>(i);
		FVector2D Yer;
		bool bBasili = false;
		GetInputTouchState(Parmak, Yer.X, Yer.Y, bBasili);
		if (bBasili) PlayerInput->InputTouch(FTouchId(INPUTDEVICEID_NONE, Parmak), ETouchType::Ended, Yer, 0.f, FPlatformTime::Cycles64());
	}
}

void ANewrozOyuncuKontrol::MenuyuKapat()
{
	if (!MenuAcik()) return;
	Menu->Kapat();
	Menu->RemoveFromParent();
	bOyunBasladi = true;

	SetPause(false);
	CreateTouchInterface();
	SetInputMode(FInputModeGameOnly());
	SetShowMouseCursor(false);
	FlushPressedKeys();
}

void ANewrozOyuncuKontrol::AyarlariUygula()
{
	if (const UNewrozAyarlar* Ayarlar = UNewrozAyarlar::Get())
	{
		Ayarlar->SesleriUygula(this);
		Ayarlar->RenkleriUygula();
	}
	// Tuş eşlemesi yalnız bir tuş ataması değişince yeniden kurulur (kaydırıcı her adımda buraya gelir)
	const UNewrozAyarlar* Ayarlar = UNewrozAyarlar::Get();
	if (Ayarlar && Ayarlar->Tuslar == UygulananTuslar) return;
	if (AKawaCharacter* Kawa = Cast<AKawaCharacter>(GetPawn()))
	{
		Kawa->TuslariYenile();
		if (Ayarlar) UygulananTuslar = Ayarlar->Tuslar;
	}
}
