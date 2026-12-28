#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "HalayRound.generated.h"

class AActor;
class AKawaCharacter;
class ANewrozAtesi;
class APlayerController;
class SWidget;
class USoundBase;

enum class EHalayStep : uint8 { Left, Stamp, Right };
enum class EHalayMark : uint8 { Open, Perfect, Good, Missed };

/**
 * The halay as a game of keeping time (#28). While Kawa dances at a lit Newroz fire a davul keeps
 * the beat and the steps of the dance come down a lane: left, right and the stamp, each on its
 * beat. Keeping time raises the ring's joy, which lifts the steps higher and brings people from
 * farther off; losing it lets the joy sink again. Nothing is won or lost, the dance just goes better.
 */
UCLASS()
class NEWROZ_API UHalayRound : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	/** Seconds between two strokes of the davul. */
	static constexpr float Beat = 0.56f;
	static constexpr float PerfectReach = 0.09f;
	static constexpr float GoodReach = 0.18f;
	/** Strokes before the first step is asked for, and how many steps are in sight at once. */
	static constexpr int32 LeadIn = 4;
	static constexpr int32 InSight = 4;

	virtual void OnWorldBeginPlay(UWorld& World) override;
	virtual void Deinitialize() override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override { RETURN_QUICK_DECLARE_CYCLE_STAT(UHalayRound, STATGROUP_Tickables); }

	bool Dancing() const { return bDancing; }
	/** 0 when the ring only shuffles, 1 when the whole square is in it. */
	float Joy() const { return Mood; }
	double Clock() const { return Time; }
	/** Strokes of the davul so far, for the ring around this fire (UHalayHalkasi); nothing when the round is not played there. */
	TOptional<double> BeatsAt(const AActor* At) const;
	int32 Streak() const { return Run; }
	int32 Joined() const { return Called.Num(); }

	/** The step that belongs to a stroke: three steps and a stamp, then the same from the other foot. */
	static EHalayStep StepAt(int32 Stroke);
	EHalayMark MarkAt(int32 Stroke) const;
	/** Kawa takes a step now; right step on the right beat is what counts. */
	void Step(EHalayStep Taken);

protected:
	virtual bool DoesSupportWorldType(const EWorldType::Type Type) const override;

private:
	TSharedPtr<SWidget> Widget;
	TWeakObjectPtr<AKawaCharacter> Dancer;
	TWeakObjectPtr<ANewrozAtesi> Fire;
	/** Whose walking the round holds still, so it is given back to the same player. */
	TWeakObjectPtr<APlayerController> Held;
	/** People the joy brought in from beyond the fire's own call. */
	TSet<TWeakObjectPtr<AActor>> Called;
	TMap<int32, EHalayMark> Marks;
	UPROPERTY(Transient) TObjectPtr<USoundBase> Dum;
	UPROPERTY(Transient) TObjectPtr<USoundBase> Tek;
	double Time = 0.0;
	float Mood = 0.f;
	int32 Stroke = 0;
	int32 Due = LeadIn;
	int32 Run = 0;
	bool bDancing = false;
	bool bHidden = false;

	ANewrozAtesi* LitFireNear(const AActor& Who) const;
	void Begin(AKawaCharacter& Kawa, ANewrozAtesi& At);
	void End();
	void Mark(EHalayMark Given);
	void CallMore();
	TSharedRef<SWidget> Build();
};
