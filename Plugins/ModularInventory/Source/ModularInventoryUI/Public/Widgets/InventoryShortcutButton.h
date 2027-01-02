#pragma once

#include "CoreMinimal.h"

#include "CommonButtonBase.h"
#include "GameplayTagContainer.h"

#include "InventoryTypes.h"

#include "InventoryShortcutButton.generated.h"

class UInventoryShortcutWidget;


/**
 * A shortcut slot the player can fill and empty, such as on a shortcut bar of an inventory screen: a button around an Inventory Shortcut Widget,
 * which shows the slot. While an item is held, clicking the button or pressing Accept on it puts the item on the slot and puts the held item
 * back where it was, as the slot only points at it; dropping a dragged item on it does the same. A right-click empties the slot, as Right Click
 * Clears says. It's a Common UI button: style it like the cells.
 */
UCLASS(Abstract, PrioritizeCategories = ("Inventory|Shortcut"))
class MODULARINVENTORYUI_API UInventoryShortcutButton : public UCommonButtonBase
{
	GENERATED_BODY()

public:
	/** Stands for another slot, such as for each slot of a bar built in a loop. Slot Tag, when set, wins. */
	UFUNCTION(BlueprintCallable, Category = "Inventory|Shortcut")
	void SetSlotIndex(int32 InSlotIndex);

	/**
	 * Does what a right-click on the slot does: empties it, with Right Click Clears, while it has an item. False, doing nothing, while it's
	 * empty or its interaction is off, and while an item is held and Interaction Style's Held Right Click isn't As Usual, as the inventory
	 * screen answers the right-click then. The screen also asks it for a right-click during a mouse drag, which no widget gets from Slate.
	 */
	bool RightClick();

protected:
	//~ Begin UUserWidget Interface
	virtual void NativeOnInitialized() override;
	virtual void NativePreConstruct() override;
	virtual bool NativeOnDrop(const FGeometry& InGeometry, const FDragDropEvent& InDragDropEvent, UDragDropOperation* InOperation) override;
	virtual FReply NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;
	//~ End UUserWidget Interface

	/** A held item was put on the slot, but the slot doesn't take it. The item is still held. Say why here, such as with a message. */
	UFUNCTION(BlueprintImplementableEvent, Category = "Inventory|Shortcut")
	void OnAssignRefused(FInventoryItemHandle Item);

	/** Before On Assign Refused, for C++ subclasses. */
	virtual void NativeOnAssignRefused(FInventoryItemHandle Item) {}

	/** Shows the slot. */
	UPROPERTY(BlueprintReadOnly, Category = "Inventory|Shortcut", meta = (BindWidget))
	TObjectPtr<UInventoryShortcutWidget> ShortcutWidget;

	/** Which slot of the owning player's shortcut component it stands for, 0 for the first. */
	UPROPERTY(EditAnywhere, Category = "Inventory|Shortcut", meta = (ClampMin = "0"))
	int32 SlotIndex = 0;

	/** Finds the slot by its tag instead, when set, such as Input.Shortcut.1, so it follows the slot if the slots are reordered. */
	UPROPERTY(EditAnywhere, Category = "Inventory|Shortcut")
	FGameplayTag SlotTag;

	/**
	 * A right-click on it empties the slot. The item stays where it is. On an empty slot the right-click goes on, such as to Back with Right
	 * Mouse Button in Modular UI's Extra Back Keys. While an item is held, the inventory screen's Held Right Click answers a right-click on the
	 * slot first, during a mouse drag too, unless it's As Usual: Put Back and Rotate leave the slot as it is.
	 */
	UPROPERTY(EditAnywhere, Category = "Inventory|Shortcut")
	bool bRightClickClears = true;

private:
	/** Tells the shortcut widget which slot to show. */
	void RefreshSlot();

	void HandleClicked();

	/** Puts the held item on the slot and puts it back where it was. False when nothing is held or the slot doesn't take it. */
	bool AssignHeldItem();
};
