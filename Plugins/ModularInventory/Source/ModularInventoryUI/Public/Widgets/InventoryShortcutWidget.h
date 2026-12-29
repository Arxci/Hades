#pragma once

#include "CoreMinimal.h"

#include "CommonButtonBase.h"
#include "GameplayTagContainer.h"

#include "InventoryTypes.h"
#include "InventoryUITypes.h"

#include "InventoryShortcutWidget.generated.h"

class APawn;
class UInventoryItemWidget;
class UInventoryShortcutComponent;
class UModularInputKeyWidget;
class UTextBlock;
struct FInventoryChangeSet;


/**
 * One slot of the owning player's Inventory Shortcut Component, such as on a HUD's shortcut bar or an inventory screen: the slot's item and its
 * name, the slot's own name, number and key, whether it's the selected slot, and a way to fill it. While an item is held, clicking the slot or
 * pressing Accept on it puts the item on the slot and puts the held item back where it was, as the slot only points at it; dropping a dragged
 * item on the slot does the same. A right-click empties the slot, as Right Click Clears says. It's a Common UI button: style it like the cells.
 * With Item Cell Size, its item is laid out on cells as in an inventory grid, so the slot is as big as the item's cells, up to Max Item
 * Cells, and one cell while it's empty: the same three settings a shortcut menu's entry has.
 * Subclass it in C++ to show more of the slot, such as whether its item is the one in use, with Native On Refresh.
 */
UCLASS(Abstract)
class MODULARINVENTORYUI_API UInventoryShortcutWidget : public UCommonButtonBase
{
	GENERATED_BODY()

public:
	/** Shows another slot, such as for each slot of a bar built in a loop. Slot Tag, when set, wins. */
	UFUNCTION(BlueprintCallable, Category = "Inventory|Shortcut")
	void SetSlotIndex(int32 InSlotIndex);

	/** The slot shown: the one with Slot Tag when it's set, else Slot Index. -1 when no slot has Slot Tag. */
	UFUNCTION(BlueprintPure, Category = "Inventory|Shortcut")
	int32 GetSlotIndex() const;

	/** The slot's item; unset while it's empty. */
	UFUNCTION(BlueprintPure, Category = "Inventory|Shortcut")
	FInventoryItemHandle GetSlotItem() const;

	/** The owning player's shortcut component, found on its pawn. */
	UFUNCTION(BlueprintPure, Category = "Inventory|Shortcut")
	UInventoryShortcutComponent* GetShortcuts() const { return Shortcuts.Get(); }

	/**
	 * Does what a right-click on the slot does: empties it, with Right Click Clears, while it has an item. False, doing nothing, while it's
	 * empty or its interaction is off, and while an item is held and Interaction Style's Held Right Click isn't As Usual, as the inventory
	 * screen answers the right-click then. The screen also asks it for a right-click during a mouse drag, which no widget gets from Slate.
	 */
	bool RightClick();

#if WITH_EDITOR
	virtual void ValidateCompiledWidgetTree(const UWidgetTree& BlueprintWidgetTree, class IWidgetCompilerLog& CompileLog) const override;
#endif

protected:
	//~ Begin UUserWidget Interface
	virtual void NativeOnInitialized() override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;
	virtual bool NativeOnDrop(const FGeometry& InGeometry, const FDragDropEvent& InDragDropEvent, UDragDropOperation* InOperation) override;
	virtual FReply NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;
	//~ End UUserWidget Interface

	/** The slot's item changed. Also fires with an unset item when the slot empties. */
	UFUNCTION(BlueprintImplementableEvent, Category = "Inventory|Shortcut")
	void OnShortcutChanged(FInventoryItemHandle Item);

	/** The slot was activated, such as by its key, to flash it. Item is unset for an empty slot. */
	UFUNCTION(BlueprintImplementableEvent, Category = "Inventory|Shortcut")
	void OnShortcutActivated(FInventoryItemHandle Item);

	/** A held item was put on the slot, but the slot doesn't take it. The item is still held. Say why here, such as with a message. */
	UFUNCTION(BlueprintImplementableEvent, Category = "Inventory|Shortcut")
	void OnAssignRefused(FInventoryItemHandle Item);

	/** The slot became the selected one, or stopped being it, such as to light it on a hotbar. */
	UFUNCTION(BlueprintImplementableEvent, Category = "Inventory|Shortcut")
	void OnSelectedChanged(bool bIsSelected);

	/** After the slot was shown again, for C++ subclasses to show more of its item. */
	virtual void NativeOnRefresh(FInventoryItemHandle Item) {}

	/** Before On Assign Refused, for C++ subclasses. */
	virtual void NativeOnAssignRefused(FInventoryItemHandle Item) {}

	/** Whether a change in the inventory changes what the slot shows. By default, only a change to the slot's own item does. */
	virtual bool ShouldRefreshFor(const FInventoryChangeSet& Changes) const;

	/** Which slot of the component it shows, 0 for the first. */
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

