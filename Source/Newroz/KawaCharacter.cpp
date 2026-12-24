#include "KawaCharacter.h"

#include "Camera/CameraComponent.h"
#include "Engine/LocalPlayer.h"
#include "Engine/OverlapResult.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "Etkilesimli.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/SpringArmComponent.h"
#include "GorevYoneticisi.h"
#include "HalkKarakteri.h"
#include "HizliSeyahat.h"
#include "NewrozHUD.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "InputModifiers.h"

AKawaCharacter::AKawaCharacter()
{
	Kit = TEXT("/Game/Karakterler/Kawa/kawa");

	// Kamera karakterle dönmez; karakter yürüdüğü yöne döner.
	bUseControllerRotationPitch = false;
	bUseControllerRotationRoll = false;

	UCharacterMovementComponent* Hareket = GetCharacterMovement();
	Hareket->JumpZVelocity = 520.f;
	Hareket->AirControl = 0.35f;
	Hareket->BrakingDecelerationWalking = 2000.f;

	KameraKolu = CreateDefaultSubobject<USpringArmComponent>(TEXT("KameraKolu"));
	KameraKolu->SetupAttachment(RootComponent);
	KameraKolu->TargetArmLength = 420.f;
	KameraKolu->SocketOffset = FVector(0.f, 40.f, 60.f);
	KameraKolu->bUsePawnControlRotation = true;
	KameraKolu->bEnableCameraLag = true;
	KameraKolu->CameraLagSpeed = 12.f;

	Kamera = CreateDefaultSubobject<UCameraComponent>(TEXT("Kamera"));
	Kamera->SetupAttachment(KameraKolu, USpringArmComponent::SocketName);
	Kamera->bUsePawnControlRotation = false;
}

void AKawaCharacter::BeginPlay()
{
	Super::BeginPlay();

	if (const APlayerController* Oyuncu = Cast<APlayerController>(GetController()))
	{
		if (UEnhancedInputLocalPlayerSubsystem* Girdi = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(Oyuncu->GetLocalPlayer()))
		{
			TuslariHazirla();
			Girdi->AddMappingContext(Tuslar, 0);
		}
	}
}

