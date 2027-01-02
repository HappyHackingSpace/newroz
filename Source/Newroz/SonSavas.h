#pragma once

#include "CoreMinimal.h"
#include "DewPatrol.h"
#include "Etkilesimli.h"
#include "GameFramework/Actor.h"
#include "GameFramework/SaveGame.h"
#include "Senlik.h"
#include "Subsystems/WorldSubsystem.h"
#include "SonSavas.generated.h"

class ADirectionalLight;
class APostProcessVolume;
class SWidget;
class UMaterialInterface;
class UPointLightComponent;
class USoundBase;
class UStaticMesh;
class UStaticMeshComponent;
struct FGorevSatiri;
class UZincirGovdesi;

/** Son savaşın kaydı (Saved/SaveGames/SonSavas.sav). */
UCLASS()
class NEWROZ_API USonSavasKaydi : public USaveGame
{
	GENERATED_BODY()

public:
	UPROPERTY() bool bKutsandi = false;
	UPROPERTY() bool bBitti = false;
};

/** Kawa'nın elindeki çekiç. Tutulan her söz için başının çevresinde bir kıvılcım döner. */
UCLASS(NotPlaceable)
class NEWROZ_API ACekic : public AActor
{
	GENERATED_BODY()

public:
	ACekic();
	virtual void Tick(float DeltaSeconds) override;

	int32 Kivilcim = 0;
	/** 0: soğuk demir, 1: Newroz ateşi gibi. */
	float Parlaklik = 0.f;

protected:
	virtual void BeginPlay() override;

private:
	UPROPERTY() TObjectPtr<UStaticMesh> Kup;
	UPROPERTY() TObjectPtr<UStaticMesh> Silindir;
	UPROPERTY() TObjectPtr<UStaticMesh> Kure;
	UPROPERTY() TObjectPtr<UMaterialInterface> Boya;
	UPROPERTY() TObjectPtr<UMaterialInterface> Kor;
	UPROPERTY() TArray<TObjectPtr<UStaticMeshComponent>> Kivilcimlar;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> KorBas;
	UPROPERTY() TObjectPtr<UPointLightComponent> Isik;
	float Saat = 0.f;
};

/** Kapıdan geçen altı arkadaştan biri. */
UCLASS(NotPlaceable)
class NEWROZ_API ASozArkadasi : public ASenlikKisisi
{
	GENERATED_BODY()

public:
	FString Soz;
	bool bEsir = false;

	virtual FText EtkilesimYazisi() const override;
	virtual void Etkiles(AKawaCharacter* Kawa) override;
	virtual bool EtkilesimeAcik() const override { return !bEsir; }
};

enum class ESavasNoktasi : uint8 { TasKapi, Sunak, DonusKapisi, Kafes };

/** Son bölümün etkileşimli yerleri: taş kapı, tapınaktaki sunak, dönüş kapısı ve kafes. */
UCLASS(NotPlaceable)
class NEWROZ_API ASavasNoktasi : public AActor, public IEtkilesimli
{
	GENERATED_BODY()

public:
	ASavasNoktasi();

	ESavasNoktasi Tur = ESavasNoktasi::TasKapi;

	virtual FText EtkilesimYazisi() const override;
	virtual void Etkiles(AKawaCharacter* Kawa) override;
	virtual bool EtkilesimeAcik() const override;

protected:
	virtual void BeginPlay() override;

private:
	UPROPERTY() TObjectPtr<UStaticMesh> Kup;
	UPROPERTY() TObjectPtr<UStaticMesh> Silindir;
	UPROPERTY() TObjectPtr<UStaticMesh> Kure;
	UPROPERTY() TObjectPtr<UMaterialInterface> Tas;
	UPROPERTY() TObjectPtr<UMaterialInterface> Kor;
	UPROPERTY() TObjectPtr<UMaterialInterface> Boya;
};

/** Zerzevan'ın yer altı tapınağı: sütunlu, kapalı küçük bir oda. Sadece içerideyken durur. */
UCLASS(NotPlaceable)
class NEWROZ_API ATapinak : public AActor
{
	GENERATED_BODY()

public:
	static constexpr float Uzunluk = 1200.f;
	static constexpr float Genislik = 760.f;
	static constexpr float Yukseklik = 420.f;

