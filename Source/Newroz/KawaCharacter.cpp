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
#include "InputAction.h"
#include "InputMappingContext.h"
#include "InputModifiers.h"
#include "NewrozAyarlar.h"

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

	Tuslar = EslemeleriKur();
}

UInputMappingContext* AKawaCharacter::EslemeleriKur()
{
	UInputMappingContext* Esleme = NewObject<UInputMappingContext>(this);
	const UNewrozAyarlar* Ayarlar = UNewrozAyarlar::Get();
	auto Tus = [Ayarlar](ETusEylemi E) { return Ayarlar ? Ayarlar->Tus(E) : UNewrozAyarlar::VarsayilanTus(E); };

	// Yürüme: X = sağ/sol, Y = ileri/geri. İleri ve geri tuşlarının tek eksenli değeri Y'ye çevrilir.
	auto Ekle = [this, Esleme](const FKey& Anahtar, bool bYEkseni, bool bTers)
	{
		FEnhancedActionKeyMapping& Baglanti = Esleme->MapKey(YurumeEylemi, Anahtar);
		if (bYEkseni) Baglanti.Modifiers.Add(NewObject<UInputModifierSwizzleAxis>(Esleme));
		if (bTers) Baglanti.Modifiers.Add(NewObject<UInputModifierNegate>(Esleme));
	};
	Ekle(Tus(ETusEylemi::Ileri), true, false);
	Ekle(Tus(ETusEylemi::Geri), true, true);
	Ekle(Tus(ETusEylemi::Sag), false, false);
	Ekle(Tus(ETusEylemi::Sol), false, true);
	// Ok tuşları her zaman yürür (atanamaz)
	Ekle(EKeys::Up, true, false);
	Ekle(EKeys::Down, true, true);
	Ekle(EKeys::Right, false, false);
	Ekle(EKeys::Left, false, true);

	Esleme->MapKey(BakmaEylemi, EKeys::Mouse2D);
	Esleme->MapKey(ZiplamaEylemi, Tus(ETusEylemi::Zipla));
	Esleme->MapKey(KosmaEylemi, Tus(ETusEylemi::Kos));
	Esleme->MapKey(YuvarlanmaEylemi, Tus(ETusEylemi::Yuvarlan));
	Esleme->MapKey(VurusEylemi, Tus(ETusEylemi::Vur));
	Esleme->MapKey(HalayEylemi, Tus(ETusEylemi::Halay));
	Esleme->MapKey(EtkilesimEylemi, Tus(ETusEylemi::Etkilesim));
	// Görev listesi sabit tuşta (J); ayarlardan atanamaz
	Esleme->MapKey(GorevEylemi, EKeys::J);

	// Oyun kolu ve telefon: ekrandaki sanal joystickler oyun kolu çubukları gibi davranır
	// (Config/DefaultInput.ini → DefaultTouchInterface). Sol çubuk yürür, sağ çubuk bakar.
	FEnhancedActionKeyMapping& SolCubukY = Esleme->MapKey(YurumeEylemi, EKeys::Gamepad_LeftY);
	SolCubukY.Modifiers.Add(NewObject<UInputModifierSwizzleAxis>(Esleme));
	Esleme->MapKey(YurumeEylemi, EKeys::Gamepad_LeftX);
	UInputModifierScalar* BakisHizi = NewObject<UInputModifierScalar>(Esleme);
	BakisHizi->Scalar = FVector(2.5, -2.5, 1.0);
	FEnhancedActionKeyMapping& SagCubukX = Esleme->MapKey(BakmaEylemi, EKeys::Gamepad_RightX);
	SagCubukX.Modifiers.Add(BakisHizi);
	FEnhancedActionKeyMapping& SagCubukY = Esleme->MapKey(BakmaEylemi, EKeys::Gamepad_RightY);
	SagCubukY.Modifiers.Add(NewObject<UInputModifierSwizzleAxis>(Esleme));
	SagCubukY.Modifiers.Add(BakisHizi);
	Esleme->MapKey(ZiplamaEylemi, EKeys::Gamepad_FaceButton_Bottom);
	Esleme->MapKey(KosmaEylemi, EKeys::Gamepad_LeftThumbstick);
	Esleme->MapKey(YuvarlanmaEylemi, EKeys::Gamepad_FaceButton_Right);
	Esleme->MapKey(VurusEylemi, EKeys::Gamepad_FaceButton_Left);
	Esleme->MapKey(EtkilesimEylemi, EKeys::Gamepad_FaceButton_Top);
	Esleme->MapKey(HalayEylemi, EKeys::Gamepad_DPad_Up);
	Esleme->MapKey(GorevEylemi, EKeys::Gamepad_DPad_Down);
	return Esleme;
}

