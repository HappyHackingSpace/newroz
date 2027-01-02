#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "DicleSuyu.generated.h"

class FBahceArazi;
class UMaterialInterface;
class UProceduralMeshComponent;
class UStaticMesh;

/**
 * Dicle (#136): haritadaki düz mavi şeritlerin yerine akan bir nehir, iki yanına çakıl kıyı, suyun kenarına taş ve kamış kurar.
 * Yol Veri/harita.json → dicle'den, genişlik ve su yüksekliği haritadaki şeritlerden, derinlik arazinin yatağından gelir; harita dosyasına dokunmaz.
 * Şeritlerin çarpışması yerinde kalır, yani suda yürüme eskisi gibidir.
 */
UCLASS()
class NEWROZ_API UDicleSuyu : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	UDicleSuyu();

	virtual void OnWorldBeginPlay(UWorld& Dunya) override;

	/** Su yüzeyinden yatağa, metre; kıyıda eksi. Arazinin dışında nehir ortalama yatağıyla sürer. */
	static double Derinlik(const FBahceArazi& Arazi, const FVector2D& Metre, double Yana, double YariGenislik, double SuMetre);

protected:
	virtual bool DoesSupportWorldType(const EWorldType::Type Tur) const override;

private:
	void KiyiKur(AActor& Nehir, const FBahceArazi& Arazi, double YariGenislik, double SuMetre, double Kopru) const;

	UPROPERTY()
	TObjectPtr<UMaterialInterface> Su;
	UPROPERTY()
	TObjectPtr<UMaterialInterface> Cakil;
	/** İki kaya ve kamış. */
	UPROPERTY()
	TArray<TObjectPtr<UStaticMesh>> Kenardakiler;
};
