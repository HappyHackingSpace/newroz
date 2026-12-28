#include "KawaCharacter.h"
#include "Combat.h"

#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Engine/LocalPlayer.h"
#include "Engine/OverlapResult.h"
#include "EngineUtils.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "Etkilesimli.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/SpringArmComponent.h"
#include "GorevYoneticisi.h"
#include "Halay.h"
#include "HalkKarakteri.h"
#include "HizliSeyahat.h"
#include "NewrozAtesi.h"
#include "NewrozHUD.h"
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
	SavunmaEylemi = Eylem(TEXT("Savunma"), EInputActionValueType::Boolean);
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

	Tuslar = EslemeleriKur();
	HaritaBaglami = HaritaEslemeleriKur();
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
	Esleme->MapKey(SavunmaEylemi, Tus(ETusEylemi::Savun));
	Esleme->MapKey(HalayEylemi, Tus(ETusEylemi::Halay));
	Esleme->MapKey(EtkilesimEylemi, Tus(ETusEylemi::Etkilesim));
	// Görev listesi sabit tuşta (J); ayarlardan atanamaz
	Esleme->MapKey(GorevEylemi, EKeys::J);
	// Harita da sabit tuşta (M). Kolda Select/View fotoğraf modunun (#56), yön tuşu yukarı halayın; harita yön tuşu sağda
	Esleme->MapKey(HaritaEylemi, EKeys::M);
	Esleme->MapKey(HaritaEylemi, EKeys::Gamepad_DPad_Right);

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
	Esleme->MapKey(SavunmaEylemi, EKeys::Gamepad_LeftTrigger);
	Esleme->MapKey(EtkilesimEylemi, EKeys::Gamepad_FaceButton_Top);
	Esleme->MapKey(HalayEylemi, EKeys::Gamepad_DPad_Up);
	Esleme->MapKey(GorevEylemi, EKeys::Gamepad_DPad_Down);
	return Esleme;
}

