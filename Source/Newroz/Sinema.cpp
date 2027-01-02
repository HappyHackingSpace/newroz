#include "Sinema.h"

#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Dom/JsonObject.h"
#include "Engine/GameViewportClient.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "EnhancedInputSubsystems.h"
#include "FotografModu.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/HUD.h"
#include "GameFramework/PlayerController.h"
#include "InputAction.h"
#include "InputCoreTypes.h"
#include "InputMappingContext.h"
#include "KawaCharacter.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "NewrozAyarlar.h"
#include "NewrozHUD.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SDPIScaler.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

DEFINE_LOG_CATEGORY_STATIC(LogSinema, Log, All);

namespace SinemaIci
{
	constexpr float AcilmaSuresi = 0.8f;
	constexpr float KapanmaSuresi = 0.35f;
	// İlk anda basılı kalan tuş (menüdeki Oyna gibi) sinematiği geçmesin
	constexpr float TusBeklemesi = 0.7f;
	constexpr float Yerden = 400.f;

	TSharedPtr<FJsonObject> Oku(const TCHAR* Dosya)
	{
		FString Metin;
		TSharedPtr<FJsonObject> Kok;
		const FString Yol = FPaths::ProjectDir() / TEXT("Veri") / Dosya;
		if (!FFileHelper::LoadFileToString(Metin, *Yol) || !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Metin), Kok))
		{
			UE_LOG(LogSinema, Warning, TEXT("Okunamadı: %s"), *Yol);
			return nullptr;
		}
		return Kok;
	}
}

bool USinema::DoesSupportWorldType(const EWorldType::Type Type) const
{
	return Type == EWorldType::Game || Type == EWorldType::PIE;
}

void USinema::Deinitialize()
{
	PencereyiKaldir();
	Super::Deinitialize();
}

TArray<FSinemaDuragi> USinema::DuraklariOku(const TCHAR* Bolum, const FVector& KawaYeri)
{
	TArray<FSinemaDuragi> Sonuc;
	const TSharedPtr<FJsonObject> Sinema = SinemaIci::Oku(TEXT("sinema.json"));
	const TSharedPtr<FJsonObject> Hikaye = SinemaIci::Oku(TEXT("hikaye.json"));
	const TArray<TSharedPtr<FJsonValue>>* Liste = nullptr;
	const TArray<TSharedPtr<FJsonValue>>* Yerler = nullptr;
	if (!Sinema || !Hikaye || !Sinema->TryGetArrayField(Bolum, Liste) || !Hikaye->TryGetArrayField(TEXT("yerler"), Yerler))
	{
		return Sonuc;
	}

	TMap<FString, FVector> Yer;
	Yer.Add(TEXT("kawa"), KawaYeri);
	for (const TSharedPtr<FJsonValue>& Y : *Yerler)
	{
		const TSharedPtr<FJsonObject>& P = Y->AsObject()->GetObjectField(TEXT("pos"));
		Yer.Add(Y->AsObject()->GetStringField(TEXT("id")),
			FVector(P->GetNumberField(TEXT("x")), P->GetNumberField(TEXT("z")), P->GetNumberField(TEXT("y"))) * 100.0);
	}

	const auto Nokta = [&Yer](const FJsonObject& D, const TCHAR* Ad, const TCHAR* Uzak, FVector& Cikan)
	{
		const FVector* Temel = Yer.Find(D.GetStringField(Ad));
		if (!Temel) return false;
		Cikan = *Temel;
		const TArray<TSharedPtr<FJsonValue>>* U = nullptr;
		if (D.TryGetArrayField(Uzak, U) && U->Num() == 3)
		{
			// Dosyada x, y (yukarı), z; Unreal'da yukarı Z
			Cikan += FVector((*U)[0]->AsNumber(), (*U)[2]->AsNumber(), (*U)[1]->AsNumber()) * 100.0;
		}
		return true;
	};
	for (const TSharedPtr<FJsonValue>& Oge : *Liste)
	{
		const FJsonObject& D = *Oge->AsObject();
		FSinemaDuragi Yeni;
		if (!Nokta(D, TEXT("yer"), TEXT("uzak"), Yeni.Goz) || !Nokta(D, TEXT("bak"), TEXT("bakUzak"), Yeni.Bak))
		{
			UE_LOG(LogSinema, Warning, TEXT("sinema.json %s: yer hikaye.json'da yok, durak atlandı"), Bolum);
			continue;
		}
		Yeni.Sure = static_cast<float>(D.GetNumberField(TEXT("sure")));
		FString Yazi;
		if (D.TryGetStringField(TEXT("yazi"), Yazi)) Yeni.Yazi = FText::FromString(Yazi);
		D.TryGetBoolField(TEXT("kes"), Yeni.bKes);
		Sonuc.Add(MoveTemp(Yeni));
	}
	return Sonuc;
}

