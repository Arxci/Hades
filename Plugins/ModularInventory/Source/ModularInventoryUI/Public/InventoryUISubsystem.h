#pragma once

#include "CoreMinimal.h"

#include "Containers/Ticker.h"
#include "Subsystems/LocalPlayerSubsystem.h"

#include "InventoryTypes.h"
#include "InventoryUITypes.h"

#include "InventoryUISubsystem.generated.h"

class UInventoryComponent;
class ULocalPlayer;
struct FInventoryChangeSet;
struct FInventoryRegistry;


DECLARE_MULTICAST_DELEGATE_ThreeParams(FInventoryUIHighlightMovedNativeSignature, FInventoryContainerHandle /*Container*/, const FInventoryPlacement& /*Placement*/, bool /*bByPlayer*/);
DECLARE_MULTICAST_DELEGATE(FInventoryUIHoveredItemHighlightChangedNativeSignature);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FInventoryUIHeldItemChangedSignature);
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FInventoryUITargetChangedSignature);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FInventoryUIHoveredItemChangedSignature, FInventoryItemHandle, Item);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FInventoryUIItemSignature, FInventoryItemHandle, Item);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FInventoryUIItemChosenSignature, FInventoryItemHandle, Item, FInventoryItemHandle, Chosen);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FInventoryUIDroppedOutsideSignature, FInventoryItemHandle, Item, int32, Count);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FInventoryUIHoldEventSignature, EInventoryHoldEvent, Event);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FInventoryUIPutDownSignature, FInventoryItemHandle, Item, EInventoryHoldEvent, Event);


/**
 * The player's inventory interaction, shared by every inventory widget: the item being held, where it would land, and the item the highlight
 * is on. Mouse drag-and-drop and gamepad pick-up-and-place both go through here, so they follow the same rules.
 * The highlight follows Modular UI's highlight rule, as every menu does: it's the grid cell, slot or list entry with focus, which the pointer
 * moving onto it, a click, or a step of the keys or a gamepad puts there. That spot is the target, and its item the hovered item, while it shows
 * the highlight. Ask the Modular UI Cursor Subsystem whether the player points or steps.
 * Holding an item changes nothing in the inventory; only placing it does, so cancelling is always safe.
 */
UCLASS()
class MODULARINVENTORYUI_API UInventoryUISubsystem : public ULocalPlayerSubsystem
{
	GENERATED_BODY()

public:
	static UInventoryUISubsystem* Get(const ULocalPlayer* LocalPlayer);

	//~ Begin USubsystem Interface
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;
	//~ End USubsystem Interface

	// Style
	/** Inventory screens set their own while they're open. */
	UFUNCTION(BlueprintCallable, Category = "Inventory UI")
	void SetStyle(const FInventoryInteractionStyle& InStyle);

	UFUNCTION(BlueprintPure, Category = "Inventory UI")
	FInventoryInteractionStyle GetStyle() const { return Style; }

	// Holding
	/**
	 * Count 0 holds the whole stack. Items that can't split are always held whole.
	 * In a grid, the item is held by the cell aimed at, when that's one of its cells, such as the focused one or the one under the cursor;
	 * otherwise by its middle cell. That cell then goes wherever the held item is aimed.
	 * One item is held at a time: while another item is held, that one is put back first, with On Hold Event's Put Back; asked for the item
	 * held already, it keeps its hold as it is, count and turn included.
	 */
	UFUNCTION(BlueprintCallable, Category = "Inventory UI")
	bool BeginHold(FInventoryItemHandle Item, int32 Count = 0);

	/**
	 * Holds the item for a mouse drag that starts on it, as Begin Hold does, marked as the drag's before anything hears of the hold, so no grid
	 * draws it on its cells beside the drag visual. While an item is held already, the drag carries that one instead: it's marked as the drag's,
	 * and nothing else is picked up. False when nothing is held after. The mark goes as the hold ends; a drag that ends without ending the hold,
	 * such as one Slate ends by itself, puts the held item back, and a hold that ends while its drag goes on, such as for a right-click's Put
	 * Back, ends the drag at the end of that frame.
	 */
	bool BeginDragHold(FInventoryItemHandle Item, int32 Count);

