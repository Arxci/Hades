#include "Widgets/InventoryDragDropOperation.h"

#include "Engine/LocalPlayer.h"
#include "Framework/Application/SlateApplication.h"
#include "InputCoreTypes.h"

#include "InventoryUISubsystem.h"
#include "InventoryWidgetHelpers.h"
#include "ModularUICursorSubsystem.h"
#include "ModularUIFocus.h"
#include "Widgets/InventoryItemWidget.h"

void UInventoryDragDropOperation::FollowHold(ULocalPlayer* LocalPlayer, float InCellSize, float InCellGap)
{
	StopFollowingHold();
	OwningPlayer = LocalPlayer;
	CellSize = FMath::Max(0.0f, InCellSize);
	CellGap = FMath::Max(0.0f, InCellGap);

	if (UInventoryUISubsystem* Subsystem = Interaction.Get())
	{
		bOffsetRotated = Subsystem->IsHeldRotated();
		Subsystem->OnHeldItemChanged.AddUniqueDynamic(this, &ThisClass::HandleHeldItemChanged);
		Subsystem->OnTargetChanged.AddUniqueDynamic(this, &ThisClass::HandleTargetChanged);
	}

	// Alt+Tab mid-drag may end the drag at once, or only once the game's window is the active one again, so it's noted as it happens.
	if (UModularUICursorSubsystem* CursorSubsystem = UModularUICursorSubsystem::Get(LocalPlayer))
	{
		GameWindowHandle = CursorSubsystem->OnGameWindowActiveChangedNative.AddUObject(this, &ThisClass::HandleGameWindowActiveChanged);
		WatchedCursor = CursorSubsystem;
	}
}

void UInventoryDragDropOperation::StopFollowingHold()
{
	if (UInventoryUISubsystem* Subsystem = Interaction.Get())
	{
		Subsystem->OnHeldItemChanged.RemoveDynamic(this, &ThisClass::HandleHeldItemChanged);
		Subsystem->OnTargetChanged.RemoveDynamic(this, &ThisClass::HandleTargetChanged);
	}
	if (UModularUICursorSubsystem* CursorSubsystem = WatchedCursor.Get())
	{
		CursorSubsystem->OnGameWindowActiveChangedNative.Remove(GameWindowHandle);
	}
	GameWindowHandle.Reset();
	WatchedCursor.Reset();
}

void UInventoryDragDropOperation::HandleHeldItemChanged()
{
	bMoved = true;

	// A turn turns the cell the held item is held by with it, and the drag visual takes the turned size, so that cell goes back under the cursor.
	const UInventoryUISubsystem* Subsystem = Interaction.Get();
	if (Subsystem && Subsystem->IsHolding() && Subsystem->IsHeldRotated() != bOffsetRotated)
	{
		bOffsetRotated = Subsystem->IsHeldRotated();
		RefreshOffset();
	}
}

void UInventoryDragDropOperation::HandleTargetChanged()
{
	const UInventoryUISubsystem* Subsystem = Interaction.Get();
	bMoved |= !Subsystem || !Subsystem->IsHeldWhereItLies();
}

void UInventoryDragDropOperation::HandleGameWindowActiveChanged(bool bActive)
{
	bLeftGameWindow |= !bActive;
}

void UInventoryDragDropOperation::RefreshOffset()
{
	// Only for a visual laid out on cells, which hangs from the cursor by its top-left. Any other stays centered on the cursor.
	const UInventoryUISubsystem* Subsystem = Interaction.Get();
	if (Subsystem && Subsystem->IsHolding() && CellSize > 0.0f && Pivot == EDragPivot::TopLeft)
	{
		Offset = InventoryWidgets::GetGrabOffset(Subsystem->GetHeldGrabCell(), Subsystem->GetHeldSize(), CellSize, CellGap);
	}
}

bool UInventoryDragDropOperation::DropAsClick(const FPointerEvent& PointerEvent)
{
	// A pooled item widget may show another item by now.
	UInventoryUISubsystem* Subsystem = Interaction.Get();
	UInventoryItemWidget* ItemWidget = PressedItemWidget.Get();
	const bool bSameItem = Subsystem && ItemWidget && Subsystem->IsHeldByDrag() && ItemWidget->GetItem() == Subsystem->GetHeldItem();
	if (!bSameItem || bMoved || !Subsystem->IsHeldWhereItLies())
	{
		return false;
	}

	return ItemWidget->Click(PointerEvent, /*bEndsDrag*/ true);
}

void UInventoryDragDropOperation::Drop_Implementation(const FPointerEvent& PointerEvent)
{
	Super::Drop_Implementation(PointerEvent);

	// The inventory widget it was let go over put the held item down, or it was a click.
	StopFollowingHold();
}

void UInventoryDragDropOperation::DragCancelled_Implementation(const FPointerEvent& PointerEvent)
{
	Super::DragCancelled_Implementation(PointerEvent);
	StopFollowingHold();

	// Nothing is left to put down when the item was put back during the drag, such as with a right-click. An item held now that the drag doesn't
	// carry, such as one Move picked up after the dragged one was put down mid-drag, isn't the drag's to put down, drop or put back.
	UInventoryUISubsystem* Subsystem = Interaction.Get();
	if (!Subsystem || !Subsystem->IsHeldByDrag())
	{
		return;
	}

	// A release carries the mouse button let go. Slate ending the drag itself, such as for Escape while the button is still down, or as the game's
	// window stops being the active one, sends none.
	const bool bButtonDown = FSlateApplication::IsInitialized() && FSlateApplication::Get().GetPressedMouseButtons().Contains(EKeys::LeftMouseButton);
	const bool bReleased = PointerEvent.GetEffectingButton().IsValid() || !bButtonDown;
	const bool bGameWindowActive = !bLeftGameWindow && ModularUI::IsGameWindowActive(OwningPlayer.Get());
	const bool bAimed = Subsystem->GetTargetContainer().IsSet();
	switch (InventoryWidgets::GetDragCancel(bDropRefused, bReleased, bGameWindowActive, Subsystem->GetStyle().bSnapHeldItem, bAimed))
	{
	case InventoryWidgets::EInventoryDragCancel::PutDownWhereDrawn:
		// Where it's drawn, the spot it was aimed at last. Refused there, the subsystem says so once, and it goes back below.
		if (Subsystem->PlaceHeld(Subsystem->GetTargetContainer(), Subsystem->GetTargetPlacement()))
		{
			return;
		}
		break;
	case InventoryWidgets::EInventoryDragCancel::DroppedOutside:
		Subsystem->OnDroppedOutside.Broadcast(Subsystem->GetHeldItem(), Subsystem->GetHeldCount());
		break;
	case InventoryWidgets::EInventoryDragCancel::PutBack:
		break;
	}

	// Back where it was, unless what heard of it ended the hold already.
	if (Subsystem->IsHeldByDrag())
	{
		Subsystem->CancelHold();
	}
}
