#pragma once

#include "CoreMinimal.h"
#include "Etkilesimli.h"
#include "KitKarakter.h"
#include "Subsystems/WorldSubsystem.h"
#include "Companion.generated.h"

class ADewGuard;
class AKawaCharacter;
struct FGorevSatiri;

/**
 * A friend at Kawa's side (#168). She keeps a step behind him, runs to catch up and is simply
 * there again if she is left far behind or cannot get through. When a dêw comes for him she goes
 * for it; when the fight is over she tends his wounds, which is the one thing that is hers alone.
 * She has something to say on the way, and every quest Kawa finishes makes her stronger.
 * E asks her to wait, or to come along again. Who she is comes from Veri/yoldaslar.json.
 */
UCLASS()
class NEWROZ_API ACompanion : public AKitKarakter, public IEtkilesimli
{
	GENERATED_BODY()

public:
	/** Left this far behind (cm), she does not walk the distance: she is beside Kawa again. */
	static constexpr float TooFar = 2500.f;
	/** She goes for a dêw that is after Kawa within this distance of him (cm). */
	static constexpr float FightRange = 1800.f;
	static constexpr float BaseDamage = 8.f;
	static constexpr float BaseMending = 30.f;
	/** What one finished quest adds to her blow and to her mending. */
	static constexpr float DamagePerQuest = 2.f;
	static constexpr float MendingPerQuest = 5.f;

	ACompanion();

	virtual void Tick(float DeltaSeconds) override;

	virtual FText EtkilesimYazisi() const override;
	virtual void Etkiles(AKawaCharacter* Kawa) override;
	/** Not in the middle of a fight: E pressed for something else must not send her off to wait. */
	virtual bool EtkilesimeAcik() const override { return !Foe.IsValid(); }

	/** Name, outfit and the things she says: one entry of Veri/yoldaslar.json. */
	void Become(const FJsonObject& Who);

	/** Kawa has finished a quest: she says so, and is stronger for it from now on. */
	void QuestKept(AKawaCharacter& Kawa) { Say(Kawa, TEXT("guclendi")); }

	const FString& Name() const { return Ad; }
	bool Waiting() const { return bWaiting; }
	bool Fighting() const { return Foe.IsValid(); }
	/** Quests Kawa has finished: what her strength is counted from. */
	int32 Bond() const;
	float Damage() const { return BaseDamage + DamagePerQuest * Bond(); }
	float Mending() const { return BaseMending + MendingPerQuest * Bond(); }
	int32 Blows() const { return Struck; }
	int32 Mended() const { return Tended; }
	int32 Rejoined() const { return Caught; }

private:
	FString Ad;
	TMap<FName, TArray<FString>> Lines;
	TWeakObjectPtr<ADewGuard> Foe;
	bool bWaiting = false;
	float BlowIn = 0.f;
	float LandIn = -1.f;
	float MendIn = 0.f;
	float TalkIn = 40.f;
	float Stuck = 0.f;
	float Sidestep = 0.f;
	float SideAngle = 0.f;
	float Behind = 0.f;
	double Closest = TNumericLimits<double>::Max();
	int32 Struck = 0;
	int32 Tended = 0;
	int32 Caught = 0;

	void Say(AKawaCharacter& Kawa, FName When);
	void Go(const FVector& To, float Speed, float DeltaSeconds);
	void Rejoin(const AKawaCharacter& Kawa);
	ADewGuard* Threat(const AKawaCharacter& Kawa) const;
};

/** Brings Kawa's companions into the world when the map starts and tells them when a quest is done. */
UCLASS()
class NEWROZ_API UCompanions : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void OnWorldBeginPlay(UWorld& World) override;
	virtual void Deinitialize() override;

	ACompanion* First() const { return Friends.IsEmpty() ? nullptr : Friends[0].Get(); }

protected:
	virtual bool DoesSupportWorldType(const EWorldType::Type Type) const override;

private:
	TArray<TWeakObjectPtr<ACompanion>> Friends;
	FDelegateHandle QuestHook;
	FTimerHandle Start;

	void Arrive();
	void QuestDone(const FGorevSatiri& Quest);
};
