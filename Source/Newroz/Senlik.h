#pragma once

#include "CoreMinimal.h"
#include "Etkilesimli.h"
#include "GameFramework/Actor.h"
#include "HalkKarakteri.h"
#include "Subsystems/WorldSubsystem.h"
#include "Senlik.generated.h"

class ANewrozAtesi;
class SWidget;
class UInstancedStaticMeshComponent;
class UMaterialInterface;
class USoundAttenuation;
class USoundBase;
class UStaticMesh;

enum class ESenlikRolu : uint8 { Halk, Davulcu, Zurnaci };

/** Şenliğe gelen kişi: renkli kıyafetli. Davulcu şenliği başlatır ve bitirir. */
UCLASS(NotPlaceable)
class NEWROZ_API ASenlikKisisi : public AHalkKarakteri
{
	GENERATED_BODY()

public:
	ASenlikKisisi();

	ESenlikRolu Rol = ESenlikRolu::Halk;
	virtual bool HalkayaGirer() const override { return Rol == ESenlikRolu::Halk; }
	FLinearColor Renk = FLinearColor::White;

	virtual FText EtkilesimYazisi() const override;
	virtual void Etkiles(AKawaCharacter* Kawa) override;

protected:
	virtual void BeginPlay() override;

private:
	UPROPERTY() TObjectPtr<UStaticMesh> Silindir;
	UPROPERTY() TObjectPtr<UStaticMesh> Koni;
	UPROPERTY() TObjectPtr<UMaterialInterface> Boya;
};

/** Yemek tezgâhı: tenteli bir masa. Yanına gelip tadına bakılır, biraz da can verir. */
UCLASS(NotPlaceable)
class NEWROZ_API ASenlikTezgahi : public AActor, public IEtkilesimli
{
	GENERATED_BODY()

public:
	ASenlikTezgahi();

	FString Yemek;
	FString Satici;
	FString Soz;
	FLinearColor TenteRengi = FLinearColor::Red;
	FLinearColor YemekRengi = FLinearColor::Yellow;
	bool bTadildi = false;

	virtual FText EtkilesimYazisi() const override;
	virtual void Etkiles(AKawaCharacter* Kawa) override;

protected:
	virtual void BeginPlay() override;

private:
	UPROPERTY() TObjectPtr<UStaticMesh> Kup;
	UPROPERTY() TObjectPtr<UStaticMesh> Silindir;
	UPROPERTY() TObjectPtr<UMaterialInterface> Boya;
};

/** Direkler arasına asılı renkli flamalar. */
UCLASS(NotPlaceable)
class NEWROZ_API ASenlikFlamalari : public AActor
{
	GENERATED_BODY()

public:
	ASenlikFlamalari();
	void As(const TArray<FVector>& Direkler);

private:
	UPROPERTY() TArray<TObjectPtr<UInstancedStaticMeshComponent>> Flama;
	UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> Direk;
	UPROPERTY() TObjectPtr<UMaterialInterface> Boya;
};

/**
 * Newroz şenliği (#106). Hikâye bitince Dört Yol'da bir davulcu bekler; onunla konuşunca meydana ateş,
 * renkli bir kalabalık, davul zurna ve yemek tezgâhları kurulur. Ateşten atlanır (#205), halaya girilir (#197),
 * yemeklerin tadına bakılır. İstenince biter, yeniden başlatılabilir. Tezgâhlar Veri/senlik.json'da.
 */
UCLASS()
class NEWROZ_API USenlik : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	static constexpr int32 AtlayisHedefi = 3;
	static constexpr int32 KalabalikBilgisayar = 14;
	static constexpr int32 KalabalikTelefon = 8;

	virtual void OnWorldBeginPlay(UWorld& Dunya) override;
	virtual void Deinitialize() override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(USenlik, STATGROUP_Tickables); }

	bool Acik() const { return bAcik; }
	void Baslat();
	void Bitir();
	void Tadildi(const ASenlikTezgahi& Tezgah);

	ASenlikKisisi* GetDavulcu() const { return Davulcu.Get(); }
	ANewrozAtesi* GetAtes() const { return Ates.Get(); }
	const TArray<TWeakObjectPtr<ASenlikTezgahi>>& GetTezgahlar() const { return Tezgahlar; }
	int32 Atlayis() const { return AtlayisSayisi; }
	bool HalayaGirdi() const { return bHalay; }
	/** Şenlik davulunun vuruşu, halka ona uysun diye (UHalayHalkasi). Davul çalmıyorsa boş. */
	TOptional<double> DavulVurusu(const AActor* At) const;
	int32 Tadilan() const;
	bool Tamam() const { return bTamam; }

protected:
	virtual bool DoesSupportWorldType(const EWorldType::Type Type) const override;

private:
	TWeakObjectPtr<ASenlikKisisi> Davulcu;
	TWeakObjectPtr<ANewrozAtesi> Ates;
	TArray<TWeakObjectPtr<ASenlikTezgahi>> Tezgahlar;
	/** Şenlik bitince kaldırılacak her şey. */
	TArray<TWeakObjectPtr<AActor>> Kurulan;
	FVector Meydan = FVector::ZeroVector;
	bool bAcik = false;
	bool bTamam = false;
	bool bHalay = false;
	bool bAtlanabilir = false;
	bool bGizli = false;
	bool bYerYok = false;
	int32 AtlayisSayisi = 0;
	int32 OncekiSeri = 0;
	float Kontrol = 0.f;
	float Vurus = 0.f;
	int32 VurusNo = 0;
	float YaziSuresi = 0.f;
	FText Yazi;
	TSharedPtr<SWidget> Pencere;

	UPROPERTY(Transient) TObjectPtr<USoundBase> Dum;
	UPROPERTY(Transient) TObjectPtr<USoundBase> Tek;
	UPROPERTY(Transient) TObjectPtr<USoundAttenuation> Uzaklik;

	bool HikayeBitti() const;
	void DavulcuyuKoy();
	ASenlikKisisi* KisiKoy(const FVector& Zemin, const FVector& Bak, ESenlikRolu Rol, int32 No);
	void Cal(float DeltaTime);
	void Duyur(const FString& Ne, float Sure);
	FText Panel(int32 Satir) const;
	TSharedRef<SWidget> PencereKur();
};
