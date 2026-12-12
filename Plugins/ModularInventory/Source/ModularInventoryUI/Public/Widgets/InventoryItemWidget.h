#pragma once

#include "CoreMinimal.h"

#include "Blueprint/UserWidget.h"
#include "Containers/Ticker.h"
#include "Engine/StreamableManager.h"

#include "InventoryTypes.h"
#include "InventoryUITypes.h"

#include "InventoryItemWidget.generated.h"

class UImage;
class UInventoryCellWidget;
class UInventoryDragDropOperation;
class UInventoryItemDefinition;
class UInventoryItemDetailsWidget;
class UInventoryUISubsystem;
class UProgressBar;
class UTextBlock;
class UTexture2D;


/**
 * Shows one item and lets the mouse drag it. Grids position and size it over its cells; elsewhere it takes its icon's size,
 * so put it in a Scale Box to fit a slot.
 * A left click and a right-click on it do what the Inventory UI Subsystem's style says, such as pick it up or open its item menu, or put the
 * held item down on it. A click is a press and a release on the item, so the release that ends a drag never counts as one. A press gives
 * focus to the cell under it, so the arrow keys go on from there. With a gamepad, Common UI turns Accept into a left press at the focused
 * cell, which reaches the item drawn over it: that press does what the style's Accept says, not Left Click.
 * In a grid, an item picked up with the mouse is held by the cell under the cursor, which then follows the cursor from cell to cell. A drag
 * that starts on it while another item is held carries that item instead: one item is in hand at a time.
 * While part of its stack is held, such as after a split, its own spot shows what's left, with its count; Left Behind Opacity only fades it
 * while the whole stack is held.
 * With the inventory screen's Make Room, a grid draws it where making room for the held item would move it, while the held item is aimed there,
 * gliding at the grid's Glide Speed: Is Moved Aside says so, and On Moved Aside fires as it changes.
 * While the highlight is on it, as Is Item Hovered says, or it's the selected item, the one acted on, it's highlighted, as Highlight When Hovered
 * and Highlight When Selected say: Highlight shows and On Highlight Changed fires. Only the item's own spot, in a grid, slot or list entry, is
 * hovered, besides a preview drawn lit: a widget that only shows the item elsewhere, such as a shortcut slot or an equipped item's display, never
 * is, so the hover lights the item in one place. In a grid, its Highlight is how the highlight shows on its cells; in a slot or list entry with a
 * Highlight Style of its own, the slot shows it instead. Selected Marker, if it has one, shows the item acted on in a look of its own, such as
 * while another item is chosen for it.
 */
