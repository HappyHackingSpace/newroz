#include "FotografModu.h"

#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/SphereComponent.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "GameFramework/PlayerController.h"
#include "HAL/FileManager.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "InputModifiers.h"
#include "KawaCharacter.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/App.h"
#include "Misc/Paths.h"
#include "UnrealClient.h"

namespace
{
	constexpr float EnDarFov = 15.f;
	constexpr float EnGenisFov = 110.f;
	constexpr float EnFazlaPozlama = 3.f;
	constexpr float EnFazlaYatma = 45.f;
	/** Kaydedilen görüntünün en geniş kenarı (ekranın iki katı, en çok 4K). */
	constexpr int32 EnGenisCekim = 3840;
	/** Fare hareketinin derece karşılığı. Kawa'nın kamerası 2,5 kullanıyor (motorun eski girdi ölçeği);
	 *  fotoğrafta ince ayar yapılabilsin diye daha yavaş. */
	constexpr float FareCarpani = 1.5f;
}

AFotografModu::AFotografModu()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bTickEvenWhenPaused = true;
	PrimaryActorTick.bStartWithTickEnabled = true;
	SetCanBeDamaged(false);

	// Kamera duvarlardan ve yerden geçmesin; karakterlere ve kalabalığa takılmasın (Spectator: yalnızca WorldStatic engeller)
	Govde = CreateDefaultSubobject<USphereComponent>(TEXT("Govde"));
	Govde->InitSphereRadius(15.f);
	Govde->SetCollisionProfileName(TEXT("Spectator"));
	Govde->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	RootComponent = Govde;

	Kamera = CreateDefaultSubobject<UCameraComponent>(TEXT("Kamera"));
	Kamera->SetupAttachment(Govde);
	Kamera->bConstrainAspectRatio = false;
	Kamera->PostProcessBlendWeight = 1.f;
}

void AFotografModu::BeginPlay()
{
	Super::BeginPlay();
	Oyuncu = Cast<APlayerController>(GetOwner());
	bTuslarHazir = TuslariKur();
}

void AFotografModu::EndPlay(const EEndPlayReason::Type Neden)
{
	if (bAcik)
	{
		Kapat();
	}
	Super::EndPlay(Neden);
}

APawn* AFotografModu::Karakter() const
{
	return Oyuncu.IsValid() ? Oyuncu->GetPawn() : nullptr;
}

