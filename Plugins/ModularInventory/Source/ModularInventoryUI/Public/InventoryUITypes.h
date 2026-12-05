#pragma once

#include "CoreMinimal.h"

#include "InventoryRegistry.h"
#include "UObject/WeakObjectPtr.h"

#include "InventoryUITypes.generated.h"

class UInventoryItemDefinition;
class UInventorySubsystem;
class USoundBase;
class UTexture2D;


UENUM(BlueprintType)
enum class EInventoryDropAction : uint8
{
	/** Nothing is held, or nothing is pointed at. */
	None,
	Place,
	/** Joins the stack already there. */
	Merge,
	/**
	 * Takes the place of other items, which move: trades places with the item already there, or with Interaction Style's Make Room, the items
	 * in its way move aside. The Inventory UI Subsystem's Get Target Moves says where each would go.
	 */
	Swap,
	Invalid
};


/** What just happened to the held item, such as for a sound or an effect. */
UENUM(BlueprintType)
enum class EInventoryHoldEvent : uint8
{
	/**
	 * Picked up: the whole stack, or part of it, which the Inventory UI Subsystem's Is Holding Part Of Stack says as this fires, such as for
	 * Split While Browsing, a Shift+drag or an item menu's Split.
	 */
	PickedUp,
	/** Put down on a free spot. */
	Placed,
	/** Put down onto a stack it joined, part of a stack put back on the rest of it included. */
	Merged,
	/**
	 * Put down where other items were, which moved: traded places with one, or with Interaction Style's Make Room, the items in its way moved
	 * aside.
	 */
	Swapped,
	/**
	 * Putting the held item down, or turning it, was tried where it can't: once for each press, and for the mouse wheel once for each spot
	 * aimed at.
	 */
	Refused,
	Rotated,
	/** The held count changed: halved, or back to the whole stack from one. */
	Split,
	/** Put back where it was, without being placed. */
	PutBack
};


/**
 * Sounds an inventory screen plays for what happens to items, and as the player moves the highlight. Each is optional, and Move Held Interval
 * paces Move Held. The screen plays every highlight sound itself, so leave the Hovered sound of grid cells' and slots' button styles empty, or
 * both play.
 */
USTRUCT(BlueprintType)
struct MODULARINVENTORYUI_API FInventoryUISounds
{
	GENERATED_BODY()

