#pragma once

#include "CoreMinimal.h"

#include "Widgets/InventoryShortcutWidget.h"

#include "HadesQuickSlotWidget.generated.h"


/**
 * One of the player's quick slots, to look at: the slot's key, and its weapon's name and rounds. It's the one row for the HUD and the quick slot
 * menu, so a slot looks the same in both.
 * On the HUD, it's lit while its weapon is in hand, and takes no room while it's empty. In the quick slot menu, the entry around it lights it, and
 * an empty slot shows as well, as the player can pick it.
 */
UCLASS(Abstract)
class HADES_API UHadesQuickSlotWidget : public UInventoryShortcutWidget
{
	GENERATED_BODY()

public:
#if WITH_EDITOR
	virtual void ValidateCompiledWidgetTree(const UWidgetTree& BlueprintWidgetTree, class IWidgetCompilerLog& CompileLog) const override;
#endif

protected:
	//~ Begin UInventoryShortcutWidget Interface
	virtual void NativeOnRefresh(FInventoryItemHandle Item) override;
	//~ End UInventoryShortcutWidget Interface
};
