﻿#include "ModularUIDragPresses.h"

namespace
{
	/** Forgets the buttons in Buttons that aren't in Held. */
	void KeepHeld(TSet<FKey>& Buttons, const TSet<FKey>& Held)
	{
		for (auto It = Buttons.CreateIterator(); It; ++It)
		{
			if (!Held.Contains(*It))
			{
				It.RemoveCurrent();
			}
		}
	}
}

bool FModularUIDragPresses::OnPress(const FKey& Button, bool bDragging, const TSet<FKey>& Held, bool bMayTake)
{
	Sync(bDragging, Held, Button);
	SeenButtons.Add(Button);

	// Only during a drag held with a button of its own, and never a press of one of its own buttons, such as one pressed again after the
	// game's window was in the background: that goes to Slate, as before.
	if (!bDragging || !bMayTake || DragButtons.IsEmpty() || DragButtons.Contains(Button))
	{
		return false;
	}
	TakenButtons.Add(Button);
	return true;
}

bool FModularUIDragPresses::OnRelease(const FKey& Button, bool bDragging, const TSet<FKey>& Held, bool bMayTake)
{
	// Button was down until now, so a drag first seen now started while it was held.
	TSet<FKey> HeldUntilNow = Held;
	HeldUntilNow.Add(Button);
	Sync(bDragging, HeldUntilNow, FKey());
	const bool bTaken = TakenButtons.Remove(Button) > 0;
	const bool bSeen = SeenButtons.Remove(Button) > 0;
	if (!bDragging)
	{
		return false;
	}

	// A press kept from Slate keeps its release from it too, as Slate ends the drag as a drop at any release it gets. Common UI's analog cursor
	// takes a thumb button's press as a key when something uses the key, so it's never seen here, though its release still comes: it's taken
	// too, unless it's one of the drag's own buttons.
	if (bTaken)
	{
		return true;
	}
	return bMayTake && !bSeen && IsThumbButton(Button) && !DragButtons.IsEmpty() && !DragButtons.Contains(Button);
}

void FModularUIDragPresses::OnTick(bool bDragging, const TSet<FKey>& Held)
{
	Sync(bDragging, Held, FKey());
}

bool FModularUIDragPresses::IsThumbButton(const FKey& Button)
{
	return Button.IsMouseButton() && Button != EKeys::LeftMouseButton && Button != EKeys::RightMouseButton && Button != EKeys::MiddleMouseButton;
}

void FModularUIDragPresses::Sync(bool bDragging, const TSet<FKey>& Held, const FKey& Pressed)
{
	// Buttons let go of without a release, such as while the game's window was in the background, where Slate forgets them, are forgotten.
	KeepHeld(TakenButtons, Held);
	KeepHeld(SeenButtons, Held);

	// Once the drag is over, the presses taken during it are let go of, so a button still held is one of the next drag's own.
	if (!bDragging)
	{
		bDragSeen = false;
		DragButtons.Reset();
		TakenButtons.Reset();
		return;
	}
	if (!bDragSeen)
	{
		bDragSeen = true;
		DragButtons = Held;
		DragButtons.Remove(Pressed);
	}
}
