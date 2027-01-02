#pragma once

#include "CoreMinimal.h"

#include "Blueprint/UserWidget.h"
#include "GameplayTagContainer.h"

#include "InventoryTypes.h"
#include "InventoryUITypes.h"

#include "InventoryShortcutWidget.generated.h"

class APawn;
class UInputAction;
class UInventoryItemWidget;
class UInventoryShortcutComponent;
class UModularInputKeyWidget;
class UTextBlock;
struct FInventoryChangeSet;


/**
 * One slot of the owning player's Inventory Shortcut Component, to look at: the slot's item and its name, the slot's own name, number and key,
 * and whether it's the selected slot. It's the one widget for a slot wherever it shows. On its own, such as on a HUD's shortcut bar, it follows
 * the player's slot by itself. Inside an Inventory Shortcut Button, such as on an inventory screen, the player fills and empties the slot. Inside
 * an Inventory Shortcut Menu Entry, the player picks the slot for an item, and the menu says what it shows.
 * Set Highlighted lights it: a menu's entry does so while it's the highlight, and on a HUD a game may, such as for the weapon in hand.
 * With Item Cell Size, its item is laid out on cells as in an inventory grid, so the slot is as big as the item's cells, up to Max Item Cells,
 * and one cell while it's empty.
 * Subclass it in C++ to show more of the slot, such as whether its item is the one in use, with Native On Refresh.
 */
UCLASS(Abstract, PrioritizeCategories = ("Inventory|Shortcut"))
class MODULARINVENTORYUI_API UInventoryShortcutWidget : public UUserWidget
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
	 * Lights the slot, or puts it out: Highlight shows, or on an empty slot Empty Highlight, if there is one. A shortcut menu's entry calls it as
	 * it becomes the highlight and stops being it. On a HUD it's yours to call, such as when the slot's weapon is taken in hand.
	 */
	UFUNCTION(BlueprintCallable, Category = "Inventory|Shortcut")
	void SetHighlighted(bool bInHighlighted);

	/** Whether the slot is lit, as Set Highlighted says. */
	UFUNCTION(BlueprintPure, Category = "Inventory|Shortcut")
	bool IsHighlighted() const { return bHighlighted; }

	/** Whether it's the one in a shortcut menu's entry, which lights it and says what it shows, rather than on its own, such as on a HUD. */
	UFUNCTION(BlueprintPure, Category = "Inventory|Shortcut")
	bool IsInMenuEntry() const { return bInMenuEntry; }

	/** The input action whose key Key Widget shows: the slot's own. None without a Key Widget. */
	const UInputAction* GetShownInputAction() const;

#if WITH_EDITOR
	virtual void ValidateCompiledWidgetTree(const UWidgetTree& BlueprintWidgetTree, class IWidgetCompilerLog& CompileLog) const override;

	/** Whether its Blueprint shows that it's lit: with a widget named Highlight, or through On Highlight Changed. */
	bool ShowsHighlight() const;
#endif