	/**
	 * The player moved the highlight onto an item, with the mouse, the keys or a gamepad, while nothing is held: once each time it comes onto
	 * the item, not again as it crosses another of the item's cells, and again as the player brings it back after it went out, such as after
	 * the pointer left the item for nothing with Always Show Highlight off, or after another button had the highlight. Never as the game puts
	 * the highlight there itself, such as as the screen opens, a page comes back or a menu over the screen closes.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Inventory UI")
	TObjectPtr<USoundBase> HoverItem;

	/**
	 * The player moved the highlight onto an empty spot, a grid cell, slot or list entry with no item, as Hover Item plays for items. None, the
	 * default, keeps empty spots silent, as inventories played with the mouse usually are.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Inventory UI")
	TObjectPtr<USoundBase> HoverEmptySpot;

	/** Picked up the whole stack. Picking up part of a stack plays Split instead, or this while Split is None. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Inventory UI")
	TObjectPtr<USoundBase> PickUp;

	/**
	 * The held item moved on to other cells, or to another slot or entry, as it's aimed: once for each step, such as a tick for each cell it
	 * moves, with the mouse, the keys or a gamepad, once a frame at most, and with the mouse and a gamepad at most once each Move Held Interval.
	 * Not as it's picked up, turned or split, which play their own sounds, nor as it goes with the highlight to the still pointer once a menu
	 * over the screen closes. While an item is held, this is the only sound a step plays: Hover Item and Hover Empty Spot play again once it's
	 * put down. None, the default, plays nothing, as grids played with the mouse are often silent.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Inventory UI")
	TObjectPtr<USoundBase> MoveHeld;

	/**
	 * The least time, in seconds, from one Move Held to the next while the mouse or a gamepad's D-pad or stick moves the held item: a quick
	 * sweep with the mouse can cross a cell each frame, and a diagonal, with the mouse across a cell's corner or with the stick, steps through
	 * the cell beside it first, so without it their ticks run together. A step sooner than this after the last Move Held moves the held item
	 * without the sound. Each press of the keys that moves the held item plays Move Held, however soon, so a held key plays it at the pace of the
	 * system's key repeat, about 30 a second by default on Windows. With any input, steps in the same frame play it once. 0 plays it for each
	 * step, once a frame at most. Above 0.1, how often the engine repeats a held D-pad direction by default, a held D-pad plays it on fewer
	 * steps, and above 0.125, how often the engine repeats a stick pushed all the way, so does such a stick. Each Move Held plays to its end,
	 * so a sound longer than the time from one to the next plays over itself, such as a double tick in a sweep, or most sounds at a held key's
	 * pace: give the sound a Sound Concurrency with Max Count 1, Resolution Rule Stop Oldest and Retrigger Time 0, so each Move Held cuts off
	 * the one before and the concurrency adds no pace of its own.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Inventory UI", meta = (ClampMin = "0", UIMax = "0.2", Units = "s", EditCondition = "MoveHeld != nullptr", EditConditionHides))
	float MoveHeldInterval = 0.06f;

	/** Put down on a free spot. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Inventory UI")
	TObjectPtr<USoundBase> PutDown;

	/** Put down onto a stack it joined. None plays Put Down. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Inventory UI")
	TObjectPtr<USoundBase> Merge;

	/**
	 * Put down where other items were, which moved: trading places with one, or with Interaction Style's Make Room, moving the items in its way
	 * aside. None plays Put Down.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Inventory UI")
	TObjectPtr<USoundBase> Swap;

	/**
	 * Putting the held item down, or turning it, was tried where it can't, such as on another item, a locked cell, or with nothing aimed at:
	 * once for each press, and for the mouse wheel once for each spot aimed at. A drag let go where it can't go plays it once, then Put Back.
	 * With the screen's Action Availability set to By Mode, an action pressed where it doesn't apply plays it too, such as Split over an item
	 * that doesn't stack.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Inventory UI", meta = (DisplayName = "Can't Place"))
	TObjectPtr<USoundBase> CantPlace;

	/** The held item turned a quarter turn. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Inventory UI")
	TObjectPtr<USoundBase> Rotate;

	/**
	 * Took part of a stack: picked up part of it, with Split While Browsing, a Shift+drag or an item menu's Split, or halved the held stack, or
	 * went back to the whole stack. Picking up part of a stack plays Pick Up while this is None.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Inventory UI")
	TObjectPtr<USoundBase> Split;

	/** Put back where it was, such as with Back. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Inventory UI")
	TObjectPtr<USoundBase> PutBack;
};


/**
 * What pressing on an item does while nothing is held: a left click, a right-click, or Accept on a gamepad or keyboard. While an item is
 * being chosen for another one, such as to combine them, a left click or Accept on an item chooses it instead.
 */
UENUM(BlueprintType)
enum class EInventoryItemPress : uint8
{
	/** Picks the item up, to put down with another click or Accept. */
	PickUp,
	/** Asks for the item's menu with the Inventory UI Subsystem's Request Item Menu, which an inventory screen answers. */
	OpenItemMenu,
	/** Nothing. The item can still be dragged, and a screen's Move and Item Menu actions still work on it. */
	None,
	/**
	 * Runs the item's default action: the first of the inventory screen's Default Actions that can run for it, such as Use, then Equip.
	 * Through the Inventory UI Subsystem's On Default Action Requested.
	 */
	DefaultAction
};


/** What a right-click does while an item is held, during a mouse drag too. */
UENUM(BlueprintType)
enum class EInventoryHeldRightClick : uint8
{
	/**
	 * Right Click decides, as with nothing held, and so does a quick slot's Right Click Clears: with Open Item Menu, a right-click on an item
	 * asks for its menu, which puts the held item back; with Pick Up, it puts the held item down there, as a click does. A right-click that
	 * nothing uses goes on, such as to Back with Right Mouse Button in Modular UI's Extra Back Keys, which puts the held item back. The same
	 * during a mouse drag, which ends once nothing it carries is held.
	 */
	AsUsual,
	/** Puts the held item back where it was as the button goes down, and ends a mouse drag that carried it. */
	PutBack,
	/** Turns the held item. A mouse drag goes on. */
	Rotate
};


/**
 * What putting the held item down on other items does. Whatever this says, joining a stack of the same kind with room for all of it comes first,
 * and an equipment slot always makes way, sending what was in it to its owner's storage.
 */
UENUM(BlueprintType)
enum class EInventoryPutOnItem : uint8
{
	/** It's refused, and Can't Place plays. */
	Refuse,
	/**
	 * The two trade places, when the whole stack is held. In a grid, only with an item taking the same cells, so a trade never depends on what
	 * space is free: aimed even partly over one such item, the held item lands exactly on it.
	 */
	TradePlaces,
	/**
	 * As Trade Places, then the other item is held, from the spot the held one left, to put down somewhere else. The item an equipment slot
	 * gives up is held too, from the storage it went to.
	 */
	PickUpOther,
	/**
	 * In the grid it's in, it goes on the cells it's aimed at, and the items there move into the space it leaves, keeping their places beside
	 * one another; grids draw them there, gliding, until it's put down. Where they don't fit, it can't go there, unless Make Room Anywhere In
	 * Grid lets them go elsewhere in the grid. Part of a stack leaves no space behind, so only Make Room Anywhere In Grid moves items for it. In
	 * other containers, it trades places with an item of its size there, as Trade Places does, landing on the cells it's aimed at.
	 */
	MakeRoom
};


/**
 * How the player handles items. Each inventory screen applies its own while it's open; all defaults is drag-and-drop with click-to-move.
 * The settings run by subject: what presses on an item do, what the pointer highlights, what happens to the held item, then moving items
 * across.
 */
USTRUCT(BlueprintType)
struct MODULARINVENTORYUI_API FInventoryInteractionStyle
{
	GENERATED_BODY()

