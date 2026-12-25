#include "PadHints.h"

#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"

// Named, not anonymous: file-local names of different files must not meet when the module is compiled as one unit
namespace Device
{
	const FKey PadButtons[] = {
		EKeys::Gamepad_FaceButton_Bottom, EKeys::Gamepad_FaceButton_Right, EKeys::Gamepad_FaceButton_Left, EKeys::Gamepad_FaceButton_Top,
		EKeys::Gamepad_LeftShoulder, EKeys::Gamepad_RightShoulder, EKeys::Gamepad_LeftTrigger, EKeys::Gamepad_RightTrigger,
		EKeys::Gamepad_DPad_Up, EKeys::Gamepad_DPad_Down, EKeys::Gamepad_DPad_Left, EKeys::Gamepad_DPad_Right,
		EKeys::Gamepad_LeftThumbstick, EKeys::Gamepad_RightThumbstick, EKeys::Gamepad_Special_Left, EKeys::Gamepad_Special_Right,
	};
	const FKey Sticks[] = { EKeys::Gamepad_LeftX, EKeys::Gamepad_LeftY, EKeys::Gamepad_RightX, EKeys::Gamepad_RightY };
	// Every key the game gives a hint for
	const FKey DeskKeys[] = {
		EKeys::W, EKeys::A, EKeys::S, EKeys::D, EKeys::Up, EKeys::Down, EKeys::Left, EKeys::Right, EKeys::SpaceBar, EKeys::LeftShift,
		EKeys::Q, EKeys::E, EKeys::H, EKeys::J, EKeys::I, EKeys::P, EKeys::Escape, EKeys::LeftMouseButton, EKeys::RightMouseButton,
	};
	// A stick at rest is never exactly at zero
	constexpr float Pushed = 0.5f;
}

bool UPadHints::DoesSupportWorldType(const EWorldType::Type Type) const
{
	return Type == EWorldType::Game || Type == EWorldType::PIE;
}

void UPadHints::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	const APlayerController* Player = GetWorld()->GetFirstPlayerController();
	if (!Player)
	{
		return;
	}
	for (const FKey& Key : Device::DeskKeys)
	{
		if (Player->WasInputKeyJustPressed(Key))
		{
			bPad = false;
		}
	}
	float MouseX = 0.f, MouseY = 0.f;
	Player->GetInputMouseDelta(MouseX, MouseY);
	if (MouseX != 0.f || MouseY != 0.f)
	{
		bPad = false;
	}
	// A finger on the glass: on a phone nothing else says the pad was put down
	float TouchX = 0.f, TouchY = 0.f;
	bool bTouching = false;
	Player->GetInputTouchState(ETouchIndex::Touch1, TouchX, TouchY, bTouching);
	if (bTouching)
	{
		bPad = false;
	}
	for (const FKey& Key : Device::PadButtons)
	{
		if (Player->WasInputKeyJustPressed(Key))
		{
			bPad = true;
		}
	}
#if !(PLATFORM_ANDROID || PLATFORM_IOS)
	// On a phone the sticks on the glass arrive as pad sticks; only a real pad's buttons count there
	for (const FKey& Stick : Device::Sticks)
	{
		if (FMath::Abs(Player->GetInputAnalogKeyState(Stick)) > Device::Pushed)
		{
			bPad = true;
		}
	}
#endif
}

const TCHAR* UPadHints::Pick(const UObject* WorldContext, const TCHAR* Keyboard, const TCHAR* Pad)
{
	const UWorld* World = GEngine ? GEngine->GetWorldFromContextObject(WorldContext, EGetWorldErrorMode::ReturnNull) : nullptr;
	const UPadHints* Hints = World ? World->GetSubsystem<UPadHints>() : nullptr;
	return Hints && Hints->OnPad() ? Pad : Keyboard;
}
