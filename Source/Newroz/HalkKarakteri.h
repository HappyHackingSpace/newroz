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

	void HalayaKatil(bool bKatil, AActor* Merkez);

	/** Newroz ateşi yanınca halkadaki yerine koşar, varınca halaya durur. */
	void AteseGel(AActor* Ates, const FVector& Yer);

	/** Bundan sonra kendi kendine dolaşmaz: işine, çarşıya, evine UGunlukHayat götürür. */
	void RutineBasla();

	/** Konuşmuyor, halayda değil, ateşe koşmuyor: rutini sürebilir. */
	bool RutinSurer() const { return Durum != EDurum::Konus && Durum != EDurum::Halay && Durum != EDurum::AteseKos; }

	/** Evine girince görünmez olur, hiçbir şey hesaplanmaz. */
	void EveGir(bool bGir);
	bool Evde() const { return bEvde; }

	/** İşinin başında ya da oturuyor: konuşurken yerinden kalkmaz, elindekini bırakmaz; halaya, ateşe çağrılmaz. */
	bool bYerlesik = false;

	/** Halaya, ateşe, iş vermeye çağrılabilir mi. */
	bool Musait() const { return !bEvde && !bYerlesik; }

	// IEtkilesimli
	virtual FText EtkilesimYazisi() const override;
	virtual void Etkiles(AKawaCharacter* Kawa) override;

protected:
	virtual void BeginPlay() override;

private:
	enum class EDurum : uint8 { Dolas, Dur, Sohbet, Konus, Halay, AteseKos, Rutin };
	EDurum Durum = EDurum::Dur;
	float DurumSure = 0.f;
	float TakilmaSure = 0.f;
	FVector Merkez = FVector::ZeroVector;
	FVector Yon = FVector::ForwardVector;
	FVector HedefYer = FVector::ZeroVector;
	float SapmaSure = 0.f;
	float SapmaAcisi = 0.f;
	bool bRutin = false;
	bool bEvde = false;
	TWeakObjectPtr<AActor> Muhatap;
	/** Which conversation of Veri/diyaloglar.json this person is in with Kawa, and the line they are on. */
	int32 Talk = INDEX_NONE;
	int32 TalkLine = 0;
	bool MoreToSay() const;

	void YeniYon();
	void DurumaGec(EDurum Yeni, float Sure);
	/** Konuşma ya da halay bitince kaldığı yere döner. */
	void Devam();
};