bool USinema::Hazir() const
{
	const APlayerController* PC = GetWorld()->GetFirstPlayerController();
	const AKawaCharacter* K = PC ? Cast<AKawaCharacter>(PC->GetPawn()) : nullptr;
	// İmleç görünüyorsa menü açıktır
	if (Oynuyor() || !K || !PC->PlayerCameraManager || PC->bShowMouseCursor || PC->IsPaused()) return false;
	const ANewrozHUD* H = Cast<ANewrozHUD>(PC->GetHUD());
	return !(H && H->GetFotografModu() && H->GetFotografModu()->Acik());
}

bool USinema::Oyna(FSinemaAyari&& Yeni)
{
	if (Yeni.Duraklar.IsEmpty() || !Hazir()) return false;

	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	ACameraActor* K = GetWorld()->SpawnActor<ACameraActor>();
	if (!K) return false;
	Kamera = K;
	K->GetCameraComponent()->bConstrainAspectRatio = false;
	K->GetCameraComponent()->SetFieldOfView(70.f);

	Ayar = MoveTemp(Yeni);
	Toplam = 0.f;
	for (const FSinemaDuragi& D : Ayar.Duraklar) Toplam += D.Sure;
	if (!Ayar.SonYuz) Ayar.SonYuzSuresi = 0.f;
	Toplam += Ayar.SonYuzSuresi;
	Oyuncu = PC;
	Kawa = Cast<AKawaCharacter>(PC->GetPawn());
	Hud = PC->GetHUD();
	Zaman = 0.f;
	Karanlik = 1.f;
	Yukseltme = 0.f;
	Durak = 0;
	bGecildi = false;
	bParmakVardi = true;
	Durum = EDurum::Oynuyor;

	if (Ayar.bSepya)
	{
		FPostProcessSettings& P = K->GetCameraComponent()->PostProcessSettings;
		P.bOverride_ColorSaturation = true;
		P.ColorSaturation = FVector4(0.12, 0.12, 0.12, 1.0);
		P.bOverride_ColorGain = true;
		P.ColorGain = FVector4(1.12, 0.92, 0.64, 1.0);
		P.bOverride_VignetteIntensity = true;
		P.VignetteIntensity = 0.9f;
	}

	Kawa->GetCharacterMovement()->StopMovementImmediately();
	Kawa->TuslariAc(false);
	if (Hud.IsValid())
	{
		bHudAcikti = Hud->bShowHUD;
		Hud->bShowHUD = false;
	}
	// Telefondaki joystickler görüntünün üstünde kalmasın
	PC->ActivateTouchInterface(nullptr);
	PC->SetViewTargetWithBlend(K, 0.f);

	// Bu tuşlar sinematik boyunca başka işe yaramasın (Esc menüyü, P fotoğraf modunu açmasın)
	if (UEnhancedInputLocalPlayerSubsystem* Girdi = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(PC->GetLocalPlayer()))
	{
		if (!Tuslar)
		{
			BosEylem = NewObject<UInputAction>(this);
			BosEylem->ValueType = EInputActionValueType::Boolean;
			Tuslar = NewObject<UInputMappingContext>(this);
			for (const FKey& Tus : { EKeys::Escape, EKeys::P, EKeys::M, EKeys::SpaceBar, EKeys::Enter, EKeys::Gamepad_Special_Left,
				EKeys::Gamepad_Special_Right, EKeys::Gamepad_FaceButton_Bottom, EKeys::Android_Back })
			{
				Tuslar->MapKey(BosEylem, Tus);
			}
		}
		Girdi->AddMappingContext(Tuslar, 100);
	}

	PencereyiKaldir();
	if (UGameViewportClient* Ekran = GetWorld()->GetGameViewport())
	{
		Pencere = PencereKur();
		Ekran->AddViewportWidgetContent(Pencere.ToSharedRef(), 8);
	}
	Yerlestir(0.f);
	UE_LOG(LogSinema, Log, TEXT("Sinematik başladı: %d durak, %.0f sn"), Ayar.Duraklar.Num(), Toplam);
	return true;
}

