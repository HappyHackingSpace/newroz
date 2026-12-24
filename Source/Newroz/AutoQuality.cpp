#include "AutoQuality.h"

#include "Engine/Engine.h"
#include "GameFramework/GameUserSettings.h"
#include "HAL/IConsoleManager.h"
#include "Scalability.h"

DEFINE_LOG_CATEGORY_STATIC(LogAutoQuality, Log, All);

namespace
{
	// A hair under 30: a phone locked to 30 measures a little either side of it, and holding its lock is not slow
	constexpr float SlowBelow = 29.f;
	constexpr float Window = 3.f;
	// Loading, shader compiling and the first camera move make the start of every session slow
	constexpr float SettleAtStart = 10.f;
	// A new level needs a moment to show what it costs
	constexpr double SettleAfterStep = 5.0;
	// A few frames this long in a window are hitches or a debugger; more are the speed of the game,
	// whether they come in a row or keep coming back between fast frames
	constexpr float Hitch = 0.5f;
	constexpr int32 HitchesExcused = 3;

	// Every world's subsystem lowers the same settings, so they share one clock for the pause after a step
	double LastStep = 0.0;

	/** Every scalability group but the resolution, which the engine moves on its own. */
	const TCHAR* const Groups[] = {
		TEXT("sg.ViewDistanceQuality"), TEXT("sg.AntiAliasingQuality"), TEXT("sg.ShadowQuality"), TEXT("sg.GlobalIlluminationQuality"),
		TEXT("sg.ReflectionQuality"), TEXT("sg.PostProcessQuality"), TEXT("sg.TextureQuality"), TEXT("sg.EffectsQuality"),
		TEXT("sg.FoliageQuality"), TEXT("sg.ShadingQuality"), TEXT("sg.LandscapeQuality"),
	};

	struct FGroup
	{
		int32 Level = 0;
		/** Set by the device profile, which the player's own settings cannot override. */
		bool bProfile = false;
	};

	/** The levels in force, not the ones in the user settings: on a phone the device profile wins over those. */
	TArray<FGroup> Live()
	{
		TArray<FGroup> Result;
		for (const TCHAR* Name : Groups)
		{
			const IConsoleVariable* Group = IConsoleManager::Get().FindConsoleVariable(Name);
			Result.Add({Group ? Group->GetInt() : 0, Group && (Group->GetFlags() & ECVF_SetByMask) == ECVF_SetByDeviceProfile});
		}
		return Result;
	}

	FString Signature(const TArray<FGroup>& Levels)
	{
		return FString::JoinBy(Levels, TEXT(" "), [](const FGroup& Group) { return FString::FromInt(Group.Level); });
	}
}

bool UAutoQuality::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	// Not while playing in the editor: the levels are the editor's own there, saved with its settings,
	// and an editor window in the background runs at three frames a second
	return WorldType == EWorldType::Game;
}

void UAutoQuality::OnWorldBeginPlay(UWorld& World)
{
	Super::OnWorldBeginPlay(World);
	Settling = SettleAtStart;
	Measured = 0.f;
	Frames = 0;
	Excused = 0;
	UAutoQualitySettings* Auto = GetMutableDefault<UAutoQualitySettings>();
	if (Auto->bAuto)
	{
		StillOurs(*Auto);
	}
}

bool UAutoQuality::StillOurs(UAutoQualitySettings& Auto) const
{
	const TArray<FGroup> Levels = Live();
	const FString Now = Signature(Levels);
	if (Auto.Start.IsEmpty())
	{
		Auto.Start = Now;
		Auto.SaveConfig();
		return true;
	}
	if (Now == (Auto.Level == INDEX_NONE ? Auto.Start : Auto.Seen))
	{
		return true;
	}
	// A device profile puts its own levels back at launch, over the ones saved after the last step.
	// That is nobody's choice: every group is either still ours or back at the profile's value.
	TArray<FString> Ours, Theirs;
	Auto.Seen.ParseIntoArray(Ours, TEXT(" "));
	Auto.Start.ParseIntoArray(Theirs, TEXT(" "));
	bool bProfileBack = false;
	bool bChosen = Ours.Num() != Levels.Num() || Theirs.Num() != Levels.Num();
	for (int32 I = 0; I < Levels.Num() && !bChosen; ++I)
	{
		const FString Level = FString::FromInt(Levels[I].Level);
		if (Level != Ours[I])
		{
			bProfileBack |= Levels[I].bProfile && Level == Theirs[I];
			bChosen = !Levels[I].bProfile || Level != Theirs[I];
		}
	}
	if (Auto.Level != INDEX_NONE && bProfileBack && !bChosen)
	{
		Lower(Auto, Auto.Level);
		UE_LOG(LogAutoQuality, Log, TEXT("The device's own levels were back at launch, quality lowered to %d again"), Auto.Level);
		return true;
	}
	// Someone else set the levels, and the only someone is the player
	Auto.bAuto = false;
	Auto.SaveConfig();
	UE_LOG(LogAutoQuality, Log, TEXT("Quality was set by hand, automatic quality stands down"));
	return false;
}

void UAutoQuality::Lower(UAutoQualitySettings& Auto, int32 Level) const
{
	Scalability::FQualityLevels Levels;
	Levels.SetFromSingleQualityLevel(Level);
	// Forced: a plain set has the lowest priority there is and loses to a device profile
	Scalability::SetQualityLevels(Levels, true);
	Auto.Level = Level;
	Auto.Seen = Signature(Live());
	Auto.SaveConfig();
	if (UGameUserSettings* Settings = GEngine ? GEngine->GetGameUserSettings() : nullptr)
	{
		// So a settings screen shows the level in force, and a computer starts on it next time
		Settings->ScalabilityQuality = Scalability::GetQualityLevels();
		Settings->SaveSettings();
	}
}

void UAutoQuality::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	UAutoQualitySettings* Auto = GetMutableDefault<UAutoQualitySettings>();
	if (!Auto->bAuto)
	{
		return;
	}
	// Real time: slow motion or a paused menu must not read as a slow machine
	const float Frame = FApp::GetDeltaTime();
	if (Frame > Hitch && Excused < HitchesExcused)
	{
		++Excused;
		return;
	}
	Settling -= Frame;
	if (Settling > 0.f || FPlatformTime::Seconds() - LastStep < SettleAfterStep)
	{
		return;
	}
	// Frames over a fixed window, not a running average: one long frame cannot make three seconds look slow
	Measured += Frame;
	++Frames;
	if (Measured < Window)
	{
		return;
	}
	const float Rate = Frames / Measured;
	Measured = 0.f;
	Frames = 0;
	Excused = 0;
	// Whose levels these are is asked once a window, and always before a step
	if (!StillOurs(*Auto))
	{
		return;
	}
	const int32 Level = Scalability::GetQualityLevels().GetMinQualityLevel();
	if (Rate >= SlowBelow || Level <= 0)
	{
		return;
	}
	Lower(*Auto, Level - 1);
	LastStep = FPlatformTime::Seconds();
	UE_LOG(LogAutoQuality, Log, TEXT("%.0f FPS over %.0f s: quality lowered from %d to %d, shadows now %d"), Rate, Window, Level, Level - 1,
		Scalability::GetQualityLevels().ShadowQuality);
}