bool AFotografModu::TuslariKur()
{
	APlayerController* PC = Oyuncu.Get();
	UEnhancedInputLocalPlayerSubsystem* Alt = PC && PC->GetLocalPlayer()
		? ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(PC->GetLocalPlayer()) : nullptr;
	if (!Alt) return false;

	auto Eylem = [this](const TCHAR* Ad, EInputActionValueType Tur)
	{
		UInputAction* E = NewObject<UInputAction>(this, Ad);
		E->ValueType = Tur;
		E->bTriggerWhenPaused = true; // fotoğraf modunda oyun duruyor
		return E;
	};
	AcEylemi = Eylem(TEXT("FotoAc"), EInputActionValueType::Boolean);
	KapatEylemi = Eylem(TEXT("FotoKapat"), EInputActionValueType::Boolean);
	CekEylemi = Eylem(TEXT("FotoCek"), EInputActionValueType::Boolean);
	HareketEylemi = Eylem(TEXT("FotoHareket"), EInputActionValueType::Axis2D);
	YukseklikEylemi = Eylem(TEXT("FotoYukseklik"), EInputActionValueType::Axis1D);
	BakisEylemi = Eylem(TEXT("FotoBakis"), EInputActionValueType::Axis2D);
	CubukBakisEylemi = Eylem(TEXT("FotoCubukBakis"), EInputActionValueType::Axis2D);
	HizliEylemi = Eylem(TEXT("FotoHizli"), EInputActionValueType::Boolean);
	GorusEylemi = Eylem(TEXT("FotoGorus"), EInputActionValueType::Axis1D);
	GorusKolEylemi = Eylem(TEXT("FotoGorusKol"), EInputActionValueType::Axis1D);
	PozlamaEylemi = Eylem(TEXT("FotoPozlama"), EInputActionValueType::Axis1D);
	YatirEylemi = Eylem(TEXT("FotoYatir"), EInputActionValueType::Axis1D);
	FiltreEylemi = Eylem(TEXT("FotoFiltre"), EInputActionValueType::Boolean);
	OdakEylemi = Eylem(TEXT("FotoOdak"), EInputActionValueType::Boolean);
	VinyetEylemi = Eylem(TEXT("FotoVinyet"), EInputActionValueType::Boolean);
	KawaEylemi = Eylem(TEXT("FotoKawa"), EInputActionValueType::Boolean);
	ZamanEylemi = Eylem(TEXT("FotoZaman"), EInputActionValueType::Boolean);
	PanelEylemi = Eylem(TEXT("FotoPanel"), EInputActionValueType::Boolean);
	SifirlaEylemi = Eylem(TEXT("FotoSifirla"), EInputActionValueType::Boolean);

	// Her zaman açık: P (oyun kolunda Görünüm/Geri tuşu) fotoğraf modunu açar ve kapatır
	AcmaTuslari = NewObject<UInputMappingContext>(this);
	AcmaTuslari->MapKey(AcEylemi, EKeys::P);
	AcmaTuslari->MapKey(AcEylemi, EKeys::Gamepad_Special_Left);

	// Yalnızca fotoğraf modunda (Kawa'nın tuşları bu sırada kapalı)
	UInputMappingContext* T = NewObject<UInputMappingContext>(this);
	FotoTuslari = T;
	auto Ters = [T](FEnhancedActionKeyMapping& Esleme) { Esleme.Modifiers.Add(NewObject<UInputModifierNegate>(T)); };
	auto Cevir = [T](FEnhancedActionKeyMapping& Esleme) { Esleme.Modifiers.Add(NewObject<UInputModifierSwizzleAxis>(T)); };
	auto Yon = [&](const FKey& Tus, bool bY, bool bTers)
	{
		FEnhancedActionKeyMapping& E = T->MapKey(HareketEylemi, Tus);
		if (bY) Cevir(E);
		if (bTers) Ters(E);
	};

	T->MapKey(KapatEylemi, EKeys::Escape);
	T->MapKey(KapatEylemi, EKeys::Gamepad_FaceButton_Right);
	T->MapKey(CekEylemi, EKeys::SpaceBar);
	T->MapKey(CekEylemi, EKeys::Enter);
	T->MapKey(CekEylemi, EKeys::LeftMouseButton);
	T->MapKey(CekEylemi, EKeys::Gamepad_FaceButton_Bottom);

	Yon(EKeys::W, true, false);
	Yon(EKeys::S, true, true);
	Yon(EKeys::D, false, false);
	Yon(EKeys::A, false, true);
	Yon(EKeys::Up, true, false);
	Yon(EKeys::Down, true, true);
	Yon(EKeys::Right, false, false);
	Yon(EKeys::Left, false, true);
	Cevir(T->MapKey(HareketEylemi, EKeys::Gamepad_LeftY));
	T->MapKey(HareketEylemi, EKeys::Gamepad_LeftX);

	T->MapKey(YukseklikEylemi, EKeys::E);
	Ters(T->MapKey(YukseklikEylemi, EKeys::Q));
	T->MapKey(YukseklikEylemi, EKeys::Gamepad_RightTriggerAxis);
	Ters(T->MapKey(YukseklikEylemi, EKeys::Gamepad_LeftTriggerAxis));

	T->MapKey(BakisEylemi, EKeys::Mouse2D);
	T->MapKey(CubukBakisEylemi, EKeys::Gamepad_RightX);
	Cevir(T->MapKey(CubukBakisEylemi, EKeys::Gamepad_RightY));

	T->MapKey(HizliEylemi, EKeys::LeftShift);
	T->MapKey(HizliEylemi, EKeys::Gamepad_LeftThumbstick);

	// Tekerlek ileri: yakınlaş (görüş açısı daralır), her çentik 5°. Oyun kolunda omuz tuşları basılı tutuldukça.
	Ters(T->MapKey(GorusEylemi, EKeys::MouseWheelAxis));
	T->MapKey(GorusKolEylemi, EKeys::Gamepad_LeftShoulder);
	Ters(T->MapKey(GorusKolEylemi, EKeys::Gamepad_RightShoulder));

	T->MapKey(PozlamaEylemi, EKeys::Two);
	Ters(T->MapKey(PozlamaEylemi, EKeys::One));
	T->MapKey(PozlamaEylemi, EKeys::Gamepad_DPad_Up);
	Ters(T->MapKey(PozlamaEylemi, EKeys::Gamepad_DPad_Down));

	T->MapKey(YatirEylemi, EKeys::C);
	Ters(T->MapKey(YatirEylemi, EKeys::Z));

	T->MapKey(FiltreEylemi, EKeys::F);
	T->MapKey(FiltreEylemi, EKeys::Gamepad_DPad_Right);
	T->MapKey(OdakEylemi, EKeys::O);
	T->MapKey(OdakEylemi, EKeys::Gamepad_RightThumbstick);
	T->MapKey(VinyetEylemi, EKeys::V);
	T->MapKey(VinyetEylemi, EKeys::Gamepad_DPad_Left);
	T->MapKey(KawaEylemi, EKeys::K);
	T->MapKey(KawaEylemi, EKeys::Gamepad_FaceButton_Top);
	T->MapKey(ZamanEylemi, EKeys::T);
	T->MapKey(PanelEylemi, EKeys::H);
	T->MapKey(PanelEylemi, EKeys::Gamepad_FaceButton_Left);
	T->MapKey(SifirlaEylemi, EKeys::R);

	GirdiBagla();
	Alt->AddMappingContext(AcmaTuslari, 1);
	return true;
}

