#include "AnaMenu.h"

#include "Blueprint/WidgetTree.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Components/Border.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/ScrollBox.h"
#include "Components/ScrollBoxSlot.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Components/WidgetSwitcher.h"
#include "Engine/GameInstance.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Translations.h"

namespace
{
	const FLinearColor MenuKehribar(1.f, 0.62f, 0.2f);
	const FLinearColor MenuSoluk(0.78f, 0.74f, 0.68f);

	FString Yuzde(float Deger)
	{
		return FString::Printf(TEXT("%%%d"), FMath::RoundToInt(Deger * 100.f));
	}

	FString Carpan(float Deger)
	{
		return FString::Printf(TEXT("%.2f×"), Deger).Replace(TEXT("."), TEXT(","));
	}

	/** Her dil kendi adıyla yazılır; böylece yanlış dile geçen de geri dönebilir. */
	FString DilAdi(const FString& Kod)
	{
		if (Kod == TEXT("ku")) return TEXT("Kurmancî");
		if (Kod == TEXT("en")) return TEXT("English");
		return TEXT("Türkçe");
	}

	FButtonStyle DugmeStili()
	{
		FButtonStyle Stil;
		Stil.SetNormal(FSlateRoundedBoxBrush(FLinearColor(0.07f, 0.05f, 0.04f, 0.88f), 6.f, FLinearColor(0.85f, 0.5f, 0.15f, 0.45f), 1.f));
		Stil.SetHovered(FSlateRoundedBoxBrush(FLinearColor(0.42f, 0.2f, 0.05f, 0.95f), 6.f, MenuKehribar, 1.5f));
		Stil.SetPressed(FSlateRoundedBoxBrush(FLinearColor(0.6f, 0.3f, 0.08f, 1.f), 6.f, MenuKehribar, 1.5f));
		Stil.SetDisabled(FSlateRoundedBoxBrush(FLinearColor(0.05f, 0.05f, 0.05f, 0.6f), 6.f));
		// Telefonda parmakla rahat basılsın diye düğmeler en az ~48 px yüksek
		Stil.SetNormalPadding(FMargin(18.f, 12.f));
		Stil.SetPressedPadding(FMargin(18.f, 13.f, 18.f, 11.f));
		return Stil;
	}
}

UNewrozAyarlar* UAnaMenu::Ayarlar() const
{
	return UNewrozAyarlar::Get();
}

TSharedRef<SWidget> UAnaMenu::RebuildWidget()
{
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		Kur();
	}
	return Super::RebuildWidget();
}

UTextBlock* UAnaMenu::Yazi(const FString& Metin, int32 Boyut, const FLinearColor& Renk)
{
	UTextBlock* T = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
	T->SetText(FText::FromString(Metin));
	FSlateFontInfo Font = T->GetFont();
	Font.Size = Boyut;
	T->SetFont(Font);
	T->SetColorAndOpacity(FSlateColor(Renk));
	return T;
}

UMenuDugmesi* UAnaMenu::Dugme(const FString& Metin, TFunction<void()> Is, TObjectPtr<UTextBlock>* Etiket)
{
	UMenuDugmesi* D = WidgetTree->ConstructWidget<UMenuDugmesi>(UMenuDugmesi::StaticClass());
	D->SetStyle(DugmeStili());
	UTextBlock* T = Yazi(Metin, 20);
	T->SetJustification(ETextJustify::Center);
	D->AddChild(T);
	D->Tiklaninca = MoveTemp(Is);
	D->Bagla();
	if (Etiket) *Etiket = T;
	return D;
}

