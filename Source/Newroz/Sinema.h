#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "Sinema.generated.h"

class ACameraActor;
class AHUD;
class AKawaCharacter;
class APlayerController;
class SWidget;
class UInputAction;
class UInputMappingContext;

/** Kameranın bir durağı: nerede durur, nereye bakar, sıradaki durağa kaç saniyede varır. */
struct FSinemaDuragi
{
	FVector Goz = FVector::ZeroVector;
	FVector Bak = FVector::ForwardVector;
	float Sure = 5.f;
	FText Yazi;
	/** Buradan sonrakine kayarak değil keserek geçilir. */
	bool bKes = false;
};

struct FSinemaAyari
{
	TArray<FSinemaDuragi> Duraklar;
	/** Görüntünün üstüne konan yazı ya da çizim (harita, jenerik) ve kaç saniye kalacağı. */
	TSharedPtr<SWidget> OnYuz;
	float OnYuzSuresi = 0.f;
	/** Son duraktan sonra siyah zeminde gösterilen yazı ve süresi. Film geçilse de bu görünür, ikinci basış bunu da geçer. */
	TSharedPtr<SWidget> SonYuz;
	float SonYuzSuresi = 0.f;
	/** Uçuşta damların ve arazinin içinden geçmesin. */
	bool bYerdenYuksek = false;
	/** Eski fotoğraf rengi. */
	bool bSepya = false;
	/** Verilirse kamerayı duraklar değil bu sürer: geçen süreye göre gözün ve baktığı yerin konumu. */
	TFunction<void(float /*Zaman*/, FVector& /*Goz*/, FVector& /*Bak*/)> Kamera;
	/** Her karede, baştan beri geçen süreyle çağrılır. */
	TFunction<void(float)> HerKare;
	/** Kamera oyuncuya dönerken (ekran karanlıkken) çağrılır. */
	TFunction<void(bool /*bGecildi*/)> Bitince;
};

/**
 * Kısa sinematikler: kamerayı duraklar arasında gezdirir, altta yazıyı gösterir, bitince oyuna döner.
 * Boşluk, Enter, Esc, oyun kolunda A ya da ekrana dokunmak geçer.
 */
UCLASS()
class NEWROZ_API USinema : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void Deinitialize() override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(USinema, STATGROUP_Tickables); }

	/** Menü, fotoğraf modu ya da başka bir sinematik açıkken başlamaz, false döner. */
	bool Oyna(FSinemaAyari&& Yeni);
	void Gec();
	bool Oynuyor() const { return Durum != EDurum::Yok; }
	/** Sinematiği geçer; sonda yazı varsa önce ona atlar. */
	void Atla();
	bool Hazir() const;
	float Suresi() const { return Toplam; }
	float Gecen() const { return Zaman; }

	/** Veri/sinema.json'daki durakları okur; yerler Veri/hikaye.json'dan, uzaklıklar metre. */
	static TArray<FSinemaDuragi> DuraklariOku(const TCHAR* Bolum, const FVector& KawaYeri);

protected:
	virtual bool DoesSupportWorldType(const EWorldType::Type Type) const override;

private:
	enum class EDurum : uint8 { Yok, Oynuyor, Kapaniyor, Aciliyor };

	FSinemaAyari Ayar;
	EDurum Durum = EDurum::Yok;
	float Zaman = 0.f;
	float Toplam = 0.f;
	float Karanlik = 0.f;
	float Yukseltme = 0.f;
	int32 Durak = 0;
	bool bGecildi = false;
	bool bParmakVardi = false;
	bool bHudAcikti = true;

	TWeakObjectPtr<APlayerController> Oyuncu;
	TWeakObjectPtr<AKawaCharacter> Kawa;
	TWeakObjectPtr<AHUD> Hud;
	TWeakObjectPtr<ACameraActor> Kamera;
	TSharedPtr<SWidget> Pencere;

	UPROPERTY(Transient)
	TObjectPtr<UInputMappingContext> Tuslar;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> BosEylem;

	void Yerlestir(float DeltaTime);
	void Birak();
	void PencereyiKaldir();
	bool GecmeTusu();
	float YaziSaydamligi() const;
	/** Sondaki yazının başladığı an. */
	float FilmSonu() const { return Toplam - Ayar.SonYuzSuresi; }
	TSharedRef<SWidget> PencereKur();
};
