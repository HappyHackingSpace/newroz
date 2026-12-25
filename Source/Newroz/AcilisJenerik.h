#pragma once

#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "Subsystems/WorldSubsystem.h"
#include "AcilisJenerik.generated.h"

/** Açılışın izlendiğini tutar (Saved/SaveGames/Acilis.sav). */
UCLASS()
class NEWROZ_API UAcilisKaydi : public USaveGame
{
	GENERATED_BODY()
};

/**
 * Oyunun açılış uçuşu (Mezopotamya haritası, Dicle, Amed) ve sondaki jenerik (#49).
 * Açılış, hiç görev bitmemişken oyun başlayınca oynar, bir kez izlenince yeni oyuna kadar bir daha çıkmaz; menü varsa kapanmasını bekler.
 * Jenerik son görev bitince akar. Son savaş gibi bitmemiş bir final varsa (SonSavas etiketli aktör) onu bekler.
 * Metinler ve kamera yolu Veri/sinema.json'da, isimler Veri/katkida_bulunanlar.json'da.
 */
UCLASS()
class NEWROZ_API UAcilisJenerik : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	static const FName SonSavasEtiketi;

	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(UAcilisJenerik, STATGROUP_Tickables); }

	bool AcilisiOynat();
	bool JenerigiOynat();

protected:
	virtual bool DoesSupportWorldType(const EWorldType::Type Type) const override;

private:
	bool bAcilisBakildi = false;
	bool bIzlendiSilindi = false;
	/** Bu oturumda bitmemiş bir şey görüldü: bitince jenerik akar. Bitmiş kayıtla açılan oyunda akmaz. */
	bool bJenerikBekliyor = false;
	bool bFinaleBakildi = false;
	float Gecen = 0.f;
	float BitisSuresi = 0.f;
};