	/** Whether the held item is carried by a mouse drag, one Begin Drag Hold started or took over. */
	bool IsHeldByDrag() const { return IsHolding() && bHeldByDrag; }

	/**
	 * Whether the held item is drawn on the cells it would land on, and keeps its aim as the pointer leaves the spot aimed at: every hold but a
	 * mouse drag's, which does only with Interaction Style's Snap Held Item, and otherwise shows the held item in a drag visual under the
	 * cursor. False while nothing is held.
	 */
	UFUNCTION(BlueprintPure, Category = "Inventory UI")
	bool IsHeldItemSnapped() const;

	/** False for items in containers whose Player Access doesn't let the player take items out, and while choosing an item. */
	UFUNCTION(BlueprintPure, Category = "Inventory UI")
	bool CanBeginHold(FInventoryItemHandle Item) const;

	/** Puts the held item back where it was, with On Hold Event's Put Back and On Item Put Down. Nothing while nothing is held. */
	UFUNCTION(BlueprintCallable, Category = "Inventory UI")
	void CancelHold();

	/** Cancel Hold without Put Back, for holds that end some other way, such as with the click a mouse drag turned out to be. */
	void EndHold();

	/** The item a mouse drag holds stays in hand, as a click holds one, once the drag is over: for a drag that turned out to be a click that picks up. */
	void KeepDragHold();

	/**
	 * Turns the held item a quarter turn around the cell it's held by, if Can Rotate Held. While an item is held that can't turn there, the turn
	 * is refused, with On Hold Event's Refused, so a press of a rotate key always gets an answer.
	 */
	UFUNCTION(BlueprintCallable, Category = "Inventory UI")
	void RotateHeld();

	/**
	 * Whether the held item can turn, and could still fit the grid it's over turned: the targeted one, or else the one it's in, counting
	 * only its rows with unlocked cells.
	 */
	UFUNCTION(BlueprintPure, Category = "Inventory UI")
	bool CanRotateHeld() const;

	/** Whether the held item is one that turns at all, wherever it's aimed. Can Rotate Held also asks whether it fits turned there. */
	UFUNCTION(BlueprintPure, Category = "Inventory UI")
	bool CanEverRotateHeld() const;

	/** Halves the held count. From one, goes back to the whole stack. */
	UFUNCTION(BlueprintCallable, Category = "Inventory UI")
	void SplitHeld();

	/** Whether the held item is a stack of more than one that can split. */
	UFUNCTION(BlueprintPure, Category = "Inventory UI")
	bool CanSplitHeld() const;

	/**
	 * Picks up half the hovered stack, rounded down, held by the cell aimed at when that's one of its cells, or else by its middle cell, as Pick
	 * Up does; Split Held then halves it again, and putting it down leaves the rest where it was. False when it can't, as Can Split Hovered says.
	 */
	UFUNCTION(BlueprintCallable, Category = "Inventory UI")
	bool SplitHovered();

	/** Whether nothing is held, and the hovered item is a stack of more than one that can split and that the player can pick up. */
	UFUNCTION(BlueprintPure, Category = "Inventory UI")
	bool CanSplitHovered() const;

	UFUNCTION(BlueprintCallable, Category = "Inventory UI")
	void SetHeldCount(int32 Count);

	UFUNCTION(BlueprintPure, Category = "Inventory UI")
	bool IsHolding() const { return HeldItem.IsSet(); }

	UFUNCTION(BlueprintPure, Category = "Inventory UI")
	FInventoryItemHandle GetHeldItem() const { return HeldItem; }