void AKawaCharacter::TuslariHazirla()
{
	if (Tuslar) return;

	auto Eylem = [this](const TCHAR* Ad, EInputActionValueType Tur)
	{
		UInputAction* E = NewObject<UInputAction>(this, Ad);
		E->ValueType = Tur;
		return E;
	};
	YurumeEylemi = Eylem(TEXT("Yurume"), EInputActionValueType::Axis2D);
	BakmaEylemi = Eylem(TEXT("Bakma"), EInputActionValueType::Axis2D);
	ZiplamaEylemi = Eylem(TEXT("Ziplama"), EInputActionValueType::Boolean);
	KosmaEylemi = Eylem(TEXT("Kosma"), EInputActionValueType::Boolean);
	YuvarlanmaEylemi = Eylem(TEXT("Yuvarlanma"), EInputActionValueType::Boolean);
	VurusEylemi = Eylem(TEXT("Vurus"), EInputActionValueType::Boolean);
	HalayEylemi = Eylem(TEXT("Halay"), EInputActionValueType::Boolean);
	EtkilesimEylemi = Eylem(TEXT("Etkilesim"), EInputActionValueType::Boolean);
	GorevEylemi = Eylem(TEXT("Gorev"), EInputActionValueType::Boolean);
	HaritaEylemi = Eylem(TEXT("Harita"), EInputActionValueType::Boolean);
	HaritaYukariEylemi = Eylem(TEXT("HaritaYukari"), EInputActionValueType::Boolean);
	HaritaAsagiEylemi = Eylem(TEXT("HaritaAsagi"), EInputActionValueType::Boolean);
	HaritaGitEylemi = Eylem(TEXT("HaritaGit"), EInputActionValueType::Boolean);
	HaritaKapatEylemi = Eylem(TEXT("HaritaKapat"), EInputActionValueType::Boolean);
	HaritaBosEylemi = Eylem(TEXT("HaritaBos"), EInputActionValueType::Axis2D);
	HaritaTiklaEylemi = Eylem(TEXT("HaritaTikla"), EInputActionValueType::Boolean);

	Tuslar = NewObject<UInputMappingContext>(this, TEXT("KawaTuslari"));

	// Yürüme: X = sağ/sol, Y = ileri/geri. W ve S'nin tek eksenli değeri Y'ye çevrilir.
	auto Ekle = [this](const FKey& Tus, bool bYEkseni, bool bTers)
	{
		FEnhancedActionKeyMapping& Baglanti = Tuslar->MapKey(YurumeEylemi, Tus);
		if (bYEkseni) Baglanti.Modifiers.Add(NewObject<UInputModifierSwizzleAxis>(Tuslar));
		if (bTers) Baglanti.Modifiers.Add(NewObject<UInputModifierNegate>(Tuslar));
	};
	Ekle(EKeys::W, true, false);
	Ekle(EKeys::Up, true, false);
	Ekle(EKeys::S, true, true);
	Ekle(EKeys::Down, true, true);
	Ekle(EKeys::D, false, false);
	Ekle(EKeys::Right, false, false);
	Ekle(EKeys::A, false, true);
	Ekle(EKeys::Left, false, true);

	Tuslar->MapKey(BakmaEylemi, EKeys::Mouse2D);
	Tuslar->MapKey(ZiplamaEylemi, EKeys::SpaceBar);
	Tuslar->MapKey(KosmaEylemi, EKeys::LeftShift);
	Tuslar->MapKey(YuvarlanmaEylemi, EKeys::Q);
	Tuslar->MapKey(VurusEylemi, EKeys::LeftMouseButton);
	Tuslar->MapKey(HalayEylemi, EKeys::H);
	Tuslar->MapKey(EtkilesimEylemi, EKeys::E);
	Tuslar->MapKey(GorevEylemi, EKeys::J);
	Tuslar->MapKey(HaritaEylemi, EKeys::M);
	// Select/View fotoğraf modunun (#56), yön tuşu yukarı halayın; harita yön tuşu sağda
	Tuslar->MapKey(HaritaEylemi, EKeys::Gamepad_DPad_Right);

	// Oyun kolu ve telefon: ekrandaki sanal joystickler oyun kolu çubukları gibi davranır
	// (Config/DefaultInput.ini → DefaultTouchInterface). Sol çubuk yürür, sağ çubuk bakar.
	FEnhancedActionKeyMapping& SolCubukY = Tuslar->MapKey(YurumeEylemi, EKeys::Gamepad_LeftY);
	SolCubukY.Modifiers.Add(NewObject<UInputModifierSwizzleAxis>(Tuslar));
	Tuslar->MapKey(YurumeEylemi, EKeys::Gamepad_LeftX);
	UInputModifierScalar* BakisHizi = NewObject<UInputModifierScalar>(Tuslar);
	BakisHizi->Scalar = FVector(2.5, -2.5, 1.0);
	FEnhancedActionKeyMapping& SagCubukX = Tuslar->MapKey(BakmaEylemi, EKeys::Gamepad_RightX);
	SagCubukX.Modifiers.Add(BakisHizi);
	FEnhancedActionKeyMapping& SagCubukY = Tuslar->MapKey(BakmaEylemi, EKeys::Gamepad_RightY);
	SagCubukY.Modifiers.Add(NewObject<UInputModifierSwizzleAxis>(Tuslar));
	SagCubukY.Modifiers.Add(BakisHizi);
	Tuslar->MapKey(ZiplamaEylemi, EKeys::Gamepad_FaceButton_Bottom);
	Tuslar->MapKey(KosmaEylemi, EKeys::Gamepad_LeftThumbstick);
	Tuslar->MapKey(YuvarlanmaEylemi, EKeys::Gamepad_FaceButton_Right);
	Tuslar->MapKey(VurusEylemi, EKeys::Gamepad_FaceButton_Left);
	Tuslar->MapKey(EtkilesimEylemi, EKeys::Gamepad_FaceButton_Top);
	Tuslar->MapKey(HalayEylemi, EKeys::Gamepad_DPad_Up);
	Tuslar->MapKey(GorevEylemi, EKeys::Gamepad_DPad_Down);

	// Harita ekranı: seç, git, kapat. Kawa'nın öbür tuşları da burada boş bir eyleme bağlı ki
	// harita açıkken Kawa yürümesin, kamera dönmesin, çekiç vurmasın.
	HaritaBaglami = NewObject<UInputMappingContext>(this, TEXT("HaritaTuslari"));
	for (const FKey& Tus : { EKeys::W, EKeys::Up, EKeys::Gamepad_DPad_Up }) HaritaBaglami->MapKey(HaritaYukariEylemi, Tus);
	for (const FKey& Tus : { EKeys::S, EKeys::Down, EKeys::Gamepad_DPad_Down }) HaritaBaglami->MapKey(HaritaAsagiEylemi, Tus);
	for (const FKey& Tus : { EKeys::E, EKeys::Enter, EKeys::SpaceBar, EKeys::Gamepad_FaceButton_Bottom }) HaritaBaglami->MapKey(HaritaGitEylemi, Tus);
	for (const FKey& Tus : { EKeys::M, EKeys::Escape, EKeys::Gamepad_FaceButton_Right, EKeys::Gamepad_DPad_Right,
		EKeys::Gamepad_Special_Right, EKeys::Android_Back }) HaritaBaglami->MapKey(HaritaKapatEylemi, Tus);
	for (const FKey& Tus : { EKeys::A, EKeys::D, EKeys::Left, EKeys::Right, EKeys::LeftShift, EKeys::Q, EKeys::H, EKeys::J, EKeys::P, EKeys::Gamepad_Special_Left, EKeys::Mouse2D,
		EKeys::Gamepad_LeftX, EKeys::Gamepad_LeftY, EKeys::Gamepad_RightX, EKeys::Gamepad_RightY, EKeys::Gamepad_LeftThumbstick,
		EKeys::Gamepad_FaceButton_Left, EKeys::Gamepad_FaceButton_Top })
	{
		HaritaBaglami->MapKey(HaritaBosEylemi, Tus);
	}
	HaritaBaglami->MapKey(HaritaTiklaEylemi, EKeys::LeftMouseButton);
}

void AKawaCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);

	TuslariHazirla();
	if (UEnhancedInputComponent* Girdi = Cast<UEnhancedInputComponent>(PlayerInputComponent))
	{
		Girdi->BindAction(YurumeEylemi, ETriggerEvent::Triggered, this, &AKawaCharacter::Yuru);
		Girdi->BindAction(BakmaEylemi, ETriggerEvent::Triggered, this, &AKawaCharacter::Bak);
		Girdi->BindAction(ZiplamaEylemi, ETriggerEvent::Started, this, &AKawaCharacter::Zipla);
		Girdi->BindAction(ZiplamaEylemi, ETriggerEvent::Completed, this, &ACharacter::StopJumping);
		Girdi->BindAction(KosmaEylemi, ETriggerEvent::Started, this, &AKawaCharacter::KosmayaBasla);
		Girdi->BindAction(KosmaEylemi, ETriggerEvent::Completed, this, &AKawaCharacter::KosmayiBirak);
		Girdi->BindAction(YuvarlanmaEylemi, ETriggerEvent::Started, this, &AKawaCharacter::Yuvarlan);
		Girdi->BindAction(VurusEylemi, ETriggerEvent::Started, this, &AKawaCharacter::Vur);
		Girdi->BindAction(HalayEylemi, ETriggerEvent::Started, this, &AKawaCharacter::Halay);
		Girdi->BindAction(EtkilesimEylemi, ETriggerEvent::Started, this, &AKawaCharacter::Etkiles);
		Girdi->BindAction(GorevEylemi, ETriggerEvent::Started, this, &AKawaCharacter::GorevListesi);
		Girdi->BindAction(HaritaEylemi, ETriggerEvent::Started, this, &AKawaCharacter::HaritaAcKapat);
		Girdi->BindAction(HaritaKapatEylemi, ETriggerEvent::Started, this, &AKawaCharacter::HaritaAcKapat);
		Girdi->BindAction(HaritaYukariEylemi, ETriggerEvent::Started, this, &AKawaCharacter::HaritaYukari);
		Girdi->BindAction(HaritaAsagiEylemi, ETriggerEvent::Started, this, &AKawaCharacter::HaritaAsagi);
		Girdi->BindAction(HaritaGitEylemi, ETriggerEvent::Started, this, &AKawaCharacter::HaritaGit);
		Girdi->BindAction(HaritaTiklaEylemi, ETriggerEvent::Started, this, &AKawaCharacter::HaritaTikla);
	}
}

void AKawaCharacter::HaritaTuslari(bool bAcik)
{
	const APlayerController* Oyuncu = Cast<APlayerController>(GetController());
	UEnhancedInputLocalPlayerSubsystem* Girdi = Oyuncu ? ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(Oyuncu->GetLocalPlayer()) : nullptr;
	if (!Girdi || !HaritaBaglami) return;
	if (bAcik) Girdi->AddMappingContext(HaritaBaglami, 10);
	else Girdi->RemoveMappingContext(HaritaBaglami);
}

