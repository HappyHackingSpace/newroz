#include "AcilisJenerik.h"

#include "Dom/JsonObject.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/PlayerController.h"
#include "GorevYoneticisi.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Rendering/DrawElements.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Sinema.h"
#include "Styling/CoreStyle.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SLeafWidget.h"
#include "Widgets/Text/STextBlock.h"

const FName UAcilisJenerik::SonSavasEtiketi(TEXT("SonSavas"));

namespace AcilisIci
{
	TAutoConsoleVariable<int32> CVarAcilis(
		TEXT("newroz.Acilis"), 1,
		TEXT("1: yeni oyun açılış uçuşuyla başlar. 0: atlanır (geliştirirken)."));

	const TCHAR* const KayitAdi = TEXT("Acilis");
	constexpr float HaritaSuresi = 7.f;
	// Son görevin bitiş mesajı okunsun, jenerik sonra başlasın
	constexpr float JenerikBeklemesi = 8.f;
	constexpr float KaymaHizi = 95.f;
	constexpr float SonBekleme = 4.f;
	const FLinearColor Altin(1.f, 0.74f, 0.28f);

	/** Akarsuların boylam ve enlemleri (yaklaşık), kaynaktan denize. */
	const FVector2D Dicle[] = {
		{39.4, 38.5}, {39.9, 38.3}, {40.24, 37.91}, {40.66, 37.85}, {41.41, 37.71}, {42.19, 37.33}, {42.8, 36.7}, {43.13, 36.34},
		{43.3, 35.5}, {43.68, 34.6}, {44.1, 34.0}, {44.37, 33.31}, {44.8, 32.7}, {45.82, 32.5}, {46.7, 32.0}, {47.15, 31.84}, {47.43, 31.0}, {48.5, 30.0} };
	const FVector2D Firat[] = {
		{39.5, 39.75}, {38.75, 38.8}, {38.5, 38.2}, {38.48, 37.55}, {37.98, 37.03}, {38.1, 36.3}, {39.0, 35.95}, {40.14, 35.33},
		{40.92, 34.45}, {42.38, 34.14}, {42.83, 33.64}, {43.78, 33.35}, {44.42, 32.47}, {45.28, 31.32}, {46.25, 31.04}, {47.43, 31.0} };
	const FVector2D Amed(40.24, 37.91);

	struct FSatir
	{
		FString Yazi;
		int32 Boy = 24;
		bool bKalin = false;
		FLinearColor Renk = FLinearColor::White;
		float Ust = 0.f;
	};
}

