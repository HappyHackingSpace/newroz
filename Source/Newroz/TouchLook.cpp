#include "TouchLook.h"

#include "GameFramework/PlayerController.h"

namespace TouchLookSet
{
	// A drag across the full height of the screen turns the view this many degrees
	constexpr double DegreesPerScreen = 150.0;
	// The left stick lives at the left edge; a finger that slips off it must not swing the camera
	constexpr double LeftEdge = 0.3;
}

bool UTouchLook::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UTouchLook::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	APlayerController* Player = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr;
	int32 Width = 0;
	int32 Height = 0;
	if (Player)
	{
		Player->GetViewportSize(Width, Height);
	}
	if (!Player || Height <= 0)
	{
		return;
	}
	// The controls swallow the touches that land on them, so every finger seen here is in the open
	uint32 NowDown = 0;
	FVector2D Places[EKeys::NUM_TOUCH_KEYS];
	for (int32 I = 0; I < EKeys::NUM_TOUCH_KEYS; ++I)
	{
		float X = 0.f;
		float Y = 0.f;
		bool bPressed = false;
		Player->GetInputTouchState(static_cast<ETouchIndex::Type>(I), X, Y, bPressed);
		Places[I] = FVector2D(X, Y);
		NowDown |= bPressed ? 1u << I : 0u;
	}
	if (Finger != INDEX_NONE && !(NowDown & 1u << Finger))
	{
		Finger = INDEX_NONE;
	}
	if (Finger == INDEX_NONE)
	{
		for (int32 I = 0; I < EKeys::NUM_TOUCH_KEYS; ++I)
		{
			if ((NowDown & ~Down & 1u << I) && Places[I].X > Width * TouchLookSet::LeftEdge)
			{
				Finger = I;
				Last = Places[I];
				break;
			}
		}
	}
	Down = NowDown;
	// A cutscene hides the sticks, so its touches arrive here; they must not leave the view turned when it ends
	if (Finger == INDEX_NONE || (Player->GetPawn() && Player->GetViewTarget() != Player->GetPawn()))
	{
		return;
	}
	const FVector2D Moved = (Places[Finger] - Last) * (TouchLookSet::DegreesPerScreen / Height);
	Last = Places[Finger];
	// Straight into the rotation the controller applies this frame, past the mouse scales, so a
	// drag turns the same angle on every screen; the camera's own pitch limits still hold
	Player->RotationInput.Yaw += Moved.X;
	Player->RotationInput.Pitch -= Moved.Y;
}
