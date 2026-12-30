#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "KitKarakter.generated.h"

class UAnimSequence;
class USkeletalMeshComponent;

/**
 * Quaternius kıyafet setlerinden (Kaynaklar/Modeller) giydirilen karakterlerin ortak sınıfı.
 * Kit: aktarılan glb'nin klasörü, ör. "/Game/Karakterler/Kawa/kawa". Gövde ana parça olur,
 * diğer parçalar (kollar, bacaklar, ten, saç...) gövdenin iskeletini izler.
 * Hıza göre bekleme / yürüme / koşu / depar / zıplama animasyonlarını kendisi seçer;
 * tek seferlik (vuruş, yuvarlanma) ve döngülü (halay, sohbet) animasyonlar bunların önüne geçer.
 */
UCLASS(Abstract)
class NEWROZ_API AKitKarakter : public ACharacter
{
	GENERATED_BODY()

public:
	AKitKarakter();

	virtual void Tick(float DeltaSeconds) override;
	virtual void OnConstruction(const FTransform& Transform) override;

	/** Aktarılan kıyafet klasörü (ör. /Game/Karakterler/Kawa/kawa). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Kit")
	FString Kit;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Kit")
	float YurumeHizi = 340.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Kit")
	float KosmaHizi = 650.f;

	/** Hareketlerin bu önekle başlayan türü varsa o oynar (ör. "Cocuk": CocukWalk_Loop). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Kit")
	FString Tarz;

	/** Kıyafetin ve saçın rengini değiştirir; ten olduğu gibi kalır. */
	void Boya(const FLinearColor& Kiyafet, const FLinearColor& Sac);

	/** Kitteki bir animasyon (ör. "Dance_Loop"); yoksa null. */
	UAnimSequence* Anim(const TCHAR* Klip);

	/** Bir kez oynatır; bitene kadar yürüme animasyonları beklenir. */
	void TekSeferlik(const TCHAR* Klip, float Hiz = 1.f);

	/** Durdurulana kadar döngüde oynatır (halay, sohbet). Boş klip döngüyü bitirir. */
	void Dongu(const TCHAR* Klip);

	/** Oynayan hareketin neresinde (saniye). */
	float HareketAni() const;

	bool Mesgul() const { return MesgulSure > 0.f; }
	bool DonguVar() const { return DonguAnim != nullptr; }

protected:
	virtual void BeginPlay() override;

	/** Kitin parçalarını yükleyip giydirir (oyunda ve editörde önizleme için). */
	void Giydir();

	UPROPERTY(Transient)
	TArray<TObjectPtr<USkeletalMeshComponent>> Parcalar;

	UPROPERTY(Transient)
	TMap<FName, TObjectPtr<UAnimSequence>> Animler;

	UPROPERTY(Transient)
	TObjectPtr<UAnimSequence> SuankiAnim;

	UPROPERTY(Transient)
	TObjectPtr<UAnimSequence> DonguAnim;

	float MesgulSure = 0.f;
	FString GiyilenKit;
};
