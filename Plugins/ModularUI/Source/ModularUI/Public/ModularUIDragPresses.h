﻿#pragma once

#include "CoreMinimal.h"

#include "InputCoreTypes.h"


/**
 * Which mouse presses and releases the Modular UI Cursor Subsystem keeps from Slate during a drag and drop with the mouse, worked out from the
 * presses and releases it's told about, with nothing of Slate in it, so it can be tested on its own. Slate passes no press to any widget
 * during a drag, and the release of any button ends the drag as a drop. So while a drag runs, and a press may be taken, such as in a menu:
 * - The drag's own buttons are those held as the drag is first seen. Their presses and releases go to Slate as usual, so letting go of one
 *   ends the drag as a drop, as it always has.
 * - A press of any other button is taken, to be offered to the menus under the pointer, and so is its release while the drag goes on.
 * - The release of a thumb button whose press was never seen, as Common UI's analog cursor took the press as a key, is taken too.
 * - A drag with no button held as it's first seen, such as one dropped with a click, takes nothing.
 * Once the drag is over, every release goes to Slate as usual.
 */
class MODULARUI_API FModularUIDragPresses
{
public:
	/**
	 * A mouse button went down, or went down again as a double-click: true to take the press. bDragging is whether a drag and drop runs now,
	 * Held the mouse buttons down now, Button among them, and bMayTake whether the press may be taken at all, such as only while a menu takes
	 * the input, and never for Common UI's simulated click for a gamepad's Accept.
	 */
	bool OnPress(const FKey& Button, bool bDragging, const TSet<FKey>& Held, bool bMayTake);

	/**
	 * A mouse button came up: true to take the release. Held is the mouse buttons still down, Button no longer among them. bMayTake is whether
	 * the release of a thumb button whose press was never seen may be taken; a release whose press was taken is taken while the drag goes on.
	 */
	bool OnRelease(const FKey& Button, bool bDragging, const TSet<FKey>& Held, bool bMayTake);

	/** Once a frame, after its input: whether a drag and drop runs now, and the mouse buttons down now. */
	void OnTick(bool bDragging, const TSet<FKey>& Held);

	/** Whether Button is a mouse button other than the left, right and middle ones, such as a thumb button. */
	static bool IsThumbButton(const FKey& Button);

private:
	/**
	 * Brings what it knows up to date: buttons no longer in Held are forgotten, and a drag first seen now takes the buttons in Held as its
	 * own, apart from Pressed, a button that only now went down.
	 */
	void Sync(bool bDragging, const TSet<FKey>& Held, const FKey& Pressed);

	/** Whether the drag running now has been seen, so its own buttons are known. */
	bool bDragSeen = false;

	/** The drag's own buttons: those held as it was first seen. */
	TSet<FKey> DragButtons;

	/** Buttons still down whose presses were taken: their releases are taken while the drag they were pressed during goes on. */
	TSet<FKey> TakenButtons;

	/** Buttons still down whose presses were seen, taken or not, so a release whose press was never seen can be told apart. */
	TSet<FKey> SeenButtons;
};
