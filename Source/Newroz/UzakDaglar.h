#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "UzakDaglar.generated.h"

class UMaterialInterface;

/**
 * Haritanın bittiği yerden ufka kadar uzanan ova ve dağlar: güneybatıda Karacadağ'ın geniş sırtı,
 * kuzeyde karlı Toroslar, güneydoğu alçak ova. Biçimleri gerçek arazinin yükseklik verisinden gelir
 * (Veri/ufuk.r16), uzaklık sıkıştırılmıştır. Gidilemez, yalnız manzara; çarpışması ve gölgesi yok.
 */
UCLASS()
class NEWROZ_API UUzakDaglar : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	UUzakDaglar();

	virtual void OnWorldBeginPlay(UWorld& Dunya) override;

	/** Şehrin ortasından bu yöne (radyan, 0 = doğu, 90° = güney) ve uzaklığa (m) düşen yükseklik (m). */
	static double Yukseklik(double Aci, double Uzaklik);

protected:
	virtual bool DoesSupportWorldType(const EWorldType::Type Tur) const override;

private:
	UPROPERTY()
	TObjectPtr<UMaterialInterface> Malzeme;
};
