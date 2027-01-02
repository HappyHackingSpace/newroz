#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Components/Button.h"
#include "Components/Slider.h"
#include "NewrozAyarlar.h"
#include "AnaMenu.generated.h"

class UTextBlock;
class UVerticalBox;
class UWidgetSwitcher;
class UNewrozAyarlar;

/** Tıklanınca bir C++ işlevi çağıran düğme (UMG'nin OnClicked'ı yalnızca UFUNCTION bağlar). */
UCLASS()
class NEWROZ_API UMenuDugmesi : public UButton
{
	GENERATED_BODY()

public:
	TFunction<void()> Tiklaninca;
	void Bagla() { OnClicked.AddUniqueDynamic(this, &UMenuDugmesi::Tiklandi); }

private:
	UFUNCTION()
	void Tiklandi() { if (Tiklaninca) Tiklaninca(); }
};

/** Değeri değişince bir C++ işlevi çağıran kaydırıcı. */
UCLASS()
class NEWROZ_API UMenuKaydirici : public USlider
{
	GENERATED_BODY()

public:
	TFunction<void(float)> Degisince;
	void Bagla() { OnValueChanged.AddUniqueDynamic(this, &UMenuKaydirici::Degisti); }

private:
	UFUNCTION()
	void Degisti(float Deger) { if (Degisince) Degisince(Deger); }
};

/**
 * Ana menü ve ayarlar ekranı (#140). Blueprint'siz, tamamen C++ ile kurulur.
 * Üç sayfa: ana menü (Oyna / Devam et, Ayarlar, Çık), ayarlar (ses, fare, erişilebilirlik, grafik) ve tuş atama.
 * Oyun açılınca ana menü olarak, oyunda Esc ile duraklatma menüsü olarak açılır.
 * Ayarlar her değişiklikte kaydedilir (UNewrozAyarlar).
 */
UCLASS()
class NEWROZ_API UAnaMenu : public UUserWidget
{
	GENERATED_BODY()

public:
	/** Menüyü açar. bOyunda: oyun başlamışsa "Devam et", değilse "Oyna" yazar. */
	void Ac(bool bOyunda);

	/** Menü kapanırken çağrılır: bekleyen ayarları kaydeder. */
	void Kapat();

	/** Oyna / Devam et seçilince çağrılır. */
	TFunction<void()> Kapaninca;

	/** Bir ayar değişince çağrılır (oyuncu kontrolcüsü sesleri ve tuşları yeniler). */
	TFunction<void()> AyarDegisince;

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual FReply NativeOnPreviewKeyDown(const FGeometry& Geometri, const FKeyEvent& Olay) override;
	virtual FReply NativeOnPreviewMouseButtonDown(const FGeometry& Geometri, const FPointerEvent& Olay) override;

private:
	enum class ESayfa : int32 { Ana, Ayarlar, Tuslar };

	void Kur();
	UWidget* AnaSayfa();
	UWidget* AyarlarSayfasi();
	UWidget* TuslarSayfasi();

	UTextBlock* Yazi(const FString& Metin, int32 Boyut, const FLinearColor& Renk = FLinearColor::White);
	UMenuDugmesi* Dugme(const FString& Metin, TFunction<void()> Is, TObjectPtr<UTextBlock>* Etiket = nullptr);
	UWidget* KaydiriciSatiri(const FString& Ad, float En, float EnCok, float Adim, float Deger,
		TFunction<void(float)> Is, TObjectPtr<UTextBlock>& DegerYazisi, TObjectPtr<UMenuKaydirici>& Kaydirici);

	void SayfayaGec(ESayfa Sayfa);
	void Geri();
	void Degisti();
	void CanliUygula();
	void YazilariYenile();
	void DiliYenile();
	void SonrakiDil();
	void TusuDinle(ETusEylemi Eylem);
	void DinlemeyiBitir();
	void TusGeldi(const FKey& Tus);

	UNewrozAyarlar* Ayarlar() const;

	UPROPERTY(Transient) TObjectPtr<UWidgetSwitcher> Sayfalar;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> OynaYazisi;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> OrtamDegeri;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> EfektDegeri;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> HassasiyetDegeri;
	UPROPERTY(Transient) TObjectPtr<UMenuKaydirici> OrtamKaydirici;
	UPROPERTY(Transient) TObjectPtr<UMenuKaydirici> EfektKaydirici;
	UPROPERTY(Transient) TObjectPtr<UMenuKaydirici> HassasiyetKaydirici;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> TersYYazisi;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> AltyaziYazisi;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> SarsintiYazisi;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> RenkYazisi;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> KaliteYazisi;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> DilYazisi;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> DilNotu;
	UPROPERTY(Transient) TObjectPtr<UTextBlock> TusMesaji;
	UPROPERTY(Transient) TArray<TObjectPtr<UTextBlock>> TusYazilari;
	UPROPERTY(Transient) TArray<TObjectPtr<UMenuDugmesi>> TusDugmeleri;
	UPROPERTY(Transient) TObjectPtr<UMenuDugmesi> AyarlarDugmesi;

	ESayfa Sayfa = ESayfa::Ana;
	bool bOyunda = false;
	/** Tuş bekleyen eylem; Sayi ise tuş beklenmiyor. */
	ETusEylemi Dinlenen = ETusEylemi::Sayi;
	/** Dinleme, onu başlatan tıklamanın bıraktığı tuşu yakalamasın diye bir kare bekler. */
	uint64 DinlemeKaresi = 0;
};