	UFUNCTION(BlueprintPure, Category = "Inventory UI")
	int32 GetHeldCount() const { return HeldCount; }

	UFUNCTION(BlueprintPure, Category = "Inventory UI")
	bool IsHeldRotated() const { return bHeldRotated; }

	/**
	 * The cell of the held item it's held by, from its top-left as it's turned now: the cell that goes on the cell aimed at, and stays under the
	 * cursor in a drag visual, after a turn too. (0, 0) while nothing is held.
	 */
	UFUNCTION(BlueprintPure, Category = "Inventory UI")
	FIntPoint GetHeldGrabCell() const { return HeldGrabCell; }

	/**
	 * Whether only part of the held item's stack is held, the rest left where it was. As On Hold Event's Picked Up fires, it says the pick-up
	 * took part of a stack, as Split While Browsing, a Shift+drag and an item menu's Split do, so inventory screens play their Split sound for it
	 * rather than Pick Up.
	 */
	UFUNCTION(BlueprintPure, Category = "Inventory UI")
	bool IsHoldingPartOfStack() const;

	/** Cells the held item takes in its held rotation. */
	UFUNCTION(BlueprintPure, Category = "Inventory UI")
	FIntPoint GetHeldSize() const;

	/**
	 * How many rows a grid widget draws for the container: the grid's rows, and for a grid that grows to fit, free rows below its last for
	 * the player to put items in, as many as the held item is tall, or one. 0 for other types.
	 */
	UFUNCTION(BlueprintPure, Category = "Inventory UI")
	int32 GetGridRowsShown(FInventoryContainerHandle Container) const;

	// Placing. In a grid, a placement passed in is the cell aimed at: the held item goes with the cell it's held by there.
	/**
	 * Puts the held item there: on a free spot, onto a stack it can join, by swapping with an item of its size there, or with Interaction Style's
	 * Make Room, by moving the items in its way aside, as Get Target Moves showed for the target. Where it can't go, it stays held, and On Hold
	 * Event says Refused.
	 */
	UFUNCTION(BlueprintCallable, Category = "Inventory UI")
	bool PlaceHeld(FInventoryContainerHandle Container, const FInventoryPlacement& Placement);

	/**
	 * What a press on a spot does: places the held item where it's drawn, at the target, or for a mouse drag without Snap Held Item, there; or
	 * while an item is being chosen, chooses the one there. Otherwise it does Press to the item there, such as pick it up or ask for its menu.
	 * Item widgets pass the style's Left Click, Right Click, Double Click or Long Press. A press that can't put the held item down, nothing aimed
	 * at included, is refused, with On Hold Event's Refused.
	 */
	UFUNCTION(BlueprintCallable, Category = "Inventory UI")
	bool PressPlacement(FInventoryContainerHandle Container, const FInventoryPlacement& Placement, EInventoryItemPress Press);

	/** What Accept does on a spot, such as on a focused cell: Press Placement with the style's Accept. */
	UFUNCTION(BlueprintCallable, Category = "Inventory UI")
	bool ActivatePlacement(FInventoryContainerHandle Container, const FInventoryPlacement& Placement);

	/**
	 * What a Move action does, whatever the style: puts the held item down where it's aimed, or picks up the hovered item, Count of it, 0 for the
	 * whole stack, such as an item menu's Split with the count chosen. Putting down where it can't go, nothing aimed at included, is refused,
	 * with On Hold Event's Refused.
	 */
	UFUNCTION(BlueprintCallable, Category = "Inventory UI")
	bool PickUpOrPlace(int32 Count = 0);

	UFUNCTION(BlueprintPure, Category = "Inventory UI")
	bool CanPickUpOrPlace() const;

	/**
	 * What a screen's Confirm does where Accept doesn't reach a cell itself: the style's Accept on the hovered item, the one the highlight is
	 * on, or puts the held item down where it's aimed, refused where it can't go, nothing aimed at included. Accept on the highlighted cell does
	 * the same.
	 */
	UFUNCTION(BlueprintCallable, Category = "Inventory UI")
	bool ActivateAimed();