	/** What a left click on an item does while nothing is held. A drag picks the item up, or while an item is held, carries that one. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Inventory UI")
	EInventoryItemPress LeftClick = EInventoryItemPress::PickUp;

	/** What a right-click on an item does while nothing is held. Held Right Click decides while an item is held. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Inventory UI")
	EInventoryItemPress RightClick = EInventoryItemPress::OpenItemMenu;

	/**
	 * What Accept on an item does while nothing is held: on the highlighted cell, the one with focus, whether the player points with the mouse
	 * or steps with the keys or a gamepad. Separate from Left Click, so a gamepad can open item menus while a click picks items up, or the other
	 * way round.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Inventory UI")
	EInventoryItemPress Accept = EInventoryItemPress::PickUp;

	/**
	 * What a double-click on an item does while nothing is held, such as Default Action to use or equip it. None leaves the second click a
	 * click like the first. A first click that picked the item up is undone, so pair it with a Left Click that does little on its own.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Inventory UI")
	EInventoryItemPress DoubleClick = EInventoryItemPress::None;

	/** What holding a finger on an item does on a touch screen, such as open its menu, as a right-click would. A tap is a left click. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Inventory UI")
	EInventoryItemPress LongPress = EInventoryItemPress::OpenItemMenu;

	/**
	 * How long a finger is held on an item for a long press, in seconds. Moving off the item, or starting a drag, cancels it. Shown while Long
	 * Press does something.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Inventory UI", meta = (ClampMin = "0.1", Units = "s", EditCondition = "LongPress != EInventoryItemPress::None", EditConditionHides))
	float LongPressTime = 0.5f;

	/**
	 * While browsing, an empty grid cell, slot or list entry the pointer moves onto takes the highlight, as a step of the keys or a gamepad onto
	 * one does. Off, only items take the highlight from the pointer, as many inventories played with the mouse do: over an empty spot the
	 * highlight stays where it was while Always Show Highlight is on (Project Settings > Plugins > Modular UI > Highlight), and nothing is
	 * highlighted there while it's off. A click on an empty spot highlights it either way, and while an item is held, the pointer aims it at the
	 * spot under it, empty or not.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Inventory UI")
	bool bPointerHighlightsEmptySpots = true;

#if WITH_EDITORONLY_DATA
	// Replaced by Project Settings > Plugins > Modular UI > Highlight > Always Show Highlight, for every menu at once. Loaded only so a screen
	// that had it on is warned about.
	UPROPERTY()
	bool bKeepLastHoveredItem_DEPRECATED = false;
#endif

	/**
	 * How a mouse drag shows the held item. On, grids draw it on the cells it would land on, it stays on the last cells aimed at as the pointer
	 * leaves them, and the drag let go anywhere puts it there. Off, a drag visual carries it under the cursor, it stops being aimed as the
	 * pointer leaves an inventory widget, and the drag let go over nothing fires On Dropped Outside and puts it back. Every other hold, by the
	 * keys, a gamepad, a click, the Move action or a split, is always drawn on the cells it would land on and keeps its aim, whatever this says.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Inventory UI")
	bool bSnapHeldItem = false;

	/**
	 * What putting the held item down on other items does: Refuse; Trade Places, the default, where the two swap spots; Pick Up Other, which
	 * trades places and then holds the other item, to put down somewhere else; or Make Room, where the items in its way move into the space it
	 * leaves, as grids show while it's aimed, with Make Room Anywhere In Grid shown below it. Whatever it says, a stack of the same kind with
	 * room for the held item is joined first, and an equipment slot makes way, sending what was in it to its owner's storage. With Make Room,
	 * the held item's own spot in its grid is drawn empty while it's aimed at that grid, whatever the item widget's Left Behind Opacity says, so
	 * the items moving into it are never drawn over it. Snap Held Item works with every value.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Inventory UI")
	EInventoryPutOnItem PutOnAnotherItem = EInventoryPutOnItem::TradePlaces;

	/**
	 * Items in the held item's way that don't fit in the space it leaves go to the nearest free spot in their grid instead, nearest to where each
	 * was, as do the items in its way in a grid it doesn't come from, and when only part of a stack is held, which leaves no space behind. Off,
	 * they only go into the space it leaves, so it can go only where they fit there. Items moved aside never leave their grid, turn or join a
	 * stack. Shown while Put On Another Item is Make Room, the only value that reads it.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Inventory UI", meta = (EditCondition = "PutOnAnotherItem == EInventoryPutOnItem::MakeRoom", EditConditionHides))
	bool bMakeRoomAnywhereInGrid = false;

#if WITH_EDITORONLY_DATA
	// Replaced by Put On Another Item: Swap Items off is Refuse, on is Trade Places, and on with Swap Picks Up Other is Pick Up Other. Loaded
	// only so an inventory screen's Post Load can carry a screen's setting over before it's saved again, when it differs from its parent
	// class's. A C++ screen class that gave these other defaults sets Put On Another Item to what they meant in its constructor, and these
	// again, so its screens are carried over against them. A screen Blueprint made from another screen Blueprint may need setting by hand.
	UPROPERTY()
	bool bSwapItems_DEPRECATED = true;

	UPROPERTY()
	bool bSwapPicksUpOther_DEPRECATED = false;
#endif

	/**
	 * What a right-click does while an item is held, during a mouse drag too. Put Back and Rotate work anywhere on an inventory screen, a quick
	 * slot included. Put Back puts the held item back as the button goes down, and ends a mouse drag that carried it, so letting go of the left
	 * button then drops nothing. Rotate turns the held item, and a mouse drag goes on. With Rotate, the right button turns the held item rather
	 * than putting it back, while Modular UI's Back Icon Keys, with Right Mouse Button in it, still shows that button as Back's key in action
	 * bars, named by the screen's Put Back Display Name while an item is held. Letting go of the right button never puts the held item down
	 * while the screen takes input: during a mouse drag, Modular UI then keeps the right button's press and release from Slate, which would end
	 * the drag as a drop at the release.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Inventory UI")
	EInventoryHeldRightClick HeldRightClick = EInventoryHeldRightClick::AsUsual;

	/** The mouse wheel turns the held item, anywhere on an inventory screen except over something that scrolls. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Inventory UI")
	bool bWheelRotatesHeld = false;

	/** Shift and a click on an item moves it to the other side, such as from a chest into the player's inventory, while there's a transfer container. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Inventory UI")
	bool bShiftClickTransfers = false;
};


/** Colors for a value by how full it is, such as a durability bar going from green to red, or a count that's green only while full. */
USTRUCT(BlueprintType)
struct MODULARINVENTORYUI_API FInventoryMeterColors
{
	GENERATED_BODY()