UWidget* UAnaMenu::KaydiriciSatiri(const FString& Ad, float En, float EnCok, float Adim, float Deger,
	TFunction<void(float)> Is, TObjectPtr<UTextBlock>& DegerYazisi, TObjectPtr<UMenuKaydirici>& Kaydirici)
{
	UHorizontalBox* Satir = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());

	UHorizontalBoxSlot* AdYeri = Satir->AddChildToHorizontalBox(Yazi(Ad, 18));
	AdYeri->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	AdYeri->SetVerticalAlignment(VAlign_Center);

	UMenuKaydirici* K = WidgetTree->ConstructWidget<UMenuKaydirici>(UMenuKaydirici::StaticClass());
	K->SetMinValue(En);
	K->SetMaxValue(EnCok);
	K->SetStepSize(Adim);
	K->SetValue(Deger);
	K->SetSliderBarColor(FLinearColor(0.3f, 0.25f, 0.2f));
	K->SetSliderHandleColor(MenuKehribar);
	K->Degisince = MoveTemp(Is);
	K->Bagla();
	Kaydirici = K;
	UHorizontalBoxSlot* KYeri = Satir->AddChildToHorizontalBox(K);
	KYeri->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	KYeri->SetVerticalAlignment(VAlign_Center);
	KYeri->SetPadding(FMargin(12.f, 0.f));

	USizeBox* DegerKutusu = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
	DegerKutusu->SetWidthOverride(72.f);
	DegerYazisi = Yazi(TEXT(""), 18, MenuKehribar);
	DegerYazisi->SetJustification(ETextJustify::Right);
	DegerKutusu->AddChild(DegerYazisi);
	Satir->AddChildToHorizontalBox(DegerKutusu)->SetVerticalAlignment(VAlign_Center);

	return Satir;
}

void UAnaMenu::Kur()
{
	SetIsFocusable(true);

	UCanvasPanel* Kok = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass());
	WidgetTree->RootWidget = Kok;

	// Şehir arkada görünsün diye yarı saydam karartma
	UBorder* Perde = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
	Perde->SetBrushColor(FLinearColor(0.f, 0.f, 0.f, 0.55f));
	UCanvasPanelSlot* PerdeYeri = Kok->AddChildToCanvas(Perde);
	PerdeYeri->SetAnchors(FAnchors(0.f, 0.f, 1.f, 1.f));
	PerdeYeri->SetOffsets(FMargin(0.f));

	USizeBox* Genislik = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
	Genislik->SetWidthOverride(600.f);
	UCanvasPanelSlot* KartYeri = Kok->AddChildToCanvas(Genislik);
	KartYeri->SetAnchors(FAnchors(0.5f, 0.5f));
	KartYeri->SetAlignment(FVector2D(0.5f, 0.5f));
	KartYeri->SetAutoSize(true);

	UVerticalBox* Kart = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	Genislik->AddChild(Kart);

	UTextBlock* Baslik = Yazi(TEXT("NEWROZ"), 64, MenuKehribar);
	Baslik->SetJustification(ETextJustify::Center);
	Kart->AddChildToVerticalBox(Baslik);
	UTextBlock* AltBaslik = Yazi(TEXT("Demirci Kawa · Amed · Sur İçi"), 18, MenuSoluk);
	AltBaslik->SetJustification(ETextJustify::Center);
	Kart->AddChildToVerticalBox(AltBaslik)->SetPadding(FMargin(0.f, 0.f, 0.f, 28.f));

	Sayfalar = WidgetTree->ConstructWidget<UWidgetSwitcher>(UWidgetSwitcher::StaticClass());
	Sayfalar->AddChild(AnaSayfa());
	Sayfalar->AddChild(AyarlarSayfasi());
	Sayfalar->AddChild(TuslarSayfasi());
	Kart->AddChildToVerticalBox(Sayfalar);

	YazilariYenile();
}

UWidget* UAnaMenu::AnaSayfa()
{
	UVerticalBox* Kutu = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	auto Ekle = [Kutu](UWidget* W) { Kutu->AddChildToVerticalBox(W)->SetPadding(FMargin(90.f, 6.f)); };

	Ekle(Dugme(TEXT("Oyna"), [this]() { if (Kapaninca) Kapaninca(); }, &OynaYazisi));
	Ekle(AyarlarDugmesi = Dugme(TEXT("Ayarlar"), [this]() { SayfayaGec(ESayfa::Ayarlar); }));
	Ekle(Dugme(TEXT("Çık"), [this]() { UKismetSystemLibrary::QuitGame(this, GetOwningPlayer(), EQuitPreference::Quit, false); }));
	return Kutu;
}