	/**
	 * The slot's item, upright. Hidden, not collapsed, while the slot is empty, so it keeps its space. It never takes clicks itself, so it
	 * can't be dragged out of the slot. With Item Cell Size, it's laid out on cells as in an inventory grid.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Inventory|Shortcut", meta = (BindWidgetOptional))
	TObjectPtr<UInventoryItemWidget> ItemWidget;

	/** The name of the slot's item, such as Shotgun: the same named widget a shortcut menu's entry has. It says nothing while the slot is empty. */
	UPROPERTY(BlueprintReadOnly, Category = "Inventory|Shortcut", meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> NameText;

	/** The slot's Display Name, such as Quick Use: the same name a shortcut menu's entry has for it. */
	UPROPERTY(BlueprintReadOnly, Category = "Inventory|Shortcut", meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> SlotNameText;

	/** The slot's number, 1 for the first, such as the number key that activates it. */
	UPROPERTY(BlueprintReadOnly, Category = "Inventory|Shortcut", meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> NumberText;

	/**
	 * Shown only while the slot is empty, such as a dash or a faded outline. Collapsed while the slot holds an item, and it never takes the
	 * pointer. Filled Marker is its opposite.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Inventory|Shortcut", meta = (BindWidgetOptional))
	TObjectPtr<UWidget> EmptyMarker;

	/**
	 * Optional. Shown only while the slot holds an item, the opposite of Empty Marker, such as the background a filled slot has: the same
	 * named widget a shortcut menu's entry has. With one background in each, only one is ever drawn, so a fade of the slots never shows one
	 * through the other. Collapsed while the slot is empty, and it never takes the pointer. Whatever is placed in it shows only on a filled
	 * slot, such as Key Widget, for a key an empty slot shouldn't show. Place it beside Empty Marker, not inside it, and keep Item Widget
	 * outside both. Without one, nothing changes.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Inventory|Shortcut", meta = (BindWidgetOptional))
	TObjectPtr<UWidget> FilledMarker;

	/**
	 * The key the player has mapped to the slot's input action, which follows rebinding. It shows on an empty slot too, so the player sees
	 * which key the slot has; placed inside Filled Marker, it shows only on a filled slot.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Inventory|Shortcut", meta = (BindWidgetOptional))
	TObjectPtr<UModularInputKeyWidget> KeyWidget;

	/** Shown only while the slot is the selected one, such as a frame around a hotbar's slot. */
	UPROPERTY(BlueprintReadOnly, Category = "Inventory|Shortcut", meta = (BindWidgetOptional))
	TObjectPtr<UWidget> SelectedMarker;

	/**
	 * Lays Item Widget out as a grid does, on cells this size: a 2 x 1 item is two cells wide, its icon unstretched, and an empty slot is one
	 * cell. Match the inventory grid's Cell Size. 0 leaves Item Widget at its icon's own size, for a slot of one fixed size: put it in a Scale
	 * Box then.
	 */
	UPROPERTY(EditAnywhere, Category = "Inventory|Shortcut", meta = (ClampMin = "0"))
	float ItemCellSize = 0.0f;

	/** Space between those cells, for items bigger than one cell. Match the inventory grid's Cell Gap. Shown while Item Cell Size is set. */
	UPROPERTY(EditAnywhere, Category = "Inventory|Shortcut", meta = (ClampMin = "0", EditCondition = "ItemCellSize > 0", EditConditionHides))
	float ItemCellGap = 0.0f;

	/**
	 * The most cells Item Widget covers, across and down, such as 2 x 1 for a slot that's never more than two cells wide and one tall. An item
	 * with more cells that way is drawn smaller, to fit, keeping its shape. 0 is no limit that way, so 0 x 0, the default, shows every item at
	 * its full size. Shown while Item Cell Size is set.
	 */
	UPROPERTY(EditAnywhere, Category = "Inventory|Shortcut", meta = (ClampMin = "0", EditCondition = "ItemCellSize > 0", EditConditionHides))
	FIntPoint MaxItemCells = FIntPoint::ZeroValue;

private:
	UFUNCTION()
	void HandlePawnChanged(APawn* OldPawn, APawn* NewPawn);

	UFUNCTION()
	void HandleShortcutsChanged();

	UFUNCTION()
	void HandleShortcutActivated(int32 ActivatedSlot, FInventoryItemHandle Item);

	UFUNCTION()
	void HandleShortcutSelected(int32 SelectedSlot, FInventoryItemHandle Item);

	void HandleClicked();

	/** Puts the held item on the slot and puts it back where it was. False when nothing is held or the slot doesn't take it. */
	bool AssignHeldItem();

	void BindShortcuts(UInventoryShortcutComponent* NewShortcuts);

protected:
	/** Shows the slot as it is now. */
	void Refresh();

private:

	TWeakObjectPtr<UInventoryShortcutComponent> Shortcuts;
	FInventoryItemHandle ShownItem;
	bool bShownOnce = false;
	bool bShownSelected = false;

	/** The item's state, such as a tag value, changes without the slots changing. */
	FInventoryRegistryListener RegistryListener;
};
