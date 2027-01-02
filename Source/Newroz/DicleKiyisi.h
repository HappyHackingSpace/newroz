#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "DicleKiyisi.generated.h"

class FJsonObject;
class UMaterialInterface;
class UStaticMesh;
class UStaticMeshComponent;
struct FProcMeshTangent;

/**
 * Dicle kıyısı (#103): Fiskaya ve döküldüğü havuz, suyu değirmene taşıyan kemer, çarkı dönen değirmen, iskele,
 * sallanan sandallar ve kelekler, pınar, dereler ve kıyı patikası. Neyin nerede durduğu Veri/dicleKiyisi.json'da;
 * harita dosyasına dokunmaz. Modeller Araclar/dicle_modelleri.py ile Araclar/dicle_kiyisi_kur.py'den.
 */
UCLASS()
class NEWROZ_API UDicleKiyisi : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void OnWorldBeginPlay(UWorld& Dunya) override;
	virtual void Tick(float Gecen) override;
	virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(UDicleKiyisi, STATGROUP_Tickables); }

	/** Bu noktada (metre) patika, dere ya da yapı var mı; çayır buraya ot dikmez. */
	bool Kapali(const FVector2D& Metre) const;

	/** Kıyının bütün parçaları bu aktörde; zemine bakan ışınlar onu atlar. */
	const AActor* Aktor() const { return Tutucu; }

protected:
	virtual bool DoesSupportWorldType(const EWorldType::Type Tur) const override;

private:
	struct FCark
	{
		TWeakObjectPtr<USceneComponent> Parca;
		/** Derece/saniye. */
		double Hiz = 0.0;
	};

	struct FYuzen
	{
		TWeakObjectPtr<USceneComponent> Parca;
		FVector Yer = FVector::ZeroVector;
		double Yon = 0.0;
		/** Santimetre ve derece. */
		double Salinim = 0.0;
		double Yatis = 0.0;
		/** Tekneler aynı anda aynı yöne yatmasın. */
		double Evre = 0.0;
	};

	struct FSerit
	{
		TArray<FVector2D> Yol;
		/** Ortadan kenara, metre. */
		double Yari = 0.0;
		FBox2D Sinir = FBox2D(ForceInit);
	};

	UStaticMeshComponent* Koy(const FJsonObject& Kayit, bool bHareketli);
	/** Zemini izleyen şerit: patika ya da dere. Kat genişliğin çarpanı; birden büyükse şerit başkasının altlığıdır. */
	void Ser(const FJsonObject& Kayit, UMaterialInterface* Malzeme, bool bDere, double Kat = 1.0);
	void Yuzey(const TArray<FVector>& Koseler, const TArray<int32>& Ucgenler, const TArray<FVector>& Normaller, const TArray<FVector2D>& UV,
		const TArray<FLinearColor>& Renkler, const TArray<FProcMeshTangent>& Tegetler, UMaterialInterface* Malzeme);
	void Taslar(const FSerit& Serit);
	bool Zemin(const FVector2D& Metre, FVector& Yer, FVector& Normal) const;

	UPROPERTY()
	TObjectPtr<AActor> Tutucu;

	TArray<FCark> Carklar;
	TArray<FYuzen> Yuzenler;
	TArray<FSerit> Seritler;
	TArray<FBox2D> Otsuz;
	double Sure = 0.0;
};