	/** Low at Low Fraction or emptier, Full at Full Fraction or fuller, and Partly Full between them, or a blend of the three with Blend. */
	FLinearColor Pick(float Fraction) const;

	/** At Full Fraction or fuller. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Inventory UI")
	FLinearColor Full = FLinearColor(FColor(140, 193, 82));

	/** Between Low Fraction and Full Fraction: neither low nor full. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Inventory UI", meta = (DisplayName = "Partly Full"))
	FLinearColor Partly = FLinearColor(FColor(232, 226, 212));

	/** Empty, or no fuller than Low Fraction. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Inventory UI")
	FLinearColor Low = FLinearColor(FColor(217, 83, 79));

	/** How full still counts as low, such as 0.25 to warn before something breaks. 0 is only when empty. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Inventory UI", meta = (ClampMin = "0", ClampMax = "1"))
	float LowFraction = 0.0f;

	/** How full counts as full, such as 0.5 for a bar that stays Full down to half. 1 is only when completely full. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Inventory UI", meta = (ClampMin = "0", ClampMax = "1"))
	float FullFraction = 1.0f;

	/** Fades smoothly from Low through Partly Full to Full between Low Fraction and Full Fraction, instead of changing in steps. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Inventory UI")
	bool bBlend = false;
};


/** Where a value display's number comes from. */
UENUM(BlueprintType)
enum class EInventoryValueSource : uint8
{
	/** A tag value, such as ammo, charges or durability. Shown only for items that have it, their definition's included. */
	TagValue,
	/** How many are in the stack. Shown only for items that stack. */
	StackCount,
	/**
	 * A number the item widget works out itself, in Resolve Custom Value, such as from a fragment, or from other items like the spare ammo
	 * held for a weapon. Tag says which number it is, so one function can serve several displays.
	 */
	Custom
};


/**
 * A number an item widget shows, such as ammo, charges, durability or a stack's count, in Text Blocks and a Progress Bar you name in its
 * designer. Each is shown only for the items it applies to. Displays in the same Group take turns, so one spot can show whichever number an
 * item has, each in its own widgets. Displays naming the same widget share it: the first that applies shows there. A named widget no shown
 * display claims is collapsed.
 */
USTRUCT(BlueprintType)
struct MODULARINVENTORYUI_API FInventoryValueDisplay
{
	GENERATED_BODY()

