#include "HadesQuickSlotWidget.h"

#include "Animation/WidgetAnimation.h"
#include "Blueprint/WidgetTree.h"

#if WITH_EDITOR
#include "Editor/WidgetCompilerLog.h"
#endif

#include "Hades/Inventory/HadesInventoryComponent.h"
#include "Hades/Inventory/HadesQuickSlotComponent.h"
#include "Hades/Player/HadesPlayerController.h"

#include "Shortcuts/InventoryShortcutComponent.h"

#define LOCTEXT_NAMESPACE "HadesQuickSlotWidget"

#if WITH_EDITOR
void UHadesQuickSlotWidget::ValidateCompiledWidgetTree(const UWidgetTree& BlueprintWidgetTree, IWidgetCompilerLog& CompileLog) const
{
	Super::ValidateCompiledWidgetTree(BlueprintWidgetTree, CompileLog);

	// Only where the Blueprint has a designer of its own.
	if (!BlueprintWidgetTree.RootWidget)
	{
		return;
	}

	// The lit look comes from In Hand Marker, In Hand Animation, or the Blueprint's own On In Hand Changed. An animation can't be seen from
	// here, so this is a note.
	const bool bHasMarker = BlueprintWidgetTree.FindWidget(GET_MEMBER_NAME_CHECKED(UHadesQuickSlotWidget, InHandMarker)) != nullptr;
	const bool bHasEvent = GetClass()->IsFunctionImplementedInScript(GET_FUNCTION_NAME_CHECKED(UHadesQuickSlotWidget, OnInHandChanged));
	if (!bHasMarker && !bHasEvent)
	{
		CompileLog.Note(LOCTEXT("NoInHandMarker", "The designer has no widget named InHandMarker, and On In Hand Changed isn't implemented, so only an animation named InHandAnimation can show that the slot's weapon is in hand. Name the lit look's widget InHandMarker."));
	}
}
#endif

void UHadesQuickSlotWidget::NativeDestruct()
{
	// Unlit as it goes, so it lights afresh if it's shown again. The Blueprint hears of it, as a Modular Button's does of its highlight, so
	// whatever On In Hand Changed did on true, such as darkening the words, isn't left that way on a HUD that's reused.
	if (bInHand)
	{
		bInHand = false;
		ShowInHand();
		OnInHandChanged(false);
	}

	Super::NativeDestruct();
}

void UHadesQuickSlotWidget::NativeOnRefresh(FInventoryItemHandle Item)
{
	Super::NativeOnRefresh(Item);

	// The slot is shown again as its weapon is drawn or put away, which the quick slot component reports as a change of the shortcuts.
	const UInventoryShortcutComponent* Component = GetShortcuts();
	const UHadesInventoryComponent* Inventory = Component ? Cast<UHadesInventoryComponent>(UInventoryComponent::FindInventoryComponent(Component->GetOwner())) : nullptr;

	// The marker is set each time, so one left visible in the designer starts hidden.
	const bool bNowInHand = Inventory && Inventory->IsInHand(Item);
	const bool bChanged = bNowInHand != bInHand;
	bInHand = bNowInHand;
	ShowInHand();
	if (bChanged)
	{
		OnInHandChanged(bInHand);
	}
}

void UHadesQuickSlotWidget::ShowInHand()
{
	// Hidden, not collapsed, so nothing moves. It never takes the pointer from the slot.
	if (InHandMarker)
	{
		InHandMarker->SetVisibility(bInHand ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Hidden);
	}

	// Loops from its start while in hand. Restoring state puts back whatever it moved as it stops, so a pulse never stops half way.
	if (InHandAnimation)
	{
		if (!bInHand)
		{
			StopAnimation(InHandAnimation);
		}
		else if (!IsAnimationPlaying(InHandAnimation))
		{
			PlayAnimation(InHandAnimation, 0.0f, /*NumLoopsToPlay*/ 0, EUMGSequencePlayMode::Forward, 1.0f, /*bRestoreState*/ true);
		}
	}
}

void UHadesQuickSlotWidget::NativeOnAssignRefused(FInventoryItemHandle Item)
{
	Super::NativeOnAssignRefused(Item);

	AHadesPlayerController::ShowNoticeTo(GetOwningPlayerPawn(), UHadesQuickSlotComponent::GetRefusedText());
}

#undef LOCTEXT_NAMESPACE