/** Açılıştaki harita: iki nehir çizilir, Amed yanar, sonra oraya yaklaşılır. */
class SMezopotamya : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(SMezopotamya) {}
		SLATE_ATTRIBUTE(float, Zaman)
	SLATE_END_ARGS()

	void Construct(const FArguments& Arg) { Zaman = Arg._Zaman; }
	virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D(100, 100); }

	virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& Yer, const FSlateRect& Kirpma, FSlateWindowElementList& Cizim, int32 Kat, const FWidgetStyle& Stil, bool bAcik) const override
	{
		const float T = Zaman.Get();
		const FVector2D Boyut = Yer.GetLocalSize();
		const FLinearColor Ton = Stil.GetColorAndOpacityTint();
		const auto Kutu = [&](const FVector2D& Sol, const FVector2D& Olcu, const FLinearColor& Renk)
		{
			FSlateDrawElement::MakeBox(Cizim, Kat, Yer.ToPaintGeometry(FVector2f(Olcu), FSlateLayoutTransform(FVector2f(Sol))),
				FCoreStyle::Get().GetBrush("WhiteBrush"), ESlateDrawEffect::None, Renk * Ton);
		};
		Kutu(FVector2D::ZeroVector, Boyut, FLinearColor(0.045f, 0.026f, 0.012f));

		// Yakınlaşırken Amed ekranın ortasına gelir
		const float Yakin = FMath::InterpEaseIn(1.f, 5.f, FMath::Clamp((T - 4.6f) / 2.4f, 0.f, 1.f), 2.f);
		const float Kayma = FMath::Clamp((T - 4.2f) / 2.f, 0.f, 1.f);
		const FVector2D Merkez = FMath::Lerp(FVector2D(43.2, 34.6), AcilisIci::Amed, FMath::SmoothStep(0.0, 1.0, double(Kayma)));
		const double Olcek = Boyut.Y / 11.5 * Yakin;
		const auto Nokta = [&](const FVector2D& P)
		{
			return FVector2D(Boyut.X * 0.5 + (P.X - Merkez.X) * 0.82 * Olcek, Boyut.Y * 0.5 - (P.Y - Merkez.Y) * Olcek);
		};
		const auto Nehir = [&](TConstArrayView<FVector2D> Su)
		{
			// Noktaların arasını yumuşak eğriyle doldur
			const float Uc = FMath::Clamp((T - 0.6f) / 3.f, 0.f, 1.f) * (Su.Num() - 1);
			const int32 Adim = FMath::CeilToInt32(Uc * 6.f);
			TArray<FVector2f> Cizgi;
			for (int32 i = 0; i <= Adim; ++i)
			{
				const double U = FMath::Min(i / 6.0, double(Uc));
				const int32 A = FMath::Min(FMath::FloorToInt32(U), Su.Num() - 2);
				const FVector2D& P1 = Su[A];
				const FVector2D& P2 = Su[A + 1];
				const FVector2D T1 = (P2 - Su[FMath::Max(A - 1, 0)]) * 0.5;
				const FVector2D T2 = (Su[FMath::Min(A + 2, Su.Num() - 1)] - P1) * 0.5;
				Cizgi.Add(FVector2f(Nokta(FMath::CubicInterp(P1, T1, P2, T2, U - A))));
			}
			if (Cizgi.Num() < 2) return;
			FSlateDrawElement::MakeLines(Cizim, Kat + 1, Yer.ToPaintGeometry(), Cizgi, ESlateDrawEffect::None, FLinearColor(0.16f, 0.42f, 0.55f) * Ton, true, 5.f);
		};
		Nehir(AcilisIci::Dicle);
		Nehir(AcilisIci::Firat);

		const TSharedRef<FSlateFontMeasure> Olcum = FSlateApplication::Get().GetRenderer()->GetFontMeasureService();
		const auto Yaz = [&](const FText& Metin, const FVector2D& P, int32 Boy, FLinearColor Renk, float Bas)
		{
			Renk.A *= FMath::Clamp((T - Bas) / 0.8f, 0.f, 1.f);
			const FSlateFontInfo Font = FCoreStyle::GetDefaultFontStyle("Bold", Boy);
			const FVector2D En(Olcum->Measure(Metin, Font));
			FSlateDrawElement::MakeText(Cizim, Kat + 2, Yer.ToPaintGeometry(FVector2f(En), FSlateLayoutTransform(FVector2f(P - En * 0.5))), Metin, Font, ESlateDrawEffect::None, Renk * Ton);
		};
		const float Sonuk = 1.f - FMath::Clamp((T - 4.6f) / 0.8f, 0.f, 1.f);
		const FLinearColor Su(0.42f, 0.68f, 0.8f, Sonuk);
		Yaz(NSLOCTEXT("Acilis", "Dicle", "Dicle"), Nokta(FVector2D(44.35, 35.3)), 24, Su, 2.4f);
		Yaz(NSLOCTEXT("Acilis", "Firat", "Fırat"), Nokta(FVector2D(40.5, 34.4)), 24, Su, 2.4f);
		Yaz(NSLOCTEXT("Acilis", "Mezopotamya", "M E Z O P O T A M Y A"), Nokta(FVector2D(43.2, 30.6)), 40, FLinearColor(0.85f, 0.7f, 0.48f, Sonuk), 1.f);

		const float Yanma = FMath::Clamp((T - 3.2f) / 0.6f, 0.f, 1.f);
		if (Yanma > 0.f)
		{
			const FVector2D P = Nokta(AcilisIci::Amed);
			const double B = (9.0 + 2.5 * FMath::Sin(T * 5.0)) * Yanma;
			Kutu(P - FVector2D(B), FVector2D(B * 2), AcilisIci::Altin);
			Yaz(INVTEXT("Amed"), P - FVector2D(0, 40), 30, AcilisIci::Altin, 3.4f);
		}
		return Kat + 3;
	}