	ATapinak();

protected:
	virtual void BeginPlay() override;

private:
	UPROPERTY() TObjectPtr<UStaticMesh> Kup;
	UPROPERTY() TObjectPtr<UStaticMesh> Silindir;
	UPROPERTY() TObjectPtr<UStaticMesh> Kure;
	UPROPERTY() TObjectPtr<UMaterialInterface> Tas;
	UPROPERTY() TObjectPtr<UMaterialInterface> KoyuTas;
	UPROPERTY() TObjectPtr<UMaterialInterface> Kor;
	UPROPERTY() TObjectPtr<UMaterialInterface> Boya;
};

/**
 * Dehak: omuzlarında iki yılan. Çekiçle yorulur, azalınca yılanlar onu korur; o kalkan ancak
 * kayıp arkadaş kurtulunca kalkar. Dövüşü Dêw'lerden gelir (#12, #26). Yılanlar kendi kemik zincirleriyle oynar (#3).
 */
UCLASS(NotPlaceable)
class NEWROZ_API ADehak : public ADewGuard
{
	GENERATED_BODY()

public:
	static constexpr float TamCan = 500.f;
	/** Yılanlar canı buraya inince araya girer. */
	static constexpr float KalkanCani = 100.f;
	static constexpr float YilanHasari = 15.f;
	static constexpr float YilanErimi = 430.f;
	/** Bu ölçekte başının tepesi 2,35 metredir. */
	static constexpr float Olcek = 1.3f;

	ADehak();
	virtual void Tick(float DeltaSeconds) override;
	virtual void Hurt(float Damage, const AActor& From, bool bHeavy) override;

	bool Kalkanda() const { return bKalkan; }
	/** Arkadaş kurtuldu: Kawa'nın bir sonraki vuruşu sonuncu. */
	void KalkaniKaldir();
	/** Kawa düştü: dövüş baştan. */
	void Toparlan();

protected:
	virtual void BeginPlay() override;

private:
	static constexpr float AtilmaSuresi = 0.35f;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UZincirGovdesi> Yilan[2];
	UPROPERTY() TObjectPtr<UPointLightComponent> Kor;
	FName Omuzlar[2];
	bool bKalkan = false;
	bool bSonDarbe = false;
	float Saat = 0.f;
	float YilanBekle = 5.f;
	/** 0'dan büyükse yılanlar geriliyor, bitince atılıyorlar. */
	float Gerilme = 0.f;
	float Atilma = 0.f;
	/** Gerilmeye ve kalkan duruşuna yumuşak geçiş, 0-1. */
	float Geri = 0.f;
	float Kalkan = 0.f;

	void YilanlariOynat(float DeltaSeconds);
};

/** Görev kutusunda gösterilecek hedef. */
struct FSonHedef
{
	FString Baslik;
	FString Aciklama;
	FString YerAdi;
	FVector Yer = FVector::ZeroVector;
	bool bIsaret = false;
};

/**
 * Altı arkadaş, altı söz ve son savaş (#167). İlk beş görev bittikçe bir söz tutulur, Kawa'nın çekicine
 * bir kıvılcım düşer. Yedi görev bitince İçkale'de geldikleri taş kapı açılır, Zerzevan'daki yer altı tapınağında
 * çekiç kutsanır, sonra İçkale'de Dehak'la dövüşülür. Arkadaş kurtulunca altıncı kıvılcım yanar, gün doğar.
 * Bitmeyene kadar dünyada SonSavas etiketli bir aktör durur, jenerik ve şenlik onu bekler.
 */
UCLASS()
class NEWROZ_API USonSavas : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	static constexpr const TCHAR* KayitAdi = TEXT("SonSavas");
	static constexpr int32 SozSayisi = 5;

	virtual void OnWorldBeginPlay(UWorld& Dunya) override;
	virtual void Deinitialize() override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(USonSavas, STATGROUP_Tickables); }

	void Dokun(ESavasNoktasi Tur);
	int32 Kivilcim() const;
	bool Kutsandi() const { return bKutsandi; }
	bool Kurtuldu() const { return bKurtuldu; }
	bool Bitti() const { return bBitti; }
	bool Tapinakta() const;
	bool KafesAcilir() const { return Dehak.IsValid() && Dehak->Alive() && Dehak->Kalkanda(); }
	ADehak* GetDehak() const { return Dehak.Get(); }
	ASavasNoktasi* GetNokta(ESavasNoktasi Tur) const;
	ACekic* GetCekic() const { return Cekic.Get(); }

	/** Bitmediyse ve sırası geldiyse gösterilecek hedef. */
	TOptional<FSonHedef> Hedef() const;

