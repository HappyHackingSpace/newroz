#pragma once

#include "CoreMinimal.h"
#include "BirdDrawer.h"
#include "Subsystems/WorldSubsystem.h"
#include "YoreKuslari.generated.h"

/**
 * Yörenin güvercin dışındaki kuşları (#45): yuvasında ve havada leylek, surların çevresinde ebabil,
 * Dicle'nin kıyısında küçük akbalıkçıl, suyunda çamurcun. Yerler Veri/kuslar.json'da; harita dosyasına dokunulmaz.
 */
UCLASS()
class NEWROZ_API UYoreKuslari : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void OnWorldBeginPlay(UWorld& Dunya) override;
	virtual void Tick(float Saniye) override;
	virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(UYoreKuslari, STATGROUP_Tickables); }

protected:
	virtual bool DoesSupportWorldType(const EWorldType::Type Tur) const override;

private:
	/** Yuvada duran leylek. */
	struct FYuvadaki
	{
		FTransform Yer;
		double Faz = 0;
	};

	/** Hiç konmadan dönen kuş: leylek ya da ebabil. */
	struct FDonen
	{
		FVector Orta = FVector::ZeroVector;
		FVector2D Yaricap = FVector2D::ZeroVector;
		double Hiz = 0;
		double Aci = 0;
		double Faz = 0;
		bool bEbabil = false;
		double Yatis = 0;
	};

	struct FBalikcil
	{
		TArray<FVector> Duraklar;
		int32 Durak = 0;
		FVector Yer = FVector::ZeroVector;
		FVector Nereden = FVector::ZeroVector;
		FVector2D Hedef = FVector2D::ZeroVector;
		double Yon = 0;
		double Adim = 0;
		/** Bulunduğu işte geçen süre ve o işin süresi (saniye). */
		double Saat = 0;
		double Sure = 3;
		enum class EIs : uint8 { Bekliyor, Yuruyor, Avlaniyor, Ucuyor } Is = EIs::Bekliyor;
	};

	struct FOrdek
	{
		FVector2D Orta = FVector2D::ZeroVector;
		double Yaricap = 0;
		double Su = 0;
		FVector2D Yer = FVector2D::ZeroVector;
		FVector2D Hedef = FVector2D::ZeroVector;
		double Yon = 0;
		double Hiz = 0;
		double Bekle = 0;
		double Faz = 0;
		bool bDisi = false;
		/** Kendi çizicisindeki sırası. */
		int32 Sira = 0;
	};

	void Kur(UWorld& Dunya, const class FJsonObject& Veri);
	FBirdPose Don(FDonen& Kus, double Saniye) const;
	FBirdPose Yuvada(const FYuvadaki& Kus) const;
	FBirdPose Avlan(FBalikcil& Kus, const FVector& Oyuncu, double Saniye);
	FBirdPose Yuz(FOrdek& Kus, const FVector& Oyuncu, double Saniye);

	TArray<FYuvadaki> Yuvadakiler;
	TArray<FDonen> Donenler;
	TArray<FBalikcil> Balikcillar;
	TArray<FOrdek> Ordekler;
	double Zaman = 0;
	/** Planın su seviyesi (cm). */
	double SuYuksekligi = 0;
	FRandomStream Rastgele{45};

	/** Yuvadakiler başta, süzülenler arkalarında. */
	UPROPERTY()
	FBirdDrawer Leylekler;
	UPROPERTY()
	FBirdDrawer Ebabiller;
	UPROPERTY()
	FBirdDrawer Akbalikcillar;
	UPROPERTY()
	FBirdDrawer Erkekler;
	UPROPERTY()
	FBirdDrawer Disiler;
};
