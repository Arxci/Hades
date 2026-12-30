#pragma once

#include "CoreMinimal.h"

#include "Input/UIActionBindingHandle.h"

#include "InventoryTypes.h"
#include "Widgets/InventoryItemMenuWidget.h"
#include "Widgets/ModularButton.h"

#include "InventoryShortcutMenuWidget.generated.h"

class UInputAction;
class UInventoryItemWidget;
class UInventoryShortcutComponent;
class UTextBlock;


/**
 * One shortcut slot in a shortcut menu, a Modular Button: its key, its number and name, and the item on it now. It shows the highlight as every
 * Modular Button does, with Highlight Style and a widget named Highlight, and, for an empty slot that should light differently, a widget
 * named EmptyHighlight in Highlight's place. Key Widget, Modular Button's, shows the slot's key, which follows rebinding. In the menu, that key
 * lights the entry, and Accept or a click picks it.
 * With Item Cell Size, its item is laid out on cells as in an inventory grid, so the entry is as big as the item's cells, up to Max Item Cells,
 * and one cell while the slot is empty: the same three settings an Inventory Shortcut Widget has.
 * Placed straight in a Canvas Panel, it's drawn over the entries beside it while it's the highlight, so a look that reaches past it, such as a
 * glow, isn't covered by them.
 */
UCLASS(Abstract)
class MODULARINVENTORYUI_API UInventoryShortcutMenuEntry : public UModularButton
{
	GENERATED_BODY()

public:
	/** Shows a slot of Shortcuts. The menu calls it for the entries it makes, and for those placed in its designer, with their own Slot Index. */
	void SetShortcutSlot(const UInventoryShortcutComponent* Shortcuts, int32 InSlotIndex);

	int32 GetSlotIndex() const { return SlotIndex; }

	/** The input action whose key the entry shows for its slot, which lights the entry in a shortcut menu. None for an entry without a Key Widget. */
	const UInputAction* GetShownSlotAction() const;

#if WITH_EDITOR
	virtual void ValidateCompiledWidgetTree(const UWidgetTree& BlueprintWidgetTree, class IWidgetCompilerLog& CompileLog) const override;
#endif

protected:
	//~ Begin UUserWidget Interface
	virtual void NativePreConstruct() override;
	virtual void NativeConstruct() override;
	//~ End UUserWidget Interface

	//~ Begin UModularButton Interface
	/** The slot's input action, whose key the player has mapped to the slot, for Key Widget. */
	virtual const UInputAction* GetKeyWidgetInputAction() const override;

	/** Highlight shows while the entry is the highlight, except on an empty slot of an entry with an Empty Highlight, which shows then. */
	virtual bool ShouldShowHighlightWidget() const override;

	/** Draws the entry over the ones beside it while it's the highlight, and shows Empty Highlight on an empty slot. */
	virtual void NativeOnHighlightChanged(bool bIsHighlighted) override;
	//~ End UModularButton Interface

	/** The slot was shown, such as to mark the slot the item is on already. Item is the slot's item now, unset while it's empty. */
	UFUNCTION(BlueprintImplementableEvent, Category = "Shortcut Menu Entry")
	void OnShortcutSlotShown(int32 ShownSlotIndex, FInventoryItemHandle Item);

	/**
	 * The slot this entry shows, 0 being the first, for entries placed in the shortcut menu's designer, such as the spokes of a wheel.
	 * Entries the menu makes for its Entry Panel are given theirs.
	 */
	UPROPERTY(EditAnywhere, Category = "Shortcut Menu Entry", meta = (ClampMin = "0"))
	int32 SlotIndex = 0;

