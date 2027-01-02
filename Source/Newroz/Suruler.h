#pragma once

#include "CoreMinimal.h"
#include "BahceArazi.h"
#include "Koyler.h"
#include "Subsystems/WorldSubsystem.h"
#include "Suruler.generated.h"

class UInstancedStaticMeshComponent;

/** Bir sürünün hayvanları ve davranışı; çizimden bağımsızdır ki sınanabilsin. Ölçüler plan metresi. */
struct NEWROZ_API FSuruDavranisi
{
	enum class ETur : uint8 { Koyun, Koc, Kuzu, Keci, Sayi };
	enum class EHal : uint8 { Otla, Bak, Yuru, Kac };

	struct FHayvan
	{
		ETur Tur = ETur::Koyun;
		EHal Hal = EHal::Otla;
		FVector2D Yer = FVector2D::ZeroVector;
		/** Gittiği yön: x doğu, y güney. */
		double Aci = 0.0;
		FVector2D Hedef = FVector2D::ZeroVector;
		double Sure = 0.0;
		double Hiz = 0.0;
		double Boy = 1.0;
		/** Yürüyüşün ve otlamanın evresi; yürüyüşünki gidilen yoldan ilerler, ayak kaymaz. */
		double Adim = 0.0;
		double Agir = 0.0;
		/** Yürüme ve otlama duruşunun payı; ikisi de sıfırsa başı havada durur. */
		double Yuruyen = 0.0;
		double Otlayan = 1.0;
		/** Kuzunun izlediği koyun; yoksa INDEX_NONE. */
		int32 Ana = INDEX_NONE;
		FLinearColor Boya = FLinearColor::White;
	};

	void Kur(const FKoyPlani::FSuru& Plan, int32 Tohum, double Pay);
	/** Kacilan: Kawa'nın yeri, yakında değilse nullptr. */
	void Ilerle(double Gecen, const FVector2D* Kacilan);

	TArray<FHayvan> Hayvanlar;
	FVector2D Merkez = FVector2D::ZeroVector;
	double Yaricap = 0.0;

	/** Yürüyüşün bir çevriminde boyu 1 olan hayvanın aldığı yol, metre (Araclar/suru_modelleri.py'nin yürüyüşünden ölçüldü). */
	static double CevrimYolu(ETur Tur) { return Tur == ETur::Kuzu ? 0.38 : 0.58; }
	/** İki hayvan arasında kalan en az aralık, metre. */
	static double Govde(ETur Tur) { return Tur == ETur::Kuzu ? 0.42 : 0.72; }

private:
	void YeniHedef(FHayvan& H);

	TArray<FVector2D> Duraklar;
	int32 Durak = 0;
	double DurakSuresi = 0.0;
	FRandomStream Sans;
};

/**
 * Obaların ve köylerin sürüleri (#105): ivesi koyunu, koç, kuzu ve kıl keçisi. Hayvanın hareketi dokuda hazırdır,
 * bir türün bütün sürüsü tek çizimle yürür. Uzaktaki sürü seyrek, çok uzaktaki hiç hesaplanmaz.
 */
UCLASS()
class NEWROZ_API USuruler : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void OnWorldBeginPlay(UWorld& Dunya) override;
	virtual void Tick(float Gecen) override;
	virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(USuruler, STATGROUP_Tickables); }

protected:
	virtual bool DoesSupportWorldType(const EWorldType::Type Tur) const override;

private:
	struct FSuru
	{
		FSuruDavranisi Davranis;
		/** Tür başına çizilen parça; Parcalar'daki sırası, yoksa INDEX_NONE. */
		int32 Parca[int32(FSuruDavranisi::ETur::Sayi)];
		double Biriken = 0.0;
	};

	void Yerlestir(FSuru& Suru);

	UPROPERTY()
	TObjectPtr<AActor> Tutucu;
	UPROPERTY()
	TArray<TObjectPtr<UInstancedStaticMeshComponent>> Parcalar;

	FBahceArazi Arazi;
	TArray<FSuru> Suruler;
};