void USinema::Gec()
{
	if (Durum != EDurum::Oynuyor) return;
	bGecildi = true;
	Durum = EDurum::Kapaniyor;
}

void USinema::Atla()
{
	if (Durum == EDurum::Oynuyor && Ayar.SonYuz && Zaman < FilmSonu())
	{
		Zaman = FilmSonu();
		return;
	}
	Gec();
}

bool USinema::GecmeTusu()
{
	APlayerController* PC = Oyuncu.Get();
	if (!PC) return false;

	bool bParmak = false;
	float X = 0.f, Y = 0.f;
	PC->GetInputTouchState(ETouchIndex::Touch1, X, Y, bParmak);
	const bool bYeniDokundu = bParmak && !bParmakVardi;
	bParmakVardi = bParmak;
	if (Zaman < SinemaIci::TusBeklemesi) return false;
	if (bYeniDokundu) return true;
	for (const FKey& Tus : { EKeys::SpaceBar, EKeys::Enter, EKeys::Escape, EKeys::Gamepad_FaceButton_Bottom, EKeys::Android_Back })
	{
		if (PC->WasInputKeyJustPressed(Tus)) return true;
	}
	return false;
}

void USinema::Yerlestir(float DeltaTime)
{
	ACameraActor* K = Kamera.Get();
	if (!K) return;

	const TArray<FSinemaDuragi>& D = Ayar.Duraklar;
	float Kalan = Zaman;
	Durak = 0;
	while (Durak < D.Num() - 1 && Kalan >= D[Durak].Sure)
	{
		Kalan -= D[Durak].Sure;
		++Durak;
	}
	const float Oran = D[Durak].Sure > 0.f ? FMath::Clamp(Kalan / D[Durak].Sure, 0.f, 1.f) : 0.f;

	// Kesme noktalarının ötesine bakmadan dört durak arasında yumuşak eğri
	const int32 A = Durak;
	const int32 B = D[A].bKes || A + 1 >= D.Num() ? A : A + 1;
	const int32 Once = A > 0 && !D[A - 1].bKes ? A - 1 : A;
	const int32 Sonra = B != A && !D[B].bKes && B + 1 < D.Num() ? B + 1 : B;
	const auto Egri = [&](FVector FSinemaDuragi::* Alan)
	{
		const FVector& P1 = D[A].*Alan;
		const FVector& P2 = D[B].*Alan;
		return FMath::CubicInterp(P1, (P2 - D[Once].*Alan) * 0.5, P2, (D[Sonra].*Alan - P1) * 0.5, double(Oran));
	};
	FVector Goz = B == A ? D[A].Goz : Egri(&FSinemaDuragi::Goz);
	FVector Bak = B == A ? D[A].Bak : Egri(&FSinemaDuragi::Bak);
	if (Ayar.Kamera) Ayar.Kamera(Zaman, Goz, Bak);

	if (Ayar.bYerdenYuksek)
	{
		FHitResult Alt;
		float Gereken = 0.f;
		if (GetWorld()->LineTraceSingleByChannel(Alt, Goz + FVector(0, 0, 30000), Goz - FVector(0, 0, SinemaIci::Yerden), ECC_Visibility))
		{
			Gereken = FMath::Max(0.f, float(Alt.ImpactPoint.Z + SinemaIci::Yerden - Goz.Z));
		}
		Yukseltme = DeltaTime > 0.f ? FMath::FInterpTo(Yukseltme, Gereken, DeltaTime, 3.f) : Gereken;
		Goz.Z += Yukseltme;
	}
	K->SetActorLocationAndRotation(Goz, (Bak - Goz).Rotation());
}