void AFotografModu::GirdiBagla()
{
	EnableInput(Oyuncu.Get());
	UEnhancedInputComponent* G = Cast<UEnhancedInputComponent>(InputComponent);
	if (!G) return;

	G->BindAction(AcEylemi, ETriggerEvent::Started, this, &AFotografModu::AcKapat);
	G->BindAction(KapatEylemi, ETriggerEvent::Started, this, &AFotografModu::KapatTusu);
	G->BindAction(CekEylemi, ETriggerEvent::Started, this, &AFotografModu::Cek);
	G->BindAction(HareketEylemi, ETriggerEvent::Triggered, this, &AFotografModu::HareketGeldi);
	G->BindAction(YukseklikEylemi, ETriggerEvent::Triggered, this, &AFotografModu::YukseklikGeldi);
	G->BindAction(BakisEylemi, ETriggerEvent::Triggered, this, &AFotografModu::BakisGeldi);
	G->BindAction(CubukBakisEylemi, ETriggerEvent::Triggered, this, &AFotografModu::CubukBakisGeldi);
	G->BindAction(HizliEylemi, ETriggerEvent::Started, this, &AFotografModu::HizliBasla);
	G->BindAction(HizliEylemi, ETriggerEvent::Completed, this, &AFotografModu::HizliBitir);
	G->BindAction(GorusEylemi, ETriggerEvent::Triggered, this, &AFotografModu::GorusGeldi);
	G->BindAction(GorusKolEylemi, ETriggerEvent::Triggered, this, &AFotografModu::GorusKolGeldi);
	G->BindAction(PozlamaEylemi, ETriggerEvent::Triggered, this, &AFotografModu::PozlamaGeldi);
	G->BindAction(YatirEylemi, ETriggerEvent::Triggered, this, &AFotografModu::YatirGeldi);
	G->BindAction(FiltreEylemi, ETriggerEvent::Started, this, &AFotografModu::FiltreDegistir);
	G->BindAction(OdakEylemi, ETriggerEvent::Started, this, &AFotografModu::OdakDegistir);
	G->BindAction(VinyetEylemi, ETriggerEvent::Started, this, &AFotografModu::VinyetDegistir);
	G->BindAction(KawaEylemi, ETriggerEvent::Started, this, &AFotografModu::KawaDegistir);
	G->BindAction(ZamanEylemi, ETriggerEvent::Started, this, &AFotografModu::ZamanDegistir);
	G->BindAction(PanelEylemi, ETriggerEvent::Started, this, &AFotografModu::PanelDegistir);
	G->BindAction(SifirlaEylemi, ETriggerEvent::Started, this, &AFotografModu::Sifirla);
}

