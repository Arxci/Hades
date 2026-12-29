#pragma once

#include "CoreMinimal.h"

#include "Widgets/InventoryShortcutMenuWidget.h"

#include "HadesQuickSlotMenu.generated.h"


/**
 * Register Shortcut, opened by the item menu's Assign Shortcut action to put a weapon on a quick slot: the plugin's shortcut menu, laid out
 * over the whole inventory rather than beside the item. It stays where it's designed and fades in whole: put a cover behind Menu Panel that
 * darkens the inventory, and in Menu Panel an Entry Panel, which lists the quick slots, and a Text named DescriptionText under it, which says
 * what picking the highlighted slot does.
 * A weapon picked onto another weapon's slot trades slots with it when it has a slot of its own, and takes the slot otherwise.
 */
UCLASS(Abstract, Blueprintable)
class HADES_API UHadesQuickSlotMenu : public UInventoryShortcutMenuWidget
{
	GENERATED_BODY()

public:
	UHadesQuickSlotMenu(const FObjectInitializer& ObjectInitializer);

#if WITH_EDITOR
	virtual void ValidateCompiledWidgetTree(const UWidgetTree& BlueprintWidgetTree, class IWidgetCompilerLog& CompileLog) const override;
#endif
};
