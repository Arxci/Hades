#pragma once

#include "CoreMinimal.h"

#include "Blueprint/DragDropOperation.h"

#include "InventoryDragDropOperation.generated.h"

class ULocalPlayer;
class UInventoryUISubsystem;
class UModularUICursorSubsystem;


/**
 * A mouse drag of the held item. The drag only carries the hold; the subsystem knows what is held and where it can go.
 * Its drag visual, if it has one, shows the held item with the cell it's held by under the cursor, after a turn too, and goes as soon as
 * nothing is held, such as after a right-click puts the item back mid-drag.
 * Let go over an inventory widget, that widget puts the held item down, or refuses it and says so once. Let go anywhere else, the held item
 * goes down where it's drawn with Snap Held Item, at the spot aimed at last; with nothing aimed at, it fires the subsystem's On Dropped Outside
 * and goes back; otherwise it goes back. A drag Slate ends with the mouse button still down, such as for Escape, or one that ends while the
 * game's window isn't the active one, such as for Alt+Tab, puts the held item back. Let go anywhere but an inventory widget, the drag only
 * acts on the hold it carries, never on an item held since by other means, such as with the Move action.
 */
UCLASS()
class MODULARINVENTORYUI_API UInventoryDragDropOperation : public UDragDropOperation
{
	GENERATED_BODY()

public:
	TWeakObjectPtr<UInventoryUISubsystem> Interaction;

	/**
	 * Follows the hold for as long as the drag lasts: with a cell size above 0, the drag visual's Offset keeps the middle of the cell the held
	 * item is held by under the cursor as it turns, for a visual laid out on cells Cell Size wide and Cell Gap apart; and whether the game's
	 * window stops being the active one, for Drag Cancelled. Item widgets call it as they start a drag.
	 */
	void FollowHold(ULocalPlayer* LocalPlayer, float InCellSize, float InCellGap);

	/**
	 * An inventory widget the drag was let go over refused the held item, and said so with the subsystem's Refused: Drag Cancelled then puts
	 * it back, rather than trying to put it down again and refusing a second time. Grids, slots, lists and shortcut slots call it from their
	 * Native On Drop.
	 */
	void MarkDropRefused() { bDropRefused = true; }

	/**
	 * Whether an inventory widget the drag was let go over refused the held item already, so a widget around it, such as the list around a
	 * list entry, doesn't try to put it down too.
	 */
	bool IsDropRefused() const { return bDropRefused; }

protected:
	//~ Begin UDragDropOperation Interface
	virtual void Drop_Implementation(const FPointerEvent& PointerEvent) override;
	virtual void DragCancelled_Implementation(const FPointerEvent& PointerEvent) override;
	//~ End UDragDropOperation Interface

private:
	UFUNCTION()
	void HandleHeldItemChanged();

	void HandleGameWindowActiveChanged(bool bActive);

	/** Stops following the hold, once the drag ends. */
	void StopFollowingHold();

	/** Sets Offset from the cell the held item is held by, as it's turned now, while the visual is laid out on cells. */
	void RefreshOffset();

	float CellSize = 0.0f;
	float CellGap = 0.0f;
	bool bDropRefused = false;

	/** The game's window stopped being the active one at some moment of the drag, such as for Alt+Tab. */
	bool bLeftGameWindow = false;

	/** Whether the held item was turned as Offset was last set, so only a turn sets it again. */
	bool bOffsetRotated = false;

	TWeakObjectPtr<ULocalPlayer> OwningPlayer;
	TWeakObjectPtr<UModularUICursorSubsystem> WatchedCursor;
	FDelegateHandle GameWindowHandle;
};