void AFotografModu::Ac()
{
	APlayerController* PC = Oyuncu.Get();
	if (bAcik || !bTuslarHazir || !PC || !PC->PlayerCameraManager) return;
	UEnhancedInputLocalPlayerSubsystem* Alt = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(PC->GetLocalPlayer());
	if (!Alt) return;

	bAcik = true;

	// Kamerayı oyuncunun kamerasının yerinden başlat; görüş açısı ve konum her açılışta sıfırlanır,
	// filtre, pozlama, odak ve vinyet bir önceki çekimden kalır.
	BaslangicYeri = PC->PlayerCameraManager->GetCameraLocation();
	BaslangicBakisi = PC->PlayerCameraManager->GetCameraRotation();
	BaslangicBakisi.Roll = 0.f;
	BaslangicFov = PC->PlayerCameraManager->GetFOVAngle();
	const APawn* K = Karakter();
	Merkez = K ? K->GetActorLocation() : BaslangicYeri;
	SetActorLocationAndRotation(BaslangicYeri, BaslangicBakisi);
	Bakis = BaslangicBakisi;
	Fov = BaslangicFov;
	Yatik = 0.f;
	Odak = 1000.f;
	bPanel = true;
	bHizli = false;
	HareketGirdisi = BakisGirdisi = FVector2D::ZeroVector;
	YukseklikGirdisi = GorusGirdisi = GorusKolGirdisi = PozlamaGirdisi = YatirGirdisi = 0.f;
	MesajSure = 0.f;
	MesajYazisi = FText::GetEmpty();
	Govde->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	GoruntuyuGuncelle();

	// Kawa'nın tuşlarını kapat, fotoğraf tuşlarını aç
	if (AKawaCharacter* Kawa = Cast<AKawaCharacter>(Karakter()))
	{
		Kawa->TuslariAc(false);
	}
	Alt->AddMappingContext(FotoTuslari, 10);

	OncekiGorus = PC->GetViewTarget();
	PC->SetViewTargetWithBlend(this, 0.f);

	bOncedenDurmus = PC->IsPaused();
	EskiZamanOlcegi = UGameplayStatics::GetGlobalTimeDilation(this);
	bKawaOncedenGizli = K && K->IsHidden();
	bKawaGizli = bKawaOncedenGizli;
	ZamaniAyarla(false);
}

void AFotografModu::Kapat()
{
	if (!bAcik) return;
	bAcik = false;
	// Çekim sürüyorsa kayıt izlenmeye devam eder (dosya yine yazılır)
	FlasDegeri = 0.f;

	APlayerController* PC = Oyuncu.Get();
	if (PC)
	{
		if (UEnhancedInputLocalPlayerSubsystem* Alt = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(PC->GetLocalPlayer()))
		{
			Alt->RemoveMappingContext(FotoTuslari);
		}
		AActor* Geri = OncekiGorus.IsValid() ? OncekiGorus.Get() : PC->GetPawn();
		PC->SetViewTargetWithBlend(Geri, 0.f);
		ZamaniAyarla(true);
		if (bOncedenDurmus && PC->PlayerCameraManager)
		{
			// Oyun başka bir yerden durdurulmuşsa kamera kendiliğinden güncellenmez
			PC->PlayerCameraManager->UpdateCamera(0.f);
		}
	}
	bZamanAkiyor = false;
	KawayiGoster(!bKawaOncedenGizli);
	if (AKawaCharacter* Kawa = Cast<AKawaCharacter>(Karakter()))
	{
		Kawa->TuslariAc(true);
	}
	Govde->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}

