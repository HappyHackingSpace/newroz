#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "InputActionValue.h"
#include "FotografModu.generated.h"

class APlayerController;
class UCameraComponent;
class UInputAction;
class UInputMappingContext;
class USphereComponent;

/** Fotoğraf modunda seçilebilen renk filtreleri. */
UENUM()
enum class EFotoFiltresi : uint8
{
	Yok,
	Canli,
	Sicak,
	Soguk,
	SiyahBeyaz,
	Sepya,
	EskiFilm,
	Sayi UMETA(Hidden)
};

/**
 * Fotoğraf modu (#56): P ile zaman durur, arayüz gizlenir ve serbest kamera açılır.
 * Oyun SetPause ile durdurulmaz: o zaman motor bulut, kenar yumuşatma ve bulanıklık geçmişini güncellemiyor,
 * kamera kıpırdayınca gökyüzünde kare kare izler kalıyordu. Bunun yerine zaman neredeyse sıfıra yavaşlatılır.
 * Kamera WASD + fareyle gezer (E/Q yukarı/aşağı, Shift hızlı), duvarlardan geçmez ve oyuncudan en fazla
 * EnUzak kadar uzaklaşır. Görüş açısı, pozlama, filtre, alan derinliği (ekranın ortasına otomatik odak),
 * vinyet ve yatırma ayarlanabilir; Kawa gizlenebilir, zaman akıtılabilir (halay sürerken çekmek için).
 * Boşluk ile ekranın iki katı çözünürlükte PNG kaydedilir: Saved/Screenshots/Newroz_<tarih>.png
 * Oyun koluyla da kullanılır (Görünüm tuşu açar). Her oyuncunun HUD'u bir tane oluşturur.
 */
UCLASS(NotPlaceable)
class NEWROZ_API AFotografModu : public AActor
{
	GENERATED_BODY()

public:
	AFotografModu();

	virtual void Tick(float DeltaSeconds) override;

	bool Acik() const { return bAcik; }
	void Ac();
	void Kapat();

	/** Ekrandaki görüntüyü PNG olarak kaydeder. */
	void Cek();

	// HUD'un paneli çizmesi için
	bool PanelGorunur() const { return bAcik && bPanel; }
	float GorusAcisi() const { return Fov; }
	float Pozlama() const { return PozlamaDegeri; }
	float Yatirma() const { return Yatik; }
	EFotoFiltresi Filtre() const { return FiltreSecimi; }
	bool OdakAcik() const { return bOdak; }
	float OdakUzakligi() const { return Odak; }
	bool VinyetAcik() const { return bVinyet; }
	bool KawaGizli() const { return bKawaGizli; }
	bool ZamanAkiyor() const { return bZamanAkiyor; }
	/** Son kaydın sonucu ("Kaydedildi: ..."); kaç saniyedir gösterildiği. */
	const FText& Mesaj() const { return MesajYazisi; }
	float MesajYasi() const { return MesajSure; }
	/** Çekimden sonra ekranın beyaz parlaması (1 → 0). */
	float Flas() const { return FlasDegeri; }
	/** Görüntü şu an çekiliyor; arayüz görüntüye girmesin diye hiçbir şey çizilmemeli. */
	bool Cekiliyor() const { return CekimKaresi >= 0; }
	static FText FiltreAdi(EFotoFiltresi Filtre);

	/** Kameranın oyuncudan uzaklaşabileceği en fazla mesafe (cm). */
	UPROPERTY(EditAnywhere, Category = "Fotoğraf")
	float EnUzak = 3000.f;

	/** Kameranın hızı (cm/sn); Shift ile 3 katı. */
	UPROPERTY(EditAnywhere, Category = "Fotoğraf")
	float Hiz = 500.f;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Neden) override;

