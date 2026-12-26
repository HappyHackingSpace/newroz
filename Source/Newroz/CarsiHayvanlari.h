#pragma once

#include "CoreMinimal.h"
#include "HayvanGovdesi.h"
#include "Subsystems/WorldSubsystem.h"
#include "CarsiHayvanlari.generated.h"

class AEsekliSatici;
class FJsonObject;

/**
 * Çarşının kedileri ve yüklü eşekleri. Haritaya konmaz: oyun başlayınca Veri/harita.json'daki yolların çevresinde
 * dam ve duvar dibi aranır, kediler bulunan yerlere, eşekli satıcılar iki ana caddeye konur.
 * Kedi yatar, oturur, arada kalkıp gezinir; Kawa yaklaşınca kaçar, alçak bir yer bulursa üstüne sıçrar,
 * ortalık sakinleşince yerine döner.
 */
UCLASS()
class NEWROZ_API UCarsiHayvanlari : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void OnWorldBeginPlay(UWorld& World) override;
	virtual void Tick(float DeltaSeconds) override;
	virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(UCarsiHayvanlari, STATGROUP_Tickables); }

	enum class EKediHali : uint8 { Yat, Otur, Gezin, Kac, Sicra };

	struct FKedi
	{
		EKediHali Hal = EKediHali::Yat;
		FVector Yer = FVector::ZeroVector;
		/** Yattığı yer ve baktığı yön; kaçtıktan sonra buraya döner. */
		FVector Yuva = FVector::ZeroVector;
		double Yon = 0;
		double YuvaYonu = 0;
		FVector2D Hedef = FVector2D::ZeroVector;
		FVector SicrayisBasi = FVector::ZeroVector;
		FVector SicrayisSonu = FVector::ZeroVector;
		double Sure = 0;
		/** Kaçarken yön yenilemeye, gezinirken vazgeçmeye kalan süre. */
		double Karar = 0;
		double Hiz = 0;
		double Evre = 0;
		double Zaman = 0;
		int32 Arayis = 0;
		bool bDamda = false;
		FHayvanDurusu Durus;
	};

	const TArray<FKedi>& GetKediler() const { return Kediler; }
	const TArray<TWeakObjectPtr<AEsekliSatici>>& GetSaticilar() const { return Saticilar; }

protected:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

private:
	struct FYol
	{
		FVector2D Bas;
		FVector2D Son;
		double Genislik;
	};

	/** Kedilerin modelleri, Kediler ile aynı sırada; hepsi bu aktörde durur. */
	UPROPERTY()
	TArray<TObjectPtr<UHayvanGovdesi>> Govdeler;
	UPROPERTY()
	TObjectPtr<AActor> Tutan;

	TArray<FYol> Yollar;
	FVector2D DortYol = FVector2D::ZeroVector;
	TArray<FKedi> Kediler;
	TArray<TWeakObjectPtr<AEsekliSatici>> Saticilar;
	FRandomStream Rastgele{ 639 };

	bool PlaniOku();
	void KedileriKoy();
	void SaticilariKoy();
	/** Yon'e en yakın, gövdesi ve kuyruğu bir yere girmeden uzanabileceği yön; yoksa false. */
	bool SigdigiYon(const FVector& Yer, double& Yon) const;
	void KediEkle(const FVector& Yer, double Yon, bool bDamda);
	void KediyiYurut(FKedi& Kedi, const FVector* Kacilan, double DeltaSeconds);
	/** İstenen yöne en yakın, önü açık yönü bulup Hedef'i oraya koyar; hiçbir yan açık değilse false. */
	bool YonSec(FKedi& Kedi, const FVector2D& Istenen) const;
	/** Yuvaya dümdüz ya da köşeleri dolanarak; yolu bulamadıkça Arayis artar. */
	void YuvayaYonel(FKedi& Kedi) const;
	bool SicrayacakYerBul(FKedi& Kedi, const FVector& Kacilan);
	/** Kedinin bir adım ötesi: önü açık ve basılacak yer varsa zemini verir. */
	bool Basabilir(const FVector& Yer, const FVector2D& Sonraki, FVector& Zemin) const;
	/** Kedinin modelini yerine ve duruşuna getirir. */
	void Yerlestir(int32 Sira);
	void Durusla(FKedi& Kedi, const FVector* Bakilan, double DeltaSeconds) const;
	/** Basılacak zemini bulur; üstünde çarpışması olmayan bir levha görünüyorsa onun üstünü verir. */
	bool Zemin(const FVector2D& Yer, double Ust, double Alt, FHitResult& Vurus) const;

	/**
	 * Çarpışması olmayan ama görünen kutular: ince dam levhaları, korkuluklar, silmeler. Işınlar bunları bulmaz;
	 * bilinmezse kedi damın içine gömülür. 10 m'lik karelere ayrılır.
	 */
	TArray<FTransform> Suslar;
	TMap<FIntPoint, TArray<int32>> SusKareleri;
	void SusleriTopla();
	bool SusunIcinde(const FVector& Nokta) const;
};