protected:
	//~ Begin UUserWidget Interface
	virtual void NativePreConstruct() override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;
	//~ End UUserWidget Interface

	/** The slot's item changed. Also fires with an unset item when the slot empties. */
	UFUNCTION(BlueprintImplementableEvent, Category = "Inventory|Shortcut")
	void OnShortcutChanged(FInventoryItemHandle Item);

	/** The slot was activated, such as by its key, to flash it. Item is unset for an empty slot. Never inside a shortcut menu's entry. */
	UFUNCTION(BlueprintImplementableEvent, Category = "Inventory|Shortcut")
	void OnShortcutActivated(FInventoryItemHandle Item);

	/** The slot became the selected one, or stopped being it, such as to light it on a hotbar. */
	UFUNCTION(BlueprintImplementableEvent, Category = "Inventory|Shortcut")
	void OnSelectedChanged(bool bIsSelected);

	/**
	 * The slot was lit or put out, as Set Highlighted says. For whatever Highlight can't do, such as dark words while the light is behind them.
	 * It also fires with false as a lit slot leaves the screen, so whatever it changed on true is put back on a HUD or a menu that's shown again.
	 */
	UFUNCTION(BlueprintImplementableEvent, Category = "Inventory|Shortcut")
	void OnHighlightChanged(bool bIsHighlighted);

	/** After the slot was shown again, for C++ subclasses to show more of its item. */
	virtual void NativeOnRefresh(FInventoryItemHandle Item) {}

	/** Whether a change in the inventory changes what the slot shows. By default, only a change to the slot's own item does. */
	virtual bool ShouldRefreshFor(const FInventoryChangeSet& Changes) const;

	/** Shows the slot as it is now. */
	void Refresh();

	/** Which slot of the component it shows, 0 for the first. Inside a shortcut button or a shortcut menu's entry, theirs counts instead. */
	UPROPERTY(EditAnywhere, Category = "Inventory|Shortcut", meta = (ClampMin = "0"))
	int32 SlotIndex = 0;

	/** Finds the slot by its tag instead, when set, such as Input.Shortcut.1, so it follows the slot if the slots are reordered. */
	UPROPERTY(EditAnywhere, Category = "Inventory|Shortcut")
	FGameplayTag SlotTag;

	/** The slot's item, upright. Hidden, not collapsed, while the slot is empty, so it keeps its space. It never takes clicks itself. */
	UPROPERTY(BlueprintReadOnly, Category = "Inventory|Shortcut", meta = (BindWidgetOptional))
	TObjectPtr<UInventoryItemWidget> ItemWidget;

	/** The name of the slot's item, such as Shotgun, or Empty Text. */
	UPROPERTY(BlueprintReadOnly, Category = "Inventory|Shortcut", meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> NameText;

	/** The slot's Display Name, such as Quick Use. */
	UPROPERTY(BlueprintReadOnly, Category = "Inventory|Shortcut", meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> SlotNameText;

	/** The slot's number, 1 for the first, such as the number key that activates it. */
	UPROPERTY(BlueprintReadOnly, Category = "Inventory|Shortcut", meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> NumberText;

	/**
	 * Shown only while the slot is empty, such as a dash or a faded outline. It's a widget of your own, where Empty Text is only what Name Text
	 * says meanwhile, so either works without the other. Collapsed while the slot holds an item, and it never takes the pointer. Filled Marker is
	 * its opposite.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Inventory|Shortcut", meta = (BindWidgetOptional))
	TObjectPtr<UWidget> EmptyMarker;

	/**
	 * Optional. Shown only while the slot holds an item, the opposite of Empty Marker, such as the background a filled slot has. With one
	 * background in each, only one is ever drawn, so a fade of the slots never shows one through the other. Collapsed while the slot is empty, and
	 * it never takes the pointer. Whatever is placed in it shows only on a filled slot, such as Key Widget, for a key an empty slot shouldn't
	 * show. Place it beside Empty Marker, not inside it, and keep Item Widget outside both. Without one, nothing changes.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Inventory|Shortcut", meta = (BindWidgetOptional))
	TObjectPtr<UWidget> FilledMarker;

	/**
	 * The key the player has mapped to the slot's input action, which follows rebinding. It shows on an empty slot too, so the player sees
	 * which key the slot has; placed inside Filled Marker, it shows only on a filled slot. In a shortcut menu, the key shown lights the slot's
	 * entry.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Inventory|Shortcut", meta = (BindWidgetOptional))
	TObjectPtr<UModularInputKeyWidget> KeyWidget;

	/** Shown only while the slot is the selected one, such as a frame around a hotbar's slot. */
	UPROPERTY(BlueprintReadOnly, Category = "Inventory|Shortcut", meta = (BindWidgetOptional))
	TObjectPtr<UWidget> SelectedMarker;

	/**
	 * Shown while the slot is lit, as Is Highlighted says, such as a glow or a frame. Hidden, not collapsed, the rest of the time, so nothing
	 * moves, and it never takes the pointer. In the designer it shows as you left it. Give it an Image Size smaller than the slot, so it never
	 * sizes the slot. Keep it outside Empty Marker, and outside Filled Marker unless there's an Empty Highlight.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Inventory|Shortcut", meta = (BindWidgetOptional))
	TObjectPtr<UWidget> Highlight;

	/**
	 * Optional. The lit look of an empty slot, where it should differ from a filled one's: a lit slot that's empty shows this, and Highlight
	 * stays hidden; a filled one shows Highlight. Without one, Highlight shows for both. Like Highlight, it's hidden the rest of the time, and it
	 * never takes the pointer. Place the two side by side, and this one outside Filled Marker.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Inventory|Shortcut", meta = (BindWidgetOptional))
	TObjectPtr<UWidget> EmptyHighlight;

	/** What Name Text says while the slot is empty. For a picture or an outline instead, name a widget EmptyMarker. */
	UPROPERTY(EditAnywhere, Category = "Inventory|Shortcut")
	FText EmptyText;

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
	// The two kinds of buttons around it say which slot it shows.
	friend class UInventoryShortcutButton;
	friend class UInventoryShortcutMenuEntry;

	/** Shows the slot with the tag when it's set, else the one at the index, as Slot Tag and Slot Index say on its own. */
	void SetSlot(int32 InSlotIndex, const FGameplayTag& InSlotTag);

	/** Shows a slot as it is now, and stays like that until it's called again. Only for a shortcut menu's entry, as its menu says when. */
	void ShowSlotOnce(UInventoryShortcutComponent* InShortcuts, int32 InSlotIndex);

	UFUNCTION()
	void HandlePawnChanged(APawn* OldPawn, APawn* NewPawn);

	UFUNCTION()
	void HandleShortcutsChanged();

	UFUNCTION()
	void HandleShortcutActivated(int32 ActivatedSlot, FInventoryItemHandle Item);

	UFUNCTION()
	void HandleShortcutSelected(int32 SelectedSlot, FInventoryItemHandle Item);

	void BindShortcuts(UInventoryShortcutComponent* NewShortcuts);

	/** Shows Highlight or Empty Highlight while the slot is lit, and hides both otherwise. */
	void RefreshHighlight();

	TWeakObjectPtr<UInventoryShortcutComponent> Shortcuts;
	FInventoryItemHandle ShownItem;
	bool bShownOnce = false;
	bool bShownSelected = false;
	bool bHighlighted = false;

	/** Set by the entry before this is constructed, so it never follows the player's slots by itself there: a menu that closes stays as it was. */
	bool bInMenuEntry = false;

	/** The item's state, such as a tag value, changes without the slots changing. */
	FInventoryRegistryListener RegistryListener;
};
