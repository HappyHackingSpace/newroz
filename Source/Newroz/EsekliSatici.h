#pragma once

#include "CoreMinimal.h"
#include "Etkilesimli.h"
#include "KitKarakter.h"
#include "EsekliSatici.generated.h"

class UBoxComponent;
class UHayvanGovdesi;
class UStaticMeshComponent;

/**
 * Yüklü eşeğini yularından çekerek caddede gidip gelen satıcı. Arada durup mal satar, sonra yoluna devam eder;
 * eşek onun geçtiği yerden, ip boyu geriden gelir. Kawa E'ye basınca durup Kurmancî bir söz söyler (Türkçesiyle).
 */
UCLASS()
class NEWROZ_API AEsekliSatici : public AKitKarakter, public IEtkilesimli
{
	GENERATED_BODY()

public:
	AEsekliSatici();

	virtual void Tick(float DeltaSeconds) override;

	/** Dolaşacağı yol (cm); sona varınca başa döner. Oyuna konmadan önce verilir. */
	TArray<FVector2D> Yol;

	/** Eşeğin dünyadaki yeri: ayaklarının ortası, yüzü X'e bakar. */
	FTransform EsekYeri() const;

	// IEtkilesimli
	virtual FText EtkilesimYazisi() const override;
	virtual void Etkiles(AKawaCharacter* Kawa) override;

protected:
	virtual void BeginPlay() override;

private:
	enum class EDurum : uint8 { Yuru, Sat, Konus };

	UPROPERTY(VisibleAnywhere, Category = "Satici")
	TObjectPtr<UBoxComponent> EsekGovdesi;
	UPROPERTY(VisibleAnywhere, Category = "Satici")
	TObjectPtr<UHayvanGovdesi> Esek;
	/** Satıcının elinden eşeğin yularına sarkan ip; boğum boğum. */
	UPROPERTY(VisibleAnywhere, Category = "Satici")
	TArray<TObjectPtr<UStaticMeshComponent>> Ip;

	FString Ad;
	EDurum Durum = EDurum::Yuru;
	float DurumSure = 0.f;
	int32 Hedef = 1;
	float TakilmaSure = 0.f;
	/** Önü kapalıyken saptığı yan ve ne kadar daha sapacağı. */
	double Sapma = 0;
	float SapmaSure = 0.f;
	TWeakObjectPtr<AActor> Muhatap;

	/** Satıcının geçtiği yer, eşeğin izleyeceği iz; en eskisi başta. */
	TArray<FVector> Iz;
	/** Eşeğin ön ve arka ayaklarının bastığı yer. */
	FVector EsekOn = FVector::ZeroVector;
	FVector EsekArka = FVector::ZeroVector;
	double EsekHizi = 0;
	double AdimEvresi = 0;
	double Zaman = 0;

	void DurumaGec(EDurum Yeni, float Sure);
	void Yuru(float DeltaSeconds);
	void EsegiYurut(float DeltaSeconds);
	void EsegiDurusla();
	/** Eşek çiziliyor mu ya da çizilebilecek kadar yakında mı? */
	bool Gorunebilir() const;
	/** Bir ayağın iki basışı arasındaki yol (cm), eşeğin o anki hızına göre. */
	double AdimBoyu() const;
	void IpiGer();
	bool OnuAcik(const FVector& Yon) const;
	/** İzin ucundan (satıcıdan) geriye doğru bu kadar uzaktaki nokta. */
	FVector IzdeGeri(double Uzaklik) const;
};
