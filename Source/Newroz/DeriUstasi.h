#pragma once

#include "CoreMinimal.h"
#include "Etkilesimli.h"
#include "GameFramework/Actor.h"
#include "GameFramework/SaveGame.h"
#include "HalkKarakteri.h"
#include "Subsystems/WorldSubsystem.h"
#include "DeriUstasi.generated.h"

class ACharacter;
class UStaticMeshComponent;

/** Sancağın hazırlanışı (#48): sırayla deri, kök boya ve mızrak sapı bulunur, ustaya götürülür. */
UENUM()
enum class ESancakAdimi : uint8
{
	/** Usta ile henüz konuşulmadı. */
	Baslamadi,
	Deri,
	Boya,
	Sap,
	/** Üçü de tamam, ustaya dönülecek. */
	Teslim,
	Bitti
};

/** Yan görevin kaydı (Saved/SaveGames/DeriUstasi.sav). */
UCLASS()
class NEWROZ_API USancakKaydi : public USaveGame
{
	GENERATED_BODY()

public:
	UPROPERTY()
	ESancakAdimi Adim = ESancakAdimi::Baslamadi;
};

/** Demirhanenin önünde duran Deri Ustası. Onunla konuşmak yan görevi başlatır ve bitirir. */
UCLASS()
class NEWROZ_API ADeriUstasi : public AHalkKarakteri
{
	GENERATED_BODY()

public:
	ADeriUstasi();

	virtual void Etkiles(AKawaCharacter* Kawa) override;

protected:
	virtual void BeginPlay() override;
};

/** Yerde duran görev malzemesi: deri, kök boya ya da mızrak sapı. E ile alınır. */
UCLASS()
class NEWROZ_API ASancakMalzemesi : public AActor, public IEtkilesimli
{
	GENERATED_BODY()

public:
	ASancakMalzemesi();

	virtual void Tick(float DeltaSeconds) override;
	virtual FText EtkilesimYazisi() const override;
	virtual void Etkiles(AKawaCharacter* Kawa) override;

	/** Hangi malzeme olduğunu seçer ve parçalarını kurar. */
	void Kur(ESancakAdimi YeniTur);
	ESancakAdimi GetTur() const { return Tur; }

private:
	ESancakAdimi Tur = ESancakAdimi::Deri;

	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Isaret;

	UPROPERTY()
	TArray<TObjectPtr<UObject>> Varliklar;
};

/** Hazır sancak: oyuncunun sırtında, direğe bağlı deri önlük. */
UCLASS()
class NEWROZ_API ASancak : public AActor
{
	GENERATED_BODY()

public:
	ASancak();

	/** Karakterin sırtına takar; adımlarıyla birlikte sallanır. */
	void Tak(ACharacter* Tasiyan);

protected:
	virtual void BeginPlay() override;

private:
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Parcalar;

	UPROPERTY()
	TArray<TObjectPtr<UObject>> Varliklar;
};

/**
 * Yan görevin kendisi. İlk ana görev (Deri Ustası ile buluş) bitince usta iş verir; ana görev zincirine dokunmaz.
 * Görevler baştan başlatılınca bu da sıfırlanır.
 */
UCLASS()
class NEWROZ_API USancakGorevi : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void OnWorldBeginPlay(UWorld& Dunya) override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(USancakGorevi, STATGROUP_Tickables); }

	ESancakAdimi GetAdim() const { return Adim; }
	/** Usta ile konuşuldu: ustanın söyleyeceği söz döner, gerekiyorsa görev ilerler. */
	FText UstaylaKonus();
	void MalzemeAlindi(ESancakAdimi Tur);

	/** Ekrandaki satır, ör. "Deri bul · Hevsel tabakhanesi · 120 m"; gösterilecek bir şey yoksa boş. */
	FText Durum(const AActor* Kimden) const;

	static FText MalzemeAdi(ESancakAdimi Tur);

protected:
	virtual bool DoesSupportWorldType(const EWorldType::Type Tur) const override;

private:
	ESancakAdimi Adim = ESancakAdimi::Baslamadi;
	TWeakObjectPtr<ADeriUstasi> Usta;
	TWeakObjectPtr<ASancakMalzemesi> Malzeme;
	TWeakObjectPtr<ASancak> Sancak;
	float Sayac = 0.f;

	bool IlkGorevBitti() const;
	void AdimaGec(ESancakAdimi Yeni);
	void DunyayiKur();
	/** Verilen yerin (m, plan) zemini; üstü örtülü yerde çatı değil, altındaki zemin. */
	FVector Zemin(const FVector2D& Plan) const;
};
