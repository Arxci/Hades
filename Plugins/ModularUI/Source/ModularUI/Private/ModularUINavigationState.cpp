#include "ModularUINavigationState.h"

bool FModularNavigationState::OnPointerMoved(const FVector2D& Position, bool bMouseAndKeyboard)
{
	// Common UI's gamepad cursor, moved onto focus as a gamepad steps: where it lands is where the cursor rests.
	if (!bMouseAndKeyboard)
	{
		RestCursorAt(Position);
		return false;
	}

	// Only as far as the player moves it: the cursor moved onto the highlight lands where it rests.
	if (!ModularUI::HasMouseMoved(CursorRest, Position))
	{
		return false;
	}
	RestCursorAt(Position);
	return SetInput(EModularNavigationInput::Pointer);
}

bool FModularNavigationState::OnPointerPressed(const FVector2D& Position, bool bSimulatedByGamepad)
{
	// Common UI turns a gamepad's Accept into a press of the left mouse button at the highlight, which isn't the player pointing.
	if (bSimulatedByGamepad)
	{
		return false;
	}
	RestCursorAt(Position);
	return SetInput(EModularNavigationInput::Pointer);
}

bool FModularNavigationState::OnWheel(const FVector2D& Position, bool bMouseAndKeyboard)
{
	if (!bMouseAndKeyboard)
	{
		return false;
	}
	RestCursorAt(Position);
	return SetInput(EModularNavigationInput::Pointer);
}

bool FModularNavigationState::OnKeyboardKey(bool bNavigationKey, bool bMenuInput, bool bRepeat, bool bDragDropping)
{
	// A drag and drop is the mouse's gesture.
	if (bDragDropping)
	{
		return false;
	}

	// The player hasn't pointed since the gamepad, so they still step, now with the keys, whatever the key.
	if (Input == EModularNavigationInput::Gamepad)
	{
		return SetInput(EModularNavigationInput::Keys);
	}

	// Only a key that moves the highlight, in a menu: shortcut keys, such as I or Escape, and keys pressed in play leave the input as it is.
	if (!bNavigationKey || !bMenuInput || Input != EModularNavigationInput::Pointer)
	{
		return false;
	}
	bFirstPressPending = !bRepeat;
	return SetInput(EModularNavigationInput::Keys);
}

bool FModularNavigationState::OnGamepadDirection(bool bDragDropping)
{
	if (bDragDropping)
	{
		return false;
	}

	// Once per press that leaves Pointer, so a stick sending its two axes in the same frame makes one first press.
	if (Input == EModularNavigationInput::Pointer || bLeftPointerThisFrame)
	{
		bFirstPressPending = true;
		bLeftPointerThisFrame = false;
	}
	return SetInput(EModularNavigationInput::Gamepad);
}

bool FModularNavigationState::OnGamepadInputMethod()
{
	if (Input == EModularNavigationInput::Gamepad)
	{
		return false;
	}
	bLeftPointerThisFrame = Input == EModularNavigationInput::Pointer;
	Input = EModularNavigationInput::Gamepad;
	return true;
}

bool FModularNavigationState::OnViewportCapturedCursor()
{
	return Input == EModularNavigationInput::Keys && SetInput(EModularNavigationInput::Pointer);
}

void FModularNavigationState::OnCursorPlaced(const FVector2D& Position)
{
	CursorRest = Position;
	bCursorAsPlaced = true;
}

void FModularNavigationState::RestCursorAt(const FVector2D& Position)
{
	bCursorAsPlaced = bCursorAsPlaced && !ModularUI::HasMouseMoved(CursorRest, Position);
	CursorRest = Position;
}

bool FModularNavigationState::ConsumeFirstPress()
{
	const bool bWasPending = bFirstPressPending;
	bFirstPressPending = false;
	return bWasPending;
}

void FModularNavigationState::EndFrame()
{
	bFirstPressPending = false;
	bLeftPointerThisFrame = false;
}

bool FModularNavigationState::SetInput(EModularNavigationInput NewInput)
{
	// Pointing again ends whatever stepping began.
	if (NewInput == EModularNavigationInput::Pointer)
	{
		bFirstPressPending = false;
		bLeftPointerThisFrame = false;
	}
	if (Input == NewInput)
	{
		return false;
	}
	Input = NewInput;
	return true;
}
