#pragma once

#include "CoreMinimal.h"

#include "GameplayTagContainer.h"
#include "Input/UIActionBindingHandle.h"

#include "InventoryTypes.h"
#include "InventoryUITypes.h"
#include "ModularActivatableWidget.h"

#include "InventoryScreenWidget.generated.h"

class UCommonActivatableWidgetStack;
class UCommonAnimatedSwitcher;
class UInventoryCellWidget;
class UInventoryGridWidget;
class UInventoryItemAction;
class UInventoryItemActionSet;
class UInventoryItemMenuWidget;
class UInventoryItemWidget;
class UInputAction;
class UInventoryUISubsystem;
class UModularTabListWidget;
class USoundBase;
class UTextBlock;
struct FInventoryItemActionContext;
enum class ECommonInputType : uint8;


/** What an inventory screen's Split does while nothing is held. Split always halves a held stack. */
UENUM(BlueprintType)
enum class EInventorySplitWhileBrowsing : uint8
{
	/** Nothing: Split only halves a held stack. */
	Off,
	/**
	 * Picks up half the highlighted stack, held by its highlighted cell, as Pick Up does, while the player steps with the keys or a gamepad, not
	 * while they point with the mouse. For a Split key the mouse uses as a modifier, such as Left Shift for Shift + drag.
	 */
	FocusedStack,
	/**
	 * Picks up half the highlighted stack whether the player steps or points, held by its highlighted cell, the one under the cursor while
	 * they point: for a Split key the mouse doesn't use as a modifier, such as Left Ctrl.
	 */
	FocusedOrHoveredStack
};


/** Which of an inventory screen's actions are bound, and so shown in action bars, at a time. */
UENUM(BlueprintType)
enum class EInventoryActionAvailability : uint8
{
	/**
	 * The actions for what the player is doing, browsing the items, holding one, or choosing one, so action bars stay still as the highlight
	 * moves: for a bar of the actions every item has then, such as Move, Item Menu and Close. Actions only some items have, such as Split, Rotate
	 * and Transfer, show for every item too, and pressed where they don't apply, such as Split over an item that doesn't stack, they answer with
	 * Can't Place.
	 */
	ByMode,
	/** No longer offered: a screen saved with it works as By Item does. */
	ByTarget UMETA(Hidden),
	/**
	 * Each item action only for an item it works on, as most inventories show them: Select, Move and Item Menu over an item, Split over a stack
	 * that can split, Transfer over an item that can go across, and while an item is held, Rotate for one that turns, wherever it's aimed.
	 * Sort and Take All follow what the player is doing. Action bars change as the highlight moves from an empty spot to an item, or from one
	 * kind of item to another, never as a held item moves.
	 */
	ByItem
};



/**
 * A Common UI screen for an inventory: push it onto a layer to open it, and close it with Close Widget. Lay out its grids, lists, slots and
 * details in the designer. It sets its input mode, can pause the game, and comes in and goes with Open Reveal, as any Modular Activatable
 * Widget.
 * While it's active, Interaction Style decides how items are handled, and its actions are bound as Action Availability says, for action
 * bars to show. Back stops choosing an item, or puts back the held item, before it closes the screen; while an item is held, action bars show
 * Back's key named Put Back Display Name. Closing the screen, or leaving the page with the items, puts the held item back as it starts, with
 * Put Back, and closing drops whatever was chosen. A right-click or the mouse wheel anywhere on it can put back or turn the held item, as the
 * style says, a right-click during a mouse drag too.
 * An item asking for its menu opens Item Menu Class on Item Menu Layer, or in Item Menu Stack.
 * Description Text, the line along the bottom of the screen, says what the player can do now: what the highlighted option of an item menu
 * open over it does, or what to do with the held item or the item being chosen for, such as where the held item can't go and why, or what
 * a highlighted button does. Browsing the items, it says nothing: what an item is belongs in a details panel.
 * The items follow Modular UI's highlight rule, as every menu does: the highlight is the grid cell, slot or list entry with focus, which the
 * pointer moves, a grid saying which of its cells the pointer is on. The highlight starts where Start On Last Highlight says, comes back to an
 * item's cell as its item menu closes, and plays Hover Item and Hover Empty Spot as the player moves it.
 * With pages, such as Map, Items and Crafting, link a Tab List to Pages, best a Modular Page Switcher: the items only work while a page
 * showing them is open, one holding a grid, list or slot widget, and each such page keeps its own highlight, which comes back as the page
 * shows again, as other pages get focus back where it was. The screen opens on Opening Page, or on the page Set Start Page names, such as for
 * a key that opens it on its crafting page.
 */
UCLASS(Abstract, Blueprintable)
class MODULARINVENTORYUI_API UInventoryScreenWidget : public UModularActivatableWidget
{
	GENERATED_BODY()

public:
	UInventoryScreenWidget(const FObjectInitializer& ObjectInitializer);