void USinema::Birak()
{
	if (APlayerController* PC = Oyuncu.Get())
	{
		if (UEnhancedInputLocalPlayerSubsystem* Girdi = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(PC->GetLocalPlayer()))
		{
			Girdi->RemoveMappingContext(Tuslar);
		}
		if (PC->GetPawn()) PC->SetViewTargetWithBlend(PC->GetPawn(), 0.f);
		PC->CreateTouchInterface();
		PC->FlushPressedKeys();
	}
	if (Kawa.IsValid()) Kawa->TuslariAc(true);
	if (Hud.IsValid()) Hud->bShowHUD = bHudAcikti;
	if (Kamera.IsValid()) Kamera->Destroy();
	Kamera.Reset();
	UE_LOG(LogSinema, Log, TEXT("Sinematik bitti (%.0f/%.0f sn%s)"), Zaman, Toplam, bGecildi ? TEXT(", geçildi") : TEXT(""));

	Ayar.Kamera = nullptr;
	Ayar.HerKare = nullptr;
	const TFunction<void(bool)> Bitince = MoveTemp(Ayar.Bitince);
	Ayar.Bitince = nullptr;
	if (Bitince) Bitince(bGecildi);
}

void USinema::PencereyiKaldir()
{
	UGameViewportClient* Ekran = GetWorld() ? GetWorld()->GetGameViewport() : nullptr;
	if (Pencere && Ekran)
	{
		Ekran->RemoveViewportWidgetContent(Pencere.ToSharedRef());
	}
	Pencere.Reset();
}

void USinema::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	// Açılıştaki takılmalarda kamera sıçramasın
	DeltaTime = FMath::Min(DeltaTime, 0.1f);

	switch (Durum)
	{
	case EDurum::Yok:
		return;
	case EDurum::Oynuyor:
		Zaman += DeltaTime;
		Karanlik = FMath::Max(1.f - Zaman / SinemaIci::AcilmaSuresi, 1.f - (Toplam - Zaman) / SinemaIci::AcilmaSuresi);
		Karanlik = FMath::Clamp(Karanlik, 0.f, 1.f);
		Yerlestir(DeltaTime);
		if (Ayar.HerKare) Ayar.HerKare(Zaman);
		if (GecmeTusu()) Atla();
		else if (Zaman >= Toplam) Durum = EDurum::Kapaniyor;
		return;
	case EDurum::Kapaniyor:
		Karanlik += DeltaTime / SinemaIci::KapanmaSuresi;
		if (Karanlik >= 1.f)
		{
			Karanlik = 1.f;
			Durum = EDurum::Aciliyor;
			Birak();
		}
		return;
	case EDurum::Aciliyor:
		Karanlik -= DeltaTime / SinemaIci::AcilmaSuresi;
		if (Karanlik <= 0.f)
		{
			Karanlik = 0.f;
			Durum = EDurum::Yok;
			PencereyiKaldir();
			Ayar = FSinemaAyari();
		}
		return;
	}
}

float USinema::YaziSaydamligi() const
{
	if (Durum != EDurum::Oynuyor || !Ayar.Duraklar.IsValidIndex(Durak)) return 0.f;
	float Bas = 0.f;
	for (int32 i = 0; i < Durak; ++i) Bas += Ayar.Duraklar[i].Sure;
	const float Son = Bas + Ayar.Duraklar[Durak].Sure;
	return FMath::Clamp(FMath::Min(Zaman - Bas, Son - Zaman) / 0.4f, 0.f, 1.f);
}