void AKawaCharacter::TuslariYenile()
{
	TuslariHazirla();
	const APlayerController* Oyuncu = Cast<APlayerController>(GetController());
	UEnhancedInputLocalPlayerSubsystem* Girdi = Oyuncu
		? ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(Oyuncu->GetLocalPlayer()) : nullptr;
	if (!Girdi) return;

	// Fotoğraf modu gibi bir ekran Kawa'nın tuşlarını kapattıysa yeni eşleme de kapalı kalır;
	// o ekran kapanınca TuslariAc(true) yeni eşlemeyi ekler.
	const bool bAcikti = Tuslar && Girdi->HasMappingContext(Tuslar);
	if (bAcikti) Girdi->RemoveMappingContext(Tuslar);
	Tuslar = EslemeleriKur();
	if (bAcikti) Girdi->AddMappingContext(Tuslar, 0);
	// Koşu tuşu değişirken basılıysa koşu takılı kalmasın
	KosmayiBirak();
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
	}
}

void AKawaCharacter::Yuru(const FInputActionValue& Deger)
{
	const FVector2D Yon = Deger.Get<FVector2D>();
	if (!Controller || Mesgul()) return;

	const FRotator Bakis(0.f, Controller->GetControlRotation().Yaw, 0.f);
	const FRotationMatrix Matris(Bakis);
	AddMovementInput(Matris.GetUnitAxis(EAxis::X), Yon.Y);
	AddMovementInput(Matris.GetUnitAxis(EAxis::Y), Yon.X);
}

void AKawaCharacter::Bak(const FInputActionValue& Deger)
{
	const FVector2D Fare = Deger.Get<FVector2D>();
	const UNewrozAyarlar* Ayarlar = UNewrozAyarlar::Get();
	const float Hassasiyet = Ayarlar ? Ayarlar->FareHassasiyeti : 1.f;
	const float Y = (Ayarlar && Ayarlar->bTersY) ? Fare.Y : -Fare.Y;
	AddControllerYawInput(Fare.X * Hassasiyet);
	AddControllerPitchInput(Y * Hassasiyet);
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
	if (!Mesgul()) Jump();
}

void AKawaCharacter::Yuvarlan()
{
	if (Mesgul() || GetCharacterMovement()->IsFalling()) return;
	// Yürüdüğü yöne, duruyorsa baktığı yöne doğru öne atıl
	FVector Yon = GetVelocity().GetSafeNormal2D();
	if (Yon.IsNearlyZero()) Yon = GetActorForwardVector();
	SetActorRotation(Yon.Rotation());
	LaunchCharacter(Yon * 750.f, true, false);
	TekSeferlik(TEXT("Roll"), 1.2f);
}

void AKawaCharacter::Vur()
{
	if (Mesgul() || GetCharacterMovement()->IsFalling()) return;
	// Demircinin çekiç vuruşu: yukarıdan aşağı inen ağır darbe
	GetCharacterMovement()->StopMovementImmediately();
	TekSeferlik(TEXT("Sword_Attack"), 1.1f);
}

void AKawaCharacter::Halay()
{
	if (Mesgul() || GetCharacterMovement()->IsFalling()) return;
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
	if (Mesgul()) return;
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