	//~ Begin UObject Interface
	virtual void PostLoad() override;
	//~ End UObject Interface

#if WITH_EDITOR
	virtual void ValidateCompiledWidgetTree(const UWidgetTree& BlueprintWidgetTree, class IWidgetCompilerLog& CompileLog) const override;
	virtual void ValidateCompiledDefaults(class IWidgetCompilerLog& CompileLog) const override;
#endif

	/**
	 * Opens Menu Class beside the item, unless the menu has nothing for it, such as no action that can run. The screen opens Item Menu
	 * Class this way; an item action can open another, such as a menu to pick a shortcut slot. The menu it opened last goes at once if its
	 * close still shows, such as the one whose action opens this one. Nothing opens while the screen itself closes.
	 */
	UFUNCTION(BlueprintCallable, Category = "Inventory|Screen")
	UInventoryItemMenuWidget* OpenItemMenu(FInventoryItemHandle Item, TSubclassOf<UInventoryItemMenuWidget> MenuClass);

	/** Open Item Menu, with Init Menu setting the menu up before it's given its item and shows, such as the recipes a recipe menu lists. */
	UInventoryItemMenuWidget* OpenItemMenuWith(FInventoryItemHandle Item, TSubclassOf<UInventoryItemMenuWidget> MenuClass, TFunctionRef<void(UInventoryItemMenuWidget&)> InitMenu);

	/**
	 * While a mouse drag holds an item, puts it down where the pointer aims, as letting go of the mouse button there would, such as for Accept
	 * pressed while the button is still down. The cell aimed at takes the highlight first, so what's put down there has it as the hold ends.
	 * False while no mouse drag holds an item, or where the item can't go, which is refused.
	 */
	bool PlaceDraggedItem();

	/**
	 * Whether the items are on screen, such as on a tabbed screen while their tab is open. While they aren't, item menus and the screen's
	 * actions don't work, and whatever was held or chosen is dropped. Showing them again gives the highlight back where it was on that page
	 * once it's drawn, without a sound: it shows there while the player steps with the keys or a gamepad, and while they point with the mouse
	 * with Always Show Highlight on (Project Settings > Plugins > Modular UI > Highlight). Pages and Tab List call it as pages change.
	 */
	UFUNCTION(BlueprintCallable, Category = "Inventory|Screen")
	void SetInventoryShown(bool bShown);

	UFUNCTION(BlueprintPure, Category = "Inventory|Screen")
	bool IsInventoryShown() const { return bInventoryShown; }

	/**
	 * Whether the player can see a grid cell, slot or list entry of this screen: the screen is open, its items are shown, and the cell is on
	 * the page shown. Cells ask it, as focus left on a page that isn't shown counts for nothing.
	 */
	bool IsCellShown(const UInventoryCellWidget& Cell) const;

	/** Opens a page of Pages, by its index, through Tab List when there is one, so its tab shows as selected. */
	UFUNCTION(BlueprintCallable, Category = "Inventory|Screen")
	void OpenPage(int32 PageIndex);

	/** The index of the page shown in Pages, or -1 without Pages. */
	UFUNCTION(BlueprintPure, Category = "Inventory|Screen")
	int32 GetOpenPage() const;

	/**
	 * The page the screen opens on the next time it opens, once, instead of Opening Page, such as its crafting page for a key that opens the
	 * screen there. Call it as the screen is pushed, before it shows, such as from a push's Init Func; called while it's open, it opens the
	 * page now. -1 goes back to Opening Page.
	 */
	UFUNCTION(BlueprintCallable, Category = "Inventory|Screen")
	void SetStartPage(int32 PageIndex);

	/** Set Start Page, by the Tab Id of the page's tab in Tab List. */
	UFUNCTION(BlueprintCallable, Category = "Inventory|Screen")
	void SetStartTab(FName TabId);

	/**
	 * The other side while this screen is open, such as a chest's container: Transfer, Take All and shift-clicks move items between
	 * it and the player. Set it each time the screen opens for a chest; closing the screen clears it.
	 */
	UFUNCTION(BlueprintCallable, Category = "Inventory|Screen")
	void SetTransferContainer(FInventoryContainerHandle Container);

	/**
	 * The widget showing the item among this screen's grids, lists and slots, on the page shown, such as to open a menu beside it. Null when
	 * none does.
	 */
	UFUNCTION(BlueprintPure, Category = "Inventory|Screen")
	UInventoryItemWidget* FindItemWidget(FInventoryItemHandle Item) const;

	/**
	 * The item widget at a point in absolute space, such as a mouse event's Screen Space Position, among this screen's grids, lists and
	 * slots. Only one drawn there now that a press there would reach counts: not one on a page that isn't shown. Null over an empty spot.
	 * Item menus use it to pass a press outside them to the item under it.
	 */
	UFUNCTION(BlueprintPure, Category = "Inventory|Screen")
	UInventoryItemWidget* FindItemWidgetAt(const FVector2D& ScreenPosition) const;