UWidget* UAnaMenu::AyarlarSayfasi()
{
	UScrollBox* Kaydirma = WidgetTree->ConstructWidget<UScrollBox>(UScrollBox::StaticClass());
	auto Bolum = [this, Kaydirma](const FString& Ad)
	{
		UTextBlock* T = Yazi(Ad, 16, MenuKehribar);
		Kaydirma->AddChild(T);
		Cast<UScrollBoxSlot>(T->Slot)->SetPadding(FMargin(0.f, 14.f, 0.f, 4.f));
	};
	auto Ekle = [Kaydirma](UWidget* W)
	{
		Kaydirma->AddChild(W);
		Cast<UScrollBoxSlot>(W->Slot)->SetPadding(FMargin(0.f, 4.f));
	};

	const UNewrozAyarlar* A = Ayarlar();
	Bolum(TEXT("DİL · LANGUAGE"));
	Ekle(Dugme(TEXT(""), [this]() { SonrakiDil(); }, &DilYazisi));
	DilNotu = Yazi(TEXT(""), 15, MenuSoluk);
	DilNotu->SetAutoWrapText(true);
	Ekle(DilNotu);

	Bolum(TEXT("SES"));
	Ekle(KaydiriciSatiri(TEXT("Ortam sesi"), 0.f, 1.f, 0.05f, A ? A->OrtamSesi : 0.8f,
		[this](float D) { if (UNewrozAyarlar* S = Ayarlar()) { S->OrtamSesi = D; } CanliUygula(); }, OrtamDegeri, OrtamKaydirici));
	Ekle(KaydiriciSatiri(TEXT("Efekt sesi"), 0.f, 1.f, 0.05f, A ? A->EfektSesi : 0.8f,
		[this](float D) { if (UNewrozAyarlar* S = Ayarlar()) { S->EfektSesi = D; } CanliUygula(); }, EfektDegeri, EfektKaydirici));

	Bolum(TEXT("KONTROL"));
	Ekle(KaydiriciSatiri(TEXT("Bakış hassasiyeti"), 0.25f, 2.f, 0.05f, A ? A->FareHassasiyeti : 1.f,
		[this](float D) { if (UNewrozAyarlar* S = Ayarlar()) { S->FareHassasiyeti = D; } CanliUygula(); }, HassasiyetDegeri, HassasiyetKaydirici));
	Ekle(Dugme(TEXT(""), [this]()
	{
		if (UNewrozAyarlar* S = Ayarlar()) { S->bTersY = !S->bTersY; }
		Degisti();
	}, &TersYYazisi));
#if PLATFORM_DESKTOP
	// Telefonda tuş yok; tuş atama yalnızca bilgisayarda
	Ekle(Dugme(TEXT("Tuş atama…"), [this]() { SayfayaGec(ESayfa::Tuslar); }));
#endif

	Bolum(TEXT("ERİŞİLEBİLİRLİK"));
	Ekle(Dugme(TEXT(""), [this]()
	{
		if (UNewrozAyarlar* S = Ayarlar()) { S->AltyaziBoyutu = (S->AltyaziBoyutu + 1) % 3; }
		Degisti();
	}, &AltyaziYazisi));
	Ekle(Dugme(TEXT(""), [this]()
	{
		if (UNewrozAyarlar* S = Ayarlar()) { S->bKameraSarsintisi = !S->bKameraSarsintisi; }
		Degisti();
	}, &SarsintiYazisi));
	Ekle(Dugme(TEXT(""), [this]()
	{
		if (UNewrozAyarlar* S = Ayarlar()) { S->RenkDuzeltmesi = (S->RenkDuzeltmesi + 1) % 4; }
		Degisti();
	}, &RenkYazisi));

	Bolum(TEXT("GRAFİK"));
	Ekle(Dugme(TEXT(""), [this]()
	{
		if (UNewrozAyarlar* S = Ayarlar())
		{
			const int32 Simdiki = S->Kalite();
			S->KaliteyiDegistir(Simdiki < 0 ? 0 : (Simdiki + 1) % 4);
		}
		Degisti();
	}, &KaliteYazisi));

	Bolum(TEXT(" "));
	Ekle(Dugme(TEXT("Varsayılanlara dön"), [this]()
	{
		if (UNewrozAyarlar* S = Ayarlar())
		{
			S->OyunAyarlariniSifirla();
			OrtamKaydirici->SetValue(S->OrtamSesi);
			EfektKaydirici->SetValue(S->EfektSesi);
			HassasiyetKaydirici->SetValue(S->FareHassasiyeti);
		}
		Degisti();
	}));
	Ekle(Dugme(TEXT("Geri"), [this]() { Geri(); }));

	// Küçük ekranlarda (telefon) liste kaydırılabilsin
	USizeBox* Yukseklik = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
	Yukseklik->SetMaxDesiredHeight(620.f);
	Yukseklik->AddChild(Kaydirma);
	return Yukseklik;
}

