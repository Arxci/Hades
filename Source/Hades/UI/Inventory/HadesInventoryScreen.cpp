#include "HadesInventoryScreen.h"

#include "GameFramework/Pawn.h"

#include "Hades/HadesGameplayTags.h"
#include "Hades/Inventory/HadesInventoryComponent.h"
#include "Hades/Player/HadesPlayerController.h"

#include "InventoryUISubsystem.h"
#include "Widgets/InventoryListWidget.h"

#define LOCTEXT_NAMESPACE "HadesInventoryScreen"

UHadesInventoryScreen::UHadesInventoryScreen(const FObjectInitializer& ObjectInitializer) : Super(ObjectInitializer)
{
	// A click opens the item's menu, and only a drag or Move picks it up. A right-click is left free, for Back (Modular UI's Extra Back Keys).
	// A mouse drag shows the held item on the cells it would land on, as every other hold does. Put down on another item, the two trade places
	// and the other one is held, to put down somewhere else. For the items in the way to move aside instead, set W_InventoryScreen's Interaction
	// Style > Put On Another Item to Make Room.
	InteractionStyle.LeftClick = EInventoryItemPress::OpenItemMenu;
	InteractionStyle.RightClick = EInventoryItemPress::None;
	InteractionStyle.Accept = EInventoryItemPress::OpenItemMenu;
	InteractionStyle.bSnapHeldItem = true;
	InteractionStyle.PutOnAnotherItem = EInventoryPutOnItem::PickUpOther;
#if WITH_EDITORONLY_DATA
	// Before Put On Another Item replaced Swap Picks Up Other, this class turned it on, and its Blueprints were saved against that. With it on
	// here too, one saved with Swap Items ticked and Swap Picks Up Other unticked loads as Trade Places, as it played, not as Pick Up Other.
	InteractionStyle.bSwapPicksUpOther_DEPRECATED = true;
#endif

	// The highlight starts where it was as the screen last closed, on the item or the empty spot, for every input, and the game pauses meanwhile.
	// Whether the mouse sees it lit is the project's Always Show Highlight (Project Settings > Plugins > Modular UI > Highlight).
	bStartOnLastHighlight = true;
	bPauseGame = true;

	// Item menus open on the Modal layer, above the screen, so the screen stays drawn behind them.
	ItemMenuLayer = HadesGameplayTags::UI_Layer_Modal;

	// The screen opens on the items, the second page, after the map, and while an item is held the tab keys rotate it.
	OpeningPage = 1;
	bTabKeysRotateHeldItem = true;

	// Split is Left Ctrl, which the mouse doesn't use as a modifier, so it picks up half the stack under the cursor too, as well as the one
	// focus is on. Shift + drag still does it with the mouse.
	SplitWhileBrowsing = EInventorySplitWhileBrowsing::FocusedOrHoveredStack;

	// The line along the bottom of the screen: what to do with a held item, or which item to choose. An item menu says what its highlighted
	// option does there. Browsing the items, it's empty: the details panel shows what the hovered item is.
	MoveHint = LOCTEXT("MoveHint", "Select an area to place this item.");
	ChooseHint = LOCTEXT("CombineHint", "Select an item to combine with.");
	InvalidHint = LOCTEXT("InvalidHint", "That can't go there.");
	InvalidHints.Add(EInventoryError::Occupied, LOCTEXT("OccupiedHint", "Something's in the way."));
	InvalidHints.Add(EInventoryError::OutOfBounds, LOCTEXT("OutOfBoundsHint", "That space can't be used yet."));
	InvalidHints.Add(EInventoryError::CannotStack, LOCTEXT("CannotStackHint", "That stack is full."));
	InvalidHints.Add(EInventoryError::NoSpace, LOCTEXT("NoSpaceHint", "Not enough space."));
}

void UHadesInventoryScreen::NativeOnActivated()
{
	// The item box's list shows the box before the screen opens, as the screen places its starting highlight among what its lists show.
	const FInventoryContainerHandle ItemBox = GetItemBox();
	if (ItemBoxList)
	{
		ItemBoxList->SetContainer(ItemBox);
	}

	Super::NativeOnActivated();

	if (UInventoryUISubsystem* Interaction = GetInteraction())
	{
		Interaction->OnItemChosen.AddUniqueDynamic(this, &ThisClass::HandleItemChosen);
	}

	// The item box is the other side while the screen shows it, so Transfer, Take All and shift-clicks move items between it and the player.
	// The screen clears it as it closes, so it's set each time it opens. A screen without an Item Box List has no other side.
	if (ItemBox.IsSet())
	{
		SetTransferContainer(ItemBox);
	}
}

void UHadesInventoryScreen::NativeOnDeactivated()
{
	if (UInventoryUISubsystem* Interaction = GetInteraction())
	{
		Interaction->OnItemChosen.RemoveDynamic(this, &ThisClass::HandleItemChosen);
	}

	Super::NativeOnDeactivated();
}

void UHadesInventoryScreen::HandleItemChosen(FInventoryItemHandle Item, FInventoryItemHandle Chosen)
{
	// Only the Combine action has the player choose an item.
	UHadesInventoryComponent* Inventory = GetPlayerInventory();
	if (Inventory && Item.IsSet())
	{
		Inventory->CombineItems(Item, Chosen);
	}
}

void UHadesInventoryScreen::NativeOnSorted(bool bSorted)
{
	Super::NativeOnSorted(bSorted);

	if (!bSorted)
	{
		AHadesPlayerController::ShowMessageTo(GetOwningPlayerPawn(), LOCTEXT("CantOrganize", "Couldn't organize your inventory."));
	}
}

// Helpers
UHadesInventoryComponent* UHadesInventoryScreen::GetPlayerInventory() const
{
	return Cast<UHadesInventoryComponent>(UInventoryComponent::FindInventoryComponent(GetOwningPlayerPawn()));
}

FInventoryContainerHandle UHadesInventoryScreen::GetItemBox() const
{
	const AHadesPlayerController* Controller = Cast<AHadesPlayerController>(GetOwningPlayer());
	const UInventoryComponent* Box = ItemBoxList && Controller ? Controller->GetItemBoxInventory() : nullptr;
	return Box ? Box->GetContainer(HadesGameplayTags::Container_ItemBox) : FInventoryContainerHandle();
}

#undef LOCTEXT_NAMESPACE
