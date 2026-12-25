#include "AdOnericiWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/EditableTextBox.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/SizeBox.h"
#include "Components/Spacer.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"

namespace
{
	// style.css renk paleti (sRGB → Linear)
	FLinearColor Hex(uint8 R, uint8 G, uint8 B, float A = 1.f)
	{
		FLinearColor C = FLinearColor::FromSRGBColor(FColor(R, G, B, 255));
		C.A = A;
		return C;
	}

	const FLinearColor RenkKartArkaPlan()   { return Hex(20, 15, 11, 0.98f); }   // .name-card
	const FLinearColor RenkAltinCerceve()   { return Hex(237, 185, 97, 0.55f); } // --gold border
	const FLinearColor RenkAltin()          { return Hex(237, 185, 97, 1.0f); }  // --gold (#edb961)
	const FLinearColor RenkAltinAcik()      { return Hex(255, 231, 189, 1.0f); } // #ffe7bd
	const FLinearColor RenkMetin()          { return Hex(248, 240, 228, 1.0f); } // --text (#f8f0e4)
	const FLinearColor RenkNotMetin()       { return Hex(232, 220, 200, 1.0f); } // #e8dcc8
	const FLinearColor RenkSoluk()          { return Hex(199, 182, 157, 1.0f); } // --muted (#c7b69d)
	const FLinearColor RenkChipNormal()     { return Hex(40, 33, 27, 0.90f); }   // .name-chip
	const FLinearColor RenkChipAktif()      { return Hex(98, 72, 34, 0.95f); }   // .name-chip.active
	const FLinearColor RenkNotArkaPlan()    { return Hex(30, 24, 19, 0.92f); }   // .name-note
	const FLinearColor RenkOnaylaDugme()    { return Hex(229, 169, 76, 1.0f); }  // .btn.primary (#f2c46d/#d88f2b)
	const FLinearColor RenkKoyuYazi()       { return Hex(25, 18, 8, 1.0f); }     // #191208

	UTextBlock* MetinOlustur(UWidgetTree* Agac, const FText& Metin, int32 Boyut, const FLinearColor& Renk, bool bKalin = false)
	{
		UTextBlock* TB = Agac->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		TB->SetText(Metin);
		FSlateFontInfo Yazi = TB->GetFont();
		Yazi.Size = Boyut;
		if (bKalin) Yazi.TypefaceFontName = FName(TEXT("Bold"));
		TB->SetFont(Yazi);
		TB->SetColorAndOpacity(FSlateColor(Renk));
		TB->SetAutoWrapText(true);
		return TB;
	}

	UButton* DugmeOlustur(UWidgetTree* Agac, const FText& Etiket, int32 Boyut, const FLinearColor& ArkaPlan, const FLinearColor& YaziRengi, bool bKalin = true)
	{
		UButton* Dugme = Agac->ConstructWidget<UButton>(UButton::StaticClass());
		Dugme->SetBackgroundColor(ArkaPlan);
		UTextBlock* Yazi = MetinOlustur(Agac, Etiket, Boyut, YaziRengi, bKalin);
		Yazi->SetAutoWrapText(false);
		Yazi->SetJustification(ETextJustify::Center);
		Dugme->AddChild(Yazi);
		return Dugme;
	}
}

TSharedRef<SWidget> UAdOnericiWidget::RebuildWidget()
{
	if (!bArayuzKuruldu && WidgetTree)
	{
		bArayuzKuruldu = true;
		ArayuzuKur();
		YeniAdOner();
	}
	return Super::RebuildWidget();
}