private:
	TAttribute<float> Zaman;
};

/** Yukarı kayan jenerik satırları; son satır ortada durur. */
class SJenerik : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(SJenerik) {}
		SLATE_ATTRIBUTE(float, Zaman)
		SLATE_ARGUMENT(TArray<AcilisIci::FSatir>, Satirlar)
	SLATE_END_ARGS()

	void Construct(const FArguments& Arg)
	{
		Zaman = Arg._Zaman;
		Satirlar = Arg._Satirlar;
	}
	virtual FVector2D ComputeDesiredSize(float) const override { return FVector2D(100, 100); }

	virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& Yer, const FSlateRect& Kirpma, FSlateWindowElementList& Cizim, int32 Kat, const FWidgetStyle& Stil, bool bAcik) const override
	{
		const FVector2D Boyut = Yer.GetLocalSize();
		const FLinearColor Ton = Stil.GetColorAndOpacityTint();
		FSlateDrawElement::MakeBox(Cizim, Kat, Yer.ToPaintGeometry(), FCoreStyle::Get().GetBrush("WhiteBrush"), ESlateDrawEffect::None, FLinearColor(0, 0, 0, 0.62f) * Ton);
		if (Satirlar.IsEmpty()) return Kat;

		const TSharedRef<FSlateFontMeasure> Olcum = FSlateApplication::Get().GetRenderer()->GetFontMeasureService();
		// Son satır ekranın ortasına gelince durur
		const double EnCok = Satirlar.Last().Ust + Boyut.Y * 0.5;
		const double Kayma = FMath::Min(double(Zaman.Get()) * AcilisIci::KaymaHizi, EnCok);
		for (const AcilisIci::FSatir& S : Satirlar)
		{
			const double Y = Boyut.Y + S.Ust - Kayma;
			if (S.Yazi.IsEmpty() || Y < -80.0 || Y > Boyut.Y) continue;
			const FSlateFontInfo Font = FCoreStyle::GetDefaultFontStyle(S.bKalin ? "Bold" : "Regular", S.Boy);
			const FVector2D En(Olcum->Measure(S.Yazi, Font));
			FSlateDrawElement::MakeText(Cizim, Kat + 1, Yer.ToPaintGeometry(FVector2f(En), FSlateLayoutTransform(FVector2f((Boyut.X - En.X) * 0.5, Y))), S.Yazi, Font, ESlateDrawEffect::None, S.Renk * Ton);
		}
		return Kat + 1;
	}

private:
	TAttribute<float> Zaman;
	TArray<AcilisIci::FSatir> Satirlar;
};