	/** Slot Index + 1, such as a number in the slot's corner. */
	UPROPERTY(BlueprintReadOnly, Category = "Shortcut Menu Entry", meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> NumberText;

	/** The slot's Display Name, such as Quick Use. */
	UPROPERTY(BlueprintReadOnly, Category = "Shortcut Menu Entry", meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> SlotNameText;

	/**
	 * The item on the slot, upright. Hidden, not collapsed, while the slot is empty, so it keeps its space. With Item Cell Size, it's laid out
	 * on cells as in an inventory grid.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Shortcut Menu Entry", meta = (BindWidgetOptional))
	TObjectPtr<UInventoryItemWidget> ItemWidget;

	/** The name of the item on the slot, or Empty Text. */
	UPROPERTY(BlueprintReadOnly, Category = "Shortcut Menu Entry", meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> NameText;

	/**
	 * Shown only while the slot is empty, such as a dimmed outline: the same named widget an Inventory Shortcut Widget has. It's a widget of
	 * your own, where Empty Text is only what Name Text says meanwhile, so either works without the other, and both can be used. Collapsed
	 * while the slot holds an item, and it never takes the pointer. Filled Marker is its opposite.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Shortcut Menu Entry", meta = (BindWidgetOptional))
	TObjectPtr<UWidget> EmptyMarker;

	/**
	 * Optional. Shown only while the slot holds an item, the opposite of Empty Marker, such as the background a filled slot has: the same
	 * named widget an Inventory Shortcut Widget has. With one background in each, only one is ever drawn, so a fade of the menu never shows
	 * one through the other. Collapsed while the slot is empty, and it never takes the pointer. Place it beside Empty Marker, not inside it,
	 * and keep Item Widget outside both. Without one, nothing changes.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Shortcut Menu Entry", meta = (BindWidgetOptional))
	TObjectPtr<UWidget> FilledMarker;

	/**
	 * Optional. The lit look of an empty slot, where it should differ from a filled one's: while the entry is the highlight and its slot is
	 * empty, this shows and Modular Button's Highlight stays hidden; on a filled slot, Highlight shows and this stays hidden. Without one,
	 * Highlight shows for both. Hidden keeps its space, so nothing moves, and it never takes the pointer. In the designer it shows as you
	 * left it. Empty Marker and Filled Marker say what the slot holds; Highlight and Empty Highlight say the entry is the highlight, so keep
	 * it outside Filled Marker and Highlight. Highlight Style, if the entry has one, shows on both.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Shortcut Menu Entry", meta = (BindWidgetOptional))
	TObjectPtr<UWidget> EmptyHighlight;

	/** What Name Text says while the slot is empty. For a picture or an outline instead, name a widget EmptyMarker. */
	UPROPERTY(EditAnywhere, Category = "Shortcut Menu Entry")
	FText EmptyText;

	/**
	 * Lays Item Widget out as a grid does, on cells this size: a 2 x 1 item is two cells wide, its icon unstretched, and an empty slot is one
	 * cell. Match the inventory grid's Cell Size. 0 leaves Item Widget at its icon's own size, for an entry of one fixed size: put it in a Scale
	 * Box then.
	 */
	UPROPERTY(EditAnywhere, Category = "Shortcut Menu Entry", meta = (ClampMin = "0"))
	float ItemCellSize = 0.0f;

	/** Space between those cells, for items bigger than one cell. Match the inventory grid's Cell Gap. Shown while Item Cell Size is set. */
	UPROPERTY(EditAnywhere, Category = "Shortcut Menu Entry", meta = (ClampMin = "0", EditCondition = "ItemCellSize > 0", EditConditionHides))
	float ItemCellGap = 0.0f;

	/**
	 * The most cells Item Widget covers, across and down, such as 2 x 1 for an entry that's never more than two cells wide and one tall. An item
	 * with more cells that way is drawn smaller, to fit, keeping its shape. 0 is no limit that way, so 0 x 0, the default, shows every item at
	 * its full size. Shown while Item Cell Size is set.
	 */
	UPROPERTY(EditAnywhere, Category = "Shortcut Menu Entry", meta = (ClampMin = "0", EditCondition = "ItemCellSize > 0", EditConditionHides))
	FIntPoint MaxItemCells = FIntPoint::ZeroValue;

private:
	/** Shows Empty Highlight while the entry is the highlight and its slot is empty, and hides it otherwise. */
	void RefreshEmptyHighlight();

	/** The slot's input action, whose key Key Widget shows. It isn't the entry's own, so the key lights the entry without pressing it. */
	UPROPERTY(Transient)
	TObjectPtr<const UInputAction> SlotInputAction;

	/** The slot shown last holds an item, which says whether Highlight or Empty Highlight lights. */
	bool bSlotFilled = false;

	/** Its ZOrder in a Canvas Panel is one higher than in the designer, while it's the highlight. */
	bool bDrawnOnTop = false;
};


/** What a shortcut menu does when the slot picked holds another item, and the menu's item is on a slot of its own. */
UENUM(BlueprintType)
enum class EInventoryShortcutTakenSlot : uint8
{
	/** The menu's item takes the slot, and the item that was on it is left on no slot. */
	Replace,
	/**
	 * The two items trade slots, as a hotbar does when one entry is dropped on another. Where the other item doesn't suit the slot it would move
	 * to, such as one its Filter refuses, the menu's item takes the slot as Replace does.
	 */
	Swap
};


/**
 * Picks one of the player's shortcut slots for an item, such as the quick slot keys or a weapon wheel's spokes. The Assign Shortcut item
 * action opens it from an item menu; it opens where the screen opens item menus, replacing that menu.
 * Beside the item, it's a context menu like any other. For a modal picker, as some survival horror games do, set Placement to As Designed,
 * lay Menu Panel out in the middle of the screen, and give the root a dim full-screen backdrop.
 * Picking a slot puts the item on it, moving it from any other slot; picking the slot it's on already takes it off. A slot that holds another
 * item gives it up, or trades it for the slot the menu's item was on, as Taken Slot says.
 * The key an entry shows in its Key Widget lights the entry, as stepping there does, unless the menu uses that input action itself, such as for
 * Back.
 * Its entries are made one of two ways, never both: from Slot Entry Class into Entry Panel, one per slot in order, or placed in the designer
 * anywhere inside Menu Panel but Entry Panel, each with its Slot Index, such as the spokes of a wheel. Don't put entries of your own inside
 * Entry Panel: it's emptied each time. It can list item actions too, under the slots.
 */
UCLASS(Abstract, Blueprintable)
class MODULARINVENTORYUI_API UInventoryShortcutMenuWidget : public UInventoryItemMenuWidget
{
	GENERATED_BODY()

public:
	//~ Begin UModularActivatableWidget Interface
	virtual UWidget* FindFocusTarget() const override;
	//~ End UModularActivatableWidget Interface

	/** Whether a shortcut slot takes the item, or it's on one already, or it has an action to list. */
	virtual bool CanOpenFor(const FInventoryItemActionContext& Context) const override;

	/**
	 * The entry showing a slot, 0 being the first, while the menu is open: placed in the designer or made for Entry Panel. None for a slot with
	 * no entry. Use it to highlight or focus a slot's entry yourself, such as to send a direction straight to the slot on that side.
	 */
	UFUNCTION(BlueprintPure, Category = "Shortcut Menu")
	UInventoryShortcutMenuEntry* GetSlotEntry(int32 SlotIndex) const;

#if WITH_EDITOR
	virtual void ValidateCompiledWidgetTree(const UWidgetTree& BlueprintWidgetTree, class IWidgetCompilerLog& CompileLog) const override;
#endif

protected:
	//~ Begin UUserWidget Interface
	virtual void NativeOnInitialized() override;
	//~ End UUserWidget Interface

	//~ Begin UCommonActivatableWidget Interface
	virtual void NativeOnActivated() override;
	//~ End UCommonActivatableWidget Interface

	//~ Begin UModularContextMenuWidget Interface
	virtual FText GetEntryDescription(UCommonButtonBase* Entry) const override;
	//~ End UModularContextMenuWidget Interface

	//~ Begin UInventoryItemMenuWidget Interface
	virtual void NativeOnItemChanged() override;
	//~ End UInventoryItemMenuWidget Interface

	/** A slot refused the item, such as one only for weapons. The menu stays open. Say why here, after Refused Hint shows. */
	UFUNCTION(BlueprintImplementableEvent, Category = "Shortcut Menu")
	void OnAssignRefused(int32 SlotIndex, FInventoryItemHandle RefusedItem);

	/** The player's shortcut component, found on the owning player's pawn. */
	UInventoryShortcutComponent* GetShortcuts() const;

	/**
	 * What the menu makes for Entry Panel, one per slot, in a menu that lists its slots in order. Leave it empty in a menu whose entries are
	 * placed in the designer: the two don't go together, and the Widget Blueprint says so as it compiles.
	 */
	UPROPERTY(EditDefaultsOnly, Category = "Shortcut Menu")
	TSubclassOf<UInventoryShortcutMenuEntry> SlotEntryClass;

	/** Picking a slot closes the menu. Off, it stays open showing the slots as they are now, such as to fill several. */
	UPROPERTY(EditDefaultsOnly, Category = "Shortcut Menu")
	bool bCloseOnPick = true;

	/**
	 * What picking a slot that holds another item does, while the menu's item is on a slot of its own: Replace leaves the other item on no slot,
	 * and Swap has the two trade slots. An item on no slot always takes the slot, as it has none to give in trade.
	 */
	UPROPERTY(EditDefaultsOnly, Category = "Shortcut Menu")
	EInventoryShortcutTakenSlot TakenSlot = EInventoryShortcutTakenSlot::Replace;

	/**
	 * Said in Description Text, the menu's and the screen's, while an entry is highlighted, such as "Assign to this slot." Empty says nothing.
	 * Here, and in Clear, Swap and Replace Hint, {Item} is the name of the item on the highlighted slot.
	 */
	UPROPERTY(EditDefaultsOnly, Category = "Shortcut Menu|Hints")
	FText AssignHint;

	/** Said instead while the highlighted slot holds this item already, such as "Remove from this slot." */
	UPROPERTY(EditDefaultsOnly, Category = "Shortcut Menu|Hints")
	FText ClearHint;

	/**
	 * Said instead while picking the highlighted slot would trade the two items' slots, such as "Swap places with {Item}." Empty says Assign
	 * Hint. Shown while Taken Slot is Swap.
	 */
	UPROPERTY(EditDefaultsOnly, Category = "Shortcut Menu|Hints", meta = (EditCondition = "TakenSlot == EInventoryShortcutTakenSlot::Swap", EditConditionHides))
	FText SwapHint;

	/**
	 * Said instead while the menu's item would take the highlighted slot from another item, which is left on no slot, such as "Replace {Item}."
	 * Empty says Assign Hint.
	 */
	UPROPERTY(EditDefaultsOnly, Category = "Shortcut Menu|Hints")
	FText ReplaceHint;

	/** Said when a slot refuses the item. */
	UPROPERTY(EditDefaultsOnly, Category = "Shortcut Menu|Hints")
	FText RefusedHint;

private:
	void HandleEntryClicked(UInventoryShortcutMenuEntry* Entry);

	/** Shows each slot as it is now. */
	void RefreshEntries();

	/** Binds the key each entry shows to lighting that entry, in place of those bound before, except an input action the menu uses itself. */
	void BindSlotKeys();

	/** A slot's key: its entry takes the highlight. */
	void HandleSlotKey(int32 SlotIndex);

	/** The entries placed in the designer, found once. */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UInventoryShortcutMenuEntry>> PlacedEntries;

	/** Every entry: those placed in the designer, then those made for Entry Panel. */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UInventoryShortcutMenuEntry>> SlotEntries;

	/** What Bind Slot Keys bound. */
	TArray<FUIActionBindingHandle> SlotKeyHandles;
};