	/**
	 * Whether it applies to a real item, and if so, its number and what's full, Max 0 for no maximum. False for an item it doesn't apply
	 * to, or while it's hidden by Hide Single or Hide When Full. Count is the stack count to show, such as part of a stack being moved.
	 * Custom numbers need the item widget, so they're always false here.
	 */
	bool Resolve(const UInventorySubsystem& Inventory, FInventoryItemHandle Item, int32 Count, float& OutValue, float& OutMax) const;

	/** Whether Hide When Full hides it at this number. */
	bool IsHiddenAt(float Value, float Max) const { return bHideWhenFull && Max > 0.0f && Value >= Max; }

	/** What its Text Block says for a number: Format with {Value}, {Max} and {Percent} filled in. */
	FText FormatText(float Value, float Max) const;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Inventory UI")
	EInventoryValueSource Source = EInventoryValueSource::TagValue;

	/** The tag value shown, such as Item.Stat.Durability. With a Custom source, it names the number for Resolve Custom Value. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Inventory UI", meta = (EditCondition = "Source != EInventoryValueSource::StackCount", EditConditionHides))
	FGameplayTag Tag;

	/**
	 * The tag value that's full, such as Item.Stat.Capacity, for the meter, the tint, {Max} and {Percent}, with the bonuses of attachments and
	 * sockets, such as an extended magazine's. Without it, or for items without it, the value the definition starts Tag at is full.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Inventory UI", meta = (EditCondition = "Source == EInventoryValueSource::TagValue", EditConditionHides))
	FGameplayTag MaxTag;

	/**
	 * Adds attachments' and sockets' bonuses to the value, as for a stat such as damage. Off, it's the item's own, as for ammo or durability.
	 * Stats in a details panel always include them: tick it for a number also listed as a stat, such as damage, so the two match.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Inventory UI", meta = (EditCondition = "Source == EInventoryValueSource::TagValue", EditConditionHides))
	bool bIncludeBonuses = false;

	/** Only items that match show it, such as only weapons, by their tags. Empty shows it for every item with the value. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Inventory UI")
	FInventoryItemQuery ItemFilter;

	/**
	 * Displays with the same Group take turns: only the first in the list that applies to the item shows, and every other in the group
	 * hides all its widgets. For one spot that shows whichever number an item has, each in its own widgets, such as a corner showing a
	 * weapon's ammo in one Text Block, else a tool's charge as a bar, else a stack's count in another Text Block. None never takes turns.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Inventory UI")
	FName Group;

	/**
	 * The name of a Text Block in the item widget's designer that shows the number. CountText, the default, takes the item widget's Count Text
	 * over: from then on, Count Text shows only what Value Displays show there, so give it a Stack Count display too for stacks to show their
	 * count. Set None, or another Text Block, for a display that only fills a bar. None shows no number.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Inventory UI")
	FName TextWidget = TEXT("CountText");

	/** What the Text Block says. {Value} is the number, {Max} what's full, and {Percent} how full it is, out of 100. Such as x{Value}, or {Value}/{Max}. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Inventory UI")
	FText Format = INVTEXT("{Value}");

	/** Decimal places {Value} and {Max} show at most, such as 1 for a weight of 2.5. 0 rounds them to whole numbers. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Inventory UI", meta = (ClampMin = "0", ClampMax = "3"))
	int32 FractionalDigits = 0;

	/** The name of a Progress Bar in the designer, filled to how full the value is, such as a durability bar. None shows no bar. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Inventory UI")
	FName MeterWidget;

	/** The name of any widget in the designer shown only while this value is, such as a darker patch behind the number. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Inventory UI")
	FName FrameWidget;

	/** A stack of one shows no count, so only real stacks show a number. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Inventory UI", meta = (EditCondition = "Source == EInventoryValueSource::StackCount", EditConditionHides))
	bool bHideSingle = false;

	/** Not shown while full, so only spent or worn items show it, such as a knife's durability. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Inventory UI")
	bool bHideWhenFull = false;

	/** Colors the Text Block and the bar by how full the value is, such as green when full and red when empty. Off, they keep the designer's colors. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Inventory UI")
	bool bTintByFullness = false;

	/** The colors Tint By Fullness picks from, by how full the value is. Shown while Tint By Fullness is on. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Inventory UI", meta = (EditCondition = "bTintByFullness", EditConditionHides))
	FInventoryMeterColors Colors;
};


/** A color for items with a tag, such as a rarity's. */
USTRUCT(BlueprintType)
struct MODULARINVENTORYUI_API FInventoryTagColor
{
	GENERATED_BODY()

