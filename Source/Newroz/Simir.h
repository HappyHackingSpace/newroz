#pragma once

#include "Components/PoseableMeshComponent.h"
#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "Simir.generated.h"

class ASahneKisisi;
class USoundBase;
struct FGorevSatiri;

/** Sîmir'in o anki duruşu. Açılar derece. */
struct FSimirDurusu
{
	/** Kanat vuruşunun yeri, tur olarak: 0'dan 0,55'e kanat iner, 1'e kadar kalkar. */
	double Evre = 0.0;
	/** 1 güçlü çırpış, 0 süzülüş. */
	double Cirpma = 1.0;
	/** Gövdenin dönüşteki yatması; baş ufka bakmayı sürdürsün diye. */
	double Yatma = 0.0;
};

/** Masal kuşu Sîmir'in gövdesi. Hazır animasyonu yok: kanat, boyun ve kuyruk kemikleri her karede kodla sürülür. */
UCLASS()
class NEWROZ_API USimirGovdesi : public UPoseableMeshComponent
{
	GENERATED_BODY()

public:
	/** Modeli yükler; model yoksa false. */
	bool Kur();
	void Durusla(const FSimirDurusu& Durus);

	/** Sırtta, omuzların arasında bir yer (gövdeye göre, cm); göğüsle birlikte oynar. */
	FTransform Sirt(const FVector& Yer) const;

private:
	int32 Kemik(const TCHAR* Ad);

	TArray<int32> Ebeveyn;
	/** Kemiklerin modeldeki duruşu ve o duruştan sapması, ikisi de gövdeye göre. */
	TArray<FTransform> Asil;
	TArray<FQuat> Donus;
	TArray<FVector> Yer;

	int32 Govde = INDEX_NONE;
	int32 Gogus = INDEX_NONE;
	int32 Boyun[2] = { INDEX_NONE, INDEX_NONE };
	int32 Bas = INDEX_NONE;
	int32 Kuyruk[4] = { INDEX_NONE, INDEX_NONE, INDEX_NONE, INDEX_NONE };
	/** Omuz, önkol, el, uç; önce sol kanat. */
	int32 Kanat[2][4] = {};
};

/** Sinematikteki bir çekim: kuş rotanın neresinde, kamera nerede. */
struct FSimirCekimi
{
	/** Çekim başlarken kuşun rota üstündeki yeri (cm) ve hızı (cm/sn). */
	double Bas = 0.0;
	double Hiz = 0.0;
	float Sure = 0.f;
	/** Çekimin başında ve sonunda. Uzaklıklar kuşa göre: X ileri, Y sağ, Z yukarı. */
	double Cirpma[2] = { 1.0, 1.0 };
	FVector Kamera[2] = { FVector::ZeroVector, FVector::ZeroVector };
	FVector Bak[2] = { FVector::ZeroVector, FVector::ZeroVector };
	/** Kamera kuşla gitmez, Kamera[0]'da durup ona bakar. */
	bool bSabit = false;
};

/**
 * Sîmir'in dağlara uçuşu (#16): Hevsel'deki gençler bulununca bir kez oynar.
 * Kuş Sur İçi'nden Hevsel'e, oradan Dicle boyunca Toroslar'a uçar; kamera onu izler.
 * Rota ve çekimler Veri/sinema.json, metin Veri/hikaye.json, dördüncü bölüm, simir.
 */
UCLASS()
class NEWROZ_API USimirUcusu : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void OnWorldBeginPlay(UWorld& Dunya) override;
	virtual void Deinitialize() override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(USimirUcusu, STATGROUP_Tickables); }

	bool Oynat();

	/** Rota boyunca kuşun altındaki en yakın engeli arar ve yazar. */
	void RotayiDenetle();

protected:
	virtual bool DoesSupportWorldType(const EWorldType::Type Type) const override;

private:
	UPROPERTY(Transient)
	TObjectPtr<USoundBase> Ses;

	TArray<FVector> Rota;
	/** Rotanın sık örnekleri ve her birine kadar uçulan yol; kuş her yerde aynı hızla gitsin. */
	TArray<FVector> Ornek;
	TArray<double> Yol;
	TArray<FSimirCekimi> Cekimler;

	TWeakObjectPtr<AActor> Kus;
	TWeakObjectPtr<USimirGovdesi> Beden;
	TWeakObjectPtr<ASahneKisisi> Yolcu[2];
	FDelegateHandle GorevKancasi;
	float Bekleme = -1.f;
	int32 SonVurus = INDEX_NONE;

	void GorevBitti(const FGorevSatiri& Biten);
	bool Oku();
	FVector Nokta(double Uzaklik) const;
	FVector Yon(double Uzaklik) const;
	/** O andaki çekim ve çekimin içinde geçen oran (0-1). */
	const FSimirCekimi& Cekim(float Zaman, double& Oran) const;
	void Kamera(float Zaman, FVector& Goz, FVector& Bak) const;
	void Oyna(float Zaman);
	void Topla();
};