void UAdOnericiWidget::ArayuzuKur()
{
	// Kartı 460px genişliğinde kompakt tut (style.css: width: min(460px, 96vw))
	UOverlay* Kok = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass());
	WidgetTree->RootWidget = Kok;

	USizeBox* KartBoyutu = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
	KartBoyutu->SetWidthOverride(460.f);
	if (UOverlaySlot* KokSlot = Kok->AddChildToOverlay(KartBoyutu))
	{
		KokSlot->SetHorizontalAlignment(HAlign_Center);
		KokSlot->SetVerticalAlignment(VAlign_Center);
	}

	// Dış altın kenarlık (1.5px çerçeve)
	UBorder* DisCerceve = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
	DisCerceve->SetBrushColor(RenkAltinCerceve());
	DisCerceve->SetPadding(FMargin(1.5f));
	KartBoyutu->AddChild(DisCerceve);

	// İç koyu kart (.name-card)
	UBorder* Kart = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
	Kart->SetBrushColor(RenkKartArkaPlan());
	Kart->SetPadding(FMargin(20.f, 18.f, 20.f, 20.f));
	DisCerceve->SetContent(Kart);

	UVerticalBox* Dikey = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	Kart->SetContent(Dikey);

	// 1. Satır: Cinsiyet filtre çipleri (.name-filters)
	UHorizontalBox* FiltreSatiri = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	TumuDugmesi = DugmeOlustur(WidgetTree, NSLOCTEXT("AdOnerici", "Tumu", "Tümü"), 12, RenkChipAktif(), RenkAltinAcik());
	KadinDugmesi = DugmeOlustur(WidgetTree, NSLOCTEXT("AdOnerici", "Kadin", "Kadın"), 12, RenkChipNormal(), RenkSoluk());
	ErkekDugmesi = DugmeOlustur(WidgetTree, NSLOCTEXT("AdOnerici", "Erkek", "Erkek"), 12, RenkChipNormal(), RenkSoluk());

	TumuDugmesi->OnClicked.AddDynamic(this, &UAdOnericiWidget::TumuSecildi);
	KadinDugmesi->OnClicked.AddDynamic(this, &UAdOnericiWidget::KadinSecildi);
	ErkekDugmesi->OnClicked.AddDynamic(this, &UAdOnericiWidget::ErkekSecildi);

	auto ChipEkle = [FiltreSatiri](UButton* D, const FMargin& Bosluk)
	{
		if (UHorizontalBoxSlot* S = FiltreSatiri->AddChildToHorizontalBox(D))
		{
			S->SetPadding(Bosluk);
		}
	};
	ChipEkle(TumuDugmesi, FMargin(0.f, 0.f, 6.f, 0.f));
	ChipEkle(KadinDugmesi, FMargin(0.f, 0.f, 6.f, 0.f));
	ChipEkle(ErkekDugmesi, FMargin(0.f));

	if (UVerticalBoxSlot* S = Dikey->AddChildToVerticalBox(FiltreSatiri))
	{
		S->SetPadding(FMargin(0.f, 0.f, 0.f, 12.f));
	}

	// 2. Satır: İsim giriş kutusu + Rastgele Ad düğmesi (.name-input-row)
	UHorizontalBox* GirisSatiri = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());

	AdKutusu = WidgetTree->ConstructWidget<UEditableTextBox>(UEditableTextBox::StaticClass());
	AdKutusu->SetHintText(NSLOCTEXT("AdOnerici", "Ipucu", "İsim yaz ya da rastgele seç…"));
	{
		FEditableTextBoxStyle Stil = AdKutusu->WidgetStyle;
		FSlateBrush KoyuKutu;
		KoyuKutu.DrawAs = ESlateBrushDrawType::Box;
		KoyuKutu.TintColor = FSlateColor(Hex(14, 10, 8, 0.95f));
		Stil.SetBackgroundImageNormal(KoyuKutu);
		Stil.SetBackgroundImageHovered(KoyuKutu);
		Stil.SetBackgroundImageFocused(KoyuKutu);
		Stil.SetBackgroundColor(FSlateColor(Hex(14, 10, 8, 0.95f)));
		Stil.SetForegroundColor(FSlateColor(Hex(255, 246, 233, 1.0f)));
		Stil.SetFocusedForegroundColor(FSlateColor(Hex(255, 246, 233, 1.0f)));
		Stil.SetPadding(FMargin(10.f, 8.f));
		FSlateFontInfo KutuYazi = Stil.TextStyle.Font;
		KutuYazi.Size = 14;
		KutuYazi.TypefaceFontName = FName(TEXT("Bold"));
		Stil.SetFont(KutuYazi);
		AdKutusu->WidgetStyle = Stil;
	}
	AdKutusu->OnTextChanged.AddDynamic(this, &UAdOnericiWidget::MetinDegisti);
	AdKutusu->OnTextCommitted.AddDynamic(this, &UAdOnericiWidget::MetinOnaylandi);

	if (UHorizontalBoxSlot* S = GirisSatiri->AddChildToHorizontalBox(AdKutusu))
	{
		S->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		S->SetPadding(FMargin(0.f, 0.f, 8.f, 0.f));
	}

	UButton* RastgeleDugme = DugmeOlustur(WidgetTree, NSLOCTEXT("AdOnerici", "Rastgele", "Rastgele Ad"), 13, RenkChipNormal(), RenkAltinAcik());
	RastgeleDugme->OnClicked.AddDynamic(this, &UAdOnericiWidget::RastgeleTiklandi);
	GirisSatiri->AddChildToHorizontalBox(RastgeleDugme);

	if (UVerticalBoxSlot* S = Dikey->AddChildToVerticalBox(GirisSatiri))
	{
		S->SetPadding(FMargin(0.f, 0.f, 0.f, 12.f));
	}

	// 3. Satır: Sol altın şeritli anlam notu (.name-note)
	UBorder* NotKapsayici = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
	NotKapsayici->SetBrushColor(RenkNotArkaPlan());
	NotKapsayici->SetPadding(FMargin(0.f));

	UHorizontalBox* NotSatiri = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	NotKapsayici->SetContent(NotSatiri);

	USizeBox* AltinSeritKutusu = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
	AltinSeritKutusu->SetWidthOverride(4.f);
	UBorder* AltinSerit = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
	AltinSerit->SetBrushColor(RenkAltin());
	AltinSeritKutusu->AddChild(AltinSerit);
	NotSatiri->AddChildToHorizontalBox(AltinSeritKutusu);

	UVerticalBox* NotIcerik = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	NotBaslikMetni = MetinOlustur(WidgetTree, FText::GetEmpty(), 13, RenkAltinAcik(), true);
	NotAnlamMetni = MetinOlustur(WidgetTree, FText::GetEmpty(), 12, RenkNotMetin(), false);

	if (UVerticalBoxSlot* S = NotIcerik->AddChildToVerticalBox(NotBaslikMetni))
	{
		S->SetPadding(FMargin(0.f, 0.f, 0.f, 4.f));
	}
	NotIcerik->AddChildToVerticalBox(NotAnlamMetni);

	if (UHorizontalBoxSlot* S = NotSatiri->AddChildToHorizontalBox(NotIcerik))
	{
		S->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		S->SetPadding(FMargin(12.f, 10.f, 12.f, 10.f));
	}

	if (UVerticalBoxSlot* S = Dikey->AddChildToVerticalBox(NotKapsayici))
	{
		S->SetPadding(FMargin(0.f, 0.f, 0.f, 14.f));
	}

	// 4. Satır: Toplam ad sayısı + Onayla düğmesi (.name-footer)
	UHorizontalBox* AltSatir = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());

	const int32 ToplamAd = UKurmanciAdKutuphanesi::TumAdlar().Num();
	UTextBlock* SayacMetni = MetinOlustur(WidgetTree, FText::Format(NSLOCTEXT("AdOnerici", "Sayac", "{0} Kurmancî ad"), ToplamAd), 11, RenkSoluk(), false);
	if (UHorizontalBoxSlot* S = AltSatir->AddChildToHorizontalBox(SayacMetni))
	{
		S->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		S->SetVerticalAlignment(VAlign_Center);
	}

	UButton* OnaylaDugme = DugmeOlustur(WidgetTree, NSLOCTEXT("AdOnerici", "Onayla", "Onayla"), 13, RenkOnaylaDugme(), RenkKoyuYazi(), true);
	OnaylaDugme->OnClicked.AddDynamic(this, &UAdOnericiWidget::OnaylaTiklandi);
	AltSatir->AddChildToHorizontalBox(OnaylaDugme);

	Dikey->AddChildToVerticalBox(AltSatir);

	CinsiyetDugmeleriniGuncelle();
}