	/** Its child tags match too. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Inventory UI")
	FGameplayTag Tag;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Inventory UI")
	FLinearColor Color = FLinearColor::White;
};


/** A tag value listed in an item's details, such as Damage from Item.Damage. */
USTRUCT(BlueprintType)
struct MODULARINVENTORYUI_API FInventoryStatDisplay
{
	GENERATED_BODY()

	/**
	 * The tag value listed, such as Item.Stat.Damage, with the bonuses of the item's attachments and sockets, such as a scope's. Items without
	 * this tag value leave the stat out.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Inventory UI")
	FGameplayTag Tag;

	/** The stat's name, in the stat widget's Label Text, such as Damage. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Inventory UI")
	FText Label;

	/** Only items that match list it, such as Fire Rate only for weapons, by their tags. Empty lists it for every item with the value. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Inventory UI")
	FInventoryItemQuery ItemFilter;

	/** Left out while the value is 0, such as a resistance the item doesn't give. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Inventory UI")
	bool bHideWhenZero = false;

	/** Shows the value out of its maximum, such as durability: Max Tag's value, or else the value the definition starts Tag at. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Inventory UI")
	bool bShowMax = false;

	/**
	 * The tag value that's the maximum, such as Item.Stat.MaxDurability, with the bonuses of attachments and sockets. Without it, or for items
	 * without it, the value the definition starts Tag at is the maximum. Shown while Show Max is on.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Inventory UI", meta = (EditCondition = "bShowMax", EditConditionHides))
	FGameplayTag MaxTag;

	/** Less is better, such as weight or reload time, so a comparison colors the difference the other way. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Inventory UI")
	bool bLowerIsBetter = false;

	/**
	 * Decimal places the value, its maximum and a comparison's difference show at most, such as 1 for a weight of 2.5. 0 rounds them to whole
	 * numbers. Halves round away from zero, as value displays round them, so one value reads the same on an item and in its details.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Inventory UI", meta = (ClampMin = "0", ClampMax = "3"))
	int32 FractionalDigits = 0;

	/**
	 * What the stat's Value Text says, such as {Value}% or {Value} kg. {Value} is the value, and with Show Max, {Max} is its maximum and
	 * {Percent} how full it is, out of 100. Empty leaves it to the stat widget: the value, or its Max Format with a maximum.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Inventory UI")
	FText Format;
};


/** A tag named in words, such as Two-Handed for Item.Trait.TwoHanded, for an item's details to list. */
USTRUCT(BlueprintType)
struct MODULARINVENTORYUI_API FInventoryTagLabel
{
	GENERATED_BODY()

