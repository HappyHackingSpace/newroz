#pragma once

#include "CoreMinimal.h"
#include "Containers/Ticker.h"
#include "GameFramework/SaveGame.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Basarimlar.generated.h"

struct FGorevSatiri;

/** Başarımların kaydı (Saved/SaveGames/Basarimlar.sav). */
UCLASS()
class NEWROZ_API UBasarimKaydi : public USaveGame
{
	GENERATED_BODY()

public:
	/** Kazanılan başarımların kimlikleri. */
	UPROPERTY()
	TArray<FName> Kazanilanlar;

	/** Gezilen yerlerin kimlikleri (Veri/hikaye.json → yerler). */
	UPROPERTY()
	TArray<FName> Gezilenler;
};

enum class EBasarimKosulu : uint8
{
	/** Yerler listesinden (boşsa bütün yerlerden) Gereken kadarını gez; Gereken 0 ise hepsini. */
	YerGez,
	/** Gereken kadar görevi bitir; 0 ise hepsini. */
	GorevBitir,
	AtesYak,
	HalayCek,
};

struct FBasarim
{
	FName Id;
	FText Ad;
	FText Aciklama;
	EBasarimKosulu Kosul = EBasarimKosulu::YerGez;
	int32 Gereken = 0;
	TArray<FName> Yerler;
};

/**
 * Başarımlar: şehri gezmeyi, görevleri, ateşi ve halayı ödüllendirir. Gezilen yerleri ve kazanılanları
 * kaydeder, kazanılınca ekranda bildirim gösterir (NewrozHUD). Liste ve koşullar Basarimlar.cpp'de.
 */
UCLASS()
class NEWROZ_API UBasarimlar : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	static constexpr const TCHAR* KayitAdi = TEXT("Basarimlar");

	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	const TArray<FBasarim>& Hepsi() const { return Liste; }
	bool Kazanildi(FName Id) const { return Kazanilanlar.Contains(Id); }
	int32 KazanilanSayisi() const { return Kazanilanlar.Num(); }
	/** Ne kadarı tamam (var / gereken). Gereken 0 dönerse başarım şu an kazanılamaz (veri okunamadı). */
	void Ilerleme(const FBasarim& B, int32& Var, int32& Gereken) const;

	/** Oyuncu bir Newroz ateşi yaktı. */
	void AtesYakildi();

	/** Ekranda gösterilecek başarım; yoksa null. Sırayla gösterilir. */
	const FBasarim* Bildirim() const;
	float BildirimYasi() const { return BildirimSuresi; }
	/** HUD bildirimi çizdikçe çağırır: süre yalnız ekrandayken işler (fotoğraf modunda bekler). */
	void BildirimCizildi(float GecenSure);
	static constexpr float BildirimBoyu = 6.f;

	/** Gezilenleri ve kazanılanları siler (geliştirici komutu). */
	void Sifirla();

private:
	TArray<FBasarim> Liste;
	TSet<FName> Kazanilanlar;
	TSet<FName> Gezilenler;

	struct FGezilecekYer
	{
		FName Id;
		/** Harita düzleminde, cm. */
		FVector2D Konum;
		float Yaricap;
	};
	TArray<FGezilecekYer> GezilecekYerler;

	TArray<int32> BildirimSirasi;
	float BildirimSuresi = 0.f;

	bool bAtesYakildi = false;
	bool bHalayCekildi = false;

	FTSTicker::FDelegateHandle Yoklama;
	FDelegateHandle GorevKancasi;

	void ListeyiKur();
	void YerleriOku();
	void Yukle();
	void Kaydet() const;
	bool Yokla(float GecenSure);
	void GorevBitti(const FGorevSatiri& Biten);
	/** Ateş görevi bittiyse o ateş yanık durur ve yeniden yakılamaz; yakılmış sayılır. */
	bool AtesGoreviBitti() const;
	/** Koşulu tamamlananları kazandırır; yeni bir şey kazanıldıysa true. */
	bool Denetle(bool bBildir);
};