void AFotografModu::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (!bTuslarHazir)
	{
		// Oyuncu henüz hazır değilse (ör. yerel oyuncu sonradan bağlandı) her karede yeniden dene
		bTuslarHazir = TuslariKur();
		return;
	}

	// Oyun dururken de akan gerçek süre; takılmalarda kamera fırlamasın
	const float Dt = FMath::Min(static_cast<float>(FApp::GetDeltaTime()), 0.1f);
	MesajSure += Dt;
	FlasDegeri = FMath::Max(0.f, FlasDegeri - Dt * 4.f);
	KaydiIzle(Dt);
	if (!bAcik) return;

	// Oyuncu kontrolcüsü yok olduysa (seviye değişimi, oyuncu ayrıldı) modu kapat
	if (!Oyuncu.IsValid())
	{
		Kapat();
		return;
	}

	Hareket(Dt);
	OdagiBul(Dt);
	GoruntuyuGuncelle();

	// Oyun başka bir yerden durdurulmuşsa motor kamerayı güncellemez; fotoğraf kamerasını kendimiz ilerletiriz
	if (GetWorld()->IsPaused() && Oyuncu->PlayerCameraManager)
	{
		Oyuncu->PlayerCameraManager->UpdateCamera(Dt);
	}
}

void AFotografModu::CubukBakisGeldi(const FInputActionValue& D)
{
	// Çubuk saniyede en çok 120° (yatay) / 90° (dikey) döndürür; fareyle aynı birime çevrilir
	const float Dt = FMath::Min(static_cast<float>(FApp::GetDeltaTime()), 0.1f);
	const FVector2D Cubuk = D.Get<FVector2D>();
	BakisGirdisi += FVector2D(Cubuk.X * 120.f, Cubuk.Y * 90.f) * Dt / FareCarpani;
}

void AFotografModu::Hareket(float Dt)
{
	// Dar açıda (yakınlaştırınca) bakış da yavaşlar ki ince ayar yapılabilsin
	const float AciOrani = FMath::Clamp(Fov / 90.f, 0.2f, 1.f);
	Bakis.Yaw += BakisGirdisi.X * FareCarpani * AciOrani;
	Bakis.Pitch = FMath::Clamp(Bakis.Pitch + BakisGirdisi.Y * FareCarpani * AciOrani, -89.f, 89.f);
	BakisGirdisi = FVector2D::ZeroVector;

	Fov = FMath::Clamp(Fov + GorusGirdisi * 5.f + GorusKolGirdisi * 40.f * Dt, EnDarFov, EnGenisFov);
	GorusGirdisi = 0.f;
	GorusKolGirdisi = 0.f;

	PozlamaDegeri = FMath::Clamp(PozlamaDegeri + PozlamaGirdisi * 1.5f * Dt, -EnFazlaPozlama, EnFazlaPozlama);
	PozlamaGirdisi = 0.f;
	Yatik = FMath::Clamp(Yatik + YatirGirdisi * 30.f * Dt, -EnFazlaYatma, EnFazlaYatma);
	YatirGirdisi = 0.f;

	const FRotator Yatay(0.f, Bakis.Yaw, 0.f);
	const FVector Ileri = Bakis.Vector();
	const FVector Sag = FRotationMatrix(Yatay).GetUnitAxis(EAxis::Y);
	FVector Adim = (Ileri * HareketGirdisi.Y + Sag * HareketGirdisi.X).GetClampedToMaxSize(1.f) + FVector::UpVector * YukseklikGirdisi;
	Adim *= Hiz * (bHizli ? 3.f : 1.f) * Dt;
	HareketGirdisi = FVector2D::ZeroVector;
	YukseklikGirdisi = 0.f;

	if (!Adim.IsNearlyZero())
	{
		// Duvara çarpınca durmak yerine duvar boyunca kay
		FHitResult Carpma;
		AddActorWorldOffset(Adim, true, &Carpma);
		if (Carpma.IsValidBlockingHit())
		{
			const FVector Kalan = FVector::VectorPlaneProject(Adim * (1.f - Carpma.Time), Carpma.Normal);
			AddActorWorldOffset(Kalan, true);
		}
	}

	// Oyuncudan çok uzaklaşma (şehrin dışına ya da surların ötesine uçmasın)
	const FVector Fark = GetActorLocation() - Merkez;
	if (Fark.Size() > EnUzak)
	{
		SetActorLocation(Merkez + Fark.GetSafeNormal() * EnUzak, true);
	}

	SetActorRotation(FRotator(Bakis.Pitch, Bakis.Yaw, Yatik));
}

