#pragma once

#include "CoreMinimal.h"
#include "BahceArazi.h"
#include "Subsystems/WorldSubsystem.h"
#include "Koyler.generated.h"

/** Veri/koyler.json: sur dışındaki köyler, çoban obaları ve sürüler. Ölçüler plan metresi. */
struct NEWROZ_API FKoyPlani
{
	struct FYer
	{
		FString Model;
		FVector2D Metre = FVector2D::ZeroVector;
		/** Kapının baktığı yan, radyan: 0 güney, artan değer doğuya döner. */
		double Yon = 0.0;
	};

	struct FAgac
	{
		FString Tur;
		FVector2D Metre = FVector2D::ZeroVector;
		double Boy = 1.0;
	};

	struct FYerlesim
	{
		FString Ad;
		FVector2D Merkez = FVector2D::ZeroVector;
		double Yaricap = 0.0;
		int32 Halk = 0;
		TArray<FVector2D> Yol;
		TArray<FYer> Evler;
		TArray<FYer> Esyalar;
		TArray<FAgac> Agaclar;
		/** Kuru taş duvarların geçtiği noktalar. */
		TArray<TArray<FVector2D>> Duvarlar;
		bool bOba = false;
	};

	struct FSuru
	{
		FString Ne;
		int32 Koyun = 0;
		int32 Koc = 0;
		int32 Kuzu = 0;
		int32 Keci = 0;
		double Yaricap = 0.0;
		TArray<FVector2D> Duraklar;
	};

	TArray<FYerlesim> Yerlesimler;
	TArray<FSuru> Suruler;

	bool Oku();
	/** Evin ya da çadırın kapladığı dairenin yarıçapı, metre. */
	static double Kaplar(const FString& Model);
	/** Köy yolunun genişliği, metre. */
	static constexpr double YolGenisligi = 3.0;
};

/**
 * Sur dışındaki köyler ve çoban obaları (#105): moloz bazalt ve kerpiç evler, avlu duvarları, kara çadırlar, ağıllar.
 * Modeller Araclar/koy_modelleri.py'den gelir, yerleri Veri/koyler.json'dan. Haritaya dokunmaz, oyun açılırken kurulur.
 * Kawa yaklaşınca köylüler gelir, uzaklaşınca kaldırılır. Yollarını ve ağaçlarını HevselBahceleri çizer.
 */
UCLASS()
class NEWROZ_API UKoyler : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void OnWorldBeginPlay(UWorld& Dunya) override;
	virtual void Tick(float Gecen) override;
	virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(UKoyler, STATGROUP_Tickables); }

protected:
	virtual bool DoesSupportWorldType(const EWorldType::Type Tur) const override;

private:
	struct FKoy
	{
		FVector2D Merkez;
		double Yaricap;
		int32 Halk;
		bool bGeldi = false;
		TArray<TWeakObjectPtr<AActor>> Kisiler;
	};

	void Kur(const FKoyPlani::FYerlesim& Yer);
	void Halk(FKoy& Koy, bool bGelsin);

	UPROPERTY()
	TObjectPtr<AActor> Tutucu;

	FBahceArazi Arazi;
	TArray<FKoy> Koyler;
	float Bakis = 0.f;
};