	/**
	 * Gives focus to where the highlight starts, or comes back to, once it's drawn: it shows there while the player steps with the keys or a
	 * gamepad, and with Always Show Highlight. Nothing while an item is held.
	 */
	UFUNCTION(BlueprintCallable, Category = "Inventory|Screen", meta = (DeprecatedFunction, DeprecationMessage = "The highlight starts by itself as the screen opens, where Start On Last Highlight says, and comes back by itself as menus close and pages show. This still gives focus to that spot."))
	void AimAtStart();

	/**
	 * Where focus goes as a page of Tab List shows: for a page showing the items, where the highlight was on it, the spot Get Focus Return Target
	 * gives, so the tab list and the screen give focus back to the same cell. Null leaves other pages to the tab list.
	 */
	virtual UWidget* GetPageFocusTarget(const UWidget& Page) const override;

	/** Where the highlight is, or comes back to, while the items are shown, unless the Blueprint says otherwise. Other pages as any widget's. */
	virtual UWidget* FindFocusTarget() const override;

	/** Runs an item action for an item on this screen if it can run, such as from a button of your own. It doesn't prompt. */
	UFUNCTION(BlueprintCallable, Category = "Inventory|Screen")
	bool RunAction(UInventoryItemAction* Action, FInventoryItemHandle Item, int32 Count = 0);

	/** Runs the first of Default Actions that can run for the item, as a press set to Default Action does. False when none can. */
	UFUNCTION(BlueprintCallable, Category = "Inventory|Screen")
	bool RunDefaultAction(FInventoryItemHandle Item);

