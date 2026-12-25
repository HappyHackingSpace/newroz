#pragma once

#include "CoreMinimal.h"
#include "KitKarakter.h"
#include "InputActionValue.h"
#include "KawaCharacter.generated.h"

class UCameraComponent;
class USpringArmComponent;
class UInputAction;
class UInputMappingContext;

/**
 * Demirci Kawa: üçüncü şahıs kamerayla oynanan karakter.
 * Yürür, koşar, zıplar, yuvarlanır, çekiçle vurur, halay çeker ve yakındaki şeylerle etkileşir.
 * Tuşlar kodda tanımlı; klavye/fare, oyun kolu ve telefondaki ekran joystickleri desteklenir.
 */
UCLASS()
class NEWROZ_API AKawaCharacter : public AKitKarakter
{
	GENERATED_BODY()

public:
	AKawaCharacter();

	virtual void Tick(float DeltaSeconds) override;

	/** Ekranın altında bir konuşma satırı gösterir (kim, ne dedi, kaç saniye). */
	void Soyle(const FText& Kim, const FText& Soz, float Sure = 4.f);

	/** Halaya başlar ya da bırakır; yakındaki halk da uyar. */
	void Halay();

	/** Önündeki şeyle etkileşir (E). */
	void Etkiles();

	/** Swings the hammer (left click); the anvil calls it for every blow of the smithing game. */
	void Vur();

	/** Raises or lowers his guard (right mouse button): he moves slowly while it is up. */
	void Savun(bool bKaldir);
	bool Savunuyor() const { return bSavunuyor; }

	/** Karakterin tuşlarını açar ya da kapatır (fotoğraf modunda kamera aynı tuşları kullanır). */
	void TuslariAc(bool bAcik);

	/** Yakındaki etkileşimli şey (yoksa null). */
	AActor* GetOdak() const { return Odak.Get(); }
	const FText& GetKonusan() const { return Konusan; }
	const FText& GetKonusma() const { return Konusma; }
	bool KonusmaVar() const { return KonusmaSure > 0.f; }
	bool HalayCekiyor() const { return DonguVar(); }

protected:
	virtual void BeginPlay() override;
	virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;

private:
	UPROPERTY(VisibleAnywhere, Category = "Kawa")
	TObjectPtr<USpringArmComponent> KameraKolu;

	UPROPERTY(VisibleAnywhere, Category = "Kawa")
	TObjectPtr<UCameraComponent> Kamera;

	UPROPERTY(Transient)
	TObjectPtr<UInputMappingContext> Tuslar;

	UPROPERTY(Transient) TObjectPtr<UInputAction> YurumeEylemi;
	UPROPERTY(Transient) TObjectPtr<UInputAction> BakmaEylemi;
	UPROPERTY(Transient) TObjectPtr<UInputAction> ZiplamaEylemi;
	UPROPERTY(Transient) TObjectPtr<UInputAction> KosmaEylemi;
	UPROPERTY(Transient) TObjectPtr<UInputAction> YuvarlanmaEylemi;
	UPROPERTY(Transient) TObjectPtr<UInputAction> VurusEylemi;
	UPROPERTY(Transient) TObjectPtr<UInputAction> SavunmaEylemi;
	UPROPERTY(Transient) TObjectPtr<UInputAction> HalayEylemi;
	UPROPERTY(Transient) TObjectPtr<UInputAction> EtkilesimEylemi;
	UPROPERTY(Transient) TObjectPtr<UInputAction> GorevEylemi;

	bool bSavunuyor = false;
	bool bKosuyor = false;
	void HiziAyarla();
	TWeakObjectPtr<AActor> Odak;
	FText Konusan;
	FText Konusma;
	float KonusmaSure = 0.f;

	void TuslariHazirla();
	void Yuru(const FInputActionValue& Deger);
	void Bak(const FInputActionValue& Deger);
	void KosmayaBasla();
	void KosmayiBirak();
	void Zipla();
	void Yuvarlan();
	void VurusBasti();
	void VurusBirakti();
	void SavunmaBasti() { Savun(true); }
	void SavunmaBirakti() { Savun(false); }
	void OdagiBul();
	void GorevListesi();
};
