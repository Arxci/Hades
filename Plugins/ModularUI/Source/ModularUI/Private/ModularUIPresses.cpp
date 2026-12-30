#include "ModularUIPresses.h"

#include "Algo/AnyOf.h"

namespace
{
	/**
	 * How many frames Common UI takes at most, once a menu closed, to give the input to what's under it. A menu that closed longer ago isn't
	 * the last one: another had the input since, and didn't say that it closed, such as one that isn't a Modular Activatable Widget.
	 */
	constexpr uint64 HandOverFrames = 2;

	/** The axis a gamepad's trigger moves besides pressing its button, which a game can map in the button's place. Invalid for any other key. */
	FKey GetTriggerAxis(const FKey& Button)
	{
		return Button == EKeys::Gamepad_LeftTrigger ? EKeys::Gamepad_LeftTriggerAxis : Button == EKeys::Gamepad_RightTrigger ? EKeys::Gamepad_RightTriggerAxis : FKey();
	}
}

void FModularUIPresses::Press(const FKey& Key, FInputDeviceId Device, EPressKind Kind)
{
	if (Kind != EPressKind::GamepadClick)
	{
		Acting.Reset();
	}
	Acting.Add(Key);

	FKeyDown& Pressed = Down.Add(Key);
	Pressed.Device = Device;
	Pressed.bAfterClose = ClosedFrame.IsSet();
	Pressed.bStandsIn = Kind != EPressKind::Key;
	Pressed.bGameHasIt = !bMenusHaveInput;
	if (Key == EKeys::LeftMouseButton)
	{
		bClickClosedMenu = false;
	}
}

void FModularUIPresses::Release(const FKey& Key)
{
	Acting.Reset();
	FKeyDown* Released = Down.Find(Key);
	if (Released && Released->bAfterClose && Released->IsForGame() && !Released->bHeldBack && !Released->bGameHasIt)
	{
		Released->bLetGo = true;
		return;
	}
	Down.Remove(Key);
}

void FModularUIPresses::ReleaseAll()
{
	Acting.Reset();
	Down.Reset();
}

void FModularUIPresses::SetActingKeys(TConstArrayView<FKey> Keys)
{
	Acting = Keys;
}

void FModularUIPresses::OnMenuClosed(uint64 Frame)
{
	ClosedFrame = Frame;
	bClickClosedMenu = !Acting.Contains(EKeys::LeftMouseButton);
	DropKeysLetGo();
	for (TPair<FKey, FKeyDown>& Pair : Down)
	{
		Pair.Value.bAfterClose = false;
		Pair.Value.bClosedMenu |= Acting.Contains(Pair.Key);
	}
}

void FModularUIPresses::OnMenusTakeInput()
{
	bMenusHaveInput = true;
	ClosedFrame.Reset();
	DropKeysLetGo();
	for (TPair<FKey, FKeyDown>& Pair : Down)
	{
		Pair.Value.bAfterClose = false;
		Pair.Value.bHeldBack = false;
		Pair.Value.bGameHasIt = false;
	}
}

void FModularUIPresses::OnGameTakesInput(uint64 Frame, TConstArrayView<FKey> KeysGoingOn)
{
	bMenusHaveInput = false;
	const bool bJustClosed = ClosedFrame.IsSet() && Frame - ClosedFrame.GetValue() <= HandOverFrames;
	ClosedFrame.Reset();
	if (!bJustClosed)
	{
		DropKeysLetGo();
	}
	for (TPair<FKey, FKeyDown>& Pair : Down)
	{
		FKeyDown& Key = Pair.Value;
		const bool bNewPress = bJustClosed && Key.bAfterClose;
		Key.bHeldBack = !Key.IsForGame() || (!bNewPress && !GoesOn(Pair.Key, KeysGoingOn));
	}
}

void FModularUIPresses::OnGameForgotKeys(TConstArrayView<FKey> KeysGoingOn)
{
	for (TPair<FKey, FKeyDown>& Pair : Down)
	{
		if (Pair.Value.IsForGame() && GoesOn(Pair.Key, KeysGoingOn))
		{
			Pair.Value.bGameHasIt = false;
		}
	}
}

bool FModularUIPresses::IsDown(const FKey& Key) const
{
	const FKeyDown* Found = Down.Find(Key);
	return Found && !Found->bLetGo;
}

bool FModularUIPresses::IsHeldBack(const FKey& Key) const
{
	const FKey Button = Key == EKeys::Gamepad_LeftTriggerAxis ? EKeys::Gamepad_LeftTrigger : Key == EKeys::Gamepad_RightTriggerAxis ? EKeys::Gamepad_RightTrigger : Key;
	const FKeyDown* Found = Down.Find(Button);
	return Found && Found->bHeldBack;
}

bool FModularUIPresses::MayMoreGoOn() const
{
	return Algo::AnyOf(Down, [](const TPair<FKey, FKeyDown>& Pair) { return Pair.Value.bHeldBack && Pair.Value.IsForGame(); });
}

bool FModularUIPresses::IsSecondClickOfClose(const FKey& Button) const
{
	// Only the left button presses buttons, so a quick second press of another, such as an Extra Back Key going Back again, still counts.
	return Button == EKeys::LeftMouseButton && bClickClosedMenu && bMenusHaveInput;
}

TArray<FModularUIPresses::FKeyForGame> FModularUIPresses::TakeKeysForGame(TConstArrayView<FKey> KeysGoingOn)
{
	TArray<FKeyForGame> Taken;
	for (auto It = Down.CreateIterator(); It; ++It)
	{
		FKeyDown& Key = It.Value();
		if (Key.bHeldBack && Key.IsForGame() && GoesOn(It.Key(), KeysGoingOn))
		{
			Key.bHeldBack = false;
		}
		if (!Key.bHeldBack && !Key.bGameHasIt)
		{
			Key.bGameHasIt = true;
			Taken.Add({ It.Key(), Key.Device });
			if (Key.bLetGo)
			{
				It.RemoveCurrent();
			}
		}
	}
	return Taken;
}

bool FModularUIPresses::GoesOn(const FKey& Key, TConstArrayView<FKey> KeysGoingOn)
{
	const FKey Axis = GetTriggerAxis(Key);
	return KeysGoingOn.Contains(Key) || (Axis.IsValid() && KeysGoingOn.Contains(Axis));
}

void FModularUIPresses::DropKeysLetGo()
{
	for (auto It = Down.CreateIterator(); It; ++It)
	{
		if (It.Value().bLetGo)
		{
			It.RemoveCurrent();
		}
	}
}
