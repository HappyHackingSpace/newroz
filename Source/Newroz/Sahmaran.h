#pragma once

#include "CoreMinimal.h"
#include "Etkilesimli.h"
#include "KitKarakter.h"
#include "Subsystems/WorldSubsystem.h"
#include "Sahmaran.generated.h"

class UZincirGovdesi;

/**
 * Yılanların şahı (#3): belden yukarısı kit karakteri, aşağısı kemik zinciriyle kıvrılan kuyruk.
 * Kuyusunun yanında durur, Kawa yaklaşınca ona döner; sözleri Veri/hikaye.json'daki bölümünden gelir.
 */
UCLASS()
class NEWROZ_API ASahmaran : public AKitKarakter, public IEtkilesimli
{
	GENERATED_BODY()

public:
	ASahmaran();

	virtual void Tick(float DeltaSeconds) override;

	// IEtkilesimli
	virtual FText EtkilesimYazisi() const override;
	virtual void Etkiles(AKawaCharacter* Kawa) override;
	/** Kuyruğunun kıyısından da konuşulur. */
	virtual FVector EtkilesimYeri(const FVector& Kimden) const override;

protected:
	virtual void BeginPlay() override;

private:
	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UZincirGovdesi> Kuyruk;

	TArray<FString> Sozler;
	int32 SozSirasi = 0;
	/** Kuyruk yerde kalır, yalnız gövde döner: kıvrımın dünyadaki yönü. */
	float KuyrukYonu = 0.f;
	float Saat = 0.f;
	float KonusmaSuresi = 0.f;

	void KuyruguOynat();
};

/** Kuyu görevinin sırası gelince Şahmaran'ı kuyusunun yanına koyar (#3); harita dosyasında yeri yok. */
UCLASS()
class NEWROZ_API USahmaranKuyuda : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual bool DoesSupportWorldType(const EWorldType::Type Type) const override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;

private:
	TWeakObjectPtr<ASahmaran> Sahmaran;
	float Bekleme = 1.f;

	void SahmaraniKoy();
	/** Şahmaran kuyu görevi sırası gelince çıkar, sonra hep orada kalır. */
	bool KuyuSirasi() const;
};
