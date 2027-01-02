#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimInstance.h"
#include "GameFramework/Actor.h"
#include "Subsystems/WorldSubsystem.h"
#include "Halay.generated.h"

class AKitKarakter;
class UAnimSequence;
class UMaterialInterface;
class UProceduralMeshComponent;

/** Halayın adımı. Davulun her vuruşunda bir ayak yere basar: iki adım sola, vur, iki adım sağa, vur. */
namespace HalayAdimi
{
	/** Yan yana iki kişinin arası (cm). */
	constexpr double Aralik = 70.0;

	/** Bir andaki duruş, cm. Yana olanlarda sağ artı. Ayaklar: 0 sol, 1 sağ. */
	struct FAdim
	{
		double Govde = 0.0;
		double Yana[2] = {0.0, 0.0};
		double One[2] = {0.0, 0.0};
		double Kalk[2] = {0.0, 0.0};
		double Cok = 0.0;
		double Egil = 0.0;
		double Kol = 0.0;
	};

	/** Vurus: davulun kaçıncı vuruşunda olduğumuz, arası küsuratlı. Cosku 0-1. */
	NEWROZ_API FAdim Hesapla(double Vurus, double Cosku);
}

/** Bir kişinin o anki halay duruşu. El yerleri dünyada, komşuyla aynı nokta. */
struct FHalayPozu
{
	double Vurus = 0.0;
	float Cosku = 0.35f;
	float Agirlik = 0.f;
	/** Halkanın yarıçapı; ayaklar bu yayın üstüne basar. */
	double Yaricap = 1e5;
	/** 0 sol, 1 sağ. */
	float ElAgirligi[2] = {0.f, 0.f};
	FVector El[2] = {FVector::ZeroVector, FVector::ZeroVector};
	bool bBasta = false;
};

/** Hazır animasyon yok: bekleme duruşunun üstüne ayakları, dizleri ve elleri davula göre koyar. */
UCLASS(Transient, NotBlueprintable)
class NEWROZ_API UHalayAnim : public UAnimInstance
{
	GENERATED_BODY()

public:
	FHalayPozu Poz;
	UPROPERTY(Transient) TObjectPtr<UAnimSequence> Bekleme;
	/** Tek başına oynayanın başladığı yer. */
	TOptional<FVector> Baslangic;

	/** Kitlerin kimisinde içe aktarma kemik adının sonuna bir özet ekliyor (hand_l_3470...). */
	static FName KemikAdi(const USkeletalMeshComponent& Govde, const TCHAR* Ad);

	/** Kalça, bel; sol ve sağ bacak (uyluk, baldır, ayak); sol ve sağ kol (üst kol, ön kol, el). */
	FName Kemikler[14];

protected:
	virtual void NativeInitializeAnimation() override;
	virtual FAnimInstanceProxy* CreateAnimInstanceProxy() override;
	virtual void DestroyAnimInstanceProxy(FAnimInstanceProxy* Proxy) override;
};

/** Halay başının boştaki elinde sallanan mendil. Kişi baştan ayrılınca ya da halayı bırakınca kendi kendine kalkar. */
UCLASS(NotPlaceable)
class NEWROZ_API AHalayMendili : public AActor
{
	GENERATED_BODY()

public:
	AHalayMendili();
	virtual void Tick(float DeltaSeconds) override;

protected:
	virtual void BeginPlay() override;

private:
	/** Bir kenardaki düğüm sayısı. */
	static constexpr int32 En = 7;

	UPROPERTY() TObjectPtr<UProceduralMeshComponent> Bez;
	UPROPERTY() TObjectPtr<UMaterialInterface> Boya;
	FName Kol, El;
	TArray<FVector> Dugum, Onceki;
	double Artan = 0.0;

	/** Mendilin tutulduğu yer: yumruğun içi. */
	FVector Tutulan() const;
	void Sar(const FVector& Uc);
	void Adim(const FVector& Uc, double Dt);
	void Ciz(bool bIlk);
};

/**
 * Halay halkaları. Herkes yan yana, el ele durur ve aynı vuruşta aynı ayağı basar. Halka ateşin
 * (ya da Kawa'nın) etrafında kurulur, dolunca dışına bir sıra daha açılır. Halay başı en sağdadır.
 */
UCLASS()
class NEWROZ_API UHalayHalkasi : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	/** Halkayı kurar; kuruluysa dokunmaz. OrtaAcisi: kalabalığın merkezden yönü (derece). */
	void Kur(const AActor& Anahtar, const FVector& Orta, int32 Kisi, double EnAzYaricap, double OrtaAcisi);
	/** Halkada yer ayırır; halay başı en sağa geçer. Boş yer yoksa false. */
	bool Gir(AKitKarakter& Kim, const AActor& Anahtar, bool bBasa = false);
	/** Halkayı kuran çıkarsa halka dağılır. */
	void Cik(const AKitKarakter& Kim);
	/** Oynadığı halkanın merkezi: ateş ya da Kawa. */
	const AActor* Merkezi(const AKitKarakter& Kim) const;
	/** Halkadaki yeri (zeminde). */
	TOptional<FVector> Yer(const AKitKarakter& Kim) const;
	/** Yerine giderken yürüyeceği nokta: ateşin ve oynayanların içinden geçmez, halkanın dışından dolanır. */
	FVector Yol(const AKitKarakter& Kim) const;
	/** Yerine varan kişiyi bu karede olması gereken yere ve duruşa getirir. */
	void Oynat(AKitKarakter& Kim, float DeltaSeconds);
	/** Halay başında mı; elinde mendil var demektir. */
	static bool Basta(const AKitKarakter& Kim);

protected:
	virtual bool DoesSupportWorldType(const EWorldType::Type Type) const override;

private:
	struct FKisi
	{
		TWeakObjectPtr<AKitKarakter> Kim;
		int32 No = 0;
		/** Numarası değişince yeni yerine yavaşça kayar. */
		double Kayan = 0.0;
		float Agirlik = 0.f;
		float Gecis = 0.f;
		float El[2] = {0.f, 0.f};
		bool bVardi = false;
		TWeakObjectPtr<AHalayMendili> Mendil;
	};
	struct FSira
	{
		double Yaricap = 0.0;
		double BasAcisi = 0.0;
		TArray<FKisi> Kisiler;
		TMap<int32, bool> Uygun;
	};
	struct FHalka
	{
		TWeakObjectPtr<const AActor> Anahtar;
		FVector Orta = FVector::ZeroVector;
		TArray<FSira> Siralar;
		double Vurus = 0.0;
		float Cosku = 0.35f;
		float Agirlik = 1.f;
		uint64 Kare = 0;
	};
	TArray<FHalka> Halkalar;

	bool Bul(const AKitKarakter& Kim, int32& Halka, int32& Sira, int32& Kisi) const;
	/** Halay başı en küçük numarada; numara arttıkça sola gidilir. */
	static double Aci(const FSira& Sira, double No) { return Sira.BasAcisi + No * HalayAdimi::Aralik / Sira.Yaricap; }
	static FVector Nokta(const FHalka& H, const FSira& S, double Aci) { return H.Orta + FVector(FMath::Cos(Aci), FMath::Sin(Aci), 0.0) * S.Yaricap; }
	bool YerUygun(const FHalka& H, FSira& S, int32 No) const;
	void Ilerlet(FHalka& H, float DeltaSeconds);
	/** Aradan biri çıkınca solundakiler boşluğu kapatır. */
	void Siklastir(FHalka& H, float DeltaSeconds) const;
};
