#pragma once

#include "CoreMinimal.h"
#include "KitKarakter.h"
#include "Subsystems/WorldSubsystem.h"
#include "DewPatrol.generated.h"

class AKawaCharacter;
class USoundBase;
class UTextRenderComponent;
struct FGorevSatiri;

enum class EDewMind : uint8 { Patrol, Wary, Chase, Return };

/**
 * One of Dehak's dêws on watch (#12). It walks its route, or stands its post, and sees what is in
 * front of it: a cone of 50° either side out to 15 m, and only what no wall hides. Seeing Kawa
 * makes it wary first; kept in sight he is chased, and a dêw that reaches him has caught him.
 * Behind its back he can pass, as long as he does not run close by.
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
	static constexpr float CatchReach = 130.f;

	ADewGuard();

	virtual void Tick(float DeltaSeconds) override;

	/** Walks Route there and back, starting at one of its points; a route of one point is a post, kept facing Yaw. */
	void Watch(const TArray<FVector>& Route, int32 StartAt, float Yaw);
	/** Forgets Kawa and goes back to its route. */
	void StandDown();

	EDewMind Mind() const { return State; }
	/** 0 unaware, 1 sure: what the mark over its head shows filling. */
	float Suspicion() const { return Doubt; }
	bool Sees(const AKawaCharacter& Kawa) const;

private:
	UPROPERTY(VisibleAnywhere)
	TObjectPtr<UTextRenderComponent> Mark;

	UPROPERTY(Transient)
	TObjectPtr<USoundBase> Alarm;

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
	void ShowMark() const;
};

/**
 * Sets the watch from the plan (Veri/harita.json → devriye) when the map starts, and deals with a
 * catch: the screen goes dark and Kawa is back where he finished his last quest. Once Dehak has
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
	bool Busy() const { return bCatching; }
	FVector Checkpoint() const { return SafePlace; }

protected:
	virtual bool DoesSupportWorldType(const EWorldType::Type Type) const override;

private:
	TArray<TWeakObjectPtr<ADewGuard>> Watch;
	FVector SafePlace = FVector::ZeroVector;
	FRotator SafeFacing = FRotator::ZeroRotator;
	FDelegateHandle QuestHook;
	FTimerHandle Dark;
	FTimerHandle Start;
	int32 Caught = 0;
	bool bCatching = false;

	void Remember();
	void QuestDone(const FGorevSatiri& Quest);
	void SendHome();
};
