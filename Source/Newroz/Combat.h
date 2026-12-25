#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "Combat.generated.h"

class AKawaCharacter;
class SWidget;
class USoundBase;

/**
 * Kawa's side of a fight (#26). A short press of the strike button is a light blow of the hammer,
 * holding it a heavy one; the blow lands part-way through the swing on every dêw in front of him.
 * A raised guard takes most of a blow that comes from the front, and nothing touches him while he
 * rolls. His health comes back on its own once he has been left alone; when it runs out the
 * patrols send him back to where he finished his last quest.
 */
UCLASS(Config = Game)
class NEWROZ_API UCombat : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	static constexpr float FullHealth = 100.f;
	/** Holding the button this long (s) makes the blow a heavy one. */
	static constexpr float HeavyHold = 0.4f;
	static constexpr float LightDamage = 20.f;
	static constexpr float HeavyDamage = 45.f;
	/** How far the hammer reaches (cm) and how wide to either side (degrees). */
	static constexpr float Reach = 230.f;
	static constexpr float HalfArc = 50.f;
	/** The share of a blow that still gets through a raised guard. */
	static constexpr float GuardLetsThrough = 0.25f;

	/** Nothing solid stands between the two, so a blow can land: reach alone would strike through a wall. */
	static bool Clear(const AActor& From, const AActor& To);

	/** The camera shakes and the screen flashes red with a blow; off for players who cannot have that ([/Script/Newroz.Combat] in DefaultGame.ini, and the settings screen once it is in). */
	UPROPERTY(Config)
	bool bShakeAndFlash = true;

	virtual void OnWorldBeginPlay(UWorld& World) override;
	virtual void Deinitialize() override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(UCombat, STATGROUP_Tickables); }

	void Press();
	void Release();
	/** Kawa's keys were switched off under a held button (photo mode, the anvil, a fall): no blow comes of it. */
	void Cancel() { HeldFor = -1.f; }
	/** Kawa has thrown himself into a roll: for as long as it lasts no blow reaches him. */
	void Rolled();
	/** A blow aimed at Kawa. Returns what it took from him. */
	float Hurt(float Damage, const AActor& From);

	/** A companion tends his wounds. */
	void Mend(float Amount) { Life = FMath::Min(FullHealth, Life + Amount); }

	float Health() const { return Life; }
	bool Rolling() const { return RollLeft > 0.f; }
	int32 Landed() const { return Hits; }
	float Reddened() const { return Flash; }

protected:
	virtual bool DoesSupportWorldType(const EWorldType::Type Type) const override;

private:
	UPROPERTY(Transient)
	TObjectPtr<USoundBase> Ring;
	UPROPERTY(Transient)
	TObjectPtr<USoundBase> Thud;
	UPROPERTY(Transient)
	TObjectPtr<USoundBase> Clank;

	TSharedPtr<SWidget> Widget;
	float Life = FullHealth;
	float HeldFor = -1.f;
	float LandIn = -1.f;
	bool bHeavy = false;
	float RollLeft = 0.f;
	float Quiet = 0.f;
	float Shake = 0.f;
	/** Real seconds the world still stands nearly still after the hammer lands, and how red the screen is from a blow taken (0 to 1). */
	float Freeze = 0.f;
	/** Ticks in a row the strike button has been seen up while a press is still open. */
	int32 UpTicks = 0;
	float Flash = 0.f;
	FVector ArmRest = FVector::ZeroVector;
	bool bArmKnown = false;
	bool bShown = false;
	bool bHidden = false;
	int32 Hits = 0;

	AKawaCharacter* Kawa() const;
	void Strike(bool bHard);
	void Land();
	void Rattle(float DeltaTime);
	TSharedRef<SWidget> Build();
};