void AFotografModu::OdagiBul(float Dt)
{
	if (!bOdak) return;
	// Ekranın ortasındaki şeye otomatik odaklan
	const FVector Bas = Kamera->GetComponentLocation();
	const FVector Son = Bas + Kamera->GetForwardVector() * 20000.f;
	FCollisionQueryParams Ayar(SCENE_QUERY_STAT(FotoOdak), true, this);
	if (bKawaGizli)
	{
		Ayar.AddIgnoredActor(Karakter());
	}
	FHitResult Isabet;
	const float Hedef = GetWorld()->LineTraceSingleByChannel(Isabet, Bas, Son, ECC_Visibility, Ayar) ? FMath::Max(Isabet.Distance, 30.f) : 20000.f;
	Odak = FMath::FInterpTo(Odak, Hedef, Dt, 8.f);
}

void AFotografModu::GoruntuyuGuncelle()
{
	Kamera->SetFieldOfView(Fov);

	FPostProcessSettings& P = Kamera->PostProcessSettings;
	P = FPostProcessSettings();
	// Oyun dururken otomatik pozlama uyarlanmaz (zaman akmıyor), bu yüzden pozlama ayarı ton eşlemesinden
	// önceki renk kazancıyla verilir: +1 bir kat parlak, -1 yarı parlak. Filtrelerin renk kazancıyla çarpılır.
	const float Parlaklik = FMath::Pow(2.f, PozlamaDegeri);
	P.bOverride_ColorGain = true;
	P.ColorGain = FVector4(1.f, 1.f, 1.f, Parlaklik);
	// Oyun dururken kamera hareketi sahneyi bulanıklaştırıyordu; fotoğrafta hareket bulanıklığı olmasın
	P.bOverride_MotionBlurAmount = true;
	P.MotionBlurAmount = 0.f;
	P.bOverride_VignetteIntensity = true;
	P.VignetteIntensity = bVinyet ? 0.9f : 0.f;
	if (bOdak)
	{
		P.bOverride_DepthOfFieldFocalDistance = true;
		P.DepthOfFieldFocalDistance = Odak;
		P.bOverride_DepthOfFieldFstop = true;
		P.DepthOfFieldFstop = 1.4f;
	}

	auto Doygunluk = [&P](float Deger) { P.bOverride_ColorSaturation = true; P.ColorSaturation = FVector4(1.f, 1.f, 1.f, Deger); };
	auto Karsitlik = [&P](float Deger) { P.bOverride_ColorContrast = true; P.ColorContrast = FVector4(1.f, 1.f, 1.f, Deger); };
	auto Renk = [&P, Parlaklik](float R, float G, float B) { P.ColorGain = FVector4(R, G, B, Parlaklik); };
	switch (FiltreSecimi)
	{
	case EFotoFiltresi::Canli: Doygunluk(1.35f); Karsitlik(1.1f); break;
	case EFotoFiltresi::Sicak: Renk(1.12f, 1.f, 0.82f); Doygunluk(1.05f); break;
	case EFotoFiltresi::Soguk: Renk(0.86f, 0.97f, 1.14f); break;
	case EFotoFiltresi::SiyahBeyaz: Doygunluk(0.f); Karsitlik(1.15f); break;
	case EFotoFiltresi::Sepya: Doygunluk(0.f); Renk(1.15f, 0.97f, 0.74f); break;
	case EFotoFiltresi::EskiFilm:
		Doygunluk(0.55f);
		Karsitlik(0.9f);
		Renk(1.06f, 1.f, 0.88f);
		P.bOverride_FilmGrainIntensity = true;
		P.FilmGrainIntensity = 0.6f;
		P.VignetteIntensity = FMath::Max(P.VignetteIntensity, 0.6f);
		break;
	default: break;
	}
}

