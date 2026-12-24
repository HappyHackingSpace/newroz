#pragma once

#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "GorevSatiri.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "GorevYoneticisi.generated.h"

class AGorevHedefi;
class UDataTable;

/** Görev ilerlemesinin kaydı (Saved/SaveGames/Gorevler.sav). */
UCLASS()
class NEWROZ_API UGorevKaydi : public USaveGame
{
	GENERATED_BODY()

public:
	/** Biten görevlerin satır adları. Sıradaki görev, tablodaki bitmemiş ilk satırdır;
	 *  böylece tabloya yeni görev eklense de eski kayıtlar bozulmaz. */
	UPROPERTY()
	TArray<FName> Bitenler;
};

/**
 * Görev zinciri: DT_Gorevler'deki görevleri sırayla verir, hedef yere bir tetik koyar,
 * görev bitince sıradakine geçer ve ilerlemeyi kaydeder. Oyunun her yerinden
 * GetGameInstance()->GetSubsystem<UGorevYoneticisi>() ile ulaşılır.
 */
UCLASS()
class NEWROZ_API UGorevYoneticisi : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	static constexpr const TCHAR* TabloYolu = TEXT("/Game/Veri/DT_Gorevler.DT_Gorevler");
	static constexpr const TCHAR* KayitAdi = TEXT("Gorevler");

	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	/** Sıradaki görev; görevler bittiyse ya da tablo yoksa null. */
	const FGorevSatiri* Guncel() const;
	/** Sıradaki görevin sıra numarası (0'dan); hepsi bittiyse Sayi(). */
	int32 Sira() const { return SiraNo; }
	int32 Sayi() const { return Satirlar.Num(); }
	const FGorevSatiri* Satir(int32 i) const;
	bool HepsiBitti() const { return Sayi() > 0 && SiraNo >= Sayi(); }

	/** Sıradaki görevi bitirir, mesajını gösterir, kaydeder ve hedefi sıradakine taşır. */
	void Tamamla();
	/** Baştan başlat (kaydı da siler). */
	void Sifirla();

	/** Ortadaki liste (J / dokunmatikte görev kutusuna dokun): görevler → başarımlar → kapalı. */
	void ListeyiAcKapat() { AcikListe = AcikListe == EListe::Kapali ? EListe::Gorevler : AcikListe == EListe::Gorevler ? EListe::Basarimlar : EListe::Kapali; }
	bool ListeAcik() const { return AcikListe == EListe::Gorevler; }
	bool BasarimListesiAcik() const { return AcikListe == EListe::Basarimlar; }

	/** Son biten görevin mesajı ve üzerinden geçen gerçek süre (sn). */
	const FText& Bildirim() const { return BildirimYazisi; }
	FText BildirimBasligi() const { return BildirimUstu; }
	double BildirimYasi() const { return FPlatformTime::Seconds() - BildirimZamani; }

	/** Bir görev bitince yayınlanır (sıradaki görev zaten güncellenmiş olur). */
	DECLARE_MULTICAST_DELEGATE_OneParam(FGorevBitti, const FGorevSatiri& /*Biten*/);
	FGorevBitti GorevBitti;

private:
	UPROPERTY(Transient)
	TObjectPtr<UDataTable> Tablo;

	/** Satır adları tablodaki sırayla. */
	TArray<FName> Satirlar;
	TSet<FName> Bitenler;
	int32 SiraNo = 0;

	TWeakObjectPtr<AGorevHedefi> Hedef;
	enum class EListe : uint8 { Kapali, Gorevler, Basarimlar };
	EListe AcikListe = EListe::Kapali;

	FText BildirimYazisi;
	FText BildirimUstu;
	double BildirimZamani = -1000.0;

	FDelegateHandle DunyaKancasi;

	void Yukle();
	void Kaydet() const;
	/** Tablodaki bitmemiş ilk görevi sıradaki yapar. */
	void SirayiBul();
	void DunyaHazir(const FActorsInitializedParams& P);
	/** Ateş görevlerinin yerinde ateş yoksa koyar (harita kilitliyken ateşler haritaya konamadı, #137). */
	void AtesleriHazirla(UWorld* Dunya);
	/** Sıradaki görevin hedefini oyun dünyasına koyar (eskisini kaldırır). */
	void HedefiKur(UWorld* Dunya);
};