	UFUNCTION(BlueprintPure, Category = "Inventory UI")
	bool CanActivateAimed() const;

	/** What placing the held item there would do, worked out with the real rules but without changing anything. */
	UFUNCTION(BlueprintCallable, Category = "Inventory UI")
	EInventoryDropAction PreviewPlacement(FInventoryContainerHandle Container, const FInventoryPlacement& Placement);

	// Target: where the highlight is, the spot with focus, or where the held item is aimed, such as the cell a drag is over. Widgets preview the
	// held item there.
	UFUNCTION(BlueprintCallable, Category = "Inventory UI")
	void SetTarget(FInventoryContainerHandle Container, const FInventoryPlacement& Placement);

	UFUNCTION(BlueprintCallable, Category = "Inventory UI")
	void ClearTarget();

	UFUNCTION(BlueprintPure, Category = "Inventory UI")
	FInventoryContainerHandle GetTargetContainer() const { return TargetContainer; }

	UFUNCTION(BlueprintPure, Category = "Inventory UI")
	FInventoryPlacement GetTargetPlacement() const { return TargetPlacement; }

	UFUNCTION(BlueprintPure, Category = "Inventory UI")
	EInventoryDropAction GetTargetAction() const { return TargetAction; }

	/**
	 * Why the held item can't go where it's aimed, such as Occupied for another item in the way, Out Of Bounds for locked cells or slots,
	 * or Rejected for a container that won't take it. None unless Get Target Action is Invalid.
	 */
	UFUNCTION(BlueprintPure, Category = "Inventory UI")
	EInventoryError GetTargetError() const { return TargetError; }

	/**
	 * Where the held item would land at the target. In a grid: moved in from the edge so it fits, rows that are wholly locked counting as past
	 * the edge; and with Interaction Style's Trade Places or Pick Up Other, aimed even partly over an item of its size that it would trade places
	 * with or join, exactly on that item. Over any other item, and always with Make Room, it stays where it's aimed.
	 */
	UFUNCTION(BlueprintPure, Category = "Inventory UI")
	FInventoryPlacement GetLandingPlacement() const { return FitInGrid(TargetContainer, TargetPlacement); }

	/**
	 * Where the held item would land aimed at Placement in Container, worked out as Get Landing Placement works it out for the target, without
	 * aiming it there, such as for a step of the keys or a gamepad looking for the next spot that moves the held item. Placement as it is
	 * outside a grid, and while nothing is held.
	 */
	UFUNCTION(BlueprintPure, Category = "Inventory UI")
	FInventoryPlacement GetLandingPlacementAt(FInventoryContainerHandle Container, const FInventoryPlacement& Placement) const { return FitInGrid(Container, Placement); }

	/**
	 * Whether putting the held item down at the target would leave it where it lies: in a grid, on the same cells and turned the same way;
	 * elsewhere, in its own slot or list entry. False while nothing is held.
	 */
	bool IsHeldWhereItLies() const;

	/**
	 * Where the items in the held item's way would go if it were put down at the target, with Interaction Style's Make Room: each item, its
	 * container and its spot, listed by where each is now, top row first. Empty when nothing would move aside, such as for a free spot, a stack
	 * it joins, a trade with a slot or another grid, or a spot it can't go. Worked out with the real rules each time the target changes, and
	 * On Target Changed says when; nothing changes in the inventory until the put-down, which makes the same moves. Grids draw each item at its
	 * spot meanwhile, gliding, and tell its item widget with On Moved Aside.
	 */
	UFUNCTION(BlueprintPure, Category = "Inventory UI")
	TArray<FInventoryItemMove> GetTargetMoves() const { return TargetMoves; }