UInputMappingContext* AKawaCharacter::HaritaEslemeleriKur()
{
	UInputMappingContext* Esleme = NewObject<UInputMappingContext>(this);
	TSet<FKey> Dolu;
	auto Bagla = [Esleme, &Dolu](UInputAction* Eylem, std::initializer_list<FKey> Anahtarlar)
	{
		for (const FKey& Anahtar : Anahtarlar)
		{
			bool bVar = false;
			Dolu.Add(Anahtar, &bVar);
			if (!bVar) Esleme->MapKey(Eylem, Anahtar);
		}
	};
	Bagla(HaritaYukariEylemi, { EKeys::W, EKeys::Up, EKeys::Gamepad_DPad_Up });
	Bagla(HaritaAsagiEylemi, { EKeys::S, EKeys::Down, EKeys::Gamepad_DPad_Down });
	Bagla(HaritaGitEylemi, { EKeys::E, EKeys::Enter, EKeys::SpaceBar, EKeys::Gamepad_FaceButton_Bottom });
	Bagla(HaritaKapatEylemi, { EKeys::M, EKeys::Escape, EKeys::Gamepad_FaceButton_Right, EKeys::Gamepad_DPad_Right,
		EKeys::Gamepad_Special_Right, EKeys::Android_Back });
	Bagla(HaritaTiklaEylemi, { EKeys::LeftMouseButton });
	// Kawa'nın öbür tuşları burada boş bir eyleme bağlı ki harita açıkken Kawa yürümesin, kamera dönmesin, çekiç vurmasın
	Bagla(HaritaBosEylemi, { EKeys::A, EKeys::D, EKeys::Left, EKeys::Right, EKeys::LeftShift, EKeys::Q, EKeys::H, EKeys::J, EKeys::P,
		EKeys::Gamepad_Special_Left, EKeys::Mouse2D, EKeys::Gamepad_LeftX, EKeys::Gamepad_LeftY, EKeys::Gamepad_RightX, EKeys::Gamepad_RightY,
		EKeys::Gamepad_LeftThumbstick, EKeys::Gamepad_FaceButton_Left, EKeys::Gamepad_FaceButton_Top, EKeys::RightMouseButton, EKeys::Gamepad_LeftTrigger });
	// Ayarlardan değiştirilmiş tuşlar da
	const UNewrozAyarlar* Ayarlar = UNewrozAyarlar::Get();
	for (int32 i = 0; Ayarlar && i < TusEylemiSayisi; ++i) Bagla(HaritaBosEylemi, { Ayarlar->Tus(static_cast<ETusEylemi>(i)) });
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
	HaritaBaglami = HaritaEslemeleriKur();
	if (bAcikti) Girdi->AddMappingContext(Tuslar, 0);
	// Koşu ya da savunma tuşu değişirken basılıysa takılı kalmasın
	KosmayiBirak();
	Savun(false);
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
		// A short press is a light strike, a held one a heavy strike: UCombat tells them apart
		Girdi->BindAction(VurusEylemi, ETriggerEvent::Started, this, &AKawaCharacter::VurusBasti);
		Girdi->BindAction(VurusEylemi, ETriggerEvent::Completed, this, &AKawaCharacter::VurusBirakti);
		Girdi->BindAction(SavunmaEylemi, ETriggerEvent::Started, this, &AKawaCharacter::SavunmaBasti);
		Girdi->BindAction(SavunmaEylemi, ETriggerEvent::Completed, this, &AKawaCharacter::SavunmaBirakti);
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
	if (bAcik)
	{
		Girdi->AddMappingContext(HaritaBaglami, 10);
		// Harita tuşları vuruş, savunma ve koşu tuşlarını devralır; basılı kalanın bırakıldığı görülmeyebilir
		if (UCombat* Dovus = GetWorld()->GetSubsystem<UCombat>()) Dovus->Cancel();
		Savun(false);
		KosmayiBirak();
	}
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
	if (HalayaGidis > 0.f)
	{
		// Oyuncu başka yere yürüyor, vazgeçti
		HalayaYolla(0.f);
		HalayiBirak();
	}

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
	const UNewrozAyarlar* Ayarlar = UNewrozAyarlar::Get();
	const float Hassasiyet = Ayarlar ? Ayarlar->FareHassasiyeti : 1.f;
	const float Y = (Ayarlar && Ayarlar->bTersY) ? Fare.Y : -Fare.Y;
	AddControllerYawInput(Fare.X * Hassasiyet);
	AddControllerPitchInput(Y * Hassasiyet);
}

void AKawaCharacter::KosmayaBasla()
{
	bKosuyor = true;
	HiziAyarla();
}

void AKawaCharacter::Savun(bool bKaldir)
{
	bSavunuyor = bKaldir;
	HiziAyarla();
}

void AKawaCharacter::HiziAyarla()
{
	// The guard and the run key are held and let go in any order: his pace follows what is held now
	GetCharacterMovement()->MaxWalkSpeed = bSavunuyor ? YurumeHizi * 0.45f : bKosuyor ? KosmaHizi : YurumeHizi;
}

void AKawaCharacter::VurusBasti()
{
	if (UCombat* Fight = GetWorld()->GetSubsystem<UCombat>()) Fight->Press();
	else Vur();
}

void AKawaCharacter::VurusBirakti()
{
	if (UCombat* Fight = GetWorld()->GetSubsystem<UCombat>()) Fight->Release();
}