protected:
	virtual bool DoesSupportWorldType(const EWorldType::Type Type) const override;

private:
	UPROPERTY(Transient) TObjectPtr<USoundBase> Cinlama;
	TWeakObjectPtr<ACekic> Cekic;
	/** Çekici tutan elin kemikleri: el, işaret ve serçe parmağın kökü ile ucu. */
	TArray<FName> ElKemikleri;
	TWeakObjectPtr<ADehak> Dehak;
	TWeakObjectPtr<ASozArkadasi> Esir;
	TWeakObjectPtr<AActor> Isaret;
	TWeakObjectPtr<ATapinak> Tapinak;
	TWeakObjectPtr<ADirectionalLight> Gunes;
	TWeakObjectPtr<APostProcessVolume> Renk;
	TArray<TWeakObjectPtr<ASavasNoktasi>> Noktalar;
	TArray<TWeakObjectPtr<ASozArkadasi>> Arkadaslar;
	TArray<TWeakObjectPtr<ADewGuard>> Dewler;
	TArray<FString> Sozler;
	TArray<FString> Tutulanlar;
	TMap<FString, FString> Yazilar;
	FDelegateHandle GorevKancasi;
	FDelegateHandle BastanKancasi;
	FTimerHandle GecisSaati;
	TFunction<void()> Arada;

	bool bKutsandi = false;
	bool bKurtuldu = false;
	bool bBitti = false;
	bool bGecis = false;
	bool bSavas = false;
	bool bDususGoruldu = false;
	bool bGizli = false;
	int32 Dalga = 0;
	int32 Dusus = 0;
	float Kontrol = 0.f;
	float ZaferSuresi = -1.f;
	float KutsamaSuresi = -1.f;
	float Safak = 0.f;
	FRotator GunesAcisi = FRotator::ZeroRotator;
	float GunesGucu = 0.f;
	FVector KapiYeri = FVector::ZeroVector;
	FVector SavasYeri = FVector::ZeroVector;
	bool bKapiYeri = false;
	bool bSavasYeri = false;
	/** Taş kapının yanına gelecek sıradaki arkadaş; hepsi geldiyse SozSayisi. */
	int32 Siradaki = SozSayisi;
	float ArkadasSuresi = 0.f;

	float YaziSuresi = 0.f;
	FText Yazi;
	TSharedPtr<SWidget> Pencere;

	FString Metin(const TCHAR* Ad) const;
	void Duyur(const FString& Ne, float Sure);
	void Kaydet() const;
	void GorevBitti(const FGorevSatiri& Biten);
	void Bastan();
	void Temizle();
	/** Kawa bir yerden ötekine düz yürüyebilir mi: aynı seviyede ve arada duvar yok. */
	bool Ulasilir(const FVector& Nereden, const FVector& Nereye) const;
	/** Verilen yerden adım adım yürünerek varılan zemin noktaları. Sokakların köşesini de döner. */
	TArray<FVector> Tara(const FVector& Bas) const;
	/** Yürünen yerlerin içinde istenen noktaya en yakın, bu yarıçapta boş olanı. */
	TOptional<FVector> EnYakin(const FVector& Aranan, float Yaricap, TFunctionRef<bool(const FVector&)> Uygun) const;
	/** Orada başka bir arkadaş durmuyor. */
	bool ArkadasUzak(const FVector& P) const;
	void ArkadasGetir();
	void KapiYeriniBul();
	void SavasYeriniBul();
	/** hikaye.json'daki yer. */
	FVector YerOku(const TCHAR* Ad) const;
	/** Kapıdan yürünen yerler; kapı kurulurken bir kez bulunur. */
	TArray<FVector> Yurunen;
	ASavasNoktasi* NoktaKoy(ESavasNoktasi Tur, const FVector& Yer, float Yon);
	ASozArkadasi* ArkadasKoy(const FVector& Zemin, const FVector& Bak, int32 No, const FString& Soz);
	void KapiyiKur();
	void SavasiKur();
	void Gec(const FVector& Yer, float Yon, TFunction<void()> Is);
	void SavasTick(float DeltaTime);
	void DewCagir(int32 Kac);
	void Zafer();
	void IsikAyarla(float DeltaTime);
	TSharedRef<SWidget> PencereKur();
};