	/** Whether putting the held item down at the target would move Item aside, as Get Target Moves says, and to where. */
	UFUNCTION(BlueprintPure, Category = "Inventory UI")
	bool FindTargetMove(FInventoryItemHandle Item, FInventoryItemMove& OutMove) const;

	// Hover: the item the highlight is on, for details panels and the screen's actions. The highlighted spot sets it: none for an empty spot,
	// and with Always Show Highlight off (Project Settings > Plugins > Modular UI > Highlight), none while the pointer is over nothing.
	UFUNCTION(BlueprintCallable, Category = "Inventory UI")
	void SetHoveredItem(FInventoryItemHandle Item);

	UFUNCTION(BlueprintPure, Category = "Inventory UI")
	FInventoryItemHandle GetHoveredItem() const { return HoveredItem; }

	/**
	 * Whether the grid cell, slot or list entry with focus shows the highlight now: the hovered item's spot, or an empty spot, where Get Hovered
	 * Item is none. False while an item is held, while focus is somewhere else, such as on the item's own menu over the screen, and while
	 * keyboard focus is outside the game. The hovered item can stay while this is false, for details panels and the screen's actions. Set
	 * Hovered Item changes the hovered item, not this. Item widgets show the hover only while this is true, and only in the hovered item's own
	 * spot.
	 */
	UFUNCTION(BlueprintPure, Category = "Inventory UI")
	bool IsHoveredItemHighlighted() const { return HighlightSpot.IsShown(); }

	// Highlight
	/**
	 * The highlight moved to a spot, a grid cell, slot or list entry, whose item, if any, is now the hovered item. bByPlayer when the player
	 * moved it there, the pointer moving onto the spot, a click or a step, rather than the game, such as as a screen opens on it. Cells call it
	 * as they take the highlight; it broadcasts On Highlight Moved.
	 */
	void ReportHighlightMoved(FInventoryContainerHandle Container, const FInventoryPlacement& Placement, bool bByPlayer);

	/** The highlight moved to a spot, as Report Highlight Moved says, for what follows it, such as an inventory screen's Hover Item sound. */
	FInventoryUIHighlightMovedNativeSignature OnHighlightMoved;

	/**
	 * Whether the cell with focus shows the highlight, as Is Hovered Item Highlighted says. Cells call Report Highlight Shown while they
	 * have focus, with whether they show the highlight, after setting the hovered item, and Report Highlight Left as they lose focus, unless
	 * it goes to another cell of their item. Spot is the cell. Each broadcasts On Hovered Item Highlight Changed as the answer changes.
	 */
	void ReportHighlightShown(const UObject& Spot, bool bShown);
	void ReportHighlightLeft(const UObject& Spot);

	/**
	 * Is Hovered Item Highlighted changed, for the item widgets, which show the hover only while it's true, and for inventory screens, which
	 * play Hover Item or Hover Empty Spot again for a spot the player brings the highlight back to once it went out.
	 */
	FInventoryUIHoveredItemHighlightChangedNativeSignature OnHoveredItemHighlightChanged;

	/** Whether the player steps the highlight with the keys or a gamepad now, rather than pointing with the mouse. */
	UFUNCTION(BlueprintPure, Category = "Inventory UI", meta = (DeprecatedFunction, DeprecationMessage = "The inventory follows Modular UI's highlight rule now: use the Modular UI Cursor Subsystem's Is Stepping."))
	bool IsFocusAiming() const;

	/** Whether the player steps the highlight with the keys now. */
	UFUNCTION(BlueprintPure, Category = "Inventory UI", meta = (DeprecatedFunction, DeprecationMessage = "The inventory follows Modular UI's highlight rule now: use the Modular UI Cursor Subsystem's Get Navigation Input, which is Keys while the keys step the highlight."))
	bool IsKeyboardAiming() const;

