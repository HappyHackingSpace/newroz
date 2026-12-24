#pragma once

#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "Subsystems/WorldSubsystem.h"
#include "HizliSeyahat.generated.h"

/** Açılmış hızlı seyahat noktaları (kapı kimlikleri, harita.json'daki id). */
UCLASS()
class NEWROZ_API UHizliSeyahatKaydi : public USaveGame
{
	GENERATED_BODY()

public:
	UPROPERTY()
	TArray<FName> Acilanlar;
};

/** Haritadaki bir hızlı seyahat noktası: dört ana kapı ve İçkale Kapısı. */
struct FSeyahatDuragi
{
	FName Id;
	FText Ad;
	/** Kapının ortası (m, harita düzleminde x, z). */
	FVector2D Konum;
	/** Varış: kapının 7 m şehir tarafı (m). */
	FVector2D Varis;
	bool bAcik = false;
};

/**
 * Kapılar arasında hızlı seyahat. Bir kapıya yürüyerek gidilince (10 m yakını) o kapı hızlı seyahat
 * noktası olarak açılır ve kaydedilir; haritada (M) yalnız açılmış kapılara gidilebilir, öbürleri
 * kilitli görünür. Gidişte ekran kısa bir süre kararır, Kawa kapının şehir tarafına konur.
 */
UCLASS()
class NEWROZ_API UHizliSeyahat : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void OnWorldBeginPlay(UWorld& Dunya) override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;

	const TArray<FSeyahatDuragi>& Duraklar() const { return Liste; }
	const TArray<FVector2D>& SurCizgisi() const { return Sur; }
	const TArray<FVector2D>& IckaleCizgisi() const { return Ickale; }
	const TArray<FVector2D>& DicleCizgisi() const { return Dicle; }

	bool HaritaAcik() const { return bHaritaAcik; }
	int32 Secili() const { return SeciliDurak; }
	bool Yolda() const { return bYolda; }

	/** Harita ekranını açar ya da kapatır (fare imleci ve tuşlar da değişir). */
	void HaritaAcKapat();
	void HaritayiKapat();
	/** Seçimi bir aşağı (+1) ya da yukarı (-1) kaydırır. */
	void SecimiKaydir(int32 Yon);
	void Sec(int32 Sira) { if (Liste.IsValidIndex(Sira)) SeciliDurak = Sira; }
	/** Seçili (ya da verilen) durağa gider; kilitliyse uyarır. */
	bool Git(int32 Sira = INDEX_NONE);

	/** Ekranda kısa bir bildirim (kapı açıldı, kilitli...). */
	const FText& Bildirim() const { return BildirimYazisi; }
	float BildirimAlfa() const { return FMath::Clamp(BildirimSure, 0.f, 1.f); }

	// Geliştirici komutları için
	void Sifirla();
	void HepsiniAc();
	/** Kapının sur içi tarafında, kapıdan Uzaklik m geride, kapıya bakan nokta. */
	bool KapiOnu(int32 Sira, float Uzaklik, FVector& Yer, FRotator& Yon) const;

protected:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

private:
	TArray<FSeyahatDuragi> Liste;
	TArray<FVector2D> Sur;
	TArray<FVector2D> Ickale;
	TArray<FVector2D> Dicle;
	FVector2D Merkez = FVector2D::ZeroVector;

	bool bHaritaAcik = false;
	bool bYolda = false;
	int32 SeciliDurak = 0;
	FText BildirimYazisi;
	float BildirimSure = 0.f;
	float YoklamaSayaci = 0.f;

	void HaritayiOku();
	void Kaydet() const;
	void Bildir(const FText& Yazi, float Sure = 4.f);
	void Isinla(int32 Sira);
	void ImleciAyarla(bool bGoster);
};
