#include "Widgets/InventorySlotWidget.h"

#include "Components/TextBlock.h"
#include "GameFramework/PlayerController.h"

#if WITH_EDITOR
#include "Editor/WidgetCompilerLog.h"
#endif

#include "Data/InventoryContainerLayout.h"
#include "Data/InventoryItemDefinition.h"
#include "InventorySubsystem.h"
#include "InventoryUISubsystem.h"
#include "InventoryWidgetHelpers.h"
#include "ModularInventory.h"
#include "Widgets/InventoryDragDropOperation.h"
#include "Widgets/InventoryItemWidget.h"
#include "Widgets/InventoryStatWidget.h"

#if WITH_EDITOR
void UInventorySlotWidget::ValidateCompiledWidgetTree(const UWidgetTree& BlueprintWidgetTree, IWidgetCompilerLog& CompileLog) const
{
	Super::ValidateCompiledWidgetTree(BlueprintWidgetTree, CompileLog);

	// A stat widget placed in the designer shows a stat of the slot's item by itself, so one that could show nothing is named here.
	UInventoryStatWidget::ValidatePlacedStatWidgets(BlueprintWidgetTree, CompileLog);
}

void UInventorySlotWidget::ValidateCompiledDefaults(IWidgetCompilerLog& CompileLog) const
{
	Super::ValidateCompiledDefaults(CompileLog);

	InventoryWidgets::ReportNoContainer(*this, StaticClass(), ContainerTag,
		{ GET_FUNCTION_NAME_CHECKED(UInventorySlotWidget, SetContainer), GET_FUNCTION_NAME_CHECKED(UInventorySlotWidget, SetContainerPlacement) }, CompileLog);
}
#endif

void UInventorySlotWidget::NativeConstruct()
{
	Super::NativeConstruct();

	RegistryListener.Bind(this, FOnInventoryRegistryChanged::FDelegate::CreateUObject(this, &ThisClass::HandleRegistryChanged));
	if (UInventoryUISubsystem* Interaction = GetInteraction())
	{
		Interaction->OnTargetChanged.AddUniqueDynamic(this, &ThisClass::HandleSlotTargetChanged);
		Interaction->OnHeldItemChanged.AddUniqueDynamic(this, &ThisClass::HandleSlotHeldItemChanged);
	}

	if (ContainerTag.IsValid())
	{
		if (APlayerController* Player = GetOwningPlayer())
		{
			Player->OnPossessedPawnChanged.AddUniqueDynamic(this, &ThisClass::HandlePawnChanged);
		}
		SetContainer(InventoryWidgets::FindPlayerContainer(*this, ContainerTag));
	}
	else
	{
		Refresh();
	}

	// Hidden until the held item is aimed here, however the designer left it.
	if (HeldItemWidget)
	{
		HeldItemWidget->HideHeldItem();
	}
	RefreshHeldItem();
}

void UInventorySlotWidget::NativeDestruct()
{
	RegistryListener.Unbind();
	if (APlayerController* Player = GetOwningPlayer())
	{
		Player->OnPossessedPawnChanged.RemoveDynamic(this, &ThisClass::HandlePawnChanged);
	}
	if (UInventoryUISubsystem* Interaction = GetInteraction())
	{
		Interaction->OnTargetChanged.RemoveDynamic(this, &ThisClass::HandleSlotTargetChanged);
		Interaction->OnHeldItemChanged.RemoveDynamic(this, &ThisClass::HandleSlotHeldItemChanged);
	}

	Super::NativeDestruct();
}

void UInventorySlotWidget::SetContainer(FInventoryContainerHandle InContainer)
{
	const UInventorySubsystem* Inventory = UInventorySubsystem::Get(this);
	const UInventoryContainerLayout* Layout = Inventory ? Inventory->GetContainerLayout(InContainer) : nullptr;
	const int32 SlotIndex = Layout ? Layout->FindSlot(SlotTag) : INDEX_NONE;

	if (SlotIndex == INDEX_NONE && InContainer.IsSet())
	{
		UE_LOG(LogInventory, Warning, TEXT("[Inventory UI] %s: the container has no slot tagged %s."), *GetPathNameSafe(this), *SlotTag.ToString());
	}

	SetContainerPlacement(SlotIndex != INDEX_NONE ? InContainer : FInventoryContainerHandle(), FInventoryPlacement::AtIndex(FMath::Max(SlotIndex, 0)));
}

void UInventorySlotWidget::SetContainerPlacement(FInventoryContainerHandle InContainer, const FInventoryPlacement& InPlacement)
{
	SetPlacement(InContainer, InPlacement);
	Refresh();
}

UInventoryItemWidget* UInventorySlotWidget::GetItemWidget(FInventoryItemHandle Item) const
{
	return Item.IsSet() && GetItem() == Item ? ItemWidget.Get() : nullptr;
}

void UInventorySlotWidget::HandlePawnChanged(APawn* OldPawn, APawn* NewPawn)
{
	SetContainer(InventoryWidgets::FindPawnContainer(*this, NewPawn, ContainerTag));
}