	// Selection: the item acted on, such as the one whose item menu is open, or the one another item is being chosen for, such as to combine
	// with it. Never the highlight, which is the hovered item. Item widgets show it with Selected Marker, Highlight When Selected and On Selected
	// Changed.
	UFUNCTION(BlueprintCallable, Category = "Inventory UI")
	void SetSelectedItem(FInventoryItemHandle Item);

	UFUNCTION(BlueprintPure, Category = "Inventory UI")
	FInventoryItemHandle GetSelectedItem() const { return SelectedItem; }

	// Item menus
	/**
	 * Asks whoever shows item menus, usually the screen, to open one. Presses on items call it as the style's Left Click, Right Click and
	 * Accept say, and so does a screen's Item Menu action; call it from your own binding otherwise.
	 */
	UFUNCTION(BlueprintCallable, Category = "Inventory UI")
	void RequestItemMenu(FInventoryItemHandle Item);

	/**
	 * Asks the screen to run the item's default action, the first of its Default Actions that can run, such as Use. Presses on items call
	 * it as the style says, such as a double-click set to Default Action.
	 */
	UFUNCTION(BlueprintCallable, Category = "Inventory UI")
	void RequestDefaultAction(FInventoryItemHandle Item);

	// Choosing: for "use this on that" actions, such as combining two items.
	/**
	 * Until another item is chosen, a click or Accept on an item fires On Item Chosen instead of picking it up. Puts down anything held,
	 * and selects Item, the one being used, until the choosing ends.
	 */
	UFUNCTION(BlueprintCallable, Category = "Inventory UI")
	void BeginChoosingItem(FInventoryItemHandle Item);

	UFUNCTION(BlueprintCallable, Category = "Inventory UI")
	void CancelChoosingItem();

	UFUNCTION(BlueprintPure, Category = "Inventory UI")
	bool IsChoosingItem() const { return bChoosingItem; }

	/** The item Begin Choosing Item was called for. */
	UFUNCTION(BlueprintPure, Category = "Inventory UI")
	FInventoryItemHandle GetChoosingFor() const { return ChoosingFor; }

	// Transfer: moving items straight between the player and another container, such as an open chest.
	/** The other side, such as an open chest's container. Inventory screens set their own while they're open. */
	UFUNCTION(BlueprintCallable, Category = "Inventory UI")
	void SetTransferContainer(FInventoryContainerHandle Container) { TransferContainer = Container; }

	UFUNCTION(BlueprintPure, Category = "Inventory UI")
	FInventoryContainerHandle GetTransferContainer() const { return TransferContainer; }

	/**
	 * Moves as much of the item as fits to the other side: into the transfer container, or out of it into the player's storage, as the
	 * player's Inventory Component takes items, so a capacity upgrade it applies is used rather than stored. Containers' Player Access
	 * decides what may leave and what may be put into the transfer container.
	 */
	UFUNCTION(BlueprintCallable, Category = "Inventory UI")
	bool TransferItem(FInventoryItemHandle Item);

	UFUNCTION(BlueprintPure, Category = "Inventory UI")
	bool CanTransferItem(FInventoryItemHandle Item) const;

	/** Moves as much as fits of everything in the transfer container into the player's storage. True when nothing is left behind. */
	UFUNCTION(BlueprintCallable, Category = "Inventory UI")
	bool TakeAll();

	/** Whether the transfer container holds anything to take. */
	UFUNCTION(BlueprintPure, Category = "Inventory UI")
	bool CanTakeAll() const;

	/**
	 * Drops the hold, the choosing, the target, the hover and the selection. Call it when an inventory screen of your own closes: an Inventory
	 * Screen Widget does it by itself, once nothing of it shows any more.
	 */
	UFUNCTION(BlueprintCallable, Category = "Inventory UI")
	void ClearInteraction();

	/**
	 * Says that the interaction is User's from now on, such as an inventory screen's as it opens. What the last user left of it, such as a screen
	 * whose close still shows the item its highlight was on, is dropped first. Give it back with End Interaction.
	 */
	void BeginInteraction(const UObject& User);

