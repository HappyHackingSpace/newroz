#pragma once

#include "CoreMinimal.h"
#include "Etkilesimli.h"
#include "GameFramework/Actor.h"
#include "Subsystems/WorldSubsystem.h"
#include "Forge.generated.h"

class AKawaCharacter;
class SWidget;
class UCameraComponent;
class UInstancedStaticMeshComponent;
class UMaterialInstanceDynamic;
class UPointLightComponent;
class USoundBase;
class UStaticMeshComponent;

/** How one blow landed on the timing bar. */
enum class EForgeBlow : uint8 { None, Missed, Good, Perfect };

/**
 * Kawa's anvil at the Demirhane and the smithing game played on it (#27): E starts it, a marker
 * sweeps a bar, and a blow struck while it crosses the middle shapes the iron. The iron cools all
 * the while, faster after a missed blow, so the piece is finished in rhythm or not at all.
 * How true the blows were decides what comes off the anvil.
 */
UCLASS()
class NEWROZ_API AForge : public AActor, public IEtkilesimli
{
	GENERATED_BODY()

public:
	AForge();

	virtual void Tick(float DeltaSeconds) override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

	virtual FText EtkilesimYazisi() const override;
	virtual void Etkiles(AKawaCharacter* Kawa) override;
	virtual bool EtkilesimeAcik() const override { return !Playing(); }

	bool Playing() const { return Smith.IsValid(); }
	/** Strikes now, as the strike key or a tap does. */
	void Strike();
	void Leave();

	/** Where the marker is on the bar, 0 to 1; the middle is the mark to hit. */
	float Marker() const;
	float Heat() const { return Warmth; }
	float Shaped() const;
	EForgeBlow LastBlow() const { return Last; }
	/** The round's outcome as shown to the player, once it is Finished. */
	const FString& Made() const { return Piece; }
	bool Finished() const { return ResultIn > 0.f; }

	/** Pieces forged so far by name, for the inventory (#29) to take over. */
	const TMap<FString, int32>& Forged() const { return Pieces; }

	/** How far from the middle of the bar a blow may land and still count, as a share of the bar. */
	static constexpr float PerfectReach = 0.06f;
	static constexpr float GoodReach = 0.15f;

protected:
	virtual void BeginPlay() override;

private:
	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UStaticMeshComponent> Stump;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UStaticMeshComponent> Anvil;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UStaticMeshComponent> Iron;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UPointLightComponent> Glow;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UCameraComponent> Camera;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UInstancedStaticMeshComponent> Sparks;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> IronLook;

	UPROPERTY(Transient)
	TObjectPtr<USoundBase> HammerSound;

	struct FSpark { FVector Place; FVector Speed; float Left = 0.f; };
	TArray<FSpark> Flying;

	TWeakObjectPtr<AKawaCharacter> Smith;
	TMap<FString, int32> Pieces;
	TSharedPtr<SWidget> Widget;
	FString Piece;
	EForgeBlow Last = EForgeBlow::None;
	float Warmth = 0.f;
	float Work = 0.f;
	float Phase = 0.f;
	float Rest = 0.f;
	float ResultIn = 0.f;
	int32 Blows = 0;
	int32 Perfect = 0;
	int32 Good = 0;
	/** Photo mode was open on the last tick. */
	bool bPhoto = false;
	/** Seconds until the keys that leave are read: the press that began the round, or closed photo mode, is still "just pressed" for a frame or two. */
	float Settle = 0.f;

	void Finish(bool bDone);
	void Burst(int32 Count);
	void UpdateSparks(float DeltaSeconds);
	void Hush(bool bHush) const;
	TSharedRef<SWidget> Build();
};

/** Puts the anvil where the plan (Veri/harita.json → yerler.ors) says Kawa's anvil stands. */
UCLASS()
class NEWROZ_API UForgeSite : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void OnWorldBeginPlay(UWorld& World) override;

protected:
	virtual bool DoesSupportWorldType(const EWorldType::Type Type) const override;
};