void UAdOnericiWidget::CinsiyetDugmeleriniGuncelle()
{
	auto Guncelle = [](UButton* Dugme, bool bAktif)
	{
		if (!Dugme) return;
		Dugme->SetBackgroundColor(bAktif ? RenkChipAktif() : RenkChipNormal());
		if (UTextBlock* TB = Cast<UTextBlock>(Dugme->GetChildAt(0)))
		{
			TB->SetColorAndOpacity(FSlateColor(bAktif ? RenkAltinAcik() : RenkSoluk()));
		}
	};
	Guncelle(TumuDugmesi, SeciliCinsiyet == EAdCinsiyet::Tumu);
	Guncelle(KadinDugmesi, SeciliCinsiyet == EAdCinsiyet::Kadin);
	Guncelle(ErkekDugmesi, SeciliCinsiyet == EAdCinsiyet::Erkek);
}

FString UAdOnericiWidget::GetSeciliAd() const
{
	return AdKutusu ? AdKutusu->GetText().ToString().TrimStartAndEnd() : MevcutKayit.Ad;
}

void UAdOnericiWidget::YeniAdOner()
{
	const TArray<FKurmanciAd> Havuz = UKurmanciAdKutuphanesi::AdlariGetir(SeciliCinsiyet);
	if (Havuz.IsEmpty()) return;

	TArray<FKurmanciAd> Kalanlar;
	for (const FKurmanciAd& K : Havuz)
	{
		if (!Gorulenler.Contains(K.Ad)) Kalanlar.Add(K);
	}

	if (Kalanlar.IsEmpty())
	{
		const FString SonAd = GetSeciliAd();
		for (const FKurmanciAd& K : Havuz) Gorulenler.Remove(K.Ad);
		for (const FKurmanciAd& K : Havuz)
		{
			if (K.Ad != SonAd || Havuz.Num() == 1) Kalanlar.Add(K);
		}
	}

	MevcutKayit = Kalanlar[FMath::RandRange(0, Kalanlar.Num() - 1)];
	bKayitBulundu = true;
	Gorulenler.Add(MevcutKayit.Ad);

	if (AdKutusu)
	{
		AdKutusu->SetText(FText::FromString(MevcutKayit.Ad));
	}
	NotuGuncelle();
	OnAdDegisti.Broadcast(MevcutKayit.Ad, MevcutKayit);
}