UWidget* UAnaMenu::TuslarSayfasi()
{
	UVerticalBox* Liste = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	UTextBlock* Ipucu = Yazi(TEXT("Değiştirmek istediğin eyleme tıkla, sonra yeni tuşa bas. Esc vazgeçer. Ok tuşları her zaman yürür."), 15, MenuSoluk);
	Ipucu->SetAutoWrapText(true);
	Liste->AddChildToVerticalBox(Ipucu)->SetPadding(FMargin(0.f, 0.f, 0.f, 8.f));

	TusYazilari.SetNum(TusEylemiSayisi);
	TusDugmeleri.SetNum(TusEylemiSayisi);
	for (int32 i = 0; i < TusEylemiSayisi; ++i)
	{
		const ETusEylemi Eylem = static_cast<ETusEylemi>(i);
		UHorizontalBox* Satir = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
		UHorizontalBoxSlot* AdYeri = Satir->AddChildToHorizontalBox(Yazi(UNewrozAyarlar::EylemAdi(Eylem).ToString(), 18));
		AdYeri->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		AdYeri->SetVerticalAlignment(VAlign_Center);

		USizeBox* TusKutusu = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
		TusKutusu->SetWidthOverride(200.f);
		TusDugmeleri[i] = Dugme(TEXT(""), [this, Eylem]() { TusuDinle(Eylem); }, &TusYazilari[i]);
		TusKutusu->AddChild(TusDugmeleri[i]);
		Satir->AddChildToHorizontalBox(TusKutusu);
		Liste->AddChildToVerticalBox(Satir)->SetPadding(FMargin(0.f, 1.f));
	}

	TusMesaji = Yazi(TEXT(""), 15, MenuKehribar);
	TusMesaji->SetAutoWrapText(true);
	Liste->AddChildToVerticalBox(TusMesaji)->SetPadding(FMargin(0.f, 8.f));

	// Yan yana: on bir satırla birlikte alt alta 16:9 ekrana sığmıyordu
	UHorizontalBox* AltSatir = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	auto YanYana = [AltSatir](UWidget* W, const FMargin& Bosluk)
	{
		UHorizontalBoxSlot* Yer = AltSatir->AddChildToHorizontalBox(W);
		Yer->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		Yer->SetPadding(Bosluk);
	};
	YanYana(Dugme(TEXT("Varsayılan tuşlar"), [this]()
	{
		DinlemeyiBitir();
		if (UNewrozAyarlar* S = Ayarlar()) { S->TuslariSifirla(); }
		TusMesaji->SetText(FText::FromString(TEXT("Tuşlar varsayılana döndü.")));
		Degisti();
	}), FMargin(0.f, 0.f, 4.f, 0.f));
	YanYana(Dugme(TEXT("Geri"), [this]() { Geri(); }), FMargin(4.f, 0.f, 0.f, 0.f));
	Liste->AddChildToVerticalBox(AltSatir)->SetPadding(FMargin(0.f, 4.f));
	return Liste;
}

void UAnaMenu::Ac(bool bOyundaMi)
{
	bOyunda = bOyundaMi;
	DinlemeyiBitir();
	SayfayaGec(ESayfa::Ana);
	YazilariYenile();
}

void UAnaMenu::Kapat()
{
	DinlemeyiBitir();
	if (UNewrozAyarlar* S = Ayarlar()) { S->SaveSettings(); }
}