private:
	UPROPERTY(VisibleAnywhere, Category = "Fotoğraf")
	TObjectPtr<USphereComponent> Govde;

	UPROPERTY(VisibleAnywhere, Category = "Fotoğraf")
	TObjectPtr<UCameraComponent> Kamera;

	UPROPERTY(Transient) TObjectPtr<UInputMappingContext> AcmaTuslari;
	UPROPERTY(Transient) TObjectPtr<UInputMappingContext> FotoTuslari;

	UPROPERTY(Transient) TObjectPtr<UInputAction> AcEylemi;
	UPROPERTY(Transient) TObjectPtr<UInputAction> KapatEylemi;
	UPROPERTY(Transient) TObjectPtr<UInputAction> CekEylemi;
	UPROPERTY(Transient) TObjectPtr<UInputAction> HareketEylemi;
	UPROPERTY(Transient) TObjectPtr<UInputAction> YukseklikEylemi;
	UPROPERTY(Transient) TObjectPtr<UInputAction> BakisEylemi;
	UPROPERTY(Transient) TObjectPtr<UInputAction> CubukBakisEylemi;
	UPROPERTY(Transient) TObjectPtr<UInputAction> HizliEylemi;
	UPROPERTY(Transient) TObjectPtr<UInputAction> GorusEylemi;
	UPROPERTY(Transient) TObjectPtr<UInputAction> GorusKolEylemi;
	UPROPERTY(Transient) TObjectPtr<UInputAction> PozlamaEylemi;
	UPROPERTY(Transient) TObjectPtr<UInputAction> YatirEylemi;
	UPROPERTY(Transient) TObjectPtr<UInputAction> FiltreEylemi;
	UPROPERTY(Transient) TObjectPtr<UInputAction> OdakEylemi;
	UPROPERTY(Transient) TObjectPtr<UInputAction> VinyetEylemi;
	UPROPERTY(Transient) TObjectPtr<UInputAction> KawaEylemi;
	UPROPERTY(Transient) TObjectPtr<UInputAction> ZamanEylemi;
	UPROPERTY(Transient) TObjectPtr<UInputAction> PanelEylemi;
	UPROPERTY(Transient) TObjectPtr<UInputAction> SifirlaEylemi;

	TWeakObjectPtr<APlayerController> Oyuncu;
	TWeakObjectPtr<AActor> OncekiGorus;

	bool bAcik = false;
	bool bTuslarHazir = false;
	bool bOncedenDurmus = false;
	float EskiZamanOlcegi = 1.f;
	/** HighResShot istendi ve henüz çizilmedi: bu karelerde arayüz çizilmez. */
	int32 CekimKaresi = -1;
	bool bPanel = true;
	bool bOdak = false;
	bool bVinyet = false;
	bool bKawaGizli = false;
	bool bKawaOncedenGizli = false;
	bool bZamanAkiyor = false;
	bool bHizli = false;

	FVector Merkez = FVector::ZeroVector;
	FVector BaslangicYeri = FVector::ZeroVector;
	FRotator BaslangicBakisi = FRotator::ZeroRotator;
	float BaslangicFov = 90.f;
	FRotator Bakis = FRotator::ZeroRotator;
	float Fov = 90.f;
	float Yatik = 0.f;
	float PozlamaDegeri = 0.f;
	float Odak = 1000.f;
	EFotoFiltresi FiltreSecimi = EFotoFiltresi::Yok;

	// Bu karede biriken girdiler
	FVector2D HareketGirdisi = FVector2D::ZeroVector;
	float YukseklikGirdisi = 0.f;
	FVector2D BakisGirdisi = FVector2D::ZeroVector;
	float GorusGirdisi = 0.f;
	float GorusKolGirdisi = 0.f;
	float PozlamaGirdisi = 0.f;
	float YatirGirdisi = 0.f;

	FString BeklenenDosya;
	float BeklemeSure = 0.f;
	/** Son çekimin saniyesi ve o saniyedeki çekim sayısı: aynı saniyedeki çekimler, önceki diske yazılmadan da ayrı ad alır. */
	FString SonCekimZamani;
	int32 AyniSaniyedeCekim = 0;
	FText MesajYazisi;
	float MesajSure = 0.f;
	float FlasDegeri = 0.f;

	bool TuslariKur();
	void GirdiBagla();
	void GoruntuyuGuncelle();
	void Hareket(float Dt);
	void OdagiBul(float Dt);
	void KaydiIzle(float Dt);
	void MesajVer(const FText& Metin);
	void KawayiGoster(bool bGoster);
	void ZamaniAyarla(bool bAkiyor);
	APawn* Karakter() const;

	/** Tuşla açma/kapatma. Çekim karesinde kapatılmaz; yoksa oyunun yazıları fotoğrafa girer. */
	void AcKapat() { if (!Cekiliyor()) { bAcik ? Kapat() : Ac(); } }
	void KapatTusu() { if (!Cekiliyor()) Kapat(); }
	void HareketGeldi(const FInputActionValue& D) { HareketGirdisi = D.Get<FVector2D>(); }
	void YukseklikGeldi(const FInputActionValue& D) { YukseklikGirdisi = D.Get<float>(); }
	void BakisGeldi(const FInputActionValue& D) { BakisGirdisi += D.Get<FVector2D>(); }
	void CubukBakisGeldi(const FInputActionValue& D);
	void GorusGeldi(const FInputActionValue& D) { GorusGirdisi += D.Get<float>(); }
	void GorusKolGeldi(const FInputActionValue& D) { GorusKolGirdisi = D.Get<float>(); }
	void PozlamaGeldi(const FInputActionValue& D) { PozlamaGirdisi = D.Get<float>(); }
	void YatirGeldi(const FInputActionValue& D) { YatirGirdisi = D.Get<float>(); }
	void HizliBasla() { bHizli = true; }
	void HizliBitir() { bHizli = false; }
	void FiltreDegistir();
	void OdakDegistir();
	void VinyetDegistir();
	void KawaDegistir();
	void ZamanDegistir();
	void PanelDegistir();
	void Sifirla();
};
