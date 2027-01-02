#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Yuz.generated.h"

class FJsonObject;
class USkeletalMeshComponent;

/** Halktan birinin yaşı. Rastgele: oyun başlarken yetişkinlerden biri seçilir; çocuk yalnız açıkça istenir. */
UENUM(BlueprintType)
enum class EYas : uint8
{
	Rastgele,
	Cocuk UMETA(DisplayName = "Çocuk"),
	Genc UMETA(DisplayName = "Genç"),
	Olgun UMETA(DisplayName = "Orta yaşlı"),
	Yasli UMETA(DisplayName = "Yaşlı")
};

/** Bir kişinin yüzü ve bedeni: hangi model, hangi sakal, hangi renkler, hangi boy. */
struct FYuzSecimi
{
	EYas Yas = EYas::Genc;
	FString Yuz;
	/** Sakalın adı; boşsa yok. */
	FString Sakal;
	FLinearColor Ten = FLinearColor::White;
	FLinearColor Sac = FLinearColor::Black;
	FLinearColor SakalRengi = FLinearColor::Black;
	FLinearColor Iris = FLinearColor::Black;
	/** Tıraşlı yüzde sakalın gölgesi, 0-1. */
	float Kirli = 0.f;
	float Boy = 1.f;
	/** Gövdenin genişliği: 1 kitin kendisi. */
	float Yapi = 1.f;
};

/** Halkın yüzleri (#94): Veri/yuzler.json'dan yaşa göre yüz, sakal ve renk seçer, hazır kitin yüzünün yerine takar. */
namespace Yuz
{
	/** Yetişkin yaşlarından biri, Veri/yuzler.json'daki ağırlıklarla. */
	NEWROZ_API EYas RastgeleYas(const FRandomStream& Rastgele);

	/** Bu yaşta birinin yüzü ve bedeni. Liste okunamadıysa Yuz boş gelir. */
	NEWROZ_API FYuzSecimi Rastgele(bool bKadin, EYas Yas, const FRandomStream& Rastgele);

	/** Belli bir kişinin yüzü: alan adları Veri/README.md'de. Yazılmayan alan FYuzSecimi'ndeki gibi kalır. */
	NEWROZ_API FYuzSecimi Oku(const FJsonObject& Kayit);

	/** Veri/yuzler.json'da adı geçen bütün modeller (yüzler ve sakallar). */
	NEWROZ_API TArray<FString> Modeller();
	NEWROZ_API FString ModelYolu(const FString& Ad);

	/** Bu model yüz ya da sakal mı: kıyafet değişince yerinde kalır. */
	NEWROZ_API bool Parcasi(const FString& Model);

	/** Elleri yüzün tenine boyar; hazır yüzlü kişiye dokunmaz. */
	NEWROZ_API void ElleriBoya(AActor& Kisi, bool bKadin);

	/**
	 * Kisi'nin hazır yüzünü (deri, göz, kaş) çıkarıp seçileni takar; ellerini aynı tene boyar, duruşunu yaşına uydurur.
	 * Govde halkın hareketini oynatan modeldir. Model eksikse hiçbir şeye dokunmaz, false döner.
	 */
	NEWROZ_API bool Tak(AActor& Kisi, USkeletalMeshComponent& Govde, bool bKadin, const FYuzSecimi& Secim);
}

/**
 * Yaşın ve yapının duruşu: çocuğun başı bedenine göre büyük, omuzları dar; yaşlının sırtı eğik. Hazır hareket
 * hesaplandıktan sonra kemiklere eklenir; kıyafet ve yüz gövdenin kemiklerini izlediğinden onlar da uyar.
 */
UCLASS()
class NEWROZ_API UBeden : public UActorComponent
{
	GENERATED_BODY()

public:
	/** Kemiğin sırası; kadın iskeletinde adların sonuna karma eklenmiş (spine_02_fb5e…), baştan eşleşen sayılır. */
	static int32 Kemik(const FReferenceSkeleton& Iskelet, const TCHAR* Ad);

	static UBeden* Ver(AActor& Kisi, USkeletalMeshComponent& Govde, EYas Yas, float Yapi);

	/** Duruş eklendikten sonra çağrılır: eldeki eşya kolu son duruşa göre büker. */
	FSimpleDelegate Ardindan;

	/** Kemiklerin son yerine duruşu ekler. */
	void Uygula(TArray<FTransform>& Kemikler) const;

protected:
	virtual void OnComponentDestroyed(bool bDestroyingHierarchy) override;

private:
	void HareketBitti();

	UPROPERTY(Transient)
	TObjectPtr<USkeletalMeshComponent> Mesh;

	FDelegateHandle Bag;
	float BasBoyu = 1.f;
	float GovdeEni = 1.f;
	/** Omuzların içeri gelişi (cm) ve sırtın eğimi (derece). */
	float Omuz = 0.f;
	/** Başın omuzlara yaklaşması (cm): çocuğun boynu kısadır. */
	float KisaBoyun = 0.f;
	float Kambur = 0.f;

	/** Kemik başına: gövde mi, baş mı, hangi yanın kolu, sırtın üstünde mi. */
	struct FKemik { int32 Kol = 0; bool bGovde = false; bool bSirt = false; bool bBas = false; };
	TArray<FKemik> Rol;
	int32 Sirt = INDEX_NONE;
	int32 Boyun = INDEX_NONE;
	int32 Bas = INDEX_NONE;
};
