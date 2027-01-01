#pragma once

#include "CoreMinimal.h"

#include "ModularUINavigationState.generated.h"


/** How a player moves the highlight in menus now, the one lit thing a menu has. */
UENUM(BlueprintType)
enum class EModularNavigationInput : uint8
{
	/**
	 * The mouse points: the cursor shows where the player put it, and the widget the pointer moves onto takes the highlight. The default, until
	 * the player steps.
	 */
	Pointer,
	/** The arrow keys or Tab step the highlight: the cursor is hidden on it. */
	Keys,
	/** A gamepad steps the highlight: Common UI hides the cursor on it. */
	Gamepad
};


/** Helpers for telling the mouse from the keyboard and gamepad. */
namespace ModularUI
{
	/** How far the cursor has to move, in pixels, for the mouse to take over from the keys or a gamepad. */
	inline constexpr double MouseTakeOverDistance = 2.0;

	/** Whether the cursor moved far enough from From to To for the mouse to take over from the keys or a gamepad. */
	inline bool HasMouseMoved(const FVector2D& From, const FVector2D& To)
	{
		return FVector2D::DistSquared(From, To) >= FMath::Square(MouseTakeOverDistance);
	}
}


/**
 * One player's navigation input, and how input moves it from one to another, with nothing of Slate or Common UI in it, so it can be tested on
 * its own. The Modular UI Cursor Subsystem feeds it each input event, with what it knows of the game then, and acts on what changed:
 * - Pointer: a mouse move of at least 2 pixels from where the cursor rests, while Common Input says the mouse and keyboard are in use, a mouse
 *   press that isn't a gamepad's simulated click, or the wheel.
 * - Keys: an arrow key or Tab while a menu of the game takes input. Any keyboard key while on Gamepad keeps the player stepping, with the keys.
 * - Gamepad: Common Input switching to a gamepad, or a gamepad direction: the D-pad, or the stick past Slate's navigation thresholds.
 * - Keys becomes Pointer as gameplay takes the cursor back; Gamepad stays, as Common Input decides it.
 * - During a mouse drag and drop, the navigation keys and the stick change nothing.
 * The first press is a navigation press that moves the input from Pointer to Keys or Gamepad, decided from this state rather than from Common
 * Input's, which switches before the press reaches the subsystem. It waits to be answered until the end of the frame.
 */
struct MODULARUI_API FModularNavigationState
{
	/** The navigation input now. */
	EModularNavigationInput GetInput() const { return Input; }

	/** Whether the player points with the mouse now. */
	bool IsPointing() const { return Input == EModularNavigationInput::Pointer; }

	/** Whether the player steps with the keys or a gamepad now. */
	bool IsStepping() const { return Input != EModularNavigationInput::Pointer; }

	/** Whether a first press waits to be answered. */
	bool IsFirstPressPending() const { return bFirstPressPending; }

	/** Where the cursor rests: the mouse takes over once it moves 2 pixels from here. */
	FVector2D GetCursorRest() const { return CursorRest; }

	/**
	 * Whether the cursor is still where the engine put it, such as in the middle of the screen as a menu opened from play. Until it has moved 2
	 * pixels from there, it points at nothing, whatever it's on.
	 */
	bool IsCursorAsPlaced() const { return bCursorAsPlaced; }

	/**
	 * The cursor moved to Position. While the mouse and keyboard are in use, a move of 2 pixels from where it rests points. While they aren't,
	 * it's Common UI moving its gamepad cursor, which never counts: the cursor rests where it put it. Returns whether the input changed.
	 */
	bool OnPointerMoved(const FVector2D& Position, bool bMouseAndKeyboard);

	/** A mouse button went down at Position. It points, unless it's Common UI's simulated click for a gamepad's Accept. Returns whether the input changed. */
	bool OnPointerPressed(const FVector2D& Position, bool bSimulatedByGamepad);

	/** The wheel turned at Position. It points while the mouse and keyboard are in use. Returns whether the input changed. */
	bool OnWheel(const FVector2D& Position, bool bMouseAndKeyboard);

	/**
	 * A keyboard key went down. A navigation key, an arrow key or Tab, steps with the keys while a menu of the game takes input, and from
	 * Pointer, unless it's a held key repeating, it's the first press. Any key while on Gamepad steps with the keys. Nothing changes during a
	 * drag and drop. Returns whether the input changed.
	 */
	bool OnKeyboardKey(bool bNavigationKey, bool bMenuInput, bool bRepeat, bool bDragDropping);

	/**
	 * A gamepad direction: a D-pad press, or the stick past Slate's navigation thresholds. It steps with the gamepad, and from Pointer, it's the
	 * first press, also when Common Input switched to the gamepad earlier in the same frame. Nothing changes during a drag and drop. Returns
	 * whether the input changed.
	 */
	bool OnGamepadDirection(bool bDragDropping);

	/** Common Input switched to a gamepad, such as for a face button or the stick: it steps with the gamepad. Returns whether the input changed. */
	bool OnGamepadInputMethod();

	/** Gameplay took the cursor back, as the game viewport captures the mouse: Keys becomes Pointer; Gamepad stays. Returns whether the input changed. */
	bool OnViewportCapturedCursor();

	/** The engine put the cursor at Position itself, such as when it shows again in a menu after play hid it. It rests there: see Is Cursor As Placed. */
	void OnCursorPlaced(const FVector2D& Position);

	/** The cursor rests at Position, such as where it was as stepping began, or where it was moved onto the highlight. */
	void RestCursorAt(const FVector2D& Position);

	/** Answers the first press, if one waits: true once per first press. */
	bool ConsumeFirstPress();

	/** The frame's input is handled: a first press nothing answered is over. */
	void EndFrame();

	/**
	 * Sets the input directly, as Step To does, and Begin and End Keyboard Navigation, now deprecated. Pointer ends a waiting first press.
	 * Returns whether the input changed.
	 */
	bool SetInput(EModularNavigationInput NewInput);

private:
	EModularNavigationInput Input = EModularNavigationInput::Pointer;

	/** See Get Cursor Rest. */
	FVector2D CursorRest = FVector2D::ZeroVector;

	/** See Is Cursor As Placed. */
	bool bCursorAsPlaced = false;

	/** A navigation press moved the input from Pointer, and nothing answered it yet. */
	bool bFirstPressPending = false;

	/**
	 * Common Input moved the input from Pointer to Gamepad this frame. Common Input sees a press before the subsystem does, so a gamepad
	 * direction that switched it is still the first press.
	 */
	bool bLeftPointerThisFrame = false;
};