namespace AcilisIci
{
	TSharedPtr<FJsonObject> Oku(const TCHAR* Dosya)
	{
		FString Metin;
		TSharedPtr<FJsonObject> Kok;
		if (FFileHelper::LoadFileToString(Metin, *(FPaths::ProjectDir() / TEXT("Veri") / Dosya)))
		{
			FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Metin), Kok);
		}
		return Kok;
	}

	/** Açılıştan sonraki söz (sinema.json "acilisSozu"): Kurmancîsi büyük, anlamı altında. Yazılmamışsa boş döner. */
	TSharedPtr<SWidget> SozKur(float& Sure)
	{
		const TSharedPtr<FJsonObject> Sinema = Oku(TEXT("sinema.json"));
		const TSharedPtr<FJsonObject>* Soz = nullptr;
		FString Yazi, Anlam;
		double Saniye = 0.0;
		if (!Sinema || !Sinema->TryGetObjectField(TEXT("acilisSozu"), Soz) || !(*Soz)->TryGetStringField(TEXT("yazi"), Yazi) || Yazi.IsEmpty()
			|| !(*Soz)->TryGetNumberField(TEXT("sure"), Saniye) || Saniye <= 0.0) return nullptr;
		(*Soz)->TryGetStringField(TEXT("anlam"), Anlam);
		Sure = float(Saniye);

		const auto Satir = [](const FString& Metin, const char* Tur, int32 Boy, const FLinearColor& Renk)
		{
			return SNew(STextBlock).Text(FText::FromString(Metin)).Font(FCoreStyle::GetDefaultFontStyle(Tur, Boy))
				.ColorAndOpacity(Renk).Justification(ETextJustify::Center).WrapTextAt(1200.f);
		};
		return SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[Satir(Yazi, "Bold", 38, Altin)]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(FMargin(0, 26, 0, 0))[Satir(Anlam, "Regular", 24, FLinearColor(0.8f, 0.8f, 0.8f))];
	}

	/** Jenerik satırları: bölümler sinema.json'dan, "isimler" bölümü katkida_bulunanlar.json'dan dolar. */
	TArray<FSatir> Satirlar()
	{
		TArray<FSatir> Sonuc;
		float Ust = 0.f;
		const auto Ekle = [&](const FString& Yazi, int32 Boy, bool bKalin, const FLinearColor& Renk, float Alt)
		{
			Sonuc.Add({ Yazi, Boy, bKalin, Renk, Ust });
			Ust += Boy * 1.8f + Alt;
		};
		const TSharedPtr<FJsonObject> Sinema = Oku(TEXT("sinema.json"));
		const TSharedPtr<FJsonObject> Kisiler = Oku(TEXT("katkida_bulunanlar.json"));
		const TArray<TSharedPtr<FJsonValue>>* Bolumler = nullptr;
		if (!Sinema || !Sinema->TryGetArrayField(TEXT("jenerik"), Bolumler)) return Sonuc;

		Ekle(TEXT("NEWROZ"), 64, true, Altin, 70.f);
		for (const TSharedPtr<FJsonValue>& Oge : *Bolumler)
		{
			const TSharedPtr<FJsonObject>& B = Oge->AsObject();
			TArray<FString> Yazilar;
			B->TryGetStringArrayField(TEXT("satirlar"), Yazilar);
			bool bIsimler = false;
			if (B->TryGetBoolField(TEXT("isimler"), bIsimler) && bIsimler && Kisiler)
			{
				Kisiler->TryGetStringArrayField(TEXT("isimler"), Yazilar);
			}
			if (Yazilar.IsEmpty()) continue;
			Ekle(B->GetStringField(TEXT("baslik")), 22, true, Altin, 14.f);
			for (const FString& Y : Yazilar) Ekle(Y, bIsimler ? 32 : 24, false, FLinearColor::White, 6.f);
			Ust += 60.f;
		}
		Ust += 260.f;
		Ekle(TEXT("Newroz pîroz be!"), 52, true, Altin, 0.f);
		return Sonuc;
	}
}

bool UAcilisJenerik::DoesSupportWorldType(const EWorldType::Type Type) const
{
	return Type == EWorldType::Game || Type == EWorldType::PIE;
}

bool UAcilisJenerik::AcilisiOynat()
{
	USinema* Sinema = GetWorld()->GetSubsystem<USinema>();
	const APlayerController* PC = GetWorld()->GetFirstPlayerController();
	if (!Sinema || !Sinema->Hazir()) return false;

	FSinemaAyari Ayar;
	Ayar.Duraklar = USinema::DuraklariOku(TEXT("acilis"), PC->GetPawn()->GetActorLocation());
	Ayar.bYerdenYuksek = true;
	Ayar.OnYuzSuresi = AcilisIci::HaritaSuresi;
	Ayar.SonYuz = AcilisIci::SozKur(Ayar.SonYuzSuresi);
	Ayar.OnYuz = SNew(SMezopotamya).Zaman_Lambda([S = TWeakObjectPtr<USinema>(Sinema)] { return S.IsValid() ? S->Gecen() : 0.f; });
	return Sinema->Oyna(MoveTemp(Ayar));
}

