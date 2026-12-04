#include "Widgets/InventoryShortcutWidget.h"

#include "Components/TextBlock.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"

#include "InventoryRegistry.h"
#include "InventoryUISubsystem.h"
#include "InventoryWidgetHelpers.h"
#include "Shortcuts/InventoryShortcutComponent.h"
#include "Widgets/InventoryDragDropOperation.h"
#include "Widgets/InventoryItemWidget.h"
#include "Widgets/ModularInputKeyWidget.h"

void UInventoryShortcutWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();

	OnClicked().AddUObject(this, &ThisClass::HandleClicked);
}

void UInventoryShortcutWidget::NativeConstruct()
{
	Super::NativeConstruct();

	// A HUD is often made before the pawn exists, so the component is found again as the pawn changes.
	if (APlayerController* Player = GetOwningPlayer())
	{
		Player->OnPossessedPawnChanged.AddUniqueDynamic(this, &ThisClass::HandlePawnChanged);
	}
	RegistryListener.Bind(this, FOnInventoryRegistryChanged::FDelegate::CreateWeakLambda(this, [this](const FInventoryChangeSet& Changes)
	{
		if (ShouldRefreshFor(Changes))
		{
			Refresh();
		}
	}));
	BindShortcuts(UInventoryShortcutComponent::FindShortcutComponent(GetOwningPlayerPawn()));
}

void UInventoryShortcutWidget::NativeDestruct()
{
	if (APlayerController* Player = GetOwningPlayer())
	{
		Player->OnPossessedPawnChanged.RemoveDynamic(this, &ThisClass::HandlePawnChanged);
	}
	RegistryListener.Unbind();

	// Unbound without refreshing, so no Blueprint event fires as the widget goes.
	if (UInventoryShortcutComponent* Previous = Shortcuts.Get())
	{
		Previous->OnShortcutsChanged.RemoveDynamic(this, &ThisClass::HandleShortcutsChanged);
		Previous->OnShortcutActivated.RemoveDynamic(this, &ThisClass::HandleShortcutActivated);
		Previous->OnShortcutSelected.RemoveDynamic(this, &ThisClass::HandleShortcutSelected);
	}
	Shortcuts.Reset();

	Super::NativeDestruct();
}

void UInventoryShortcutWidget::HandlePawnChanged(APawn* OldPawn, APawn* NewPawn)
{
	BindShortcuts(UInventoryShortcutComponent::FindShortcutComponent(NewPawn));
}

void UInventoryShortcutWidget::BindShortcuts(UInventoryShortcutComponent* NewShortcuts)
{
	if (UInventoryShortcutComponent* Previous = Shortcuts.Get())
	{
		Previous->OnShortcutsChanged.RemoveDynamic(this, &ThisClass::HandleShortcutsChanged);
		Previous->OnShortcutActivated.RemoveDynamic(this, &ThisClass::HandleShortcutActivated);
		Previous->OnShortcutSelected.RemoveDynamic(this, &ThisClass::HandleShortcutSelected);
	}

	Shortcuts = NewShortcuts;
	if (NewShortcuts)
	{
		NewShortcuts->OnShortcutsChanged.AddUniqueDynamic(this, &ThisClass::HandleShortcutsChanged);
		NewShortcuts->OnShortcutActivated.AddUniqueDynamic(this, &ThisClass::HandleShortcutActivated);
		NewShortcuts->OnShortcutSelected.AddUniqueDynamic(this, &ThisClass::HandleShortcutSelected);
	}
	Refresh();
}

void UInventoryShortcutWidget::SetSlotIndex(int32 InSlotIndex)
{
	SlotIndex = FMath::Max(0, InSlotIndex);
	Refresh();
}

int32 UInventoryShortcutWidget::GetSlotIndex() const
{
	const UInventoryShortcutComponent* Component = Shortcuts.Get();
	if (SlotTag.IsValid())
	{
		return Component ? Component->FindSlotWithTag(SlotTag) : INDEX_NONE;
	}
	return SlotIndex;
}

FInventoryItemHandle UInventoryShortcutWidget::GetSlotItem() const
{
	const UInventoryShortcutComponent* Component = Shortcuts.Get();
	return Component ? Component->GetSlotItem(GetSlotIndex()) : FInventoryItemHandle();
}

void UInventoryShortcutWidget::HandleShortcutsChanged()
{
	Refresh();
}

void UInventoryShortcutWidget::HandleShortcutActivated(int32 ActivatedSlot, FInventoryItemHandle Item)
{
	if (ActivatedSlot != INDEX_NONE && ActivatedSlot == GetSlotIndex())
	{
		OnShortcutActivated(Item);
	}
}

void UInventoryShortcutWidget::HandleShortcutSelected(int32 SelectedSlot, FInventoryItemHandle Item)
{
	Refresh();
}

bool UInventoryShortcutWidget::ShouldRefreshFor(const FInventoryChangeSet& Changes) const
{
	const FInventoryItemHandle Item = GetSlotItem();
	return Item.IsSet() && Changes.Items.Contains(Item);
}

