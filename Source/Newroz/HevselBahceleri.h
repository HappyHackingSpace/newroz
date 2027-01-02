#pragma once

#include "CoreMinimal.h"
#include "BahceArazi.h"
#include "Subsystems/WorldSubsystem.h"
#include "HevselBahceleri.generated.h"

class FJsonObject;
class UHierarchicalInstancedStaticMeshComponent;
class UStaticMesh;

/**
 * Hevsel Bahçeleri ve sur dışındaki kır (#287): kavaklıklar, meyvelikler, aralarından ark geçen bostan parselleri;
 * tepelerde ekin, sürülmüş tarla, meşe, alıç, geven ve bazalt taşları. Şehirdeki avluların ağaçları da buradan gelir.
 * Yolların ve açıklıkların yeri Veri/hevsel.json'da, modeller Araclar/bahce_modelleri.py ve bahce_kur.py'den.
 * Harita dosyasına dokunmaz: her şey oyun açılırken hep aynı tohumla kurulur, sg.FoliageQuality ile seyrelir.
 */
UCLASS()
class NEWROZ_API UHevselBahceleri : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void OnWorldBeginPlay(UWorld& Dunya) override;
	virtual void Tick(float Gecen) override;
	virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(UHevselBahceleri, STATGROUP_Tickables); }

	/** Bu noktada (metre) bostan, tarla, ark ya da yol var mı; çayır buraya ot dikmez. */
	bool Kapali(const FVector2D& Metre) const;

protected:
	virtual bool DoesSupportWorldType(const EWorldType::Type Tur) const override;

private:
	/** Zemine serilen örtüler; sıra Araclar/bahce_kur.py'deki malzemelerle aynı. */
	enum class EOrtu : uint8 { Surulu, Sebze, Ekin, Cimen, Taslik, Yol, Ark, Su, Sayi };

	/** Dikilen modeller; adlar HevselBahceleri.cpp'de. */
	enum class EBitki : uint8 { Kavak1, Kavak2, Sogut, Meyve1, Meyve2, Dut, Mese, Alic, Cali, Geven, Kamis, UzunOt, Marul, Sogan, Yesillik, Kaya1, Kaya2, Sayi };

	/** Aynı örtüden, aynı bölgedeki yüzeyler tek parça çizilir. */
	struct FYuzey
	{
		TArray<FVector> Kose;
		TArray<FVector> Normal;
		TArray<FVector2D> UV;
		TArray<FLinearColor> Renk;
		TArray<FVector> Teget;
		TArray<int32> Ucgen;
	};

	/** Parselin köşeleri: iki yönde 0-1 arası bir noktayı yere çevirir. */
	using FYer = TFunctionRef<FVector2D(double, double)>;

	void SinirlariKur(const FJsonObject& Bahce);
	void Isaretle(TBitArray<>& Harita, const FVector2D& Metre, double Yaricap);
	void HatIsaretle(TBitArray<>& Harita, const TArray<FVector2D>& Hat, double Yaricap);
	bool Dolu(const TBitArray<>& Harita, const FVector2D& Metre) const;

	void Kur();
	void Kaldir();
	void Vadi(int32 Taraf, double Bas, double Son, bool bBostan, FRandomStream& Sans);
	void Bostan(FYer Yer, double En, double Boy, FRandomStream& Sans);
	void Kir(FRandomStream& Sans);
	void Avlular(FRandomStream& Sans);

	/** Köşeleri araziye oturan bir örtü parçası; kenarları tırtıklı biter. En ve Boy metre. */
	void Ser(EOrtu Ortu, FYer Yer, double En, double Boy, double Adim, double Ton, double Yukari, bool bYuvarlak = false);
	/** Hat boyunca enine kesiti olan şerit: yol ve ark. Kesit: ortadan uzaklık ve yerden yükseklik, metre. */
	void Serit(EOrtu Ortu, const TArray<FVector2D>& Hat, TConstArrayView<FVector2D> Kesit);
	FYuzey& Yuzey(EOrtu Ortu, const FVector2D& Metre);
	bool Dik(EBitki Bitki, const FVector2D& Metre, double Olcek, FRandomStream& Sans);
	/** Sıra halinde ağaç: iki uç arasında Aralik metrede bir. */
	void Sira(EBitki Bitki, const FVector2D& A, const FVector2D& B, double Aralik, FRandomStream& Sans);

	UPROPERTY()
	TObjectPtr<AActor> Tutucu;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMesh>> Modeller;

	FBahceArazi Arazi;
	/** Bir metrelik kareler: hiçbir şey dikilmeyen yerler ve bahçenin toprağını ya da yolunu örttüğü yerler. */
	TBitArray<> Yasak;
	TBitArray<> Ekili;
	/** Dicle kıyısının dereleri: toprak yol burada kesilir, su üstünden akar. */
	TBitArray<> Dere;
	int32 Kare = 0;

	TArray<TArray<FVector2D>> Yollar;
	TArray<double> YolGenisligi;
	TArray<FVector2D> Ucus;
	double UcusYari = 0.0;
	double UcusBoyu = 0.0;
	FVector2D Kiyi = FVector2D::ZeroVector;
	FVector2D Uc = FVector2D::ZeroVector;
	int32 Tohum = 0;

	/** Avlu ağaçlarının yeri ve boyu; haritadaki top biçimli taçlardan okunur. */
	TArray<FVector4> AvluAgaclari;
	/** Köylerin ağaçları: türü; yeri (metre) ve boyu. */
	TArray<TPair<EBitki, FVector>> KoyAgaclari;
	TMap<FIntVector, FYuzey> Yuzeyler;
	TArray<TArray<FTransform>> Dikilen;

	/** Kurulurken geçerli olan sg.FoliageQuality; kurulmadıysa -1. */
	int32 Kalite = -1;
	bool bHazir = false;
	float Bakis = 0.f;
};
