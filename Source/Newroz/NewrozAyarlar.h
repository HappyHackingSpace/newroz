#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameUserSettings.h"
#include "InputCoreTypes.h"
#include "NewrozAyarlar.generated.h"

/** Klavye ve fareyle yeniden atanabilen eylemler. Ok tuşları her zaman yürüme yedeği olarak kalır. */
UENUM()
enum class ETusEylemi : uint8
{
	Ileri,
	Geri,
	Sol,
	Sag,
	Kos,
	Zipla,
	Yuvarlan,
	Vur,
	Halay,
	Etkilesim,
	Sayi UMETA(Hidden)
};

/** Atanabilir eylem sayısı (Sayi hariç). */
inline constexpr int32 TusEylemiSayisi = static_cast<int32>(ETusEylemi::Sayi);

/**
 * Oyuncunun ayarları: ses, fare, erişilebilirlik, grafik kalitesi ve tuşlar.
 * Unreal'ın GameUserSettings sistemiyle Saved/Config/<platform>/GameUserSettings.ini dosyasına kaydedilir;
 * grafik kalitesi (Scalability) ve çözünürlük üst sınıftan gelir.
 * Config/DefaultEngine.ini → GameUserSettingsClassName ile motora tanıtılır.
 */
UCLASS(config = GameUserSettings, configdonotcheckdefaults)
class NEWROZ_API UNewrozAyarlar : public UGameUserSettings
{
	GENERATED_BODY()

public:
	UNewrozAyarlar();

	/** Motorun kullandığı ayar nesnesi. */
	static UNewrozAyarlar* Get();

	/** Ortam sesi (rüzgâr, kalabalık, ateş): 0-1. */
	UPROPERTY(config)
	float OrtamSesi = 0.8f;

	/** Efekt sesi (adım, çekiç, vuruş): 0-1. */
	UPROPERTY(config)
	float EfektSesi = 0.8f;

	/** Bakış hassasiyeti çarpanı: 0,25-2. */
	UPROPERTY(config)
	float FareHassasiyeti = 1.f;

	/** Fare yukarı itilince aşağı bakılsın. */
	UPROPERTY(config)
	bool bTersY = false;

	/** Konuşma ve hikâye yazılarının boyu: 0 normal, 1 büyük, 2 daha büyük. */
	UPROPERTY(config)
	int32 AltyaziBoyutu = 0;

	/** Kapalıysa hiçbir kamera sarsıntısı başlamaz (ANewrozKamera). */
	UPROPERTY(config)
	bool bKameraSarsintisi = true;

	/** Renk körlüğü düzeltmesi: 0 kapalı, 1 kırmızı, 2 yeşil, 3 mavi. */
	UPROPERTY(config)
	int32 RenkDuzeltmesi = 0;

	/** Konuşma yazılarının çarpanı (normal boyda 1). */
	static float AltyaziOlcegi();
	static FText AltyaziAdi(int32 Boyut);
	static FText RenkDuzeltmesiAdi(int32 Tur);
	/** Seçili renk düzeltmesini bütün pencereye uygular. */
	void RenkleriUygula() const;

	/** ETusEylemi sırasıyla atanan tuşlar. */
	UPROPERTY(config)
	TArray<FKey> Tuslar;

	FKey Tus(ETusEylemi Eylem) const;
	static FKey VarsayilanTus(ETusEylemi Eylem);
	static FText EylemAdi(ETusEylemi Eylem);

	/** Tuşun ekranda görünecek kısa adı: "W", "Boşluk", "Sol tık". */
	static FText TusAdi(const FKey& Tus);

	/** Atanamayan tuşlar: Esc, F1-F12, Ctrl, Alt, Windows, ok tuşları, oyun kolu ve eksenler. */
	static bool Atanamaz(const FKey& Tus);

	/**
	 * Tuşu eyleme atar. Tuş başka bir eylemdeyse ikisi yer değiştirir.
	 * Mesaj: oyuncuya gösterilecek açıklama. Atanamayan tuşta false döner.
	 */
	bool TusAta(ETusEylemi Eylem, const FKey& Tus, FText& Mesaj);

	void TuslariSifirla();

	/** Ses, fare, erişilebilirlik ve tuşları varsayılana döndürür (grafik kalitesine dokunmaz). */
	void OyunAyarlariniSifirla();

	/** 0 Düşük, 1 Orta, 2 Yüksek, 3 Çok yüksek; -1 elle ayarlanmış. */
	int32 Kalite() const { return GetOverallScalabilityLevel(); }
	void KaliteyiDegistir(int32 Seviye);
	static FText KaliteAdi(int32 Seviye);

	/**
	 * Ses seviyelerini Content/Sesler/SM_Ayarlar karışımına yazar. Karışım oyun başında bir kez
	 * etkinleştirilir (bKarisimiEtkinlestir); sonraki değişiklikler çalan seslere hemen yansır.
	 */
	void SesleriUygula(const UObject* Dunya, bool bKarisimiEtkinlestir = false) const;

	virtual void SetToDefaults() override;
	virtual void LoadSettings(bool bForceReload = false) override;

private:
	/** Kayıttan gelen değerleri sınırlar; bozuk ya da çakışan tuşlarda tuşları sıfırlar. */
	void Duzelt();
};
