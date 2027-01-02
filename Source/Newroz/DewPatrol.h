#pragma once

#include "CoreMinimal.h"
#include "KitKarakter.h"
#include "Subsystems/WorldSubsystem.h"
#include "DewPatrol.generated.h"

class AKawaCharacter;
class FJsonObject;
class USoundBase;
class UTextRenderComponent;
struct FGorevSatiri;

enum class EDewMind : uint8 { Patrol, Wary, Chase, Return, Down };

/**
 * One of Dehak's dêws on watch (#12). It walks its route, or stands its post, and sees what is in
 * front of it: a cone of 50° either side out to 15 m, and only what no wall hides. Seeing Kawa
 * makes it wary first; kept in sight he is chased, and a dêw that reaches him strikes at him (#26).
 * Behind its back he can pass, as long as he does not run close by. The hammer brings it down.
 * A townsperson's outfit stands in until there is a Dêw model (#3).
 */
UCLASS()
class NEWROZ_API ADewGuard : public AKitKarakter
{
	GENERATED_BODY()

public:
	static constexpr float SightRange = 1500.f;
	static constexpr float SightHalfAngle = 50.f;
	/** A running Kawa is heard this close, from any side (cm). */
	static constexpr float HearRange = 550.f;
	/** How close it comes before it strikes, and what one of its blows takes from Kawa. */
	static constexpr float StrikeReach = 150.f;
	static constexpr float StrikeDamage = 25.f;
	static constexpr float FullHealth = 60.f;

	ADewGuard();

	virtual void Tick(float DeltaSeconds) override;

	/** Walks Route there and back, starting at one of its points; a route of one point is a post, kept facing Yaw. */
	void Watch(const TArray<FVector>& Route, int32 StartAt, float Yaw);
	/** Forgets Kawa and goes back to its route. */
	void StandDown();

	/** A blow of the hammer: it staggers back, knows where Kawa is, and falls when its health is gone. */
	virtual void Hurt(float Damage, const AActor& From, bool bHeavy);
	bool Alive() const { return State != EDewMind::Down; }
	float Health() const { return Life; }

	EDewMind Mind() const { return State; }
	/** 0 unaware, 1 sure: what the mark over its head shows filling. */
	float Suspicion() const { return Doubt; }
	bool Sees(const AKawaCharacter& Kawa) const;

protected:
	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UTextRenderComponent> Mark;

	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UTextRenderComponent> Pips;

	UPROPERTY(Transient)
	TObjectPtr<USoundBase> Alarm;

	/** What it starts with; Dehak himself takes more to bring down (#167). */
	float MaxLife = FullHealth;
	float Life = FullHealth;
	float Rest = 0.f;
	float LandIn = -1.f;

	TArray<FVector> Points;
	int32 Next = 0;
	int32 Step = 1;
	float PostYaw = 0.f;
	EDewMind State = EDewMind::Patrol;
	float Doubt = 0.f;
	float Unseen = 0.f;
	float Stuck = 0.f;
	float Sidestep = 0.f;
	float SideAngle = 0.f;
	FVector LastSeen = FVector::ZeroVector;

	void Become(EDewMind Now);
	void Go(const FVector& To, float Speed, float DeltaSeconds);
	void Face(const FVector& At, float DeltaSeconds);
	void ShowMark();
	/** What the marks show now, so that they are only set again when it changes. */
	int32 ShownSure = INDEX_NONE;
	int32 ShownStrokes = INDEX_NONE;
};

/**
 * Sets the watch from the plan (Veri/harita.json → devriye) when the map starts, and deals with
 * Kawa's fall: the screen goes dark and he is back where he finished his last quest. Once Dehak has
 * fallen, with every quest done, the dêws are gone.
 */
UCLASS()
class NEWROZ_API UDewPatrols : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void OnWorldBeginPlay(UWorld& World) override;
	virtual void Deinitialize() override;

	void Catch(AKawaCharacter& Kawa);
	int32 Guards() const;
	int32 Catches() const { return Caught; }
	/** Nobody hunts or fights for now: the player is being sent home, or a camera other than the player's own has the view. */
	bool Busy() const;
	/** Inside a mosque's or a church's ground: nobody hunts, follows or strikes there, the player included. */
	bool Sheltered(const FVector& At) const;
	/** Where to walk to get from From to To without crossing a refuge: To itself, or a point beside the refuge in the way. */
	FVector Around(const FVector& From, const FVector& To) const;
	FVector Checkpoint() const { return SafePlace; }
	/** From now on he wakes here after a fall, until the next quest is done. */
	void WakeAt(const FVector& Place, const FRotator& Facing);

protected:
	virtual bool DoesSupportWorldType(const EWorldType::Type Type) const override;

private:
	TArray<TWeakObjectPtr<ADewGuard>> Watch;
	/** Centre and radius (cm) of each place the plan names as a refuge (devriye.siginaklar). */
	TArray<TPair<FVector2D, double>> Refuges;
	FVector SafePlace = FVector::ZeroVector;
	FRotator SafeFacing = FRotator::ZeroRotator;
	FDelegateHandle QuestHook;
	FDelegateHandle ResetHook;

	/** Posts the guards the plan names. */
	void SetOut();
	void MarkRefuges(const FJsonObject& Duty);
	void StartOver();
	FTimerHandle Dark;
	FTimerHandle Start;
	int32 Caught = 0;
	bool bCatching = false;

	void Remember();
	void QuestDone(const FGorevSatiri& Quest);
	void SendHome();
};
