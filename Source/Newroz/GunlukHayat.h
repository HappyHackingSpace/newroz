#pragma once

#include "CoreMinimal.h"
#include "Dom/JsonObject.h"
#include "GameFramework/Actor.h"
#include "SokakAgi.h"
#include "Subsystems/WorldSubsystem.h"
#include "GunlukHayat.generated.h"

class AHalkKarakteri;
class AHanKapisi;
class UGunDongusu;
class UPointLightComponent;
class USceneComponent;
class UStaticMesh;
class UStaticMeshComponent;

/** Bir günlük hayat sahnesinin eşyaları: örs, tandır, tavla... Yerini ve içindekileri Veri/hayat.json söyler. */
UCLASS()
class NEWROZ_API AHayatSahnesi : public AActor
{
	GENERATED_BODY()

public:
	AHayatSahnesi();

	/** Kişinin ayak ucuna göre kurulmuş bir eşyayı onun durduğu yere koyar (Araclar/hayat_esyalari.py ile aynı eksenler). */
	UStaticMeshComponent* EsyaKoy(const FString& Ad, const FTransform& Durus);
};

/**
 * Şehrin günlük hayatı (#33, #95). Halktan herkesin günün saatine göre bir programı var: sabah işe ya da çarşıya,
 * öğle Ulu Cami avlusuna, akşam eve. Zanaatkârlar tezgâhının başına, kadınlar tandıra, oyuncular tavlaya oturur.
 * Kimin ne zaman nerede olacağı, sahnelerin yeri ve eşyası Veri/hayat.json'da; yolları FSokakAgi bulur.
 *
 * Oyuncunun yakınındakiler kendi ayağıyla yürür; uzaktakiler aynı yol üstünde seyrek adımlarla ilerletilir,
 * evine girenler hiç hesaplanmaz.
 *
 * Konsol: newroz.Hayat 0 (kapatır), newroz.HayatYerles (herkesi saatine göre yerine koyar), newroz.HayatRota (bütün yolları denetler).
 */
UCLASS()
class NEWROZ_API UGunlukHayat : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	/** Herkesi beklemeden günün saatindeki yerine koyar: film, deneme ve oyunun başı için. */
	void HemenYerles();

	/** Her saat için herkesin yolunu bulur, yol boyunca bir insanın duvara ya da eşyaya değip değmediğini sayar. */
	void RotalariDenetle();

	/** O an yürüyenlerin bedeninin duvara değip değmediğini sayar; saat hızlandırılarak bütün gün izlenebilir. */
	void IzlemeyiAc(bool bAc);

	/** Sahnenin (ör. "bakirci") yeri ve yönü. */
	bool SahneYeri(FName Ad, FTransform& Yer) const;

	int32 DisardaKac() const;

	virtual void OnWorldBeginPlay(UWorld& Dunya) override;
	virtual void Deinitialize() override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;

protected:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

