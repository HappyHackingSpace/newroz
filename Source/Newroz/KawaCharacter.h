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
 * Klavye tuşları ayarlardan (UNewrozAyarlar) okunur ve menüden değiştirilebilir;
 * oyun kolu ve telefondaki ekran joystickleri de desteklenir.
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

	/** Oyuncunun yönettiği Kawa (yoksa null). */
	static AKawaCharacter* Bul(const UWorld* Dunya);

	/** Harita açıkken harita tuşları (seç, git, kapat) öbür tuşların önüne geçer. */
	void HaritaTuslari(bool bAcik);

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

	/** Ayarlarda tuşlar değişince tuş eşlemelerini baştan kurar. */
	void TuslariYenile();

protected:
	virtual void BeginPlay() override;
	virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;

private:
	UPROPERTY(VisibleAnywhere, Category = "Kawa")
	TObjectPtr<USpringArmComponent> KameraKolu;

	UPROPERTY(VisibleAnywhere, Category = "Kawa")
	TObjectPtr<UCameraComponent> Kamera;

	/** Halay başındaki yerine yürürken kalan süre; 0 ise yürümüyor. */
	float HalayaGidis = 0.f;
	void HalayaYolla(float Sure);
	void HalayaYuru(float DeltaSeconds);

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
	UPROPERTY(Transient) TObjectPtr<UInputAction> HaritaEylemi;

	/** Harita ekranının tuşları; açıkken üstte durur, aynı tuşları Kawa'dan alır. */
	UPROPERTY(Transient) TObjectPtr<UInputMappingContext> HaritaBaglami;
	UPROPERTY(Transient) TObjectPtr<UInputAction> HaritaYukariEylemi;
	UPROPERTY(Transient) TObjectPtr<UInputAction> HaritaAsagiEylemi;
	UPROPERTY(Transient) TObjectPtr<UInputAction> HaritaGitEylemi;
	UPROPERTY(Transient) TObjectPtr<UInputAction> HaritaKapatEylemi;
	UPROPERTY(Transient) TObjectPtr<UInputAction> HaritaBosEylemi;
	UPROPERTY(Transient) TObjectPtr<UInputAction> HaritaTiklaEylemi;

	bool bSavunuyor = false;
	bool bKosuyor = false;
	void HiziAyarla();
	TWeakObjectPtr<AActor> Odak;
	FText Konusan;
	FText Konusma;
	float KonusmaSure = 0.f;

	void TuslariHazirla();
	UInputMappingContext* EslemeleriKur();
	UInputMappingContext* HaritaEslemeleriKur();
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
	void HaritaAcKapat();
	/** Harita açıksa Kawa'nın kendi tuşları (yürüme, bakma, vuruş...) iş görmez. */
	bool HaritaAcik() const;
	void HaritaYukari();
	void HaritaAsagi();
	void HaritaGit();
	void HaritaTikla();
};
