#pragma once

#include "CoreMinimal.h"

#include "Input/UIActionBindingHandle.h"

#include "InventoryTypes.h"
#include "Widgets/InventoryItemMenuWidget.h"
#include "Widgets/ModularButton.h"

#include "InventoryShortcutMenuWidget.generated.h"

class UInputAction;
class UInventoryShortcutComponent;
class UInventoryShortcutWidget;


/**
 * One shortcut slot in a shortcut menu: a Modular Button around an Inventory Shortcut Widget, which shows the slot's key, its number and name, and
 * the item on it. The entry lights that widget while it's the highlight, beside whatever a Modular Button shows of its own, such as Highlight
 * Style. In the menu, the key the widget shows lights the entry, and Accept or a click picks it.
 * The menu says when its entries show their slots again, so a menu that closes stays as it was, whatever the pick changed.
 * Placed straight in a Canvas Panel, it's drawn over the entries beside it while it's the highlight, so a look that reaches past it, such as a
 * glow, isn't covered by them.
 */
UCLASS(Abstract, PrioritizeCategories = ("ShortcutMenuEntry", "ModularButton"))
class MODULARINVENTORYUI_API UInventoryShortcutMenuEntry : public UModularButton
{
	GENERATED_BODY()

public:
	/** Shows a slot of Shortcuts. The menu calls it for the entries it makes, and for those placed in its designer, with their own Slot Index. */
	void SetShortcutSlot(UInventoryShortcutComponent* Shortcuts, int32 InSlotIndex);

	int32 GetSlotIndex() const { return SlotIndex; }

	/** The input action whose key the entry shows for its slot, which lights the entry in a shortcut menu. None for an entry that shows no key. */
	const UInputAction* GetShownSlotAction() const;

protected:
	//~ Begin UUserWidget Interface
	virtual void NativeOnInitialized() override;
	virtual void NativePreConstruct() override;
	//~ End UUserWidget Interface

	//~ Begin UModularButton Interface
#if WITH_EDITOR
	virtual bool HasHighlightWidget(const UWidgetTree& BlueprintWidgetTree) const override;
#endif

	/** Lights the shortcut widget, and draws the entry over the ones beside it, while it's the highlight. */
	virtual void NativeOnHighlightChanged(bool bIsHighlighted) override;
	//~ End UModularButton Interface

	/** The slot was shown, such as to mark the slot the item is on already. Item is the slot's item now, unset while it's empty. */
	UFUNCTION(BlueprintImplementableEvent, Category = "Shortcut Menu Entry")
	void OnShortcutSlotShown(int32 ShownSlotIndex, FInventoryItemHandle Item);

	/** Shows the slot, as it does on a HUD. */
	UPROPERTY(BlueprintReadOnly, Category = "Shortcut Menu Entry", meta = (BindWidget))
	TObjectPtr<UInventoryShortcutWidget> ShortcutWidget;

	/**
	 * The slot this entry shows, 0 being the first, for entries placed in the shortcut menu's designer, such as the spokes of a wheel.
	 * Entries the menu makes for its Entry Panel are given theirs.
	 */
	UPROPERTY(EditAnywhere, Category = "Shortcut Menu Entry", meta = (ClampMin = "0"))
	int32 SlotIndex = 0;

private:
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
 * The key an entry shows for its slot lights the entry, as stepping there does, unless the menu uses that input action itself, such as for Back.
 * Its entries are made one of two ways, never both: from Slot Entry Class into Entry Panel, one per slot in order, or placed in the designer
 * anywhere inside Menu Panel but Entry Panel, each with its Slot Index, such as the spokes of a wheel. Don't put entries of your own inside
 * Entry Panel: it's emptied each time. It can list item actions too, under the slots.
 */
UCLASS(Abstract, Blueprintable, PrioritizeCategories = ("ShortcutMenu", "ItemMenu|Actions", "ContextMenu|Placement", "ModularUI|Input"))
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