bool AKawaCharacter::HaritaAcik() const
{
	const UHizliSeyahat* Seyahat = GetWorld() ? GetWorld()->GetSubsystem<UHizliSeyahat>() : nullptr;
	return Seyahat && Seyahat->HaritaAcik();
}

void AKawaCharacter::HaritaAcKapat()
{
	if (UHizliSeyahat* Seyahat = GetWorld()->GetSubsystem<UHizliSeyahat>()) Seyahat->HaritaAcKapat();
}

void AKawaCharacter::HaritaYukari()
{
	if (UHizliSeyahat* Seyahat = GetWorld()->GetSubsystem<UHizliSeyahat>()) Seyahat->SecimiKaydir(-1);
}

void AKawaCharacter::HaritaAsagi()
{
	if (UHizliSeyahat* Seyahat = GetWorld()->GetSubsystem<UHizliSeyahat>()) Seyahat->SecimiKaydir(1);
}

void AKawaCharacter::HaritaGit()
{
	if (UHizliSeyahat* Seyahat = GetWorld()->GetSubsystem<UHizliSeyahat>()) Seyahat->Git();
}

AKawaCharacter* AKawaCharacter::Bul(const UWorld* Dunya)
{
	const APlayerController* Oyuncu = Dunya ? Dunya->GetFirstPlayerController() : nullptr;
	return Oyuncu ? Cast<AKawaCharacter>(Oyuncu->GetPawn()) : nullptr;
}

void AKawaCharacter::HaritaTikla()
{
	APlayerController* Oyuncu = Cast<APlayerController>(GetController());
	FVector2D Konum;
	if (!Oyuncu || !Oyuncu->GetMousePosition(Konum.X, Konum.Y)) return;
	if (ANewrozHUD* Hud = Oyuncu->GetHUD<ANewrozHUD>()) Hud->Tikla(Konum);
}

void AKawaCharacter::Yuru(const FInputActionValue& Deger)
{
	const FVector2D Yon = Deger.Get<FVector2D>();
	if (!Controller || Mesgul() || HaritaAcik()) return;

	const FRotator Bakis(0.f, Controller->GetControlRotation().Yaw, 0.f);
	const FRotationMatrix Matris(Bakis);
	AddMovementInput(Matris.GetUnitAxis(EAxis::X), Yon.Y);
	AddMovementInput(Matris.GetUnitAxis(EAxis::Y), Yon.X);
}

void AKawaCharacter::Bak(const FInputActionValue& Deger)
{
	const FVector2D Fare = Deger.Get<FVector2D>();
	// Harita açıkken fare imleci oynar, kamera dönmez
	if (HaritaAcik()) return;
	AddControllerYawInput(Fare.X);
	AddControllerPitchInput(-Fare.Y);
}

void AKawaCharacter::KosmayaBasla()
{
	GetCharacterMovement()->MaxWalkSpeed = KosmaHizi;
}

void AKawaCharacter::KosmayiBirak()
{
	GetCharacterMovement()->MaxWalkSpeed = YurumeHizi;
}

void AKawaCharacter::Zipla()
{
	if (!Mesgul() && !HaritaAcik()) Jump();
}

void AKawaCharacter::Yuvarlan()
{
	if (Mesgul() || HaritaAcik() || GetCharacterMovement()->IsFalling()) return;
	// Yürüdüğü yöne, duruyorsa baktığı yöne doğru öne atıl
	FVector Yon = GetVelocity().GetSafeNormal2D();
	if (Yon.IsNearlyZero()) Yon = GetActorForwardVector();
	SetActorRotation(Yon.Rotation());
	LaunchCharacter(Yon * 750.f, true, false);
	TekSeferlik(TEXT("Roll"), 1.2f);
}

void AKawaCharacter::Vur()
{
	if (Mesgul() || HaritaAcik() || GetCharacterMovement()->IsFalling()) return;
	// Demircinin çekiç vuruşu: yukarıdan aşağı inen ağır darbe
	GetCharacterMovement()->StopMovementImmediately();
	TekSeferlik(TEXT("Sword_Attack"), 1.1f);
}