void UAnaMenu::SayfayaGec(ESayfa Yeni)
{
	DinlemeyiBitir();
	// Ayarlar sayfasından çıkarken kaydırıcılarla değişen sesler ve hassasiyet de kaydedilsin
	if (Sayfa == ESayfa::Ayarlar && Yeni != ESayfa::Ayarlar)
	{
		if (UNewrozAyarlar* S = Ayarlar()) { S->SaveSettings(); }
	}
	Sayfa = Yeni;
	if (TusMesaji) TusMesaji->SetText(FText::GetEmpty());
	if (Sayfalar)
	{
		Sayfalar->SetActiveWidgetIndex(static_cast<int32>(Yeni));
		// Klavye ve oyun koluyla gezinebilmek için odak sayfadaki ilk düğmeye
		switch (Yeni)
		{
		case ESayfa::Ana: SetKeyboardFocus(); break;
		case ESayfa::Ayarlar: OrtamKaydirici->SetKeyboardFocus(); break;
		case ESayfa::Tuslar: TusDugmeleri[0]->SetKeyboardFocus(); break;
		}
	}
}

void UAnaMenu::Geri()
{
	switch (Sayfa)
	{
	case ESayfa::Tuslar: SayfayaGec(ESayfa::Ayarlar); break;
	case ESayfa::Ayarlar: SayfayaGec(ESayfa::Ana); break;
	case ESayfa::Ana: if (bOyunda && Kapaninca) Kapaninca(); break;
	}
}

void UAnaMenu::Degisti()
{
	if (UNewrozAyarlar* S = Ayarlar())
	{
		S->SaveSettings();
	}
	CanliUygula();
}

void UAnaMenu::CanliUygula()
{
	// Kaydırıcılar sürüklenirken her adımda dosyaya yazılmaz; değer hemen uygulanır,
	// kayıt ayarlar sayfasından çıkarken ya da menü kapanırken yapılır.
	if (AyarDegisince) AyarDegisince();
	YazilariYenile();
}

void UAnaMenu::YazilariYenile()
{
	const UNewrozAyarlar* S = Ayarlar();
	if (!S || !Sayfalar) return;

	OynaYazisi->SetText(FText::FromString(bOyunda ? TEXT("Devam et") : TEXT("Oyna")));
	OrtamDegeri->SetText(FText::FromString(Yuzde(S->OrtamSesi)));
	EfektDegeri->SetText(FText::FromString(Yuzde(S->EfektSesi)));
	HassasiyetDegeri->SetText(FText::FromString(Carpan(S->FareHassasiyeti)));
	TersYYazisi->SetText(FText::FromString(FString::Printf(TEXT("Ters Y ekseni: %s"), S->bTersY ? TEXT("Açık") : TEXT("Kapalı"))));
	AltyaziYazisi->SetText(FText::Format(FText::FromString(TEXT("Konuşma yazısı: {0}")), UNewrozAyarlar::AltyaziAdi(S->AltyaziBoyutu)));
	SarsintiYazisi->SetText(FText::FromString(FString::Printf(TEXT("Sarsıntı ve kızıl parlama: %s"), S->bKameraSarsintisi ? TEXT("Açık") : TEXT("Kapalı"))));
	RenkYazisi->SetText(FText::Format(FText::FromString(TEXT("Renk körlüğü düzeltmesi: {0}")), UNewrozAyarlar::RenkDuzeltmesiAdi(S->RenkDuzeltmesi)));
	KaliteYazisi->SetText(FText::Format(FText::FromString(TEXT("Grafik kalitesi: {0}")), UNewrozAyarlar::KaliteAdi(S->Kalite())));
	DiliYenile();
	for (int32 i = 0; i < TusYazilari.Num(); ++i)
	{
		const ETusEylemi Eylem = static_cast<ETusEylemi>(i);
		TusYazilari[i]->SetText(Eylem == Dinlenen
			? FText::FromString(TEXT("Bir tuşa bas…"))
			: UNewrozAyarlar::TusAdi(S->Tus(Eylem)));
		TusYazilari[i]->SetColorAndOpacity(FSlateColor(Eylem == Dinlenen ? MenuKehribar : FLinearColor::White));
	}
}