TSharedRef<SWidget> USinema::PencereKur()
{
	const FSlateBrush* Duz = FCoreStyle::Get().GetBrush("WhiteBrush");
	const TWeakObjectPtr<USinema> Ben(this);
#if PLATFORM_ANDROID || PLATFORM_IOS
	const FText Ipucu = NSLOCTEXT("Sinema", "GecDokun", "Geçmek için dokun");
#else
	const FText Ipucu = NSLOCTEXT("Sinema", "GecTus", "Geçmek için Boşluk");
#endif
	const auto Gorunur = [Ben] { return Ben.IsValid() && (Ben->Durum == EDurum::Oynuyor || Ben->Durum == EDurum::Kapaniyor) ? EVisibility::HitTestInvisible : EVisibility::Collapsed; };

	const TSharedRef<SOverlay> Katmanlar = SNew(SOverlay).Visibility(EVisibility::HitTestInvisible);
	if (Ayar.OnYuz)
	{
		Katmanlar->AddSlot()
		[
			SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush("NoBorder")).Padding(0.f)
			.Visibility_Lambda([Ben, Gorunur] { return Ben.IsValid() && Ben->Zaman < Ben->Ayar.OnYuzSuresi ? Gorunur() : EVisibility::Collapsed; })
			.ColorAndOpacity_Lambda([Ben] { return FLinearColor(1, 1, 1, Ben.IsValid() ? FMath::Clamp(Ben->Ayar.OnYuzSuresi - Ben->Zaman, 0.f, 1.f) : 0.f); })
			[
				Ayar.OnYuz.ToSharedRef()
			]
		];
	}
	for (const EVerticalAlignment Kenar : { VAlign_Top, VAlign_Bottom })
	{
		Katmanlar->AddSlot().VAlign(Kenar)
		[
			SNew(SBox).HeightOverride(96.f).Visibility_Lambda(Gorunur)
			[
				SNew(SBorder).BorderImage(Duz).BorderBackgroundColor(FLinearColor::Black)
			]
		];
	}
	Katmanlar->AddSlot().HAlign(HAlign_Center).VAlign(VAlign_Bottom).Padding(FMargin(60, 0, 60, 120))
	[
		SNew(SBox).Visibility_Lambda(Gorunur)
		[
			SNew(STextBlock)
			.Font(FCoreStyle::GetDefaultFontStyle("Regular", FMath::RoundToInt32(26 * UNewrozAyarlar::AltyaziOlcegi())))
			.Justification(ETextJustify::Center)
			.WrapTextAt(1250.f)
			.ShadowOffset(FVector2D(2, 2))
			.ShadowColorAndOpacity_Lambda([Ben] { return FLinearColor(0, 0, 0, Ben.IsValid() ? Ben->YaziSaydamligi() * 0.85f : 0.f); })
			.ColorAndOpacity_Lambda([Ben] { return FSlateColor(FLinearColor(1, 1, 1, Ben.IsValid() ? Ben->YaziSaydamligi() : 0.f)); })
			.Text_Lambda([Ben] { return Ben.IsValid() && Ben->Ayar.Duraklar.IsValidIndex(Ben->Durak) ? Ben->Ayar.Duraklar[Ben->Durak].Yazi : FText::GetEmpty(); })
		]
	];
	if (Ayar.SonYuz)
	{
		// Film kararır, yazı biraz sonra belirir
		Katmanlar->AddSlot()
		[
			SNew(SBorder).BorderImage(Duz).Padding(0.f)
			.HAlign(HAlign_Center).VAlign(VAlign_Center)
			.Visibility_Lambda([Ben, Gorunur] { return Ben.IsValid() && Ben->Zaman >= Ben->FilmSonu() ? Gorunur() : EVisibility::Collapsed; })
			.BorderBackgroundColor_Lambda([Ben] { return FSlateColor(FLinearColor(0, 0, 0, Ben.IsValid() ? FMath::Clamp((Ben->Zaman - Ben->FilmSonu()) / 0.6f, 0.f, 1.f) : 0.f)); })
			.ColorAndOpacity_Lambda([Ben] { return FLinearColor(1, 1, 1, Ben.IsValid() ? FMath::Clamp((Ben->Zaman - Ben->FilmSonu() - 0.6f) / 0.9f, 0.f, 1.f) : 0.f); })
			[
				Ayar.SonYuz.ToSharedRef()
			]
		];
	}
	Katmanlar->AddSlot().HAlign(HAlign_Right).VAlign(VAlign_Bottom).Padding(FMargin(0, 0, 40, 32))
	[
		SNew(STextBlock)
		.Visibility_Lambda(Gorunur)
		.Font(FCoreStyle::GetDefaultFontStyle("Regular", 15))
		.ColorAndOpacity(FLinearColor(1, 1, 1, 0.55f))
		.Text(Ipucu)
	];
	Katmanlar->AddSlot()
	[
		SNew(SBorder).BorderImage(Duz)
		.BorderBackgroundColor_Lambda([Ben] { return FSlateColor(FLinearColor(0, 0, 0, Ben.IsValid() ? Ben->Karanlik : 0.f)); })
	];

	return SNew(SDPIScaler)
		.Visibility(EVisibility::HitTestInvisible)
		.DPIScale_Lambda([Ben]
		{
			FVector2D Boyut(1920, 1080);
			const UGameViewportClient* Ekran = Ben.IsValid() && Ben->GetWorld() ? Ben->GetWorld()->GetGameViewport() : nullptr;
			if (Ekran) Ekran->GetViewportSize(Boyut);
			return FMath::Max(0.3f, float(FMath::Min(Boyut.X / 1600.0, Boyut.Y / 1080.0)));
		})
		[
			Katmanlar
		];
}
