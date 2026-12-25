#pragma once

#include "CoreMinimal.h"
#include "KitKarakter.h"
#include "Subsystems/WorldSubsystem.h"
#include "GeriDonus.generated.h"

class ANewrozAtesi;
struct FGorevSatiri;

/** Sinematikte rol alan kişi: söylenen yere yürür, kimseyle çarpışmaz. Kendi modelleri gelene kadar halk kıyafetiyle. */
UCLASS(NotPlaceable)
class NEWROZ_API ASahneKisisi : public AKitKarakter
{
	GENERATED_BODY()

public:
	ASahneKisisi();
	virtual void Tick(float DeltaSeconds) override;

	void Yuru(const FVector& Yer, float Hiz);
	void Don(const FVector& Yer);
	/** Düştüğü yerden ayağa kalkmış olarak devam eder. */
	void Kalk();

private:
	FVector Hedef = FVector::ZeroVector;
	bool bYuruyor = false;
};

/**
 * Geri dönüş: Kawa'nın oğulları (#47). Çarşıdaki ilk görev bitince, üçüncü bölümün içinde bir kez oynar.
 * Sahne çarşıda boş bir yere kurulur, bitince kaldırılır. Metni Veri/hikaye.json, üçüncü bölüm, geriDonus.
 */
UCLASS()
class NEWROZ_API UGeriDonus : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void OnWorldBeginPlay(UWorld& Dunya) override;
	virtual void Deinitialize() override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(UGeriDonus, STATGROUP_Tickables); }

	bool Oynat();

protected:
	virtual bool DoesSupportWorldType(const EWorldType::Type Type) const override;

private:
	TWeakObjectPtr<ASahneKisisi> Baba;
	TWeakObjectPtr<ASahneKisisi> Ogul;
	TWeakObjectPtr<ASahneKisisi> Dew[2];
	TWeakObjectPtr<ANewrozAtesi> Ocak;
	/** Sahne boyunca saklanan, bitince geri gelen kişiler. */
	TArray<TWeakObjectPtr<AActor>> Saklanan;
	FTransform Sahne;
	FDelegateHandle GorevKancasi;
	float Bekleme = -1.f;
	float SonVurus = 0.f;
	int32 Adim = 0;

	void GorevBitti(const FGorevSatiri& Biten);
	bool YerBul(FTransform& Cikan) const;
	ASahneKisisi* Koy(const TCHAR* Kit, const FVector& Yer, const FVector& Bak, float Boy);
	FVector Nokta(double Ileri, double Yan, double Yukari = 0.0) const { return Sahne.TransformPosition(FVector(Ileri, Yan, Yukari)); }
	void Oyna(float Zaman);
	void Topla();
};
