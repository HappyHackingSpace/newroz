#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "GunDongusu.generated.h"

class ADirectionalLight;
class APostProcessVolume;
class ASkyLight;
class ASokakFeneri;
class UDirectionalLightComponent;

/**
 * Gece–gündüz döngüsü. Haritadaki güneşi (Gunes) saate göre döndürür; gökyüzü, bulutlar ve
 * gökyüzü ışığı renklerini kendileri uyarlar. Gece güneşin karşısında soluk bir ay ışığı yanar,
 * kapılardaki ve önemli yerlerdeki sokak fenerleri akşam yanıp sabah söner.
 *
 * Gün uzunluğu Config/DefaultGame.ini → [/Script/Newroz.GunDongusu] ya da oyunda
 * newroz.GunUzunlugu <dakika> ile değişir (0: zaman durur).
 */
UCLASS(Config = Game)
class NEWROZ_API UGunDongusu : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	/** Bir oyun gününün gerçek dakika cinsinden uzunluğu (0: saat durur). */
	UPROPERTY(Config)
	float GunUzunluguDakika = 20.f;

	/** Oyun açılınca saat kaç olsun. */
	UPROPERTY(Config)
	float BaslangicSaati = 10.f;

	/** Güneşin öğlen en fazla kaç derece yükseldiği (Diyarbakır'da Mart sonunda ~52°). */
	UPROPERTY(Config)
	float EnYuksekGunes = 52.f;

	/** Haritada güneş bulunduysa döngü çalışıyor. */
	bool Etkin() const { return bHazir; }

	/** 0–24 */
	float Saat() const { return SaatDegeri; }
	void SaatiAyarla(float YeniSaat);

	/** 0 gündüz, 1 tam gece; şafakta ve akşam arada. Fenerler buna göre yanar. */
	float Gece() const { return GeceDegeri; }

	/** "Sabah", "Akşam" gibi. */
	FText VaktinAdi() const;

	// UTickableWorldSubsystem
	virtual void OnWorldBeginPlay(UWorld& Dunya) override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;

protected:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

private:
	TWeakObjectPtr<UDirectionalLightComponent> Gunes;
	TWeakObjectPtr<UDirectionalLightComponent> Ay;
	TWeakObjectPtr<ASkyLight> GokIsigi;
	/** Gece pozlamayı kısan, sınırsız bir son işleme hacmi (göz uyumu geceyi gündüz gibi aydınlatmasın). */
	TWeakObjectPtr<APostProcessVolume> GecePozlamasi;
	TArray<TWeakObjectPtr<ASokakFeneri>> Fenerler;

	float SaatDegeri = 10.f;
	float GeceDegeri = 0.f;
	float GunesSiddeti = 10.f;
	float GokIsigiSiddeti = 1.f;
	bool bHazir = false;
	/** Telefonda gökyüzü ışığı sürekli yakalanmaz; birkaç saniyede bir yenilenir. */
	float YakalamaSayaci = 0.f;

	void IsiklariBul(UWorld& Dunya);
	void FenerleriKoy(UWorld& Dunya);
	/** Güneşi, ayı ve fenerleri saate göre ayarlar. */
	void Uygula();
};