void UAnaMenu::DiliYenile()
{
	const UGameInstance* Oyun = GetGameInstance();
	const UTranslations* Ceviriler = Oyun ? Oyun->GetSubsystem<UTranslations>() : nullptr;
	if (!Ceviriler || !DilYazisi || !DilNotu) return;

	const FString Kod = Ceviriler->Language();
	DilYazisi->SetText(FText::Format(NSLOCTEXT("AnaMenu", "Dil", "Dil: {0}"), FText::FromString(DilAdi(Kod))));
	const bool bEksik = UTranslations::Languages().Contains(Kod) && Ceviriler->Translated(Kod) < Ceviriler->Texts();
	DilNotu->SetText(NSLOCTEXT("AnaMenu", "DilEksik", "Bu dile çevrilmemiş yazılar Türkçe görünür."));
	DilNotu->SetVisibility(bEksik ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
}

void UAnaMenu::SonrakiDil()
{
	const UGameInstance* Oyun = GetGameInstance();
	UTranslations* Ceviriler = Oyun ? Oyun->GetSubsystem<UTranslations>() : nullptr;
	if (!Ceviriler) return;

	const TConstArrayView<FString> Diller = UTranslations::Languages();
	Ceviriler->SetLanguage(Diller[(Diller.Find(Ceviriler->Language()) + 1) % Diller.Num()]);
	YazilariYenile();
}

void UAnaMenu::TusuDinle(ETusEylemi Eylem)
{
	Dinlenen = Eylem;
	DinlemeKaresi = GFrameCounter;
	TusMesaji->SetText(FText::Format(FText::FromString(TEXT("\"{0}\" için yeni tuşa bas (Esc: vazgeç).")), UNewrozAyarlar::EylemAdi(Eylem)));
	// Tuşlar bu widget'a gelsin (Enter/Boşluk düğmeye basmasın)
	SetKeyboardFocus();
	YazilariYenile();
}

void UAnaMenu::DinlemeyiBitir()
{
	if (Dinlenen == ETusEylemi::Sayi) return;
	Dinlenen = ETusEylemi::Sayi;
	YazilariYenile();
}

void UAnaMenu::TusGeldi(const FKey& Tus)
{
	UNewrozAyarlar* S = Ayarlar();
	const ETusEylemi Eylem = Dinlenen;
	if (!S || Eylem == ETusEylemi::Sayi) return;

	FText Mesaj;
	if (S->TusAta(Eylem, Tus, Mesaj))
	{
		Dinlenen = ETusEylemi::Sayi;
		TusMesaji->SetText(Mesaj.IsEmpty()
			? FText::Format(FText::FromString(TEXT("\"{0}\" artık {1}.")), UNewrozAyarlar::EylemAdi(Eylem), UNewrozAyarlar::TusAdi(Tus))
			: Mesaj);
		Degisti();
		TusDugmeleri[static_cast<int32>(Eylem)]->SetKeyboardFocus();
	}
	else
	{
		// Atanamayan tuş: dinlemeye devam
		TusMesaji->SetText(Mesaj);
	}
}

FReply UAnaMenu::NativeOnPreviewKeyDown(const FGeometry& Geometri, const FKeyEvent& Olay)
{
	const FKey Tus = Olay.GetKey();
	if (Dinlenen != ETusEylemi::Sayi)
	{
		if (Tus == EKeys::Escape || Tus == EKeys::Gamepad_Special_Right || Tus == EKeys::Android_Back)
		{
			DinlemeyiBitir();
			TusMesaji->SetText(FText::FromString(TEXT("Vazgeçildi.")));
		}
		else if (!Olay.IsRepeat() && GFrameCounter > DinlemeKaresi)
		{
			TusGeldi(Tus);
		}
		return FReply::Handled();
	}
	// Android'in geri tuşu menüyü açtığı gibi bir adım geri götürür ve kapatır
	if (Tus == EKeys::Escape || Tus == EKeys::Gamepad_FaceButton_Right || Tus == EKeys::Gamepad_Special_Right || Tus == EKeys::Android_Back)
	{
		if (!Olay.IsRepeat()) Geri();
		return FReply::Handled();
	}
	return Super::NativeOnPreviewKeyDown(Geometri, Olay);
}

FReply UAnaMenu::NativeOnPreviewMouseButtonDown(const FGeometry& Geometri, const FPointerEvent& Olay)
{
	if (Dinlenen != ETusEylemi::Sayi && GFrameCounter > DinlemeKaresi)
	{
		TusGeldi(Olay.GetEffectingButton());
		return FReply::Handled();
	}
	return Super::NativeOnPreviewMouseButtonDown(Geometri, Olay);
}
