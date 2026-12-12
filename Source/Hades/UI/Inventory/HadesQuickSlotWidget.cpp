#include "HadesQuickSlotWidget.h"

#include "Animation/WidgetAnimation.h"
#include "Blueprint/WidgetTree.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/TextBlock.h"

#if WITH_EDITOR
#include "Editor/WidgetCompilerLog.h"
#endif

#include "Hades/Inventory/HadesInventoryComponent.h"
#include "Hades/Player/HadesPlayerController.h"

#include "Shortcuts/InventoryShortcutComponent.h"

#define LOCTEXT_NAMESPACE "HadesQuickSlotWidget"

UHadesQuickSlotWidget::UHadesQuickSlotWidget(const FObjectInitializer& ObjectInitializer) : Super(ObjectInitializer)
{
	// A tile is the weapon's cells, up to two cells wide and one tall: a bigger weapon is drawn smaller, to fit. Item Cell Size and Item Cell
	// Gap, which turn this on, are the inventory grid's, so they're set in the Widget Blueprint.
	MaxItemCells = FIntPoint(2, 1);
}

#if WITH_EDITOR
void UHadesQuickSlotWidget::ValidateCompiledWidgetTree(const UWidgetTree& BlueprintWidgetTree, IWidgetCompilerLog& CompileLog) const
{
	Super::ValidateCompiledWidgetTree(BlueprintWidgetTree, CompileLog);

	// Only where the Blueprint has a designer of its own.
	if (!BlueprintWidgetTree.RootWidget)
	{
		return;
	}

	// Without Item Cell Size the tile never takes the size of its weapon's cells.
	if (ItemCellSize <= 0.0f)
	{
		CompileLog.Warning(LOCTEXT("NoItemCellSize", "Item Cell Size is 0, so the tile doesn't take the size of its weapon's cells: a weapon two cells wide gets the same tile as a small one. Set Item Cell Size and Item Cell Gap to the inventory grid's Cell Size and Cell Gap."));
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
	// Unlit as it goes, without a word to the Blueprint, so it lights afresh if it's shown again.
	if (bInHand)
	{
		bInHand = false;
		ShowInHand();
	}

	Super::NativeDestruct();
}

bool UHadesQuickSlotWidget::ShouldRefreshFor(const FInventoryChangeSet& Changes) const
{
	// A gun's spare rounds are in other items, so any change can change them.
	return true;
}

void UHadesQuickSlotWidget::NativeOnRefresh(FInventoryItemHandle Item)
{
	Super::NativeOnRefresh(Item);

	const UInventoryShortcutComponent* Component = GetShortcuts();
	const UHadesInventoryComponent* Inventory = Component ? Cast<UHadesInventoryComponent>(UInventoryComponent::FindInventoryComponent(Component->GetOwner())) : nullptr;
	const int32 Capacity = Inventory ? Inventory->GetCapacity(Item) : 0;
	const ESlateVisibility AmmoVisibility = Capacity > 0 ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed;
	if (AmmoText)
	{
		AmmoText->SetVisibility(AmmoVisibility);
		if (Capacity > 0)
		{
			const int32 Rounds = Inventory->GetLoadedRounds(Item);
			AmmoText->SetText(FText::AsNumber(Rounds));
			AmmoText->SetColorAndOpacity(FSlateColor(AmmoColors.Pick(static_cast<float>(Rounds) / Capacity)));
		}
	}
	if (SpareAmmoText)
	{
		SpareAmmoText->SetVisibility(AmmoVisibility);
		if (Capacity > 0)
		{
			SpareAmmoText->SetText(FText::Format(LOCTEXT("SpareRounds", "/{0}"), Inventory->GetSpareRounds(Item)));
		}
	}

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

	// In the cross, a Canvas Panel, one ZOrder more draws the lit tile and its glow over the tiles beside it.
	UCanvasPanelSlot* CanvasSlot = Cast<UCanvasPanelSlot>(Slot);
	if (CanvasSlot && bInHand != bDrawnOnTop)
	{
		bDrawnOnTop = bInHand;
		CanvasSlot->SetZOrder(CanvasSlot->GetZOrder() + (bInHand ? 1 : -1));
	}
}

void UHadesQuickSlotWidget::NativeOnAssignRefused(FInventoryItemHandle Item)
{
	Super::NativeOnAssignRefused(Item);

	AHadesPlayerController::ShowMessageTo(GetOwningPlayerPawn(), LOCTEXT("CantAssign", "Only weapons go in quick slots."));
}

#undef LOCTEXT_NAMESPACE
