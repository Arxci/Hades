#pragma once

#include "CoreMinimal.h"

#include "GameplayTagContainer.h"

#include "InventoryUITypes.h"
#include "Widgets/InventoryCellWidget.h"

#include "InventorySlotWidget.generated.h"

class APawn;
class UInventoryItemWidget;
class UTextBlock;
struct FInventoryChangeSet;


/**
 * One slot of a slot container, such as the main hand in the equipment slots. Place these by hand to lay out an equipment screen.
 * List widgets use it for their entries too. A slot past its container's usable slots is locked, as a grid's locked cells are: disabled,
 * with Locked Marker shown, until the container's capacity grows.
 * The slot is what the player highlights, as a menu's row is: with a Highlight Style, it shows the highlight itself, with its item or without
 * one, and its Item Widget's own Highlight then only shows the item being acted on, such as while its item menu is open.
 * While the held item is aimed at the slot, Held Item Widget shows it there, where it would land, and On Placement Preview Changed says what
 * putting it down there would do.
 * An Inventory Stat Widget placed in the designer shows a stat of the slot's item by itself, such as its count in a column of a list's rows.
 */
UCLASS(Abstract, PrioritizeCategories = ("Inventory|Slot", "Style"))
class MODULARINVENTORYUI_API UInventorySlotWidget : public UInventoryCellWidget
{
	GENERATED_BODY()

public:
#if WITH_EDITOR
	virtual void ValidateCompiledWidgetTree(const UWidgetTree& BlueprintWidgetTree, class IWidgetCompilerLog& CompileLog) const override;
	virtual void ValidateCompiledDefaults(class IWidgetCompilerLog& CompileLog) const override;
#endif

	/** Points the slot at a container yourself, instead of finding Container Tag on the player. */
	UFUNCTION(BlueprintCallable, Category = "Inventory|Slot")
	void SetContainer(FInventoryContainerHandle InContainer);

	/** Shows any position of any container, ignoring Slot Tag, such as one entry of a list. */
	UFUNCTION(BlueprintCallable, Category = "Inventory|Slot")
	void SetContainerPlacement(FInventoryContainerHandle InContainer, const FInventoryPlacement& InPlacement);

	/** Item Widget while it shows the item, such as to open a menu beside it; otherwise null. */
	UFUNCTION(BlueprintPure, Category = "Inventory|Slot")
	UInventoryItemWidget* GetItemWidget(FInventoryItemHandle Item) const;

	/**
	 * Whether it finds its own place, by Container Tag or Slot Tag, as a slot placed by hand does, rather than being given one, as a list's
	 * entry is.
	 */
	bool FindsOwnPlace() const { return ContainerTag.IsValid() || SlotTag.IsValid(); }

protected:
	//~ Begin UUserWidget Interface
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;
	virtual bool NativeOnDragOver(const FGeometry& InGeometry, const FDragDropEvent& InDragDropEvent, UDragDropOperation* InOperation) override;
	virtual void NativeOnDragLeave(const FDragDropEvent& InDragDropEvent, UDragDropOperation* InOperation) override;
	virtual bool NativeOnDrop(const FGeometry& InGeometry, const FDragDropEvent& InDragDropEvent, UDragDropOperation* InOperation) override;
	//~ End UUserWidget Interface

	/** Also fires with an unset item when the slot empties. */
	UFUNCTION(BlueprintImplementableEvent, Category = "Inventory|Slot")
	void OnSlotItemChanged(FInventoryItemHandle NewItem);

	/** What dropping the held item here would do, while it's aimed here; None otherwise. */
	UFUNCTION(BlueprintImplementableEvent, Category = "Inventory|Slot")
	void OnPlacementPreviewChanged(EInventoryDropAction Action);

	/** A container of the owning player's inventory component, such as Container.Equipment. Found on construct, and again when the player's pawn changes. */
	UPROPERTY(EditAnywhere, Category = "Inventory|Slot")
	FGameplayTag ContainerTag;

	/**
	 * Which slot of the container this widget shows, by the slot's tag in the container layout, such as the main hand. A list sets its
	 * entries' places itself: leave it empty there.
	 */
	UPROPERTY(EditAnywhere, Category = "Inventory|Slot")
	FGameplayTag SlotTag;

	/** Hidden while the slot is empty. */
	UPROPERTY(BlueprintReadOnly, Category = "Inventory|Slot", meta = (BindWidgetOptional))
	TObjectPtr<UInventoryItemWidget> ItemWidget;

	/**
	 * Optional. Shows the held item while it's aimed at this slot, where it would land, as grids draw it on their cells: for every hold but a
	 * mouse drag without the screen's Snap Held Item, which a drag visual carries under the cursor. Lay it over Item Widget, such as both in one
	 * Overlay inside the Scale Box, as the held item takes Item Widget's place; it gets On Held Item Shown as it starts showing an item.
	 * Collapsed otherwise, and never hit-testable. Without it, nothing shows the held item while it's aimed here. A list's entries get it
	 * through the list's Entry Class.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Inventory|Slot", meta = (BindWidgetOptional))
	TObjectPtr<UInventoryItemWidget> HeldItemWidget;

	/** The item's name, for rows of a list such as a storage box. Empty while the slot is. */
	UPROPERTY(BlueprintReadOnly, Category = "Inventory|Slot", meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> NameText;

private:
	// Named apart from the cell's own handlers: a dynamic delegate finds its function by name, so a slot handler named like one of the cell's
	// would never run.
	UFUNCTION()
	void HandleSlotTargetChanged();

	UFUNCTION()
	void HandleSlotHeldItemChanged();

	UFUNCTION()
	void HandlePawnChanged(APawn* OldPawn, APawn* NewPawn);

	/** Shows the held item in Held Item Widget while it's aimed here and drawn where it would land, and hides it otherwise. */
	void RefreshHeldItem();

	/**
	 * Gives the slot's item to the stat widgets in the designer, counted as Item Widget counts it: what's left here while part of its stack
	 * is held.
	 */
	void RefreshStatWidgets();

	void HandleRegistryChanged(const FInventoryChangeSet& Changes);
	void Refresh();

	FInventoryItemHandle ShownItem;
	EInventoryDropAction PreviewAction = EInventoryDropAction::None;
	FInventoryRegistryListener RegistryListener;
};