void UInventoryShortcutWidget::Refresh()
{
	const UInventoryShortcutComponent* Component = Shortcuts.Get();
	const int32 ShownSlot = GetSlotIndex();
	const FInventoryItemHandle Item = GetSlotItem();

	if (ItemWidget)
	{
		// Hidden, not collapsed, so a Size Box around it keeps its size while the slot is empty. It never takes clicks itself: an item
		// widget would start dragging the item out of its real container.
		ItemWidget->SetItem(Item);
		ItemWidget->SetVisibility(Item.IsSet() ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Hidden);
	}
	if (NameText)
	{
		NameText->SetText(Component ? Component->GetSlotDisplayName(ShownSlot) : FText::GetEmpty());
	}
	if (NumberText)
	{
		NumberText->SetText(ShownSlot != INDEX_NONE ? FText::AsNumber(ShownSlot + 1) : FText::GetEmpty());
	}
	if (EmptyMarker)
	{
		EmptyMarker->SetVisibility(Item.IsSet() ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
	}
	if (KeyWidget)
	{
		KeyWidget->SetInputAction(Component && ShownSlot != INDEX_NONE ? Component->GetSlotInputAction(ShownSlot) : nullptr);
	}

	const bool bShouldSelect = Component && ShownSlot != INDEX_NONE && Component->GetSelectedSlot() == ShownSlot;
	if (SelectedMarker)
	{
		SelectedMarker->SetVisibility(bShouldSelect ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	}

	NativeOnRefresh(Item);
	if (Item != ShownItem || !bShownOnce)
	{
		ShownItem = Item;
		bShownOnce = true;
		OnShortcutChanged(Item);
	}
	if (bShouldSelect != bShownSelected)
	{
		bShownSelected = bShouldSelect;
		OnSelectedChanged(bShouldSelect);
	}
}

void UInventoryShortcutWidget::HandleClicked()
{
	AssignHeldItem();
}

bool UInventoryShortcutWidget::AssignHeldItem()
{
	UInventoryUISubsystem* Interaction = UInventoryUISubsystem::Get(GetOwningLocalPlayer());
	UInventoryShortcutComponent* Component = Shortcuts.Get();
	if (!Interaction || !Component || !Interaction->IsHolding())
	{
		return false;
	}

	const FInventoryItemHandle Held = Interaction->GetHeldItem();
	if (!Component->AssignItem(GetSlotIndex(), Held))
	{
		NativeOnAssignRefused(Held);
		OnAssignRefused(Held);
		return false;
	}

	// The slot only points at the item, so the item goes back where it was.
	Interaction->CancelHold();
	return true;
}

bool UInventoryShortcutWidget::NativeOnDrop(const FGeometry& InGeometry, const FDragDropEvent& InDragDropEvent, UDragDropOperation* InOperation)
{
	UInventoryDragDropOperation* Operation = Cast<UInventoryDragDropOperation>(InOperation);
	if (Operation && AssignHeldItem())
	{
		return true;
	}

	// A slot that refused the held item answered with On Assign Refused, so the drag puts the held item back, rather than down at the spot of a
	// grid it was aimed at last.
	const UInventoryUISubsystem* Interaction = UInventoryUISubsystem::Get(GetOwningLocalPlayer());
	if (Operation && Interaction && Interaction->IsHolding())
	{
		Operation->MarkDropRefused();
	}
	return Super::NativeOnDrop(InGeometry, InDragDropEvent, InOperation);
}

bool UInventoryShortcutWidget::RightClick()
{
	// Only a slot with an item takes the right-click, so on an empty one it goes on, such as to Back. While an item is held, Held Right Click's
	// Put Back and Rotate answer it on the screen instead, so it goes on then too. A Common UI button whose interaction is off keeps every press
	// to itself, so the slot never sees one then, and answers the screen's asking during a mouse drag the same way.
	UInventoryShortcutComponent* Component = Shortcuts.Get();
	if (!Component || !IsInteractionEnabled())
	{
		return false;
	}
	const int32 ShortcutIndex = GetSlotIndex();
	const UInventoryUISubsystem* Interaction = UInventoryUISubsystem::Get(GetOwningLocalPlayer());
	const bool bHolding = Interaction && Interaction->IsHolding();
	const EInventoryHeldRightClick HeldRightClick = Interaction ? Interaction->GetStyle().HeldRightClick : EInventoryHeldRightClick::AsUsual;
	if (!InventoryWidgets::DoesShortcutRightClickClear(bRightClickClears, Component->GetSlotItem(ShortcutIndex).IsSet(), bHolding, HeldRightClick))
	{
		return false;
	}
	Component->ClearSlot(ShortcutIndex);
	return true;
}

FReply UInventoryShortcutWidget::NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	// A right-click the slot doesn't take goes on to the screen, such as to Held Right Click or to Back.
	if (InMouseEvent.GetEffectingButton() == EKeys::RightMouseButton && RightClick())
	{
		return FReply::Handled();
	}
	return Super::NativeOnMouseButtonDown(InGeometry, InMouseEvent);
}
