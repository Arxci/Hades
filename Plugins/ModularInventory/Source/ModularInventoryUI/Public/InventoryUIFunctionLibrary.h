#pragma once

#include "CoreMinimal.h"

#include "Kismet/BlueprintFunctionLibrary.h"

#include "InventoryTypes.h"
#include "InventoryUITypes.h"

#include "InventoryUIFunctionLibrary.generated.h"

class UUserWidget;


/** Ways of showing an item's numbers from a graph, for a widget of your own, such as a counter on a HUD or a row of a crafting list. */
UCLASS()
class MODULARINVENTORYUI_API UInventoryUIFunctionLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/**
	 * Gives an item to every Inventory Stat Widget in a widget's designer, and in the user widgets placed there, at any depth: each then
	 * shows the first of its Stats that applies to the item, and keeps it up to date as the item changes. For a widget of your own that shows
	 * an item, such as one on a HUD. An item widget, a slot, a shortcut widget, a shortcut menu's entry, an equipped item widget and a details
	 * panel do this themselves, and the stat widgets inside one of those are left to it. Given a stat widget, it's Set Item. An unset item
	 * shows nothing.
	 */
	UFUNCTION(BlueprintCallable, Category = "Inventory|UI", meta = (DefaultToSelf = "Widget"))
	static void ShowItemOnStatWidgets(UUserWidget* Widget, FInventoryItemHandle Item);

	/** The color for how full something is, from 0 to 1, as the colors say, such as for a bar or a number of your own. */
	UFUNCTION(BlueprintPure, Category = "Inventory|UI")
	static FLinearColor PickMeterColor(const FInventoryMeterColors& Colors, float Fraction);
};