void UAdOnericiWidget::NotuGuncelle()
{
	if (!NotBaslikMetni || !NotAnlamMetni) return;

	const FString Girilen = GetSeciliAd();
	if (Girilen.IsEmpty())
	{
		NotBaslikMetni->SetText(NSLOCTEXT("AdOnerici", "Baslik", "Kurmancî Ad Önerici"));
		NotAnlamMetni->SetText(NSLOCTEXT("AdOnerici", "Bos", "Bir ad yazın ya da \"Rastgele Ad\" düğmesine basın."));
		return;
	}

	if (bKayitBulundu)
	{
		const FText Cinsiyet = MevcutKayit.Cinsiyet == TEXT("kadin") ? NSLOCTEXT("AdOnerici", "Kadin", "Kadın") : NSLOCTEXT("AdOnerici", "Erkek", "Erkek");
		NotBaslikMetni->SetText(FText::Format(INVTEXT("{0} ({1})"), FText::FromString(MevcutKayit.Ad), Cinsiyet));
		NotAnlamMetni->SetText(FText::FromString(MevcutKayit.Anlam));
	}
	else
	{
		NotBaslikMetni->SetText(FText::FromString(Girilen));
		NotAnlamMetni->SetText(NSLOCTEXT("AdOnerici", "OzelAd", "Özel ad — listede anlamı bulunamadı."));
	}
}

void UAdOnericiWidget::MetinDegisti(const FText& YeniMetin)
{
	FString Metin = YeniMetin.ToString();
	if (Metin.Len() > 32)
	{
		Metin = Metin.Left(32);
		if (AdKutusu) AdKutusu->SetText(FText::FromString(Metin));
	}

	FKurmanciAd Bulunan;
	bKayitBulundu = UKurmanciAdKutuphanesi::AdBul(Metin, Bulunan);
	MevcutKayit = bKayitBulundu ? Bulunan : FKurmanciAd();
	NotuGuncelle();
	OnAdDegisti.Broadcast(Metin.TrimStartAndEnd(), MevcutKayit);
}

void UAdOnericiWidget::MetinOnaylandi(const FText& Metin, ETextCommit::Type Yontem)
{
	if (Yontem == ETextCommit::OnEnter)
	{
		Onayla();
	}
}

void UAdOnericiWidget::Onayla()
{
	const FString Ad = GetSeciliAd();
	if (Ad.IsEmpty()) return;
	OnAdOnaylandi.Broadcast(Ad, MevcutKayit);
}

void UAdOnericiWidget::TumuSecildi()
{
	if (SeciliCinsiyet == EAdCinsiyet::Tumu) return;
	SeciliCinsiyet = EAdCinsiyet::Tumu;
	CinsiyetDugmeleriniGuncelle();
	YeniAdOner();
}

void UAdOnericiWidget::KadinSecildi()
{
	if (SeciliCinsiyet == EAdCinsiyet::Kadin) return;
	SeciliCinsiyet = EAdCinsiyet::Kadin;
	CinsiyetDugmeleriniGuncelle();
	YeniAdOner();
}

void UAdOnericiWidget::ErkekSecildi()
{
	if (SeciliCinsiyet == EAdCinsiyet::Erkek) return;
	SeciliCinsiyet = EAdCinsiyet::Erkek;
	CinsiyetDugmeleriniGuncelle();
	YeniAdOner();
}

void UAdOnericiWidget::RastgeleTiklandi()
{
	YeniAdOner();
}

void UAdOnericiWidget::OnaylaTiklandi()
{
	Onayla();
}
