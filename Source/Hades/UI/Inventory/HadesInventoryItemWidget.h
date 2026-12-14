#pragma once

#include "CoreMinimal.h"

#include "Widgets/InventoryItemWidget.h"

#include "HadesInventoryItemWidget.generated.h"

class UHadesQuickSlotComponent;
class UModularInputKeyWidget;
class UTextBlock;


/**
 * An item in the inventory with the game's marks on it: the key of the quick slot it's on, and whether it's in hand.
 * Numbers such as a gun's rounds and a stack's count aren't this class's: an Inventory Stat Widget placed in the Blueprint's designer shows
 * them, from its own Stats, which lists a Tag Value stat for Item.Stat.Rounds and then a Stack Count stat, so only the first that applies to
 * an item shows. It's collapsed, with the patch behind the number, for an item with neither. Another number, such as a durability bar, is
 * another stat widget placed beside it.
 * The plugin's item widget highlights it and hides its Background on the stand-in for a moved item.
 */
UCLASS(Abstract)
class HADES_API UHadesInventoryItemWidget : public UInventoryItemWidget
{
	GENERATED_BODY()

protected:
	//~ Begin UUserWidget Interface
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;
	//~ End UUserWidget Interface

	//~ Begin UInventoryItemWidget Interface
	virtual void NativeOnItemChanged() override;
	//~ End UInventoryItemWidget Interface

	/** The key the player has bound to the item's quick slot, which follows rebinding. It collapses itself while the item has no quick slot. */
	UPROPERTY(BlueprintReadOnly, Category = "Inventory|Item", meta = (BindWidgetOptional))
	TObjectPtr<UModularInputKeyWidget> QuickSlotKeyWidget;

	/** The number of the quick slot the item is on, 1 for the first, such as on a badge in the corner. Collapsed while it has none. */
	UPROPERTY(BlueprintReadOnly, Category = "Inventory|Item", meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> QuickSlotNumberText;

	/** Shown only while the item is on a quick slot, such as the corner Quick Slot Key Widget sits on. */
	UPROPERTY(BlueprintReadOnly, Category = "Inventory|Item", meta = (BindWidgetOptional))
	TObjectPtr<UWidget> QuickSlotMarker;

	/** Shown while the item is in hand. */
	UPROPERTY(BlueprintReadOnly, Category = "Inventory|Item", meta = (BindWidgetOptional))
	TObjectPtr<UWidget> EquippedMarker;

private:
	UFUNCTION()
	void RefreshMarks();

	TWeakObjectPtr<UHadesQuickSlotComponent> QuickSlots;
};
