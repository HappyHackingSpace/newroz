#pragma once

#include "CoreMinimal.h"
#include "Etkilesimli.h"
#include "KitKarakter.h"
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

	/** Yerinde durup sohbet eden biri mi (dolaşmaz). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Halk")
	bool bSohbetci = false;

	/** Dolaşırken bu noktadan en fazla bu kadar uzaklaşır (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Halk")
	float DolasmaYaricapi = 3000.f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Halk")
	FString Ad;

	/** Merkez verilirse onun halkasındaki yerine yürüyüp el ele tutuşur, verilmezse olduğu yerde oynar. */
	void HalayaKatil(bool bKatil, AActor* Merkez);
	/** Halkaya girer mi; davul zurna çalan yerinde kalır. */
	virtual bool HalkayaGirer() const { return true; }

	/** Newroz ateşi yanınca halkadaki yerine koşar, varınca halaya durur. */
	void AteseGel(AActor* Ates);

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
	float SapmaSure = 0.f;
	float SapmaAcisi = 0.f;
	TWeakObjectPtr<AActor> Muhatap;
	/** Which conversation of Veri/diyaloglar.json this person is in with Kawa, and the line they are on. */
	int32 Talk = INDEX_NONE;
	int32 TalkLine = 0;
	bool MoreToSay() const;

	void YeniYon();
	void DurumaGec(EDurum Yeni, float Sure);
};