void AKawaCharacter::KosmayiBirak()
{
	bKosuyor = false;
	HiziAyarla();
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
	if (UCombat* Fight = GetWorld()->GetSubsystem<UCombat>()) Fight->Rolled();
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
	const bool bBasla = !HalayCekiyor() && HalayaGidis <= 0.f;
	GetCharacterMovement()->StopMovementImmediately();
	HalayaYolla(0.f);

	// Yanan ateşin halkasına girer; yakında ateş yoksa halkayı kendi önünde kurar
	AActor* Merkez = this;
	for (TActorIterator<ANewrozAtesi> It(GetWorld()); It && bBasla; ++It)
	{
		if (It->bYanik && It->CagirmaYaricapi > 0.f && FVector::Dist(It->GetActorLocation(), GetActorLocation()) < 1200.0) Merkez = *It;
	}

	// Yakındaki halk da halaya katılır (ya da bırakır)
	TArray<FOverlapResult> Yakindakiler;
	GetWorld()->OverlapMultiByObjectType(Yakindakiler, GetActorLocation(), FQuat::Identity,
		FCollisionObjectQueryParams(ECC_Pawn), FCollisionShape::MakeSphere(1200.f));
	int32 Katilan = 0;
	for (const FOverlapResult& Sonuc : Yakindakiler) Katilan += Sonuc.GetActor() && Sonuc.GetActor()->IsA<AHalkKarakteri>();
	UHalayHalkasi* Halka = GetWorld()->GetSubsystem<UHalayHalkasi>();
	if (bBasla && Halka)
	{
		const FVector Zemin = GetActorLocation() - FVector(0, 0, GetDefaultHalfHeight());
		if (Merkez == this)
		{
			const double Yaricap = FMath::Clamp((Katilan + 1) * HalayAdimi::Aralik / (UE_DOUBLE_TWO_PI * 0.85), 200.0, 500.0);
			Halka->Kur(*this, Zemin + GetActorForwardVector() * Yaricap, Katilan + 1, Yaricap, GetActorRotation().Yaw + 180.0);
		}
		else CastChecked<ANewrozAtesi>(Merkez)->HalkayiKur(Katilan + 1, *this);
		if (Halka->Gir(*this, *Merkez, true)) HalayaYolla(10.f);
		else HalayaDur();
	}
	else HalayiBirak();
	for (const FOverlapResult& Sonuc : Yakindakiler)
	{
		AHalkKarakteri* Kisi = Cast<AHalkKarakteri>(Sonuc.GetActor());
		// Ateşin halkası Kawa bırakınca dağılmaz, onu ateş toplar
		if (Kisi && (bBasla || !Halka || !Halka->Merkezi(*Kisi))) Kisi->HalayaKatil(bBasla, Merkez);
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
	HalayaYuru(DeltaSeconds);
	OdagiBul();
}

void AKawaCharacter::HalayaYolla(float Sure)
{
	HalayaGidis = Sure;
	// Halkaya giderken kalabalığa takılmasın
	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Pawn, Sure > 0.f ? ECR_Ignore : ECR_Block);
}

void AKawaCharacter::HalayaYuru(float DeltaSeconds)
{
	if (HalayaGidis <= 0.f) return;
	HalayaGidis -= DeltaSeconds;
	UHalayHalkasi* Halka = GetWorld()->GetSubsystem<UHalayHalkasi>();
	const TOptional<FVector> Yer = Halka ? Halka->Yer(*this) : TOptional<FVector>();
	const FVector Fark = Yer ? *Yer - GetActorLocation() : FVector::ZeroVector;
	if (Yer && Fark.Size2D() > 40.0 && Fark.Size2D() < 2500.0 && HalayaGidis > 0.f)
	{
		AddMovementInput((Halka->Yol(*this) - GetActorLocation()).GetSafeNormal2D());
		return;
	}
	if (Fark.Size2D() > 2500.0)
	{
		// Yolda başka yere ışınlandı
		HalayaYolla(0.f);
		HalayiBirak();
		return;
	}
	// Vardı; yolu kapalıysa olduğu yerde oynar
	if (Halka && Fark.Size2D() > 150.0) Halka->Cik(*this);
	HalayaYolla(0.f);
	GetCharacterMovement()->StopMovementImmediately();
	HalayaDur();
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
		Savun(false);
		if (UCombat* Fight = GetWorld()->GetSubsystem<UCombat>()) Fight->Cancel();
		KosmayiBirak();
	}
}