void AKawaCharacter::Halay()
{
	if (Mesgul() || HaritaAcik() || GetCharacterMovement()->IsFalling()) return;
	const bool bBasla = !HalayCekiyor();
	GetCharacterMovement()->StopMovementImmediately();
	Dongu(bBasla ? TEXT("Dance_Loop") : TEXT(""));

	// Yakındaki halk da halaya katılır (ya da bırakır)
	TArray<FOverlapResult> Yakindakiler;
	GetWorld()->OverlapMultiByObjectType(Yakindakiler, GetActorLocation(), FQuat::Identity,
		FCollisionObjectQueryParams(ECC_Pawn), FCollisionShape::MakeSphere(1200.f));
	int32 Katilan = 0;
	for (const FOverlapResult& Sonuc : Yakindakiler)
	{
		if (AHalkKarakteri* Kisi = Cast<AHalkKarakteri>(Sonuc.GetActor()))
		{
			Kisi->HalayaKatil(bBasla, this);
			++Katilan;
		}
	}
	if (bBasla)
	{
		Soyle(FText::FromString(TEXT("Kawa")), Katilan > 0
			? FText::FromString(FString::Printf(TEXT("Werin, em govendê bigirin! (Gelin, halay çekelim!) · %d kişi katıldı"), Katilan))
			: FText::FromString(TEXT("Werin, em govendê bigirin! (Gelin, halay çekelim!)")), 3.f);
	}
}

void AKawaCharacter::Etkiles()
{
	if (Mesgul() || HaritaAcik()) return;
	if (IEtkilesimli* Hedef = Cast<IEtkilesimli>(Odak.Get()))
	{
		Hedef->Etkiles(this);
	}
}

void AKawaCharacter::Soyle(const FText& Kim, const FText& Soz, float Sure)
{
	Konusan = Kim;
	Konusma = Soz;
	KonusmaSure = Sure;
}

void AKawaCharacter::OdagiBul()
{
	// 3 m içinde, önümüzdeki en yakın etkileşimli şey
	TArray<FOverlapResult> Yakindakiler;
	FCollisionObjectQueryParams Turler;
	Turler.AddObjectTypesToQuery(ECC_Pawn);
	Turler.AddObjectTypesToQuery(ECC_WorldDynamic);
	Turler.AddObjectTypesToQuery(ECC_WorldStatic);
	FCollisionQueryParams Ayar;
	Ayar.AddIgnoredActor(this);
	GetWorld()->OverlapMultiByObjectType(Yakindakiler, GetActorLocation(), FQuat::Identity, Turler, FCollisionShape::MakeSphere(300.f), Ayar);

	AActor* EnIyi = nullptr;
	float EnIyiPuan = -1.f;
	for (const FOverlapResult& Sonuc : Yakindakiler)
	{
		AActor* Aday = Sonuc.GetActor();
		const IEtkilesimli* Etkilesimli = Cast<IEtkilesimli>(Aday);
		if (!Etkilesimli || !Etkilesimli->EtkilesimeAcik()) continue;
		const FVector Fark = Etkilesimli->EtkilesimYeri(GetActorLocation()) - GetActorLocation();
		const float Onunde = FVector::DotProduct(Fark.GetSafeNormal2D(), GetActorForwardVector());
		const float Puan = Onunde + 1.f - Fark.Size() / 300.f;
		if (Puan > EnIyiPuan)
		{
			EnIyiPuan = Puan;
			EnIyi = Aday;
		}
	}
	Odak = EnIyi;
}

void AKawaCharacter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (KonusmaSure > 0.f) KonusmaSure -= DeltaSeconds;
	OdagiBul();
}

void AKawaCharacter::GorevListesi()
{
	if (UGorevYoneticisi* Gorevler = GetGameInstance() ? GetGameInstance()->GetSubsystem<UGorevYoneticisi>() : nullptr)
	{
		Gorevler->ListeyiAcKapat();
	}
}

void AKawaCharacter::TuslariAc(bool bAcik)
{
	const APlayerController* Oyuncu = Cast<APlayerController>(GetController());
	UEnhancedInputLocalPlayerSubsystem* Girdi = Oyuncu
		? ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(Oyuncu->GetLocalPlayer()) : nullptr;
	if (!Girdi || !Tuslar) return;

	if (bAcik)
	{
		if (!Girdi->HasMappingContext(Tuslar))
		{
			Girdi->AddMappingContext(Tuslar, 0);
		}
	}
	else
	{
		Girdi->RemoveMappingContext(Tuslar);
		// Kapatılırken basılı kalan koşu bırakılsın
		KosmayiBirak();
	}
}