	/** Drops the interaction, as Clear Interaction does, once User is done with it. Nothing when another user has begun since: it's theirs. */
	void EndInteraction(const UObject& User);

	/** Picked up, put down, rotated or split, or taken over by a mouse drag, which changes how it's drawn (Is Held Item Snapped). */
	UPROPERTY(BlueprintAssignable, Category = "Inventory UI")
	FInventoryUIHeldItemChangedSignature OnHeldItemChanged;

	/**
	 * What just happened to the held item, for sounds and effects: picked up, placed, merged, swapped, refused, rotated, split or put back.
	 * After On Held Item Changed. A pick-up of part of a stack says so with Is Holding Part Of Stack. Every press that can't put the held item
	 * down or turn it is refused. Holds that end because the item went away or was transferred, or a mouse drag turned out to be a click, send
	 * nothing, and so does a hold dropped by Clear Interaction; an inventory screen puts the held item back, with Put Back, as it starts to close
	 * or its items page is left.
	 */
	UPROPERTY(BlueprintAssignable, Category = "Inventory UI")
	FInventoryUIHoldEventSignature OnHoldEvent;

	/**
	 * The held item went down, with the item now there: the one placed, the stack it joined, or the item put back. Event is Placed,
	 * Merged, Swapped or Put Back. After On Hold Event, once grids and lists show the item where it went. Item widgets showing it get
	 * On Put Down.
	 */
	UPROPERTY(BlueprintAssignable, Category = "Inventory UI")
	FInventoryUIPutDownSignature OnItemPutDown;

	/** The target moved, or what placing there would do changed. */
	UPROPERTY(BlueprintAssignable, Category = "Inventory UI")
	FInventoryUITargetChangedSignature OnTargetChanged;

	UPROPERTY(BlueprintAssignable, Category = "Inventory UI")
	FInventoryUIHoveredItemChangedSignature OnHoveredItemChanged;

	UPROPERTY(BlueprintAssignable, Category = "Inventory UI")
	FInventoryUIItemSignature OnSelectedItemChanged;

	/** Request Item Menu was called. Inventory screens open their Item Menu Class for the item. */
	UPROPERTY(BlueprintAssignable, Category = "Inventory UI")
	FInventoryUIItemSignature OnItemMenuRequested;

	/** Request Default Action was called. Inventory screens run their Default Actions for the item. */
	UPROPERTY(BlueprintAssignable, Category = "Inventory UI")
	FInventoryUIItemSignature OnDefaultActionRequested;

	/** Chosen was picked after Begin Choosing Item was called for Item. */
	UPROPERTY(BlueprintAssignable, Category = "Inventory UI")
	FInventoryUIItemChosenSignature OnItemChosen;

	/**
	 * A mouse drag of the held item was let go outside every inventory widget, with nothing aimed at, such as to drop it in the world, as many
	 * games do. With Snap Held Item, a drag let go while aimed puts the item where it's drawn instead. Never for a drag ended with Escape, or
	 * while the game's window wasn't the active one, which put the item back. The held item is put back after.
	 */
	UPROPERTY(BlueprintAssignable, Category = "Inventory UI")
	FInventoryUIDroppedOutsideSignature OnDroppedOutside;

private:
	FInventoryRegistry* GetRegistry() const;
	UInventoryComponent* GetPlayerInventory() const;

	/**
	 * Whether Transfer Item could move the item, as the containers' Player Access allows, and which way: into the player's storage, as the
	 * player's Inventory Component takes items, or into the transfer container.
	 */
	bool FindTransferDirection(FInventoryItemHandle Item, bool& bOutToPlayer) const;
	FInventoryPlacement FitInGrid(FInventoryContainerHandle Container, const FInventoryPlacement& Placement) const;