UCLASS(Abstract)
class MODULARINVENTORYUI_API UInventoryItemWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	/** Call again when the item changes; grids and slots do this for you. */
	UFUNCTION(BlueprintCallable, Category = "Inventory|Item")
	void SetItem(FInventoryItemHandle InItem);

	/**
	 * Sizes the icon to the item's cells and turns it with the item. The widget itself also covers the gaps between its cells, and the
	 * icon is centered on it, so the icon keeps its shape. Max Cells caps the cells the widget covers each way, 0 for no limit that way, such
	 * as 2 x 1 on a slot that shows any item in at most two cells side by side: an icon bigger than them is scaled down to fit, keeping its
	 * shape. While it shows no item, the widget covers one cell.
	 */
	void SetCellLayout(float InCellSize, float InCellGap, bool bInRotated, FIntPoint InMaxCells = FIntPoint::ZeroValue);

	/**
	 * Makes this widget stand in for the held item: it shows the held item, count and turn, and is never held or hovered itself. Each
	 * time it starts showing an item, it gets On Held Item Shown.
	 */
	void ShowHeldItem(float InCellSize, float InCellGap);

	/** Hides a widget standing in for the held item, such as once the held item is aimed elsewhere, until Show Held Item. */
	void HideHeldItem();

	/**
	 * Shows a definition rather than an item, with no inventory needed, such as on a grid's designer preview or in a shop: its icon, the
	 * preview's count, turn and tag values, and drawn hovered if it's lit. Set Item shows a real item again. Cell Size 0 isn't laid out on cells.
	 */
	UFUNCTION(BlueprintCallable, Category = "Inventory|Item")
	void ShowPreview(const FInventoryItemPreview& InPreview, float InCellSize = 0.0f, float InCellGap = 0.0f);

	/** The preview shown, or null while it shows an item. For marks a subclass draws, such as from the preview's tag values. */
	const FInventoryItemPreview* GetPreview() const { return bPreview ? &Preview : nullptr; }

	/**
	 * Picks the item up and returns the drag that carries it, for a drag that starts on something over the item, such as its menu.
	 * Count 0 is the whole stack. In a grid, it's held by the cell under the cursor. While an item is held, the drag carries that one instead,
	 * and nothing is picked up.
	 */
	UFUNCTION(BlueprintCallable, Category = "Inventory|Item")
	UInventoryDragDropOperation* BeginDrag(int32 Count = 0);

	// What the mouse does to the item, for a press that something over the item took, such as an item menu: it then acts for the item.
	/** Does what a left click on the item does: with Shift, moves it to the other side where the style allows; otherwise the style's Left Click, on its cell under the cursor. */
	void Click(const FPointerEvent& MouseEvent);

	/**
	 * Does what a right-click on the item does, as the style's Right Click says. False when that's nothing, such as while the style's
	 * Held Right Click leaves right-clicks to the screen.
	 */
	bool RightClick(const FPointerEvent& MouseEvent);

	/** Does what a double-click on the item does, as the style's Double Click says. False when that's None, so the click counts as a click. */
	bool DoubleClick(const FPointerEvent& MouseEvent);

	/**
	 * Picks the item up as a left-button drag on it does: the whole stack, or half of it with Shift. While an item is held, such as part of this
	 * stack after a split, the drag carries the held item instead.
	 */
	UInventoryDragDropOperation* BeginMouseDrag(const FPointerEvent& MouseEvent);

	/**
	 * In a grid, the cell at that point on the screen, each cell taking half the gap around it: one of the item's own cells, or while an item is
	 * held, the grid's cell there, which the pointer aims the held item at, wherever this item is drawn, such as moved aside to make room for the
	 * held item or gliding to new cells. Elsewhere, the item's own placement.
	 */
	FInventoryPlacement GetPlacementAt(const FVector2D& ScreenPosition) const;

	UFUNCTION(BlueprintPure, Category = "Inventory|Item")
	FInventoryItemHandle GetItem() const { return Item; }

	UFUNCTION(BlueprintPure, Category = "Inventory|Item")
	const UInventoryItemDefinition* GetDefinition() const;

	/**
	 * How many it shows: in its own spot, the stack less any part of it held, such as 6 of 12 after a split, and the whole stack while all of
	 * it, or none of it, is held; on a drag visual, how many are held.
	 */
	UFUNCTION(BlueprintPure, Category = "Inventory|Item")
	int32 GetCount() const;

	/** The whole stack is held. Only then does Left Behind Opacity fade the item in its own spot, and On Held Changed fire. */
	UFUNCTION(BlueprintPure, Category = "Inventory|Item")
	bool IsHeld() const { return bHeld; }

	/** Part of the stack is held, such as after a split: its own spot shows what's left, with its count, as it is. */
	UFUNCTION(BlueprintPure, Category = "Inventory|Item")
	bool IsPartlyHeld() const { return bPartlyHeld; }

	/** How many of the item are held, the whole stack or part of it. 0 while none are. On a drag visual, how many it carries. */
	UFUNCTION(BlueprintPure, Category = "Inventory|Item")
	int32 GetHeldCount() const;

	/**
	 * The highlight is on it: it's the hovered item, and the highlight is on one of its cells, or its slot, rather than somewhere else, such as on
	 * its menu. Only in the item's own spot, in a grid, slot or list entry, never where it only shows the item, such as in a shortcut slot or an
	 * equipped item's display. Never while something is held. A preview, from Show Preview, is the exception: it's hovered while it's drawn lit,
	 * wherever it's shown.
	 */
	UFUNCTION(BlueprintPure, Category = "Inventory|Item")
	bool IsItemHovered() const { return bHovered; }

	/**
	 * For a slot or list entry that shows the highlight itself, in its own Highlight Style: while bOwnerShows, being the hovered item doesn't
	 * show Highlight, as if Highlight When Hovered were off, so the hover doesn't light both the slot and its item. Being selected, and On
	 * Hovered Changed, work as before.
	 */
	void SetHoverShownByOwner(bool bOwnerShows);

	/**
	 * It's the Inventory UI Subsystem's selected item, the one acted on: its item menu is open, or another item is being chosen for it, such as
	 * to combine with it.
	 */
	UFUNCTION(BlueprintPure, Category = "Inventory|Item")
	bool IsSelected() const { return bSelected; }

	/**
	 * Hovered, as Is Item Hovered says, while Highlight When Hovered is on and no slot or list entry around it shows the highlight in its own
	 * Highlight Style, or selected, while Highlight When Selected is on. A preview drawn lit is highlighted whatever Highlight When Hovered says.
	 * Never on the stand-in for a held item.
	 */
	UFUNCTION(BlueprintPure, Category = "Inventory|Item")
	bool IsHighlighted() const { return bHighlighted; }

	UFUNCTION(BlueprintPure, Category = "Inventory|Item")
	bool IsDragVisual() const { return bDragVisual; }

	/**
	 * Drawn away from its own cells, at the spot making room for the held item would move it to, with the inventory screen's Make Room, while
	 * the held item is aimed there. Grid items only. On Moved Aside fires as it changes.
	 */
	UFUNCTION(BlueprintPure, Category = "Inventory|Item")
	bool IsMovedAside() const { return bMovedAside; }

	/**
	 * Grids call it each time where the item is drawn for the held item changes: moved aside, moved on to another such spot, or no longer drawn
	 * aside. Fires On Moved Aside.
	 */
	void SetMovedAside(bool bInMovedAside);

	//~ Begin UObject Interface
	virtual void PostLoad() override;
	//~ End UObject Interface

