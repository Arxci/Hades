#include "Widgets/InventoryShortcutButton.h"

#include "InputCoreTypes.h"

#include "InventoryUISubsystem.h"
#include "InventoryWidgetHelpers.h"
#include "Shortcuts/InventoryShortcutComponent.h"
#include "Widgets/InventoryDragDropOperation.h"
#include "Widgets/InventoryShortcutWidget.h"

void UInventoryShortcutButton::NativeOnInitialized()
{
	Super::NativeOnInitialized();

	// Before the shortcut widget is constructed, so it never shows another slot first.
	RefreshSlot();
	OnClicked().AddUObject(this, &ThisClass::HandleClicked);
}

void UInventoryShortcutButton::NativePreConstruct()
{
	Super::NativePreConstruct();

	// In the designer too, so buttons placed by hand show which slot they are.
	if (IsDesignTime())
	{
		RefreshSlot();
	}
}

void UInventoryShortcutButton::SetSlotIndex(int32 InSlotIndex)
{
	SlotIndex = FMath::Max(0, InSlotIndex);
	RefreshSlot();
}

void UInventoryShortcutButton::RefreshSlot()
{
	if (ShortcutWidget)
	{
		ShortcutWidget->SetSlot(SlotIndex, SlotTag);
	}
}

void UInventoryShortcutButton::HandleClicked()
{
	AssignHeldItem();
}

bool UInventoryShortcutButton::AssignHeldItem()
{
	UInventoryUISubsystem* Interaction = UInventoryUISubsystem::Get(GetOwningLocalPlayer());
	UInventoryShortcutComponent* Component = ShortcutWidget ? ShortcutWidget->GetShortcuts() : nullptr;
	if (!Interaction || !Component || !Interaction->IsHolding())
	{
		return false;
	}

	const FInventoryItemHandle Held = Interaction->GetHeldItem();
	if (!Component->AssignItem(ShortcutWidget->GetSlotIndex(), Held))
	{
		NativeOnAssignRefused(Held);
		OnAssignRefused(Held);
		return false;
	}

	// The slot only points at the item, so the item goes back where it was.
	Interaction->CancelHold();
	return true;
}

bool UInventoryShortcutButton::NativeOnDrop(const FGeometry& InGeometry, const FDragDropEvent& InDragDropEvent, UDragDropOperation* InOperation)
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

bool UInventoryShortcutButton::RightClick()
{
	// Only a slot with an item takes the right-click, so on an empty one it goes on, such as to Back. While an item is held, Held Right Click's
	// Put Back and Rotate answer it on the screen instead, so it goes on then too. A Common UI button whose interaction is off keeps every press
	// to itself, so the slot never sees one then, and answers the screen's asking during a mouse drag the same way.
	UInventoryShortcutComponent* Component = ShortcutWidget ? ShortcutWidget->GetShortcuts() : nullptr;
	if (!Component || !IsInteractionEnabled())
	{
		return false;
	}
	const int32 ShortcutIndex = ShortcutWidget->GetSlotIndex();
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

FReply UInventoryShortcutButton::NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	// A right-click the slot doesn't take goes on to the screen, such as to Held Right Click or to Back.
	if (InMouseEvent.GetEffectingButton() == EKeys::RightMouseButton && RightClick())
	{
		return FReply::Handled();
	}
	return Super::NativeOnMouseButtonDown(InGeometry, InMouseEvent);
}
