#pragma once

#include "CoreMinimal.h"
#include "Etkilesimli.h"
#include "KitKarakter.h"
#include "Yuz.h"
#include "HalkKarakteri.generated.h"

/**
 * Sur İçi halkı: sokaklarda dolaşır, durup soluklanır, bazıları sohbet eder.
 * Kawa yaklaşıp E'ye basınca ona döner ve Kurmancî bir söz söyler (Türkçesiyle).
 * Kawa halay çekince yakındakiler de katılır. Adları Veri/isimler.json'dan gelir.
 */
UCLASS()
class NEWROZ_API AHalkKarakteri : public AKitKarakter, public IEtkilesimli
{
	GENERATED_BODY()

public:
	AHalkKarakteri();

	virtual void Tick(float DeltaSeconds) override;

	/** Kadın kıyafeti mi (ad seçimi için). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Halk")
	bool bKadin = false;

	/** Yaşı: yüzünü, boyunu ve duruşunu belirler. Rastgele kalırsa oyun başlarken bir yetişkin yaşı seçilir. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Halk")
	EYas Yas = EYas::Rastgele;

	/** Yerinde durup sohbet eden biri mi (dolaşmaz). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Halk")
	bool bSohbetci = false;

	/** Dolaşırken bu noktadan en fazla bu kadar uzaklaşır (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Halk")
	float DolasmaYaricapi = 3000.f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Halk")
	FString Ad;

	void HalayaKatil(bool bKatil, AActor* Merkez);

	/** Newroz ateşi yanınca halkadaki yerine koşar, varınca halaya durur. */
	void AteseGel(AActor* Ates, const FVector& Yer);

	// IEtkilesimli
	virtual FText EtkilesimYazisi() const override;
	virtual void Etkiles(AKawaCharacter* Kawa) override;

protected:
	virtual void BeginPlay() override;

private:
	enum class EDurum : uint8 { Dolas, Dur, Sohbet, Konus, Halay, AteseKos };
	EDurum Durum = EDurum::Dur;
	float DurumSure = 0.f;
	float TakilmaSure = 0.f;
	FVector Merkez = FVector::ZeroVector;
	FVector Yon = FVector::ForwardVector;
	FVector HedefYer = FVector::ZeroVector;
	float SapmaSure = 0.f;
	float SapmaAcisi = 0.f;
	TWeakObjectPtr<AActor> Muhatap;
	/** Which conversation of Veri/diyaloglar.json this person is in with Kawa, and the line they are on. */
	int32 Talk = INDEX_NONE;
	int32 TalkLine = 0;
	bool MoreToSay() const;

	/** Hazır kitin yerine kıyafet kataloğundan (#90) rastgele bir takım giyer. */
	void YoreselGiyin();
	/** Boyu uzatıp kısaltır, ayakları yerde kalır. */
	void Boyla(float Boy);
	void YeniYon();
	void DurumaGec(EDurum Yeni, float Sure);
};