#if WITH_EDITOR
	virtual void ValidateCompiledWidgetTree(const UWidgetTree& BlueprintWidgetTree, class IWidgetCompilerLog& CompileLog) const override;
#endif

protected:
	//~ Begin UUserWidget Interface
	virtual void NativeOnInitialized() override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;
	virtual FReply NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;
	virtual FReply NativeOnMouseButtonUp(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;
	virtual FReply NativeOnMouseButtonDoubleClick(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;
	virtual void NativeOnMouseEnter(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;
	virtual void NativeOnMouseLeave(const FPointerEvent& InMouseEvent) override;
	virtual void NativeOnDragDetected(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent, UDragDropOperation*& OutOperation) override;
	//~ End UUserWidget Interface

	/** Before On Item Changed, for C++ subclasses. */
	virtual void NativeOnItemChanged() {}

	/** After On Held Changed, On Hovered Changed, On Selected Changed, On Highlight Changed or On Moved Aside, for C++ subclasses. */
	virtual void NativeOnInteractionChanged() {}

	/** Before On Value Display Changed, for C++ subclasses. */
	virtual void NativeOnValueDisplayChanged(int32 Index, const FInventoryValueDisplay& Display, bool bShown, float Value, float Max, float Fraction) {}

	/**
	 * Works out a Value Display whose Source is Custom: its number, and what's full, Max 0 for none. Return false to hide it. Display's Tag
	 * says which number, so one function serves several, such as spare ammo for a weapon from the rest of the inventory, or a value from a
	 * fragment. The item is Get Item, or only Get Definition on a designer preview. False by default.
	 */
	UFUNCTION(BlueprintNativeEvent, Category = "Inventory|Item")
	bool ResolveCustomValue(const FInventoryValueDisplay& Display, float& OutValue, float& OutMax) const;

	/**
	 * A Value Display started or stopped showing, or its number or what's full changed, including as the widget first shows an item. For
	 * what its named widgets can't do, such as a radial meter's material, or a pulse when ammo runs low. Index is its place in Value
	 * Displays, and Fraction how full it is, from 0 to 1, or 0 without a maximum.
	 */
	UFUNCTION(BlueprintImplementableEvent, Category = "Inventory|Item")
	void OnValueDisplayChanged(int32 Index, const FInventoryValueDisplay& Display, bool bShown, float Value, float Max, float Fraction);

	/** The item or its state changed. Update what the base doesn't, like a mark for an item that's in hand. */
	UFUNCTION(BlueprintImplementableEvent, Category = "Inventory|Item")
	void OnItemChanged();

	/**
	 * The whole stack was picked up or put down, by mouse or gamepad. This is the item in its own spot, which Left Behind Opacity fades; the
	 * tile that moves with the held item is another widget, which gets On Held Item Shown. Splitting the held stack, which leaves part of it
	 * here, fires it with false, as the spot shows what's left; Is Partly Held says so. Picking up only part of the stack never fires it.
	 */
	UFUNCTION(BlueprintImplementableEvent, Category = "Inventory|Item")
	void OnHeldChanged(bool bIsHeld);

	/**
	 * On a widget standing in for the held item, such as the tile a grid draws on the cells it would land on, or a drag visual: it
	 * started showing an item. That's one just picked up, the other item of a swap, or the held item reaching this grid. Play a pick-up
	 * effect here, such as scaling the icon.
	 */
	UFUNCTION(BlueprintImplementableEvent, Category = "Inventory|Item")
	void OnHeldItemShown();

	/**
	 * The held item just went down here: How is Placed on a free spot, Merged onto this stack, Swapped where other items were, which moved, or
	 * Put Back where it came from. The widget already shows it where it is. Play a put-down effect here.
	 */
	UFUNCTION(BlueprintImplementableEvent, Category = "Inventory|Item")
	void OnPutDown(EInventoryHoldEvent How);

	/**
	 * Where a grid draws it changed to make room for the held item, with the inventory screen's Make Room: moved aside (true), moved on to another
	 * such spot (true again), or no longer drawn aside (false), back on its own cells as the held item is aimed elsewhere, put back or put down
	 * elsewhere, or staying where it is as the held item is put down, that spot becoming its own. It glides there at the grid's Glide Speed. Play
	 * a short effect here on true, such as a quick fade while it glides; false needs none, as it may not move at all.
	 */
	UFUNCTION(BlueprintImplementableEvent, Category = "Inventory|Item")
	void OnMovedAside(bool bIsMovedAside);

	/**
	 * It became, or stopped being, hovered, as Is Item Hovered says: the item the highlight is on, with the highlight on one of its cells, or its
	 * slot, in the item's own spot, in a grid, slot or list entry, or a preview drawn lit.
	 */
	UFUNCTION(BlueprintImplementableEvent, Category = "Inventory|Item")
	void OnHoveredChanged(bool bIsHovered);

	/**
	 * It became, or stopped being, the Inventory UI Subsystem's selected item, the one acted on: its item menu is open, or another item is
	 * being chosen for it, such as to combine with it.
	 */
	UFUNCTION(BlueprintImplementableEvent, Category = "Inventory|Item")
	void OnSelectedChanged(bool bIsSelected);

	/**
	 * It became, or stopped being, highlighted, as Is Highlighted says. For whatever Highlight alone can't show, such as an animation.
	 */
	UFUNCTION(BlueprintImplementableEvent, Category = "Inventory|Item")
	void OnHighlightChanged(bool bIsHighlighted);

	/** Put it straight in an Overlay, centered rather than filling it, so it can turn with the item. */
	UPROPERTY(BlueprintReadOnly, Category = "Inventory|Item", meta = (BindWidgetOptional))
	TObjectPtr<UImage> Icon;

	/**
	 * Covers the item's cells, such as a tile, so a big item reads as one. Hidden on a drag visual and on the held item a grid draws, so
	 * what's under them shows through, such as the placement preview.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Inventory|Item", meta = (BindWidgetOptional))
	TObjectPtr<UWidget> Background;

	/**
	 * Shown while the item is highlighted, the item the player points at or acts on, and hidden otherwise. It's only a switch, and how it
	 * looks is up to you: put whatever your game shows for that inside it, such as a lit tile, an outline, a cursor frame, or a glow given a
	 * negative padding so it reaches past the item, and animate it from On Highlight Changed. To show the item acted on in a look of its own,
	 * use Selected Marker and untick Highlight When Selected. Give it a cue beside color, such as an outline or a shape, so players who can't
	 * tell the colors apart see it too.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Inventory|Item", meta = (BindWidgetOptional))
	TObjectPtr<UWidget> Highlight;

	/**
	 * Optional. Shown while the item is acted on, the Inventory UI Subsystem's selected item: its item menu is open, or another item is being
	 * chosen for it, such as to combine with it. Hidden otherwise, and on the widget standing in for the held item. Give it a look of its own,
	 * such as a corner badge or a pulsing outline, and untick Highlight When Selected, so it never looks like Highlight on the item the player
	 * points at or steps to, which can show at the same time. Hidden keeps its space, so nothing moves.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Inventory|Item", meta = (BindWidgetOptional))
	TObjectPtr<UWidget> SelectedMarker;

	/**
	 * Having the highlight on it, as Is Item Hovered says, whether the player points at it or steps to it, highlights the item. In a slot or list
	 * entry with a Highlight Style of its own, the slot shows that instead.
	 */
	UPROPERTY(EditAnywhere, Category = "Inventory|Item|Highlight")
	bool bHighlightWhenHovered = true;

	/**
	 * Being acted on highlights the item: while its item menu is open, or another item is chosen for it, such as to combine with it. While
	 * choosing, the item the player points at or steps to is highlighted too: untick this and show the item acted on with Selected Marker
	 * instead, so the two look different.
	 */
	UPROPERTY(EditAnywhere, Category = "Inventory|Item|Highlight")
	bool bHighlightWhenSelected = true;

	/** The item's name, such as for an item widget laid out as a row of a list: icon, name, then count. */
	UPROPERTY(BlueprintReadOnly, Category = "Inventory|Item", meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> NameText;

	/**
	 * Shows a stack's count, such as 2, for items that stack, a count of one included, and is collapsed for items that don't, with no setup.
	 * Until a Value Display names it: then it shows only what Value Displays show there, so add a Stack Count display in Count Text to change
	 * its format, such as x{Value}, or to hide a count of one.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Inventory|Item", meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> CountText;

	/**
	 * Numbers shown on the item, such as ammo, charges, durability or a stack's count, each in Text Blocks and a Progress Bar you name in
	 * the designer, so any number can be added without code. Each shows only for items it applies to. For one spot that shows whichever
	 * number an item has, give the displays the same Group: the first in the list that applies shows, each in its own widgets if you like,
	 * such as ammo colored by how full the weapon is, else a stack's count. A named widget none shows in is collapsed. Widget names that
	 * don't exist are reported when the widget compiles.
	 */
	UPROPERTY(EditAnywhere, Category = "Inventory|Item|Values", meta = (TitleProperty = "{Group} {Source} {Tag} in {TextWidget}"))
	TArray<FInventoryValueDisplay> ValueDisplays;

	/**
	 * How much of the item still shows where it was, in its grid, slot or list entry, while the whole stack is held, as a fraction of its
	 * opacity: 0, the default, leaves the spot empty, as the held item itself is drawn where it would land, or under the cursor in a drag
	 * visual; 1 leaves it as it is, such as to show where Cancel puts it back. It isn't the held item's own look: that's the widget standing in
	 * for it, which gets On Held Item Shown. While only part of the stack is held, the spot shows what's left, as it is, whatever this says, and
	 * a widget that only shows the item elsewhere, such as a shortcut slot or an equipped item's display, shows it as it is. With the inventory
	 * screen's Make Room, the spot in a grid is empty while the held item is aimed at that grid, whatever this says, as the items in its way may
	 * move into it.
	 */
	UPROPERTY(EditAnywhere, Category = "Inventory|Item|Moving", meta = (ClampMin = "0", ClampMax = "1"))
	float LeftBehindOpacity = 0.0f;

	/** Tinted by the item's tags, such as a rarity border: the first Tag Colors entry whose tag the item has. Without one, it keeps its own color. */
	UPROPERTY(BlueprintReadOnly, Category = "Inventory|Item", meta = (BindWidgetOptional))
	TObjectPtr<UImage> TagTint;

	/**
	 * Colors for Tag Tint by the item's tags, such as a rarity's: the first entry whose tag the item has, a child tag of it counting too, colors
	 * it. Without a Tag Tint in the designer, they color nothing.
	 */
	UPROPERTY(EditAnywhere, Category = "Inventory|Item", meta = (TitleProperty = "Tag"))
	TArray<FInventoryTagColor> TagColors;

	/**
	 * Carries the held item under the cursor during a mouse drag, unless the inventory screen's Interaction Style has Snap Held Item on, when
	 * grids draw it on the cells it would land on instead. From a grid, the cell the item is held by stays under the cursor, after a turn too;
	 * it goes as soon as nothing is held, such as after a right-click puts the item back mid-drag. None uses this widget's own class.
	 */
	UPROPERTY(EditAnywhere, Category = "Inventory|Item|Moving")
	TSubclassOf<UInventoryItemWidget> DragVisualClass;

	/**
	 * The size of the drag visual's cells, in pixels, for a drag that starts where this widget isn't in a grid, such as inside an equipment
	 * slot: a 2 x 1 item's visual is two of these wide. In a grid, the grid's Cell Size is used. Only for a mouse drag without the inventory
	 * screen's Snap Held Item, which a drag visual carries.
	 */
	UPROPERTY(EditAnywhere, Category = "Inventory|Item|Moving", meta = (ClampMin = "1"))
	float DragCellSize = 64.0f;

	/**
	 * A details widget shown beside the cursor while the mouse rests on the item, as Slate tooltips are: the mouse only, never the keys or a
	 * gamepad. For players who step with the keys or a gamepad, give the screen a details widget with Follow Hovered Item instead, or as well.
	 * None shows no tooltip.
	 */
	UPROPERTY(EditAnywhere, Category = "Inventory|Item")
	TSubclassOf<UInventoryItemDetailsWidget> MouseTooltipClass;

private:
	UFUNCTION()
	void HandleHeldItemChanged();

	UFUNCTION()
	void HandleHoveredItemChanged(FInventoryItemHandle HoveredItem);

	UFUNCTION()
	void HandleSelectedItemChanged(FInventoryItemHandle SelectedItem);

	UFUNCTION()
	void HandleItemPutDown(FInventoryItemHandle PutDownItem, EInventoryHoldEvent Event);

	/** For the held item's own spot, which Make Room leaves empty while the held item is aimed at its grid. */
	UFUNCTION()
	void HandleTargetChanged();

	/** The spot with focus started or stopped showing the highlight, as the Inventory UI Subsystem's Is Hovered Item Highlighted says. */
	void HandleHoveredItemHighlightChanged();

	UInventoryUISubsystem* GetInteraction() const;

	void Refresh();
	void FindValueDisplayWidgets();
	void RefreshValueDisplays();

	/** Fires On Value Display Changed for a display, if what it shows changed since it last did for the item shown. */
	void ReportValueDisplay(int32 Index, bool bShown, float Value, float Max);

	/** The display's number and what's full, for the item or the preview shown. False when it doesn't apply to it, or is hidden as it is. */
	bool ResolveValueDisplay(const FInventoryValueDisplay& Display, float& OutValue, float& OutMax) const;

	/** Whether the item or the preview shown matches Filter. A preview has no item, so its definition and its values stand in for one. */
	bool MatchesShownItem(const FInventoryItemQuery& Filter) const;
	void RefreshTagTint();
	void RefreshInteraction();
	void RefreshHighlight();
	void ApplyCellLayout();

	FVector2D GetCursorPosition() const;

	/** The cell a press at that point is on: in a grid, the cell of the item there; elsewhere, such as in a slot, the cell the item is drawn in. */
	UInventoryCellWidget* FindCellAt(const FVector2D& ScreenPosition) const;

	// Long press: a finger held on the item, on a touch screen, does the style's Long Press, timed in real time so it works while paused.
	void StartLongPress(const FPointerEvent& TouchEvent);
	void StopLongPress();
	void HandleLongPress(const FVector2D& ScreenPosition);

	FTSTicker::FDelegateHandle LongPressHandle;

	/** Is Hovered Item Highlighted, watched while the widget is constructed. */
	FDelegateHandle HoveredItemHighlightHandle;

	/** The finger now down did a long press, so neither its lift nor a drag it starts counts. */
	bool bLongPressed = false;

	FInventoryItemHandle Item;
	float CellSize = 0.0f;
	float CellGap = 0.0f;

	/** The most cells it covers each way while laid out on cells, 0 for no limit that way. */
	FIntPoint MaxCells = FIntPoint::ZeroValue;
	bool bRotated = false;
	bool bHeld = false;
	bool bPartlyHeld = false;

	/** How many of the stack were held as its spot last showed what's left. */
	int32 ShownHeldCount = 0;
	bool bHovered = false;
	bool bSelected = false;
	bool bHighlighted = false;

	/** A slot or list entry around it shows the highlight itself. See Set Hover Shown By Owner. */
	bool bHoverShownByOwner = false;

	/** It's drawn in a grid, slot or list entry: its item's own spot, the only place it's hovered, which Left Behind Opacity fades while held. */
	bool bInOwnSpot = false;

	/** It's drawn in a grid, where Make Room leaves its spot empty while it's the held item and aimed at that grid. */
	bool bInGrid = false;

	/** The fraction of its opacity Left Behind Opacity, or Make Room's empty spot, gave it last, 1 while it isn't faded. */
	float ShownSpotOpacity = 1.0f;

	/** Drawn aside to make room for the held item. See Is Moved Aside. */
	bool bMovedAside = false;

	bool bDragVisual = false;
	bool bPressed = false;
	bool bPreview = false;

	/** The item this stand-in last started showing, so On Held Item Shown fires once for it. It waits for the widget to be built. */
	FInventoryItemHandle ShownHeldItem;
	bool bHeldItemShownPending = false;
	FLinearColor DefaultTagTint = FLinearColor::White;
	float DefaultRenderOpacity = 1.0f;

	UPROPERTY(Transient)
	FInventoryItemPreview Preview;

	TWeakObjectPtr<const UInventoryItemDefinition> ShownDefinition;

	/** The preview's own icon while it's the one shown, rather than its definition's. */
	TWeakObjectPtr<UTexture2D> ShownPreviewIcon;
	TSharedPtr<FStreamableHandle> IconHandle;

	/** The widgets each of Value Displays names, found once, with their designer colors to go back to, and what it last reported. */
	struct FValueDisplayWidgets
	{
		TWeakObjectPtr<UTextBlock> Text;
		TWeakObjectPtr<UProgressBar> Meter;
		TWeakObjectPtr<UWidget> Frame;
		FSlateColor DefaultTextColor;
		FLinearColor DefaultMeterColor = FLinearColor::White;

		/** What On Value Display Changed last said for the item shown, so it only fires again once that changes. */
		bool bReported = false;
		bool bReportedShown = false;
		float ReportedValue = 0.0f;
		float ReportedMax = 0.0f;
	};
	TArray<FValueDisplayWidgets> ValueDisplayWidgets;

	/** What the reports were about. Pooled widgets show other items, which report afresh. */
	FInventoryItemHandle ReportedItem;
	TWeakObjectPtr<const UInventoryItemDefinition> ReportedDefinition;

	/** On Value Display Changed is implemented in Blueprint, so it's worth calling. */
	bool bReportsValueDisplays = false;

	/** A Value Display names Count Text, so the displays decide what it shows. */
	bool bValueDisplaysShowCount = false;

	// The single meter that came before Value Displays. Loaded only so PostLoad can turn a widget's setup into a Value Displays entry.
	UPROPERTY()
	FGameplayTag MeterTag_DEPRECATED;

	UPROPERTY()
	FGameplayTag MeterMaxTag_DEPRECATED;

	UPROPERTY()
	FText MeterFormat_DEPRECATED = INVTEXT("{Value}");

	UPROPERTY()
	bool bHideFullMeter_DEPRECATED = false;

	UPROPERTY()
	bool bTintMeter_DEPRECATED = false;

	UPROPERTY()
	FInventoryMeterColors MeterColors_DEPRECATED;

	// The count settings that came before Count Text followed Value Displays. Loaded only so PostLoad can turn a widget's setup into a Stack
	// Count display in Count Text.
	UPROPERTY()
	bool bHideCountOfOne_DEPRECATED = false;

	UPROPERTY()
	FText CountFormat_DEPRECATED = INVTEXT("{Count}");

	UPROPERTY(Transient)
	TObjectPtr<UInventoryItemDetailsWidget> DetailsTooltip;
};