bool UAcilisJenerik::JenerigiOynat()
{
	USinema* Sinema = GetWorld()->GetSubsystem<USinema>();
	const APlayerController* PC = GetWorld()->GetFirstPlayerController();
	if (!Sinema || !Sinema->Hazir()) return false;

	const TArray<AcilisIci::FSatir> Satirlar = AcilisIci::Satirlar();
	if (Satirlar.IsEmpty()) return false;
	FSinemaAyari Ayar;
	Ayar.Duraklar = USinema::DuraklariOku(TEXT("jenerikKamera"), PC->GetPawn()->GetActorLocation());
	Ayar.bYerdenYuksek = true;

	// Kamera yolu, isim sayısı kaç olursa olsun jenerikle aynı anda biter
	float Yol = 0.f;
	for (const FSinemaDuragi& D : Ayar.Duraklar) Yol += D.Sure;
	const float Sure = (Satirlar.Last().Ust + 540.f) / AcilisIci::KaymaHizi + AcilisIci::SonBekleme;
	for (FSinemaDuragi& D : Ayar.Duraklar) D.Sure *= Sure / FMath::Max(Yol, 0.1f);
	Ayar.OnYuzSuresi = Sure + 5.f;
	Ayar.OnYuz = SNew(SJenerik).Satirlar(Satirlar).Zaman_Lambda([S = TWeakObjectPtr<USinema>(Sinema)] { return S.IsValid() ? S->Gecen() : 0.f; });
	return Sinema->Oyna(MoveTemp(Ayar));
}

void UAcilisJenerik::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	const UGameInstance* Oyun = GetWorld()->GetGameInstance();
	const UGorevYoneticisi* Gorevler = Oyun ? Oyun->GetSubsystem<UGorevYoneticisi>() : nullptr;
	const USinema* Sinema = GetWorld()->GetSubsystem<USinema>();
	if (!Gorevler || !Sinema || Gorevler->Sayi() == 0) return;

	// Harita ve oyuncu yerine otursun
	Gecen += DeltaTime;
	if (Gecen < 0.5f) return;
	if (!bAcilisBakildi && Sinema->Hazir())
	{
		bAcilisBakildi = true;
		if (Gorevler->Sira() == 0 && AcilisIci::CVarAcilis.GetValueOnGameThread() != 0
			&& !UGameplayStatics::DoesSaveGameExist(AcilisIci::KayitAdi, 0) && AcilisiOynat())
		{
			UGameplayStatics::SaveGameToSlot(UGameplayStatics::CreateSaveGameObject(UAcilisKaydi::StaticClass()), AcilisIci::KayitAdi, 0);
		}
	}
	// Hikâye ilerledi: baştan başlanırsa açılış yine görünsün
	if (Gorevler->Sira() == 0) bIzlendiSilindi = false;
	else if (!bIzlendiSilindi)
	{
		bIzlendiSilindi = true;
		UGameplayStatics::DeleteGameInSlot(AcilisIci::KayitAdi, 0);
	}

	// Bitmiş kayıtla açıldıysa bir kez bakılır, bekleyecek bir şey yoksa aktörler her karede gezilmez
	bool bBitti = Gorevler->HepsiBitti();
	if (bBitti && !bJenerikBekliyor && bFinaleBakildi) return;
	bFinaleBakildi = true;
	for (TActorIterator<AActor> It(GetWorld()); bBitti && It; ++It)
	{
		bBitti = !It->ActorHasTag(SonSavasEtiketi);
	}
	if (!bBitti)
	{
		bJenerikBekliyor = true;
		BitisSuresi = 0.f;
	}
	else if (bJenerikBekliyor && (BitisSuresi += DeltaTime) > AcilisIci::JenerikBeklemesi && JenerigiOynat())
	{
		bJenerikBekliyor = false;
	}
}

#if !UE_BUILD_SHIPPING
namespace AcilisIci
{
	FAutoConsoleCommandWithWorld KomutAcilis(TEXT("newroz.AcilisOynat"), TEXT("Açılış uçuşunu baştan oynatır"),
		FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* Dunya) { if (UAcilisJenerik* A = Dunya ? Dunya->GetSubsystem<UAcilisJenerik>() : nullptr) A->AcilisiOynat(); }));
	FAutoConsoleCommandWithWorld KomutJenerik(TEXT("newroz.JenerikOynat"), TEXT("Jeneriği oynatır"),
		FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* Dunya) { if (UAcilisJenerik* A = Dunya ? Dunya->GetSubsystem<UAcilisJenerik>() : nullptr) A->JenerigiOynat(); }));
}
#endif
