#pragma once

#include "CoreMinimal.h"

#include "Widgets/InventoryShortcutMenuWidget.h"

#include "HadesQuickSlotMenu.generated.h"


/**
 * Register Shortcut's overlay, opened by the item menu's Assign Shortcut action to put a weapon on a quick slot: the plugin's shortcut
 * menu, laid out as a modal overlay rather than beside the item. It stays where it's designed and fades in whole: lay Menu Panel out over
 * a dim backdrop, with an entry placed in it for each quick slot, where that slot sits on the HUD, and a Text named DescriptionText under
 * them, which says what picking the highlighted slot does.
 * A weapon picked onto another weapon's slot trades slots with it when it has a slot of its own, and takes the slot otherwise.
 * A direction, on the keys or a gamepad, moves the highlight straight to that direction's slot, from any slot: up to slot 1, right to
 * slot 2, down to slot 3 and left to slot 4, as the slots are laid out.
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

protected:
	//~ Begin UUserWidget Interface
	virtual FNavigationReply NativeOnNavigation(const FGeometry& MyGeometry, const FNavigationEvent& InNavigationEvent, const FNavigationReply& InDefaultReply) override;
	//~ End UUserWidget Interface
};