private:
	/** Görünme saati: hareketin bu saniyeleri arasında elde ya da sahnede durur. Boşsa hep görünür. */
	using FAnlar = TArray<FVector2f>;

	struct FAlet
	{
		FString Model;
		FName Kemik;
		FTransform Yer;
		FAnlar Anlar;
	};

	/** Bir kişilik yer: tezgâhın başı, tavlanın bir yanı, damdaki minder. */
	struct FDurak
	{
		FName Ad;
		/** Ayak ortası, zeminde; önü kişinin baktığı yön. */
		FTransform Yer;
		FString Klip;
		/** Karşılıklı oynayanlardan ikincisi hareketin ortasından başlar (0-1). */
		float Evre = 0.f;
		TWeakObjectPtr<AHalkKarakteri> Sahip;
		/** Eşyaların içindeki yere girilen, yürünerek varılan nokta. */
		FVector Yaklasma = FVector::ZeroVector;
		/** Yaklasma'dan buraya basamak basamak çıkan yol (dama çıkan dik merdiven); boşsa düz gidilir. */
		TArray<FVector> Merdiven;
		struct FZamanli { TWeakObjectPtr<UStaticMeshComponent> Parca; FAnlar Anlar; };
		TArray<FZamanli> Zamanli;
	};

	struct FMekan
	{
		struct FAlan { FVector Yer; float Yaricap = 0.f; };
		TArray<FAlan> Alanlar;
		FVector2f Bekleme = FVector2f(6.f, 16.f);
		/** Gelenlerin bu kadarı yere oturur. */
		float Oturan = 0.f;
	};

	struct FSaat
	{
		float Saat = 0.f;
		FName Hedef;
	};
	using FProgram = TArray<FSaat>;

	enum class EFaz : uint8 { Karar, YolBekle, Yuru, Yanas, SiraBekle, Gir, Is, Kalk, Bekle, EvOnu, Evde };

	struct FKisi
	{
		TWeakObjectPtr<AHalkKarakteri> Halk;
		FProgram Program;
		/** Herkes aynı dakikada yola çıkmasın (saat). */
		float Kayma = 0.f;
		FVector Ev = FVector::ZeroVector;
		FName Hedef;
		int32 Durak = INDEX_NONE;
		EFaz Faz = EFaz::Karar;
		float Sure = 0.f;
		FString Klip;
		TArray<FVector> Yol;
		FVector Nereye = FVector::ZeroVector;
		int32 YolSira = 0;
		/** İşinden kalkmış, eşyaların arasından çıkıyor; varınca nereye gideceğine yeniden bakar. */
		bool bCikis = false;
		/** Merdivende: yolun üstünden ayrılmaz. */
		bool bMerdiven = false;
		int32 Istek = 0;
		int32 Basarisiz = 0;
		FTransform Son;
		FTransform Bas;
		bool bYayan = true;
		bool bKesildi = false;
		/** Rutini kesildiğinde durduğu yer. */
		FVector KesikYer = FVector::ZeroVector;
		float Birikmis = 0.f;
		float Takilma = 0.f;
		float Sapma = 0.f;
		float SapmaAcisi = 0.f;
		float Zorla = 0.f;
		TWeakObjectPtr<AHalkKarakteri> Es;
		float SozSirasi = 0.f;
		struct FElde { TWeakObjectPtr<UStaticMeshComponent> Parca; FAnlar Anlar; };
		TArray<FElde> Elde;
	};

	struct FIsik
	{
		TWeakObjectPtr<UPointLightComponent> Isik;
		float Siddet = 0.f;
		/** Yalnız karanlıkta mı yanar (fener); değilse hep (ocak). */
		bool bGece = false;
		float Evre = 0.f;
	};

	TUniquePtr<FSokakAgi> Ag;
	TArray<FDurak> Duraklar;
	TMap<FName, FTransform> Sahneler;
	TMap<FName, FMekan> Mekanlar;
	TMap<FName, FProgram> Programlar;
	TMap<FString, TArray<FAlet>> Aletler;
	TMap<FString, FAnlar> AletAnlari;
	TArray<FVector> Evler;
	TArray<FKisi> Kisiler;
	TArray<FIsik> Isiklar;
	TArray<TWeakObjectPtr<AHanKapisi>> Kapilar;
	/** Halktan biri kapalı bir han kapısına gelince açar. */
	void KapilariAc();
	bool bKuruldu = false;
	float Gecen = 0.f;
	int32 BeklenenKare = 0;
	bool bIzle = false;
	float IzlemeSayaci = 0.f;
	int32 IzlenenAdim = 0;
	int32 IzlenenCarpma = 0;
	int32 IzlenenKare = 0;
	double IzlenenSure = 0.0;

	void Kur(UWorld& Dunya);
	void SahneleriKur(UWorld& Dunya, const FJsonObject& Veri);
	void EviSec(FKisi& K);
	void KisileriKur(UWorld& Dunya, const FJsonObject& Veri);
	void HalkiAl(UWorld& Dunya, const FJsonObject& Veri);
	static FProgram ProgramOku(const TArray<TSharedPtr<FJsonValue>>& Satirlar);
	static FAnlar AnlariOku(const TArray<TSharedPtr<FJsonValue>>* Satirlar);

	float Saat() const;
	FName ProgramdaNe(const FKisi& K, float Saat) const;
	int32 DurakBul(FName Ad) const;

	void Yurut(FKisi& K, float Dt, const FVector& Kamera, const FVector& Bakis);
	void KararVer(FKisi& K);
	void YolIste(FKisi& K, const FVector& Nereye);
	void Varildi(FKisi& K);
	bool Adimla(FKisi& K, float Dt, double Uzaklik);
	void YereKoy(FKisi& K, const FTransform& Yer);
	void Otur(FKisi& K, bool bHemen);
	void AletleriAl(FKisi& K);
	void AletleriBirak(FKisi& K);
	void Sohbet(FKisi& K, float Dt);
	void Ayrilis(FKisi& K);
	/** Kişi o noktada duruyor ya da oraya yürüyor mu */
	static bool Yakininda(const FKisi& K, const FVector& Yer, double Uzak);
	bool HedefNoktasi(FKisi& K, FName Hedef, FVector& Yer, bool bSohbetAra);
	float HareketSuresi(const FKisi& K, const FString& Klip) const;
	static float YariBoy(const AHalkKarakteri& H);
	static bool AnInda(const FAnlar& Anlar, float An);
};
