#pragma once

#include "CoreMinimal.h"
#include "Etkilesimli.h"
#include "GameFramework/Actor.h"
#include "NewrozAtesi.generated.h"

class UCapsuleComponent;
class UInstancedStaticMeshComponent;
class UMaterialInstanceDynamic;
class UPointLightComponent;
class UStaticMesh;
class UStaticMeshComponent;

/**
 * Newroz ateşi: odun yığını, alev, duman, kıvılcım ve titreyen ışık.
 * Kawa yanına gelip E'ye basınca yanar; çevredeki halk ateşin etrafına toplanıp halaya durur.
 * Boyut 1 küçük bir ateş, 2-3 Keçi Burcu'ndaki büyük ateş. bYanik açıksa baştan yanıyor gelir.
 * Telefonda da çalışsın diye duman ve kıvılcım CPU'da, az sayıda parçayla yürüyor.
 */
UCLASS()
class NEWROZ_API ANewrozAtesi : public AActor, public IEtkilesimli
{
	GENERATED_BODY()

public:
	ANewrozAtesi();

	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void Tick(float DeltaSeconds) override;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ates", meta = (ClampMin = "0.3", ClampMax = "5"))
	float Boyut = 1.6f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ates")
	bool bYanik = false;

	/** Oyun başlarken altındaki zemine (burçta burcun tepesine) kendisi otursun. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ates")
	bool bZemineOtur = true;

	/** Boyut 1 iken ışığın şiddeti. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ates")
	float IsikSiddeti = 60.f;

	/** Ateş yanınca bu kadar yakındaki halk toplanır (cm). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ates")
	float CagirmaYaricapi = 4000.f;

	UFUNCTION(BlueprintCallable, Category = "Ates")
	void Yak();

	/** Çevresindeki halay halkasını kurar, varsa dokunmaz. Halkanın ortası bu kişinin durduğu yöne bakar. */
	void HalkayiKur(int32 Kisi, const AActor& Yandaki);

	// IEtkilesimli
	virtual FText EtkilesimYazisi() const override;
	virtual void Etkiles(AKawaCharacter* Kawa) override;

protected:
	virtual void BeginPlay() override;

private:
	struct FKivilcim { FVector Yer; FVector Hiz; float Omur; float Sure; };
	struct FDuman { FVector Yer; float Omur; float Sure; float Kayma; };

	UPROPERTY(VisibleAnywhere, Category = "Ates")
	TObjectPtr<UCapsuleComponent> Engel;

	UPROPERTY(VisibleAnywhere, Category = "Ates")
	TObjectPtr<UPointLightComponent> Isik;

	UPROPERTY(VisibleAnywhere, Category = "Ates")
	TObjectPtr<UInstancedStaticMeshComponent> Kivilcimlar;

	UPROPERTY(VisibleAnywhere, Category = "Ates")
	TObjectPtr<UInstancedStaticMeshComponent> Dumanlar;

	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Alevler;

	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Odunlar;

	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Taslar;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UMaterialInstanceDynamic>> AlevRenkleri;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> OdunRengi;

	TArray<FKivilcim> KivilcimVeri;
	TArray<FDuman> DumanVeri;
	float Guc = 0.f;
	float Zaman = 0.f;

	void Yerlestir();
	void ZemineOtur();
	void KivilcimDogur(FKivilcim& K) const;
	void HalkiTopla();
};