void UInventorySlotWidget::Refresh()
{
	// A slot past the container's usable slots is locked, until Set Capacity unlocks it.
	const UInventorySubsystem* Inventory = UInventorySubsystem::Get(this);
	SetLocked(Inventory && GetContainer().IsSet() && !Inventory->IsPlacementUsable(GetContainer(), GetPlacement()));

	const FInventoryItemHandle Item = GetItem();
	if (ItemWidget)
	{
		// Hidden, not collapsed: a Size Box whose only child is collapsed shrinks to nothing, overrides and all. With a Highlight Style, the
		// slot shows the highlight itself, with its item or without, so the item's own Highlight only shows what it's acted on.
		ItemWidget->SetItem(Item);
		ItemWidget->SetVisibility(Item.IsSet() ? ESlateVisibility::Visible : ESlateVisibility::Hidden);
		ItemWidget->SetHoverShownByOwner(HighlightStyle.Get() != nullptr);
	}
	if (NameText)
	{
		const UInventoryItemDefinition* Definition = Inventory ? Inventory->GetItemDefinition(Item) : nullptr;
		NameText->SetText(Definition ? Definition->DisplayName : FText::GetEmpty());
	}
	RefreshStatWidgets();

	if (Item != ShownItem)
	{
		ShownItem = Item;
		OnSlotItemChanged(Item);
	}

	// An item arriving or leaving, such as a list entry showing the next item after one was taken out, changes the hovered item while the slot
	// shows the highlight, as a grid's cells do.
	RefreshHighlight();
}

void UInventorySlotWidget::HandleRegistryChanged(const FInventoryChangeSet& Changes)
{
	if (Changes.Containers.Contains(GetContainer()))
	{
		Refresh();
	}
}

void UInventorySlotWidget::HandleSlotTargetChanged()
{
	const UInventoryUISubsystem* Interaction = GetInteraction();
	const EInventoryDropAction Action = Interaction && IsTargeted() && Interaction->IsHolding() ? Interaction->GetTargetAction() : EInventoryDropAction::None;
	if (Action != PreviewAction)
	{
		PreviewAction = Action;
		OnPlacementPreviewChanged(Action);
	}
	RefreshHeldItem();
}

void UInventorySlotWidget::HandleSlotHeldItemChanged()
{
	// Picked up, put down, turned, split, or taken over by a mouse drag, which may draw it under the cursor instead.
	HandleSlotTargetChanged();

	// Part of the slot's own stack being picked up, or put back, changes how many are left here.
	RefreshStatWidgets();
}

void UInventorySlotWidget::RefreshStatWidgets()
{
	const FInventoryItemHandle Item = GetItem();
	const UInventorySubsystem* Inventory = UInventorySubsystem::Get(this);
	const UInventoryUISubsystem* Interaction = GetInteraction();
	const int32 HeldCount = Interaction && Item.IsSet() && Interaction->GetHeldItem() == Item ? Interaction->GetHeldCount() : 0;
	UInventoryStatWidget::ShowItemIn(*this, Item, InventoryWidgets::GetCountLeftInSpot(Inventory ? Inventory->GetItemCount(Item) : 0, HeldCount));
}

void UInventorySlotWidget::RefreshHeldItem()
{
	if (!HeldItemWidget)
	{
		return;
	}

	// Drawn here while it's aimed here, as grids draw it on their cells. Cell size 0 leaves its icon at its own size, as Item Widget's is in a
	// slot, so a Scale Box around both fits them alike.
	const UInventoryUISubsystem* Interaction = GetInteraction();
	if (Interaction && Interaction->IsHeldItemSnapped() && IsTargeted())
	{
		HeldItemWidget->ShowHeldItem(0.0f, 0.0f);
	}
	else
	{
		HeldItemWidget->HideHeldItem();
	}
}

// Mouse drops
bool UInventorySlotWidget::NativeOnDragOver(const FGeometry& InGeometry, const FDragDropEvent& InDragDropEvent, UDragDropOperation* InOperation)
{
	UInventoryUISubsystem* Interaction = GetInteraction();
	if (!Cast<UInventoryDragDropOperation>(InOperation) || !Interaction || !GetContainer().IsSet())
	{
		return Super::NativeOnDragOver(InGeometry, InDragDropEvent, InOperation);
	}

	Interaction->SetTarget(GetContainer(), GetPlacement());
	return true;
}

void UInventorySlotWidget::NativeOnDragLeave(const FDragDropEvent& InDragDropEvent, UDragDropOperation* InOperation)
{
	Super::NativeOnDragLeave(InDragDropEvent, InOperation);

	// A drag without Snap Held Item stops being aimed here as it leaves, as it's drawn under the cursor.
	UInventoryUISubsystem* Interaction = GetInteraction();
	if (Interaction && Interaction->IsHolding() && !Interaction->IsHeldItemSnapped() && IsTargeted())
	{
		Interaction->ClearTarget();
	}
}

bool UInventorySlotWidget::NativeOnDrop(const FGeometry& InGeometry, const FDragDropEvent& InDragDropEvent, UDragDropOperation* InOperation)
{
	UInventoryUISubsystem* Interaction = GetInteraction();
	UInventoryDragDropOperation* Operation = Cast<UInventoryDragDropOperation>(InOperation);
	if (!Operation || !Interaction || !GetContainer().IsSet())
	{
		return Super::NativeOnDrop(InGeometry, InDragDropEvent, InOperation);
	}

	// The highlight is where the player let go, which a drag, sending no mouse moves, couldn't move it to on the way.
	if (GetIsEnabled())
	{
		InventoryWidgets::FocusByPointer(*this, InDragDropEvent);
	}

	// A hand that only moved a little while it clicked.
	if (Operation->DropAsClick(InDragDropEvent))
	{
		return true;
	}

	// Refused, it says so once here, and the drag puts the held item back rather than trying again.
	const bool bPlaced = Interaction->PlaceHeld(GetContainer(), GetPlacement());
	if (!bPlaced && Interaction->IsHolding())
	{
		Operation->MarkDropRefused();
	}
	return bPlaced;
}
