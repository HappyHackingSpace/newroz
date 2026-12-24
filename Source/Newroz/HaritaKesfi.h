#pragma once

#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "Subsystems/WorldSubsystem.h"
#include "HaritaKesfi.generated.h"

/** Haritada gezilmiş yerler (Saved/SaveGames/Kesif.sav). */
UCLASS()
class NEWROZ_API UKesifKaydi : public USaveGame
{
	GENERATED_BODY()

public:
	/** Izgaranın kenarındaki hücre sayısı; ızgara değişirse eski kayıt okunmaz. */
	UPROPERTY()
	int32 Kenar = 0;

	/** Hücre başına bir bit, satır satır. */
	UPROPERTY()
	TArray<uint8> Hucreler;
};

/**
 * Haritanın karanlık kısmı: Kawa bir yerin yakınından geçince oradaki hücreler açılır ve kaydedilir.
 * Harita ekranı (NewrozHUD) gezilmemiş hücreleri karartır.
 */
UCLASS()
class NEWROZ_API UHaritaKesfi : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	/** Bir hücrenin eni (m). Izgara (0, 0) merkezlidir, surların dışındaki yamacı da kapsar. */
	static constexpr float HucreBoyu = 10.f;
	static constexpr int32 KenarSayisi = 80;

	virtual void OnWorldBeginPlay(UWorld& Dunya) override;
	virtual void Deinitialize() override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(UHaritaKesfi, STATGROUP_Tickables); }

	bool Acik(int32 X, int32 Z) const;
	/** Verilen noktanın (m, harita düzlemi) çevresini açar; yeni bir hücre açıldıysa true. */
	bool Ac(const FVector2D& Konum, float Yaricap);
	/** Hücrenin sol üst köşesi (m, harita düzlemi). */
	static FVector2D Kose(int32 X, int32 Z) { return FVector2D(X - KenarSayisi / 2, Z - KenarSayisi / 2) * HucreBoyu; }
	int32 AcikSayisi() const { return Hucreler.CountSetBits(); }

	void Kaydet();
	void Sifirla();

protected:
	virtual bool DoesSupportWorldType(const EWorldType::Type Tur) const override;

private:
	TBitArray<> Hucreler;
	float YoklamaSayaci = 0.f;
	/** Kaydedilmemiş yeni hücre varsa kayda kalan süre, yoksa eksi. */
	float KayitSayaci = -1.f;
};