void AFotografModu::Cek()
{
	APlayerController* PC = Oyuncu.Get();
	// Önceki çekim hâlâ yazılıyorsa yenisi beklemez; önceki dosya yine diske yazılır, yalnız mesajı çıkmaz
	if (!bAcik || !PC || Cekiliyor()) return;

	FIntPoint Boyut(1920, 1080);
	if (const FViewport* Ekran = GEngine && GEngine->GameViewport ? GEngine->GameViewport->Viewport : nullptr)
	{
		Boyut = Ekran->GetSizeXY();
	}
	// Ekranın iki katı çözünürlük, en geniş kenar en çok 4K
	const float Carpan = FMath::Min(2.f, static_cast<float>(EnGenisCekim) / FMath::Max(Boyut.X, Boyut.Y));
	const int32 G = FMath::Max(1, FMath::RoundToInt(Boyut.X * Carpan));
	const int32 Y = FMath::Max(1, FMath::RoundToInt(Boyut.Y * Carpan));

	const FString Klasor = FPaths::ConvertRelativePathToFull(FPaths::ScreenShotDir());
	// Aynı saniyedeki çekimler öncekinin üstüne yazmasın. Önceki dosya henüz diske yazılmamış olabilir,
	// bu yüzden yalnız diskte olana bakmak yetmez: bu saniyede kaçıncı çekim olduğu da sayılır.
	const FString Zaman = FDateTime::Now().ToString(TEXT("%Y-%m-%d_%H-%M-%S"));
	AyniSaniyedeCekim = Zaman == SonCekimZamani ? AyniSaniyedeCekim + 1 : 1;
	SonCekimZamani = Zaman;
	auto Ad = [&Klasor, &Zaman](int32 Sira)
	{
		return Klasor / (Sira <= 1 ? FString::Printf(TEXT("Newroz_%s.png"), *Zaman) : FString::Printf(TEXT("Newroz_%s_%d.png"), *Zaman, Sira));
	};
	FString Dosya = Ad(AyniSaniyedeCekim);
	while (IFileManager::Get().FileExists(*Dosya))
	{
		Dosya = Ad(++AyniSaniyedeCekim);
	}
	IFileManager::Get().MakeDirectory(*Klasor, true);

	BeklenenDosya = Dosya;
	BeklemeSure = 0.f;
	// HUD (panel, yazılar) da çekime giriyor; çekim karesi çizilene kadar HUD hiçbir şey çizmez (Cekiliyor)
	CekimKaresi = 0;
	MesajVer(FText::GetEmpty());
	PC->ConsoleCommand(FString::Printf(TEXT("HighResShot %dx%d filename=\"%s\""), G, Y, *Dosya));
}

