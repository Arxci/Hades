#include "HadesQuickSlotWidget.h"

#if WITH_EDITOR
#include "Blueprint/WidgetTree.h"
#include "Editor/WidgetCompilerLog.h"
#endif

#include "Hades/Inventory/HadesInventoryComponent.h"

#include "Shortcuts/InventoryShortcutComponent.h"

#define LOCTEXT_NAMESPACE "HadesQuickSlotWidget"

#if WITH_EDITOR
void UHadesQuickSlotWidget::ValidateCompiledWidgetTree(const UWidgetTree& BlueprintWidgetTree, IWidgetCompilerLog& CompileLog) const
{
	Super::ValidateCompiledWidgetTree(BlueprintWidgetTree, CompileLog);

	// Only where the Blueprint has a designer of its own.
	if (BlueprintWidgetTree.RootWidget && !ShowsHighlight())
	{
		CompileLog.Warning(LOCTEXT("NoHighlight", "The designer has no widget named Highlight, and On Highlight Changed isn't implemented, so nothing shows that the slot's weapon is in hand, or which slot is lit in the quick slot menu. Name the lit look's widget Highlight."));
	}
}
#endif

void UHadesQuickSlotWidget::NativeOnRefresh(FInventoryItemHandle Item)
{
	Super::NativeOnRefresh(Item);

	if (IsInMenuEntry())
	{
		return;
	}

	// The slot is shown again as its weapon is drawn or put away, which the quick slot component reports as a change of the shortcuts.
	const UInventoryShortcutComponent* Component = GetShortcuts();
	const UHadesInventoryComponent* Inventory = Component ? Cast<UHadesInventoryComponent>(UInventoryComponent::FindInventoryComponent(Component->GetOwner())) : nullptr;
	SetHighlighted(Inventory && Inventory->IsInHand(Item));
	SetVisibility(Item.IsSet() ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
}

#undef LOCTEXT_NAMESPACE