	/**
	 * Whether putting the held item down on Other at Container would trade their places: Put On Another Item isn't Refuse, the whole stack is
	 * held, Other isn't a stack it joins, both take the same cells at both ends in a grid, and the player may move Other where the held item
	 * was. The swap test of Resolve Placement, which Fit In Grid's snap shares, so the preview and the put-down agree. With Make Room, only a
	 * put-down in another container trades this way: in the held item's own grid, making room covers a trade too.
	 */
	bool CanSwapWith(FInventoryContainerHandle Container, FInventoryItemHandle Other) const;
	EInventoryDropAction ResolvePlacement(FInventoryContainerHandle Container, const FInventoryPlacement& Placement, bool bApply);

	/**
	 * Also says why, when it's Invalid, and with Make Room, where the items in the held item's way go, in Out Moves, which it empties first. The
	 * target's plan is the only caller that keeps the moves, so a preview of another spot never changes it.
	 */
	EInventoryDropAction ResolvePlacement(FInventoryContainerHandle Container, const FInventoryPlacement& Placement, bool bApply, EInventoryError& OutError,
		TArray<FInventoryItemMove>* OutMoves = nullptr);
	/** Picked Up is announced unless bAnnounce is false, such as for the item a swap picks up. */
	bool BeginHoldBy(FInventoryItemHandle Item, int32 Count, const FIntPoint& GrabCell, bool bAnnounce = true);

	void SetHeld(FInventoryItemHandle Item, int32 Count, bool bRotated);

	/**
	 * Place Held for a press: with nowhere to put the held item at all, such as nothing aimed at, the press is refused here, so every press gets
	 * an answer. A drag let go answers through the widget it's let go over instead.
	 */
	bool PressPlaceHeld(FInventoryContainerHandle Container, const FInventoryPlacement& Placement);

	/**
	 * Watches a hold marked as a mouse drag's, each frame, until it isn't one: a drag Slate ends without telling UMG puts the held item back,
	 * and a hold that ends while its drag goes on ends the drag, when it's an inventory item's drag for this subsystem.
	 */
	void WatchDragHold();
	void StopWatchingDragHold();

	/** Which of the item's cells is aimed at, from its top-left. Unset unless the target is one of its cells in a grid. */
	TOptional<FIntPoint> GetTargetedCell(FInventoryItemHandle Item) const;
	void RefreshTarget();
	void HandleRegistryChanged(const FInventoryChangeSet& Changes);

	FInventoryInteractionStyle Style;

	FInventoryItemHandle HeldItem;
	int32 HeldCount = 0;
	bool bHeldRotated = false;

	/** The cell of the held item it's held by, from its top-left as it's turned now. In a grid, it goes on the cell aimed at. */
	FIntPoint HeldGrabCell = FIntPoint::ZeroValue;

	/** The hold is carried by a mouse drag, so it's drawn as Snap Held Item says. Cleared as the hold ends. */
	bool bHeldByDrag = false;
	FTSTicker::FDelegateHandle DragHoldWatch;

	FInventoryContainerHandle TargetContainer;
	FInventoryPlacement TargetPlacement;
	EInventoryDropAction TargetAction = EInventoryDropAction::None;
	EInventoryError TargetError = EInventoryError::None;

	/** The plan: where the items in the held item's way go if it's put down at the target, with Make Room. See Get Target Moves. */
	TArray<FInventoryItemMove> TargetMoves;

	FInventoryItemHandle HoveredItem;
	FInventoryItemHandle SelectedItem;

	/** Whether the cell with focus shows the highlight, and which cell said so. */
	InventoryWidgets::FInventoryHighlightSpot HighlightSpot;

	bool bChoosingItem = false;
	FInventoryItemHandle ChoosingFor;

	FInventoryContainerHandle TransferContainer;

	/** Who the interaction is for, from Begin Interaction to End Interaction. */
	TWeakObjectPtr<const UObject> InteractionUser;

	/** Only listens while holding, to drop the hold when the item goes away. */
	FInventoryRegistryListener RegistryListener;
};