void AFotografModu::KaydiIzle(float Dt)
{
	// Çekim karesi çizildi mi? (HighResShot istenince bir sonraki karede çizilir, sonra bayrak iner)
	if (CekimKaresi >= 0 && ++CekimKaresi >= 2 && !GIsHighResScreenshot)
	{
		CekimKaresi = -1;
		FlasDegeri = 1.f;
		MesajVer(FText::FromString(TEXT("Kaydediliyor…")));
	}
	if (BeklenenDosya.IsEmpty() || Cekiliyor()) return;
	BeklemeSure += Dt;
	if (IFileManager::Get().FileExists(*BeklenenDosya) && IFileManager::Get().FileSize(*BeklenenDosya) > 0)
	{
		MesajVer(FText::Format(FText::FromString(TEXT("Kaydedildi: {0}")), FText::FromString(FPaths::ConvertRelativePathToFull(BeklenenDosya))));
		UE_LOG(LogTemp, Log, TEXT("Fotoğraf kaydedildi: %s"), *BeklenenDosya);
		BeklenenDosya.Reset();
	}
	else if (BeklemeSure > 10.f)
	{
		MesajVer(FText::FromString(TEXT("Fotoğraf kaydedilemedi.")));
		UE_LOG(LogTemp, Warning, TEXT("Fotoğraf kaydedilemedi: %s"), *BeklenenDosya);
		BeklenenDosya.Reset();
	}
}

void AFotografModu::MesajVer(const FText& Metin)
{
	MesajYazisi = Metin;
	MesajSure = 0.f;
}

void AFotografModu::KawayiGoster(bool bGoster)
{
	if (APawn* K = Karakter())
	{
		K->SetActorHiddenInGame(!bGoster);
	}
	bKawaGizli = !bGoster;
}

void AFotografModu::ZamaniAyarla(bool bAkiyor)
{
	bZamanAkiyor = bAkiyor;
	// En küçük izin verilen ölçek (0,0001): sahne donar ama görüntüleme normal çalışır.
	// 0 verilirse motor yine 0,0001'e çekip her açılışta uyarı yazıyor.
	UGameplayStatics::SetGlobalTimeDilation(this, bAkiyor ? EskiZamanOlcegi : 0.0001f);
}

FText AFotografModu::FiltreAdi(EFotoFiltresi Filtre)
{
	switch (Filtre)
	{
	case EFotoFiltresi::Canli: return FText::FromString(TEXT("Canlı"));
	case EFotoFiltresi::Sicak: return FText::FromString(TEXT("Sıcak"));
	case EFotoFiltresi::Soguk: return FText::FromString(TEXT("Soğuk"));
	case EFotoFiltresi::SiyahBeyaz: return FText::FromString(TEXT("Siyah-beyaz"));
	case EFotoFiltresi::Sepya: return FText::FromString(TEXT("Sepya"));
	case EFotoFiltresi::EskiFilm: return FText::FromString(TEXT("Eski film"));
	default: return FText::FromString(TEXT("Yok"));
	}
}

void AFotografModu::FiltreDegistir()
{
	FiltreSecimi = static_cast<EFotoFiltresi>((static_cast<int32>(FiltreSecimi) + 1) % static_cast<int32>(EFotoFiltresi::Sayi));
}

void AFotografModu::OdakDegistir()
{
	bOdak = !bOdak;
}

void AFotografModu::VinyetDegistir()
{
	bVinyet = !bVinyet;
}

void AFotografModu::KawaDegistir()
{
	KawayiGoster(bKawaGizli);
}

void AFotografModu::ZamanDegistir()
{
	if (bOncedenDurmus)
	{
		MesajVer(FText::FromString(TEXT("Oyun başka bir yerden durdurulmuş; zaman akıtılamıyor.")));
		return;
	}
	ZamaniAyarla(!bZamanAkiyor);
}

void AFotografModu::PanelDegistir()
{
	bPanel = !bPanel;
}

void AFotografModu::Sifirla()
{
	SetActorLocation(BaslangicYeri);
	Bakis = BaslangicBakisi;
	Fov = BaslangicFov;
	Yatik = 0.f;
	PozlamaDegeri = 0.f;
	FiltreSecimi = EFotoFiltresi::Yok;
	bOdak = false;
	bVinyet = false;
	MesajVer(FText::FromString(TEXT("Kamera ve ayarlar sıfırlandı.")));
}
