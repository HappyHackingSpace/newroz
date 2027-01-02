#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "EldekiEsya.generated.h"

class UInstancedStaticMeshComponent;
class USkeletalMeshComponent;
class UStaticMesh;
class UStaticMeshComponent;

/**
 * Halkın elinde taşıdığı baston, çoban değneği ya da tespih (#91). Hazır hareketlerde eller boş olduğundan, hareket
 * hesaplandıktan sonra kol ele göre yeniden bükülür: el sapı kavrar, değneğin ucu adım boyunca yerde aynı noktada kalır.
 * Tespihin taneleri ipe dizilidir, elin hareketiyle sallanır; duran kişi taneleri birer birer çeker.
 * Elin başka işte olduğu hareketlerde (halay, oturma) eşya görünmez, kol hazır hareketinde kalır.
 */
UCLASS()
class NEWROZ_API UEldekiEsya : public UActorComponent
{
	GENERATED_BODY()

public:
	/** Kisi'ye Ad'lı eşyayı verir; Govde halkın hareketini oynatan modeldir. Model yoksa null. */
	static UEldekiEsya* Ver(AActor& Kisi, USkeletalMeshComponent& Govde, const FString& Ad, const FString& Klasor, const TStaticArray<FLinearColor, 3>& Renkler);

	/** Bu hareket oynarken eşya elde mi. */
	static bool ElBos(const FString& HareketAdi);

	/** Değneğin yerdeki ucu (dünya); tespihte sıfır. */
	FVector Uc() const { return Ucu; }
	bool Gorunur() const { return bGorunur; }

protected:
	virtual void OnComponentDestroyed(bool bDestroyingHierarchy) override;

private:
	/** Bir kolun kemikleri ve sapı kavrayan elin duruşu. */
	struct FKol
	{
		int32 Ust = INDEX_NONE;
		int32 Alt = INDEX_NONE;
		int32 El = INDEX_NONE;
		int32 Isaret = INDEX_NONE;
		/** Duruş pozunda elin dönüşü; parmakların ve başparmağın yönü. */
		FQuat ElDonusu = FQuat::Identity;
		FQuat Yonler = FQuat::Identity;
		/** Avucun ortası, ele göre. */
		FVector Avuc = FVector::ZeroVector;
		/** Kapalı parmaklar: kemik ve üstüne göre yeri. */
		TArray<TPair<int32, FTransform>> Parmaklar;
	};

	bool Kur(USkeletalMeshComponent& Govde, const FString& Ad, const FString& Klasor, const TStaticArray<FLinearColor, 3>& Renkler);
	void KoluOku(const TCHAR* Yan, const TCHAR* YumrukHareketi);
	void HareketBitti();
	void Degnek(TArray<FTransform>& Kemikler, float Sure, bool bYuruyor, float Evre, float Tur);
	void Tespih(TArray<FTransform>& Kemikler, float Sure, bool bDuruyor);
	void KoluBuk(TArray<FTransform>& Kemikler, const FVector& ElYeri, const FQuat& ElYonu, const FVector& Dirsek, float Pay) const;
	FVector Zemin(const FVector& Yer) const;
	void Goster(bool bGoster);

	UPROPERTY(Transient)
	TObjectPtr<USkeletalMeshComponent> Mesh;

	/** Değnek ya da tespihin imamesi. */
	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> Esya;

	UPROPERTY(Transient)
	TObjectPtr<UInstancedStaticMeshComponent> Taneler;

	FKol Kol;
	FDelegateHandle Bag;
	double SonZaman = -1.0;
	bool bGorunur = true;
	bool bTespih = false;
	bool bBaston = false;
	float Pay = 0.f;

	FVector Ucu = FVector::ZeroVector;
	FVector AdimBasi = FVector::ZeroVector;
	float Adim = -1.f;
	float SonEvre = 0.f;

	/** Tespihin ipi: kapalı bir halka; ilk düğüm parmağın üstünde durur. Sonuncusu imamenin ucu. */
	TArray<FVector> Ip;
	TArray<FVector> EskiIp;
	float Cekilen = 0.f;
	float CekmeSuresi = 0.f;
};
