#pragma once

#include "CoreMinimal.h"
#include "Etkilesimli.h"
#include "GameFramework/Actor.h"
#include "Subsystems/WorldSubsystem.h"
#include "EtkilesimliNesneler.generated.h"

class UMaterialInstanceDynamic;
class UMaterialInterface;
class USphereComponent;
class UStaticMesh;
class UStaticMeshComponent;

/**
 * Kawa'nın E ile kullandığı küçük nesnelerin ortak yanı: motorun küp, silindir ve küresinden kurulur, zemine oturur,
 * yalnız hareket ederken çalışır.
 */
UCLASS(Abstract)
class NEWROZ_API AEtkilesimliNesne : public AActor, public IEtkilesimli
{
	GENERATED_BODY()

public:
	AEtkilesimliNesne();

	// Yazıyı ve işi her nesne kendisi verir
	virtual FText EtkilesimYazisi() const override PURE_VIRTUAL(AEtkilesimliNesne::EtkilesimYazisi, return FText(););
	virtual void Etkiles(AKawaCharacter* Kawa) override PURE_VIRTUAL(AEtkilesimliNesne::Etkiles, );

protected:
	virtual void BeginPlay() override;

	/** Kawa'nın bulduğu görünmez alan; hiçbir şeyi engellemez. */
	UPROPERTY(VisibleAnywhere, Category = "Nesne")
	TObjectPtr<USphereComponent> Alan;

	UPROPERTY()
	TObjectPtr<UStaticMesh> Kup;

	UPROPERTY()
	TObjectPtr<UStaticMesh> Silindir;

	UPROPERTY()
	TObjectPtr<UStaticMesh> Kure;

	/** Zemin, aktörün yerinden bu kadar ötede ölçülür (nesnenin kendi yeri doluysa). */
	FVector ZeminNoktasi = FVector::ZeroVector;

	/** Boyut metre, yer santimetre. bKati: Kawa içinden geçemez. */
	UStaticMeshComponent* Parca(const TCHAR* Ad, UStaticMesh* Sekil, USceneComponent* Ust, const FVector& Boyut, const FVector& Yer,
		const FLinearColor& Renk, bool bKati = false);

	/** Şehir modeli bu yapıyı zaten içeriyorsa kendi çerçevemiz gizlenir, taşlar üst üste binmez. */
	void YapiyiGizle();

	/** Yalnız şehir modeli yokken görünen parçalar. */
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Yapi;

	/** İki nokta arasında (aktöre göre, cm) başka bir şeyin duvarı var mı? */
	bool DuvarVar(const FVector& Bas, const FVector& Son) const;

private:
	UPROPERTY()
	TObjectPtr<UMaterialInterface> Boya;

	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Parcalar;

	TArray<FLinearColor> Renkler;
};

/** Şahmaran Kuyusu: E ile kova iner, suyla dolup çıkar. İlk seferinde dipten bir fısıltı gelir. */
UCLASS()
class NEWROZ_API AKuyu : public AEtkilesimliNesne
{
	GENERATED_BODY()

public:
	AKuyu();

	virtual void Tick(float DeltaSeconds) override;
	virtual FText EtkilesimYazisi() const override;
	virtual void Etkiles(AKawaCharacter* Kawa) override;
	virtual bool EtkilesimeAcik() const override { return Sure < 0.f; }
	virtual FVector EtkilesimYeri(const FVector& Kimden) const override;

	/** Kovanın yerden yüksekliği (cm). */
	float KovaYuksekligi() const;

protected:
	virtual void BeginPlay() override;

private:
	UPROPERTY() TObjectPtr<USceneComponent> Kova;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> KovaSuyu;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> Ip;
	UPROPERTY() TObjectPtr<USceneComponent> Kol;

	TWeakObjectPtr<AKawaCharacter> Ceken;
	/** Çekiş başlayalı geçen süre; kova duruyorsa eksi. */
	float Sure = -1.f;
	bool bSuyaDegdi = false;
	bool bFisildadi = false;

	void KovayiKoy(float Yukseklik);
};

/** Han kapısı: iki ahşap kanat, E ile Kawa'nın baktığı yöne açılır, yine E ile kapanır. */
UCLASS()
class NEWROZ_API AHanKapisi : public AEtkilesimliNesne
{
	GENERATED_BODY()

public:
	AHanKapisi();

	virtual void Tick(float DeltaSeconds) override;
	virtual FText EtkilesimYazisi() const override;
	virtual void Etkiles(AKawaCharacter* Kawa) override;
	virtual bool EtkilesimeAcik() const override { return FMath::IsNearlyEqual(Aci, HedefAci, 0.5f); }
	virtual FVector EtkilesimYeri(const FVector& Kimden) const override;

	bool Acik() const { return !FMath::IsNearlyZero(HedefAci); }
	/** Handa işi olan mahalleli de açar; kanatlar gelenden uzağa döner. */
	void Ac(const FVector& Gelen);
	float KanatAcisi() const { return Aci; }

protected:
	virtual void BeginPlay() override;

private:
	UPROPERTY() TArray<TObjectPtr<USceneComponent>> Kanatlar;

	float Aci = 0.f;
	float HedefAci = 0.f;

	bool AradaBiriVar() const;
};

/** Çarşıdaki bakır kaplar: E'ye her basışta sıradaki kap çınlar ve sallanır. */
UCLASS()
class NEWROZ_API ABakirKaplar : public AEtkilesimliNesne
{
	GENERATED_BODY()

public:
	ABakirKaplar();

	virtual void Tick(float DeltaSeconds) override;
	virtual FText EtkilesimYazisi() const override;
	virtual void Etkiles(AKawaCharacter* Kawa) override;

private:
	UPROPERTY() TArray<TObjectPtr<USceneComponent>> Kaplar;

	int32 Sira = 0;
	int32 Sallanan = INDEX_NONE;
	float Sure = 0.f;
};

/** Oyun başlarken kuyuyu, han kapısını ve bakır kapları yerlerine koyar. Haritaya elle konmuş olan varsa onu bırakır. */
UCLASS()
class NEWROZ_API UNesneYerlestirici : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void OnWorldBeginPlay(UWorld& Dunya) override;

protected:
	virtual bool DoesSupportWorldType(const EWorldType::Type Tur) const override;
};