	/** Items with a child tag of it have it too. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Inventory UI")
	FGameplayTag Tag;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Inventory UI")
	FText Label;
};


/** How a list widget orders its entries. Only how they're shown: the container keeps its own order. */
UENUM(BlueprintType)
enum class EInventoryListSort : uint8
{
	/** As the container holds them. */
	ContainerOrder,
	/** By the items' names. */
	Name,
	/** By their definitions' Category, then by name, so items of a kind sit together. */
	Category,
	/** By a tag value with its bonuses, such as weight, price or damage, then by name. */
	TagValue,
	/** By how many are in each stack, then by name. */
	Count
};


/**
 * An item drawn without being in any inventory, such as on a grid's designer preview: a definition, and how it looks.
 * Item widgets show it with Show Preview.
 */
USTRUCT(BlueprintType)
struct MODULARINVENTORYUI_API FInventoryItemPreview
{
	GENERATED_BODY()

	/** The value of Tag, from Tag Values or else the definition's. False when neither has it. */
	bool FindTagValue(const FGameplayTag& Tag, float& OutValue) const;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Inventory UI")
	TObjectPtr<UInventoryItemDefinition> Definition;

	/** Drawn instead of the definition's icon, such as one that isn't saved yet. Empty draws the definition's. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Inventory UI")
	TObjectPtr<UTexture2D> Icon;

	/** Its top-left cell on a grid. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Inventory UI", meta = (ClampMin = "0"))
	FIntPoint Cell = FIntPoint::ZeroValue;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Inventory UI")
	bool bRotated = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Inventory UI", meta = (ClampMin = "1"))
	int32 Count = 1;

	/** Drawn as if hovered, to see the highlight. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Inventory UI")
	bool bHighlighted = false;

	/** Tag values it has instead of its definition's, such as durability for a meter. A game's item widget can read others for its own marks. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Inventory UI", meta = (TitleProperty = "Tag"))
	TArray<FInventoryTagValue> TagValues;
};


/** Hears the world's inventory registry while bound. Unbind it before its owner goes away. */
struct MODULARINVENTORYUI_API FInventoryRegistryListener
{
	void Bind(const UObject* WorldContextObject, FOnInventoryRegistryChanged::FDelegate&& Delegate);
	void Unbind();

private:
	TWeakObjectPtr<UInventorySubsystem> Subsystem;
	FDelegateHandle Handle;
};


namespace InventoryWidgets
{
	/**
	 * A held item and where it would land, as an inventory screen last saw them, to tell a step of the held item from the rest, for the Move Held
	 * sound. Item unset while nothing is held, and Container unset while nothing is aimed at.
	 */
	struct FInventoryHeldStep
	{
		FInventoryItemHandle Item;
		int32 Count = 0;
		bool bRotated = false;
		FInventoryContainerHandle Container;
		FInventoryPlacement Landing;
	};

	/**
	 * Whether the spot with focus shows the highlight, as the spots, grid cells, slots and list entries, say, and which spot said it last.
	 * The spot with focus says whether it shows the highlight, taking over from any other. A spot that lost focus says the highlight left it,
	 * which counts only while it's the spot that said last, or that spot is gone, so a spot losing focus after another took over changes
	 * nothing. Report and Leave return true when the answer changed.
	 */
	struct FInventoryHighlightSpot
	{
		bool Report(const UObject& Spot, bool bInShown)
		{
			Reporter = &Spot;
			return SetShown(bInShown);
		}

		bool Leave(const UObject& Spot)
		{
			if (Reporter.IsValid() && Reporter.Get() != &Spot)
			{
				return false;
			}
			Reporter.Reset();
			return SetShown(false);
		}

		bool IsShown() const { return bShown; }

	private:
		bool SetShown(bool bInShown)
		{
			const bool bChanged = bInShown != bShown;
			bShown = bInShown;
			return bChanged;
		}

		TWeakObjectPtr<const UObject> Reporter;
		bool bShown = false;
	};
}
