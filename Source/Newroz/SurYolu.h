#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Subsystems/WorldSubsystem.h"
#include "SurYolu.generated.h"

class UInstancedStaticMeshComponent;

/**
 * Sur üstü yürüyüş yolu. Surları ASurWalls kuruyor; bu aktör onun planını ve SurWall ölçülerini okuyup şunları ekler:
 *  - seçili burçların yakınına yerden sur üstüne çıkan taş merdiven,
 *  - sur üstünden kulelerin mazgallarını aşan basamaklar: köşe burçlarının tepesine inilir, ara kuleler
 *    ve kapılar boydan boya geçilir,
 *  - basamakların dış kenarına, kule tepelerine ve kapı üstüne korkuluk; dışa bakan yerlerde ayrıca
 *    karakteri durduran görünmez engel (zıplayınca da dışarı düşülmesin).
 * Sur içine doğru korkuluk yok; gerçekte de yok, oradan şehre atlanabilir.
 */
UCLASS()
class NEWROZ_API ASurYolu : public AActor
{
	GENERATED_BODY()

public:
	ASurYolu();

	/** Yakınına yerden merdiven konacak burçlar (harita.json disSur sırasıyla; 4 Keçi, 7 Yedi Kardeş, 8 Evli Beden). */
	UPROPERTY(EditAnywhere, Category = "Sur")
	TArray<int32> MerdivenliBurclar = { 4, 7, 8, 11, 12 };

	/** Yerden çıkan merdivenlerin alt ucu ve çıkış yönü (geliştirici komutu newroz.SuraGit için). */
	TArray<FTransform> MerdivenBaslari;

	/** Kapı kulelerinin birkaç metre önünde sur üstü, kapıya bakarak (geliştirici komutu için). */
	TArray<FTransform> KapiUstleri;

	/** Basamakları ve korkulukları baştan kurar. */
	void Kur();

	virtual void OnConstruction(const FTransform& Transform) override;

protected:
	virtual void BeginPlay() override;

	UPROPERTY(VisibleAnywhere, Category = "Sur")
	TObjectPtr<UInstancedStaticMeshComponent> Basamaklar;

	UPROPERTY(VisibleAnywhere, Category = "Sur")
	TObjectPtr<UInstancedStaticMeshComponent> Korkuluklar;

	/** Görünmez; yalnız karakteri durdurur. */
	UPROPERTY(VisibleAnywhere, Category = "Sur")
	TObjectPtr<UInstancedStaticMeshComponent> Engeller;

private:
	/** Merkezi (m, harita düzleminde) verilen, Taban'dan Ust'e kadar kutu. Boyut: boy, en (m). */
	void Kutu(UInstancedStaticMeshComponent* Hangi, const FVector2D& Merkez, double YawDerece, double Boy, double En, double Taban, double Ust);
};

/** SurIci haritasında elle konmuş bir ASurYolu yoksa oyun başlarken bir tane koyar (harita kilitli). */
UCLASS()
class NEWROZ_API USurYoluKurucu : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void OnWorldBeginPlay(UWorld& Dunya) override;

protected:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
};