	/**
	 * Sorts the container Get Sort Container says, Main Grid's by default, as Sort Settings say, putting back the held item first. Sort Input
	 * Action is bound only while nothing is held. On Sorted says whether it could: a grid can be too full to fit everything again, and then
	 * nothing moves.
	 */
	UFUNCTION(BlueprintCallable, Category = "Inventory|Screen")
	bool SortItems();

protected:
	//~ Begin UUserWidget Interface
	virtual void NativeOnInitialized() override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;
	virtual FReply NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;
	virtual FReply NativeOnMouseButtonDoubleClick(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;
	virtual FReply NativeOnMouseWheel(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;
	//~ End UUserWidget Interface

	//~ Begin UCommonActivatableWidget Interface
	virtual void NativeOnActivated() override;
	virtual void NativeOnDeactivated() override;
	virtual bool NativeOnHandleBackAction() override;
	//~ End UCommonActivatableWidget Interface

	//~ Begin UModularActivatableWidget Interface
	virtual void NativeOnCloseStarted() override;
	virtual void NativeOnClosed() override;
	virtual void RegisterConfirmAction() override;
	virtual FText GetHint() const override;

	/**
	 * A grid maps the pointer to its cells itself: its items cover their cells, and each cell takes half the gap around it, so the cell under
	 * the pointer takes the highlight, an item or not. Slots and list entries are found as any menu's buttons are. Never a locked cell, which acts
	 * as a gap does, and while nothing is held, an empty spot only with the style's Pointer Highlights Empty Spots.
	 */
	virtual UWidget* FindPointerTarget(const FPointerEvent& MouseEvent) const override;

	/** While an item is held, the cell it's aimed at: the held item, drawn where it would land, is the highlight then. */
	virtual UWidget* FindFirstPressTarget() const override;

	/**
	 * Where focus goes back to while the items are shown: while an item is held, where it's aimed; else the item to come back to, such as the
	 * one whose item menu closed, or the item highlighted, by its cell aimed at last when that's one of its cells, or else its first; else the
	 * spot aimed at last, such as an empty cell; else where the highlight starts. Only on the page shown. Other pages as any widget's.
	 */
	virtual UWidget* GetFocusReturnTarget() const override;

	/**
	 * For a grid cell, slot or list entry: an item is held, as the held item drawn where it would land always shows the highlight, or Always
	 * Show Highlight is on, or the pointer is on it, as its grid says for a grid cell.
	 */
	virtual bool IsHighlightShownOn(const UWidget& Widget) const override;

	virtual void NativeOnNavigationInputChanged(EModularNavigationInput NavigationInput) override;

	/**
	 * A right-click during a mouse drag, which Slate passes to no widget, does what it does without the drag: Interaction Style's Held Right
	 * Click first, so Put Back puts the held item back, which ends the drag, and Rotate turns it as the drag goes on; otherwise the quick slot
	 * or item under the pointer does what a right-click on it does; otherwise the base answers, going Back for one of the project's Extra Back
	 * Keys. Other buttons go to the base.
	 */
	virtual bool NativeOnPressDuringDrag(const FPointerEvent& Press) override;
	//~ End UModularActivatableWidget Interface

	/**
	 * Binds the actions as Action Availability says. Called as the screen opens, and as what the player can do changes, never while it closes:
	 * nothing on a closed screen works, and what's left to see of its close keeps its action bar as it was. Override to bind your own with Set
	 * Action Bound, after calling Super.
	 */
	virtual void RefreshActions();

	/**
	 * Binds the input action while bBound, with Register Input Action, so one with a Hold trigger holds, and unbinds it otherwise. A null
	 * action is never bound. Action bars show it while bShouldDisplayInActionBar, named Display Name, or its input action's Description while
	 * that's empty. A binding whose name, or whether it shows, changes is bound again, as an action bar that keeps the button of an action it
	 * shows, such as a Modular Bound Action Bar, shows a new name only for a new binding.
	 */
	void SetActionBound(FUIActionBindingHandle& Handle, const UInputAction* InputAction, bool bBound, const FSimpleDelegate& Handler,
		bool bShouldDisplayInActionBar = true, const FText& DisplayName = FText::GetEmpty());

	/**
	 * Adds a menu Open Item Menu made to Item Menu Layer, or else to Item Menu Stack. Override to open it somewhere else, such as a stack of
	 * your own.
	 */
	virtual UInventoryItemMenuWidget* PushItemMenu(TSubclassOf<UInventoryItemMenuWidget> MenuClass, TFunctionRef<void(UInventoryItemMenuWidget&)> InitMenu);

	/** The container Sort Items sorts: Main Grid's. Override to sort another, such as the player's backpack by its tag. */
	virtual FInventoryContainerHandle GetSortContainer() const;

	/**
	 * Whether a page of Pages shows items, so the items work while it's open: by default, whether it holds a grid, list or slot widget, at any
	 * depth, so a crafting page with its own grid, or an item box page, works as the items page does. Without Pages, or for -1, true.
	 * Override to decide otherwise, such as by the page's tab.
	 */
	virtual bool DoesPageShowItems(int32 PageIndex) const;

	/** Before On Item Menu Requested, for C++ subclasses. */
	virtual void NativeOnItemMenuRequested(FInventoryItemHandle Item) {}

	/** Before On Sorted, for C++ subclasses. */
	virtual void NativeOnSorted(bool bSorted) {}

	/**
	 * An item asked for its menu: pressed as the style's Left Click, Right Click or Accept says, with the Item Menu action, or with Request
	 * Item Menu. After Item Menu Class opens. Without one, open a menu of your own here, then call its Set Screen and Set Item.
	 */
	UFUNCTION(BlueprintImplementableEvent, Category = "Inventory|Screen")
	void OnItemMenuRequested(FInventoryItemHandle Item);

	/** Sort Items ran: whether everything was sorted, or nothing moved because it couldn't all fit again, such as to tell the player. */
	UFUNCTION(BlueprintImplementableEvent, Category = "Inventory|Screen")
	void OnSorted(bool bSorted);

	UInventoryUISubsystem* GetInteraction() const;

	// Item Menus
	/** The menu an item opens when it asks for one, such as with a right-click. None leaves item menus to On Item Menu Requested. */
	UPROPERTY(EditDefaultsOnly, Category = "Inventory Screen|Item Menus")
	TSubclassOf<UInventoryItemMenuWidget> ItemMenuClass;

	/**
	 * The Modular UI layer item menus open on, such as UI.Layer.Modal, above the screen's own layer, so they never put the screen aside.
	 * None opens them in Item Menu Stack instead.
	 */
	UPROPERTY(EditDefaultsOnly, Category = "Inventory Screen|Item Menus", meta = (Categories = "UI.Layer"))
	FGameplayTag ItemMenuLayer;

	/** Where item menus open without an Item Menu Layer: a Common Activatable Widget Stack drawn over the rest of the screen and filling it. */
	UPROPERTY(BlueprintReadOnly, Category = "Inventory Screen|Item Menus", meta = (BindWidgetOptional))
	TObjectPtr<UCommonActivatableWidgetStack> ItemMenuStack;

	// Interaction
	/** How items are handled while this screen is active. The style from before comes back when it closes. */
	UPROPERTY(EditDefaultsOnly, Category = "Inventory Screen|Interaction")
	FInventoryInteractionStyle InteractionStyle;

	/**
	 * With a Tab List, while an item is held, the tab list's Next Tab and Previous Tab keys turn it instead of changing pages, whichever item it
	 * is, so they never change pages mid-move: an item that can't turn answers with Can't Place. Action bars show Next Tab's key named Rotate
	 * while the held item can turn and Rotate Input Action's own prompt doesn't show. The other ways to turn it, which work alongside, are
	 * Interaction Style's Held Right Click and Wheel Rotates Held, and Rotate Input Action.
	 */
	UPROPERTY(EditDefaultsOnly, Category = "Inventory Screen|Interaction")
	bool bTabKeysRotateHeldItem = false;

	/**
	 * What a press set to Default Action runs, such as a double-click: the first of these that can run for the item, such as Use, then
	 * Equip. It doesn't prompt; a count is the one a prompt would start at.
	 */
	UPROPERTY(EditDefaultsOnly, Category = "Inventory Screen|Interaction")
	TObjectPtr<UInventoryItemActionSet> DefaultActions;

	// Navigation
	/**
	 * Where the highlight starts with nothing to come back to: its first cell, while it's on the page shown, unless Get Desired Focus Target is
	 * implemented. Sort Items sorts its container.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Inventory Screen|Navigation", meta = (BindWidgetOptional))
	TObjectPtr<UInventoryGridWidget> MainGrid;

	/**
	 * Where the highlight starts as the screen opens, for every input: on the spot highlighted when the screen last closed, the item wherever it
	 * is now, or the empty spot, while it's still there on the page that opens, so the player picks up where they left off. Closed on a page
	 * without items, the spot highlighted as the items were left counts. An item that went, such as one used up, starts on Main Grid's first
	 * cell, as the screen does with this off. The highlight shows there at once while the player steps with the keys or a gamepad, and with
	 * Always Show Highlight on (Project Settings > Plugins > Modular UI > Highlight) for the mouse too.
	 */
	UPROPERTY(EditDefaultsOnly, Category = "Inventory Screen|Navigation")
	bool bStartOnLastHighlight = false;

	// Pages
	/** A tab for each page of Pages, in the same order. The screen links them as it's constructed. */
	UPROPERTY(BlueprintReadOnly, Category = "Inventory Screen|Pages", meta = (BindWidgetOptional))
	TObjectPtr<UModularTabListWidget> TabList;

	/**
	 * The screen's pages, such as a map, the items, and files. The items work on the pages that show them, those holding a grid, list or slot
	 * widget; on the others, whatever was held is put back.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Inventory Screen|Pages", meta = (BindWidgetOptional))
	TObjectPtr<UCommonAnimatedSwitcher> Pages;

	/** The index of the page in Pages the screen opens on, usually the one with the items, unless Set Start Page names another. */
	UPROPERTY(EditDefaultsOnly, Category = "Inventory Screen|Pages", meta = (ClampMin = "0"))
	int32 OpeningPage = 0;

	// Hints: what Description Text says to do now, ahead of what's highlighted. What the highlighted option of an item menu open over the
	// screen does comes first. Browsing the items, it says nothing.
	/** What to do while an item is held, such as "Select an area to place this item." */
	UPROPERTY(EditDefaultsOnly, Category = "Inventory Screen|Hints")
	FText MoveHint;

	/** Why the held item can't go where it's aimed, by the reason. Reasons not listed say Invalid Hint. */
	UPROPERTY(EditDefaultsOnly, Category = "Inventory Screen|Hints")
	TMap<EInventoryError, FText> InvalidHints;

	/** Why the held item can't go where it's aimed, for reasons not in Invalid Hints. Empty keeps Move Hint. */
	UPROPERTY(EditDefaultsOnly, Category = "Inventory Screen|Hints")
	FText InvalidHint;

	/** What to do while an item is being chosen for another, such as "Select an item to combine with." */
	UPROPERTY(EditDefaultsOnly, Category = "Inventory Screen|Hints")
	FText ChooseHint;

	// Sorting
	/** How Sort Items orders the items, such as biggest first and then by name, or by category. */
	UPROPERTY(EditDefaultsOnly, Category = "Inventory Screen|Sorting")
	FInventorySortSettings SortSettings;

	// Sound
	/**
	 * Played while this screen is active: as the player moves the highlight onto an item or an empty spot, and for what happens to the held
	 * item. Each is optional, and Move Held Interval paces Move Held with the mouse and a gamepad. Open Sound and Close Sound, under Modular UI,
	 * play as the screen opens and closes.
	 */
	UPROPERTY(EditDefaultsOnly, Category = "Inventory Screen|Sound")
	FInventoryUISounds Sounds;

	/**
	 * Which actions are bound, and so shown in action bars, at a time. By Item, the default: each item action only for an item it works on, such
	 * as Split only over a stack that can split, so action bars change as the highlight moves from one kind of item to another. By Mode: the
	 * actions for what the player is doing, browsing, holding an item or choosing one, so action bars stay still as the highlight moves; an
	 * action pressed where it doesn't apply answers with Can't Place.
	 */
	UPROPERTY(EditDefaultsOnly, Category = "Inventory Screen|Actions")
	EInventoryActionAvailability ActionAvailability = EInventoryActionAvailability::ByItem;

	// Each action is an input action players can rebind, shown in action bars by its Description beside its key. Each is optional. A Hold
	// trigger on one makes it a hold, such as to sort only once the key has been held for a moment. Confirm Display Name, with the screen's
	// other input settings, is under Input: Accept's label in action bars, which only names it. Accept goes to the highlighted cell, the one with
	// focus, with every input; with a gamepad Confirm is only shown, and with the mouse and keyboard, Confirm also does what Accept on the hovered
	// item does, should Accept reach the screen rather than a cell, with or without a label. Neither shows on a page without items.
	/**
	 * Picks up the hovered item, the one the highlight is on, or puts the held item down where it's aimed. How keys pick items up when Accept
	 * opens item menus. While an item is held, it's still bound, but action bars show it only while Confirm doesn't show, as both put it down.
	 */
	UPROPERTY(EditDefaultsOnly, Category = "Inventory Screen|Actions")
	TObjectPtr<const UInputAction> MoveInputAction;

	/**
	 * Opens the menu of the hovered item, the one the highlight is on, while nothing is held, such as a gamepad face button or the keyboard's
	 * Menu key. How gamepads and keys reach item menus when Accept picks items up.
	 */
	UPROPERTY(EditDefaultsOnly, Category = "Inventory Screen|Actions")
	TObjectPtr<const UInputAction> ItemMenuInputAction;

	/**
	 * Turns the held item, while it can turn and still fit. By Item, action bars show it while the held item is one that turns; By Mode, for
	 * every held item.
	 */
	UPROPERTY(EditDefaultsOnly, Category = "Inventory Screen|Actions")
	TObjectPtr<const UInputAction> RotateInputAction;

	/**
	 * Halves the held stack, while it's a stack of more than one that can split, or back to the whole stack from one. While nothing is held,
	 * picks up half of a stack, as Split While Browsing says. By Item, action bars show it while it can do one of those; By Mode, for every
	 * item.
	 */
	UPROPERTY(EditDefaultsOnly, Category = "Inventory Screen|Actions")
	TObjectPtr<const UInputAction> SplitInputAction;

	/**
	 * What Split does while nothing is held: Off, nothing; Focused Stack, picks up half the highlighted stack while the player steps with the
	 * keys or a gamepad; Focused Or Hovered Stack, while they point with the mouse too, for a Split key the mouse doesn't use as a modifier, such
	 * as Left Ctrl. A drag that starts on a stack partly picked up this way carries the part picked up. Shown while Split Input Action is set.
	 */
	UPROPERTY(EditDefaultsOnly, Category = "Inventory Screen|Actions", meta = (EditCondition = "SplitInputAction != nullptr", EditConditionHides))
	EInventorySplitWhileBrowsing SplitWhileBrowsing = EInventorySplitWhileBrowsing::FocusedStack;

	/**
	 * Moves the hovered item, the one the highlight is on, to the other side, while there's a transfer container and it fits. By Item, action
	 * bars show it over an item that can go across; By Mode, while there's a transfer container.
	 */
	UPROPERTY(EditDefaultsOnly, Category = "Inventory Screen|Actions")
	TObjectPtr<const UInputAction> TransferInputAction;

	/** Takes everything that fits from the transfer container into the player's storage, while it holds anything and nothing is held or chosen. */
	UPROPERTY(EditDefaultsOnly, Category = "Inventory Screen|Actions")
	TObjectPtr<const UInputAction> TakeAllInputAction;

	/** Sorts the items with Sort Items, while they show and nothing is held or chosen. */
	UPROPERTY(EditDefaultsOnly, Category = "Inventory Screen|Actions")
	TObjectPtr<const UInputAction> SortInputAction;

	/**
	 * While an item is held, Back puts it back where it was, and action bars show Back's key with this name, such as Cancel, whether or not
	 * Back shows while nothing is held (Is Back Action Displayed In Action Bar). Empty leaves Back as it is while holding too. Shown while Is
	 * Back Handler, under Back, is on, as the screen has no Back of its own to name otherwise.
	 */
	UPROPERTY(EditDefaultsOnly, Category = "Inventory Screen|Actions", meta = (EditCondition = "bIsBackHandler", EditConditionHides))
	FText PutBackDisplayName = NSLOCTEXT("InventoryScreenWidget", "PutBackDisplayName", "Cancel");

private:
	UFUNCTION()
	void HandleItemMenuRequested(FInventoryItemHandle Item);

	UFUNCTION()
	void HandleInteractionChanged();

	UFUNCTION()
	void HandleHoveredItemChanged(FInventoryItemHandle Item);

	UFUNCTION()
	void HandleHoldEvent(EInventoryHoldEvent Event);

	UFUNCTION()
	void HandleSelectedItemChanged(FInventoryItemHandle Item);

	UFUNCTION()
	void HandleDefaultActionRequested(FInventoryItemHandle Item);

	UFUNCTION()
	void HandleTabSelected(FName TabId);

	FInventoryItemActionContext MakeActionContext(FInventoryItemHandle Item) const;

	/**
	 * Gives focus back to where the highlight comes back to, Get Focus Return Target, once it's drawn, such as when the items' page shows
	 * again: the game puts it there, so it plays no sound, and it shows there while the player steps, or with Always Show Highlight.
	 */
	void ReturnToItems();

	/** Whether the page open shows items, or there are no pages. */
	bool IsItemsPageOpen() const;

	/**
	 * Shows the items while the page at Page Index shows them, and leaves them otherwise. Going from one page that shows items to another, the
	 * items are left and shown again, so each page keeps its own highlight.
	 */
	void ShowItemsOfPage(int32 PageIndex);

	/** Whether Widget is on the page Pages shows, or not inside Pages at all. Always without Pages. */
	bool IsOnOpenPage(const UWidget& Widget) const;

	/** The grid cell, list entry or slot for a spot, on the page shown, while it's shown and enabled. Null otherwise. */
	UInventoryCellWidget* FindShownCell(FInventoryContainerHandle Container, const FInventoryPlacement& Placement) const;

	/** Where the highlight starts with nothing else to go to: Main Grid's first cell while it's on the page shown, else the first cell there. */
	UInventoryCellWidget* FindFirstCell() const;

	/** Whether a cell takes the highlight from the pointer: it's shown and not locked, and has an item, or empty spots do, or an item is held. */
	bool TakesHighlightFromPointer(const UInventoryCellWidget* Cell) const;

	/** Keeps where the highlight is on the items page shown, for when it shows again, and for Start On Last Highlight. */
	void KeepPageHighlight();

	/** Gives the items page at Page Index back where its highlight was, for focus to come back to. */
	void LoadPageHighlight(int32 PageIndex);

	/** Puts the highlight's start where Start On Last Highlight says, on the items page shown, for focus to go to as the screen opens. */
	void ApplyHighlightStart();

	/** The highlight moved, for Hover Item and Hover Empty Spot. */
	void HandleHighlightMoved(FInventoryContainerHandle Container, const FInventoryPlacement& Placement, bool bByPlayer);

	/**
	 * The spot with focus started or stopped showing the highlight, as the Inventory UI Subsystem's Is Hovered Item Highlighted says: once it's
	 * out, the next spot the player moves it to sounds, the same one included.
	 */
	void HandleHighlightShownChanged();

	void PlayInventorySound(USoundBase* Sound) const;

	/**
	 * Puts back or turns the held item for a right-click, as Held Right Click says, with or without a mouse drag. False when it's for nothing
	 * here.
	 */
	bool HandleHeldRightClick(const FPointerEvent& InMouseEvent);

	/**
	 * For a right-click during a mouse drag, which Slate passes to no widget: the quick slot or item under the pointer does what a right-click
	 * on it does, the innermost first, as Slate would pass the press on without the drag. False when none of them uses it.
	 */
	bool RightClickUnderPointer(const FPointerEvent& Press);

	void HandleInputMethodChanged(ECommonInputType InputType);

	/**
	 * Ends the close of the item menu opened last, should it still show, so what the menu kept for once it had closed runs now, such as an
	 * action that picks its item up.
	 */
	void FinishItemMenu();

	/**
	 * An item menu the screen opened closed: focus comes back to its item's cell, or to the cell aimed at last if the item went, for every
	 * input, once the screen takes input again (Get Focus Return Target). Its item stays selected until the highlight shows again, with Always
	 * Show Highlight on, while the player steps, or while the pointer rests on the item, and is otherwise let go at once. Not for one another
	 * replaced.
	 */
	void HandleItemMenuDeactivated(TWeakObjectPtr<UInventoryItemMenuWidget> Menu);

	/**
	 * Whether Item, whose item menu closed, stays selected until the highlight shows on a spot again, for the settings, the navigation input
	 * and the pointer as they are now: Always Show Highlight is on, the player steps, or the player points and the item widget under the
	 * pointer shows Item. bFocusReturnsToItem is whether focus comes back to the item at all. Never once a spot shows the highlight.
	 */
	bool ShouldKeepSelectionOf(FInventoryItemHandle Item, bool bFocusReturnsToItem) const;

	/**
	 * Asks Should Keep Selection Of again each frame while Selection To Clear is kept, and lets it go once nothing keeps it, such as as the
	 * pointer leaves the item before focus is back, so the item never stays lit with nothing about to highlight it.
	 */
	void WatchKeptSelection();
	void StopWatchingKeptSelection();

	/** Lets Selection To Clear go: its item is deselected, unless the player has chosen it for something since. */
	void LetKeptSelectionGo();

	/** Whether Split picks up half a stack while nothing is held, as Split While Browsing says while the player steps or points. */
	bool CanSplitWhileBrowsing() const;

	/** Binds Confirm only to show it, without taking Accept from the focused cell, while bShown. Only with a Confirm Display Name to show. */
	void SetConfirmShown(bool bShown);

	/**
	 * Binds Confirm to act on the hovered item, for the mouse and keyboard, while bBound, whether or not Confirm Display Name names it: the
	 * name only says whether action bars show it. Confirm is Accept, which Common UI binds once per widget: the hidden Accept Modular UI binds
	 * for Is Taking Input is let go of while Confirm is bound, and Set Confirm Shown's Confirm has to be unbound before Confirm is bound.
	 */
	void SetConfirmBound(bool bBound);

	/**
	 * Names Back Put Back Display Name in action bars while bHolding, and otherwise shows and names it as Common UI does, as Is Back Action
	 * Displayed In Action Bar and Override Back Action Display Name say. Common UI binds an action once per widget, so the first time Back is
	 * named, the screen unbinds the binding Common UI made for it as a back handler, found by its Enhanced Input action or its data table row,
	 * and binds its own, which it keeps until it's destructed, bound again for each change of name.
	 */
	void RefreshBackBinding(bool bHolding);

	/** Back, from the screen's own Back binding: as Common UI's own binding runs it. */
	void HandleBackBinding();

	/**
	 * Answers an action pressed where it doesn't apply, such as Split over an item that doesn't stack, with Can't Place. By Mode binds the
	 * actions whatever is highlighted, so every press gets an answer.
	 */
	void RefuseAction() const;

	void HandleConfirmAction();
	void HandleMoveAction();
	void HandleItemMenuAction();
	void HandleRotateAction();
	void HandleSplitAction();
	void HandleTransferAction();
	void HandleTakeAllAction();
	void HandleSortAction();

	/** A spot the highlight was on: its item, if it had one, and its container and placement, such as the cell aimed at. */
	struct FHighlightSpot
	{
		FInventoryItemHandle Item;
		FInventoryContainerHandle Container;
		FInventoryPlacement Placement;
	};

	FInventoryInteractionStyle PreviousStyle;
	FInventoryContainerHandle TransferContainer;
	bool bInventoryShown = true;

	/** The spot last aimed at while the screen is open, which focus goes back to. */
	FInventoryContainerHandle LastAimedContainer;
	FInventoryPlacement LastAimedPlacement;

	/**
	 * The item focus comes back to ahead of the hovered item: the one whose item menu closed, the one highlighted as a page was left, or the one
	 * Start On Last Highlight starts on. Done with as the highlight lands anywhere.
	 */
	FInventoryItemHandle ReturnItem;

	/**
	 * The item whose item menu closed, kept selected until the highlight shows on a spot again as focus comes back, then let go. Unset while
	 * there's none to let go.
	 */
	FInventoryItemHandle SelectionToClear;

	/** Asks each frame whether Selection To Clear is still kept, while there's one. See Watch Kept Selection. */
	FTSTicker::FDelegateHandle KeptSelectionHandle;

	/** The page the items are shown on now, or none while they aren't. -1 without Pages. */
	TOptional<int32> ShownItemsPage;

	/**
	 * Where the highlight was on each page that shows items, by page index, as the items were last left: for the page to come back to as it
	 * shows again, and, with Start On Last Highlight, as the screen opens again.
	 */
	TMap<int32, FHighlightSpot> PageHighlights;

	/**
	 * The spot the highlight was last on, as it moved, so an item sounds once whichever of its cells the highlight crosses, until the highlight
	 * goes out.
	 */
	FHighlightSpot HighlightSpot;

	/**
	 * Whether the highlight still shows on Highlight Spot. False once no spot shows it, such as while the pointer is over nothing with Always
	 * Show Highlight off, while an item is held, or while a menu or another button has the highlight, so the next spot the player moves it to
	 * sounds, the same one included.
	 */
	bool bHighlightSpotShown = false;

	/** The held item and where it would land, as the screen last saw them, so Move Held plays at most once for each step. */
	InventoryWidgets::FInventoryHeldStep LastHeldStep;

	/**
	 * When Move Held last played, in FPlatformTime::Seconds, for Move Held Interval: unset until it plays for the item held now, so the first
	 * step of each item held plays it at once.
	 */
	TOptional<double> LastMoveHeldTime;

	/** The frame Move Held last played in, by GFrameCounter, so it plays once a frame at most, whatever item is held. Unset until it first plays. */
	TOptional<uint64> LastMoveHeldFrame;

	/** Where the mouse wheel last tried to turn the held item and couldn't, with that item, so the refusal answers once for each spot. */
	TOptional<FHighlightSpot> WheelRefusal;

	/** The page the screen opens on next, from Set Start Page, or -1 for Opening Page. */
	int32 StartPage = INDEX_NONE;

	/** The menu Open Item Menu opened last, wherever Push Item Menu put it. See Finish Item Menu. */
	TWeakObjectPtr<UInventoryItemMenuWidget> OpenedMenu;

	FUIActionBindingHandle ConfirmHandle;
	FUIActionBindingHandle ConfirmShownHandle;
	FUIActionBindingHandle MoveHandle;
	FUIActionBindingHandle ItemMenuHandle;
	FUIActionBindingHandle RotateHandle;
	FUIActionBindingHandle SplitHandle;
	FUIActionBindingHandle TransferHandle;
	FUIActionBindingHandle TakeAllHandle;
	FUIActionBindingHandle SortHandle;
	FUIActionBindingHandle PreviousTabRotateHandle;
	FUIActionBindingHandle NextTabRotateHandle;

	/** The screen's own Back binding, once it has taken Back over from Common UI's to name it while an item is held. */
	FUIActionBindingHandle BackHandle;

	/** The screen's own Back binding is named Put Back Display Name now. */
	bool bBackNamedPutBack = false;

	/**
	 * Common UI refused the screen's own Back binding, as it can't bind Back for the screen at all, such as without a Back in the project's
	 * Common UI Input Data, so the screen leaves Back as it is until it's constructed again.
	 */
	bool bBackBindingRefused = false;

#if WITH_EDITORONLY_DATA
	// Replaced by the base's Input Config. Loaded only so PostLoad can carry a screen's setting over.
	UPROPERTY()
	bool bGameKeepsInput_DEPRECATED = false;

	// Replaced by the base's Default Description. Loaded only so PostLoad can carry a screen's text over.
	UPROPERTY()
	FText IdleHint_DEPRECATED;
#endif
};
