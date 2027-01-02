#pragma once

#include "CoreMinimal.h"

#include "Blueprint/DragDropOperation.h"

#include "InventoryDragDropOperation.generated.h"

class ULocalPlayer;
class UInventoryItemWidget;
class UInventoryUISubsystem;
class UModularUICursorSubsystem;


/**
 * A mouse drag of the held item. The drag only carries the hold; the subsystem knows what is held and where it can go.
 * Its drag visual, if it has one, shows the held item with the cell it's held by under the cursor, after a turn too, and goes as soon as
 * nothing is held, such as after a right-click puts the item back mid-drag.
 * Slate makes a drag of any press that moves a few pixels, as a quick or a shaky hand does while it clicks. So a drag that never took the item
 * from its place, let go where it lies, counts as the click it was meant to be (Drop As Click).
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
	 * The item widget pressed to start the drag, when the drag may still turn out to be a click on it. Null for a drag that can't, such as one
	 * that carries an item held already.
	 */
	TWeakObjectPtr<UInventoryItemWidget> PressedItemWidget;

	/**
	 * Follows the hold for as long as the drag lasts: with a cell size above 0, the drag visual's Offset keeps the middle of the cell the held
	 * item is held by under the cursor as it turns, for a visual laid out on cells Cell Size wide and Cell Gap apart; and whether the game's
	 * window stops being the active one, for Drag Cancelled; and whether the held item was ever aimed anywhere but where it lies, turned or
	 * split, for Drop As Click. Item widgets call it as they start a drag.
	 */
	void FollowHold(ULocalPlayer* LocalPlayer, float InCellSize, float InCellGap);

	/**
	 * Clicks the item the drag began on, when that's all the player did: let go where the item lies, it was never aimed anywhere else, turned or
	 * split. Nothing is put down or back then, and the item stays in hand only where a click picks it up. False for any other drag, and where a
	 * click does nothing: the held item is to be put down. Grids and slots call it from their Native On Drop, before they put anything down.
	 */
	bool DropAsClick(const FPointerEvent& PointerEvent);

	/**
	 * An inventory widget the drag was let go over refused the held item, and said so with the subsystem's Refused: Drag Cancelled then puts
	 * it back, rather than trying to put it down again and refusing a second time. Grids, slots, lists and shortcut buttons call it from their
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

	UFUNCTION()
	void HandleTargetChanged();

	void HandleGameWindowActiveChanged(bool bActive);

	/** Stops following the hold, once the drag ends. */
	void StopFollowingHold();

	/** Sets Offset from the cell the held item is held by, as it's turned now, while the visual is laid out on cells. */
	void RefreshOffset();

	float CellSize = 0.0f;
	float CellGap = 0.0f;
	bool bDropRefused = false;

	/** The held item was aimed anywhere but where it lies at some moment of the drag, turned or split, so wherever it ends, it's no click. */
	bool bMoved = false;

	/** The game's window stopped being the active one at some moment of the drag, such as for Alt+Tab. */
	bool bLeftGameWindow = false;

	/** Whether the held item was turned as Offset was last set, so only a turn sets it again. */
	bool bOffsetRotated = false;

	TWeakObjectPtr<ULocalPlayer> OwningPlayer;
	TWeakObjectPtr<UModularUICursorSubsystem> WatchedCursor;
	FDelegateHandle GameWindowHandle;
};
