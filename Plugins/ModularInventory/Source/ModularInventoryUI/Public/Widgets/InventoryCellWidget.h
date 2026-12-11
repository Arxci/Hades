#pragma once

#include "CoreMinimal.h"

#include "CommonButtonBase.h"

#include "InventoryTypes.h"
#include "ModularHighlightHold.h"
#include "ModularUINavigationState.h"

#include "InventoryCellWidget.generated.h"

class UInventoryGridWidget;
class UInventoryUISubsystem;
class UModularUICursorSubsystem;


/**
 * A focusable spot in a container: one grid cell, or one slot or list entry. Common UI handles its focus and Accept, so it behaves like every
 * other menu button, and it follows Modular UI's highlight rule: the highlight is the cell with focus, while the player steps to it with the keys
 * or a gamepad, points at it, or, with Always Show Highlight (Project Settings > Plugins > Modular UI > Highlight), whatever put focus there. The
 * pointer moving onto a cell gives it focus; in a grid, the grid says which cell the pointer is on, each cell taking half the gap around it and
 * the items over it, as items cover their cells.
 * The cell with focus aims the held item at itself, and while it shows the highlight, its item is the hovered item, which details panels and
 * the screen's actions follow. Accept picks up the item here, or puts the held one down, as the style says.
 * It sets its own look: Style while it isn't the highlight, Highlight Style while it is, and Holding Style while an item is held, each falling
 * back to Style while empty. A grid cell under an item never shows Highlight Style: the item's own Highlight shows the highlight in the item's
 * shape. Change those three rather than calling Set Style, which the cell replaces at its next change.
 * In a grid, the arrow keys, a gamepad's D-pad and stick, Tab and Shift+Tab treat an item bigger than one cell as one stop while nothing is
 * held: one press leaves it. While an item is held and aimed at the grid, the arrow keys, the D-pad and the stick move the held item instead:
 * each press takes it to the next spot that way where it's drawn somewhere new and covers no locked cell, focus going to the cell it's aimed
 * at there, and the grid's Horizontal Navigation Edge and Vertical Navigation Edge act once no such spot is left in the grid that way. On an
 * inventory screen, the first of them after the mouse may only show the highlight, as Modular UI's First Press Shows Highlight says.
 */
UCLASS(Abstract)
class MODULARINVENTORYUI_API UInventoryCellWidget : public UCommonButtonBase
{
	GENERATED_BODY()

public:
	//~ Begin UObject Interface
	virtual void PostLoad() override;
	//~ End UObject Interface

	UFUNCTION(BlueprintCallable, Category = "Inventory|Cell")
	void SetPlacement(FInventoryContainerHandle InContainer, const FInventoryPlacement& InPlacement);

	UFUNCTION(BlueprintPure, Category = "Inventory|Cell")
	FInventoryContainerHandle GetContainer() const { return Container; }

	UFUNCTION(BlueprintPure, Category = "Inventory|Cell")
	FInventoryPlacement GetPlacement() const { return Placement; }

	/** The item covering this cell or sitting in this slot. */
	UFUNCTION(BlueprintPure, Category = "Inventory|Cell")
	FInventoryItemHandle GetItem() const;

	/**
	 * Locks or unlocks the cell. A locked cell, past its container's capacity, is disabled: it draws with its style's Disabled brush, can't be
	 * clicked and never takes the highlight, from the pointer or a step. In a grid, the keys and a gamepad never step a held item onto it,
	 * while the pointer can aim one over it, where putting it down is refused. Locked Marker shows, if the cell has one, and On Cell Locked
	 * Changed fires. Grids and slot widgets lock their cells as their container's capacity says.
	 */
	void SetLocked(bool bInLocked);

	UFUNCTION(BlueprintPure, Category = "Inventory|Cell")
	bool IsLocked() const { return bLocked; }

	/**
	 * Whether the cell is highlighted, in Highlight Style's look: it has focus and shows the highlight, as Modular UI's highlight rule says,
	 * while nothing is held. Never for a grid cell under an item, whose item shows the highlight instead. A slot or list entry is highlighted
	 * with its item or without one.
	 */
	UFUNCTION(BlueprintPure, Category = "Inventory|Cell")
	bool IsHighlighted() const { return bHighlighted; }

	/** Whether focus is on the cell, aiming here, while the player steps with the keys or a gamepad. */
	UFUNCTION(BlueprintPure, Category = "Inventory|Cell", meta = (DeprecatedFunction, DeprecationMessage = "The inventory follows Modular UI's highlight rule now: use Is Highlighted, and the Modular UI Cursor Subsystem's Is Stepping."))
	bool IsAimedByFocus() const;

	/**
	 * Whether the pointer is on the cell: for a grid cell, the grid says the pointer is over it, the half of a gap that's its, or any cell of
	 * the item over it, as an item's cells are one place for the pointer; for a slot or list entry, it's hovered. For Modular UI's highlight
	 * rule while the player points.
	 */
	bool IsPointerOn() const;

	/**
	 * Works out again whether the cell shows the highlight, and shows it. bByPlayer when the player's pointer moving caused it, for the
	 * highlight's sounds. Grids call it as the pointer moves over their cells.
	 */
	void RefreshHighlight(bool bByPlayer = false);

	/**
	 * For a cell that kept focus while its items weren't shown, such as on a page left and come back to, which gets no new focus: aims here and
	 * shows the highlight again, as focus arriving does, without a sound. Inventory screens call it as their items show again.
	 */
	void RestoreHighlight();

#if WITH_EDITOR
	virtual void ValidateCompiledWidgetTree(const UWidgetTree& BlueprintWidgetTree, class IWidgetCompilerLog& CompileLog) const override;
	virtual void ValidateCompiledDefaults(class IWidgetCompilerLog& CompileLog) const override;
#endif

protected:
	//~ Begin UUserWidget Interface
	virtual void NativeOnInitialized() override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;
	virtual void NativeOnAddedToFocusPath(const FFocusEvent& InFocusEvent) override;
	virtual void NativeOnRemovedFromFocusPath(const FFocusEvent& InFocusEvent) override;
	virtual void NativeOnFocusChanging(const FWeakWidgetPath& PreviousFocusPath, const FWidgetPath& NewWidgetPath, const FFocusEvent& InFocusEvent) override;
	virtual FNavigationReply NativeOnNavigation(const FGeometry& MyGeometry, const FNavigationEvent& InNavigationEvent, const FNavigationReply& InDefaultReply) override;
	//~ End UUserWidget Interface

	UInventoryUISubsystem* GetInteraction() const;
	bool IsTargeted() const;

	/**
	 * The cell was locked or unlocked by Set Locked, such as to play an animation as an upgrade unlocks it. Cells start unlocked, so this
	 * also fires as a cell that starts locked is first locked.
	 */
	UFUNCTION(BlueprintImplementableEvent, Category = "Inventory|Cell")
	void OnCellLockedChanged(bool bIsLocked);

	/**
	 * The cell started or stopped being highlighted, as Is Highlighted says, for what a style can't show, such as an animated frame. Never for a
	 * grid cell under an item, whose item shows the highlight instead.
	 */
	UFUNCTION(BlueprintImplementableEvent, Category = "Inventory|Cell")
	void OnHighlightChanged(bool bShown);

	/**
	 * Optional. Shown only while the cell is locked, on top of the style's Disabled brush, such as a padlock or a hatched tile. Leave it out
	 * when the Disabled brush alone sets locked cells apart, such as a plain dark tile beside empty ones marked with a cross.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Inventory|Cell", meta = (BindWidgetOptional))
	TObjectPtr<UWidget> LockedMarker;

	/**
	 * The look of the one cell showing the highlight, used instead of Style: the empty cell, slot or list entry the player steps to or points
	 * at, or a slot or list entry with its item. Never on a grid cell under an item, whose item's own Highlight shows it, and never while an
	 * item is held. Give its Normal Base and Normal Hovered the lit look alike, as the pointer, or the cursor Modular UI hides on the highlight,
	 * is often on it, and keep Style's Normal Hovered the same as its Normal Base, so only the highlight lights. Make the change easy to see:
	 * at least 3:1 contrast with Style, over at least a 2-pixel outline or a fill. Leave its Hovered sound empty: the screen's Hover Item and
	 * Hover Empty Spot play as the highlight moves. Empty, a cell shows the highlight only through Style's hovered look.
	 */
	UPROPERTY(EditAnywhere, Category = "Style")
	TSubclassOf<UCommonButtonStyle> HighlightStyle;

	/**
	 * The look of every cell while an item is held, used instead of Style and Highlight Style, such as cells whose outlines only show then: the
	 * held item, drawn where it would land, is the highlight. Keep its Normal Hovered the same as its Normal Base, so the cell under the pointer
	 * doesn't light beside the held item, give it Style's Disabled look for locked cells, and leave its Hovered sound empty. Empty keeps Style.
	 */
	UPROPERTY(EditAnywhere, Category = "Style")
	TSubclassOf<UCommonButtonStyle> HoldingStyle;

private:
	UFUNCTION()
	void HandleHeldItemChanged();

	void HandleNavigationInputChanged(EModularNavigationInput NavigationInput);
	void HandleGameWindowActiveChanged(bool bActive);

	/**
	 * A slot or list entry is under the pointer as it's hovered, by the player as the Modular UI Cursor Subsystem's Is Player Moving Pointer
	 * says, for the highlight's sounds. A grid says which of its cells the pointer is on itself.
	 */
	void HandleHovered();
	void HandleUnhovered();

	/** Holding Style while an item is held, Highlight Style while the cell is highlighted, and Style otherwise, each when it's set. */
	void ApplyCellStyle();

	/**
	 * Navigation in Direction from the far edge of the cell's item, in Out Reply, so one press leaves the item, and true. False to navigate
	 * as usual: no item here, an item held, the item's edge already, or a cell outside a grid.
	 */
	bool NavigateOffItem(const FNavigationEvent& Event, FNavigationReply& OutReply) const;

	/**
	 * A step of the held item with the arrow keys, or a gamepad's D-pad or stick, while it's aimed at the cell's grid, in Out Reply, and true:
	 * Slate's own navigation, repeated from the cell the held item is aimed at, past each cell where the held item would still be drawn where it
	 * is or would cover a locked cell, each cell at most once, so every press moves it or does what the edge says. False to navigate as usual:
	 * another press, nothing held or a held item drawn under the cursor, aimed at another container, a cell outside a grid, or a widget around
	 * the grid that sends the press somewhere of its own, set in the designer.
	 */
	bool StepHeldItem(const FNavigationEvent& Event, FNavigationReply& OutReply);

	void RefreshLockedMarker();

	/** Aims the held item here: the target is where the highlight is. Not while the cell's items aren't shown. */
	void Aim();
	void StopAiming();
	void HandleClicked();

	/** Focus left the cell for good: it stops aiming the held item here, and works out its highlight again. */
	void LoseFocus();

	/** Whether focus moving along New Focus Path lands on another cell of this cell's item in its grid. See bFocusStaysOnItem. */
	bool DoesFocusStayOnItem(const FWidgetPath& NewFocusPath) const;

	/** The grid the cell is one of the cells of, or null for a slot or list entry. */
	const UInventoryGridWidget* GetGrid() const;

	/**
	 * Whether the player can see the cell's items: an inventory screen it's on shows them, on the page shown. Always for a cell on no
	 * inventory screen. Focus left on a page that isn't shown counts for nothing.
	 */
	bool IsShownToPlayer() const;

	FInventoryContainerHandle Container;
	FInventoryPlacement Placement;
	TSubclassOf<UCommonButtonStyle> IdleStyle;
	bool bLocked = false;

	/**
	 * Focus is on the cell, or on the button inside it. It still counts while Highlight Hold keeps it through a focus change the menu the
	 * cell is on is about to undo.
	 */
	bool bHasFocus = false;

	/**
	 * Keeps the cell's focus, and with it the highlight and the hovered item, through a focus change the menu the cell is on is about to undo,
	 * such as a press on a tab or an entry of an action bar, which take no focus. Modular UI's rule, shared with every Modular Button.
	 */
	FModularHighlightHold HighlightHold;

	/** The cell shows the highlight, as Modular UI's highlight rule says: it has focus, and the player steps, points at it, or it always shows. */
	bool bShowsHighlight = false;

	/** Is Highlighted: it shows the highlight in Highlight Style's look. */
	bool bHighlighted = false;

	/**
	 * While focus moves from this cell to another cell of its item, such as as the pointer crosses a big item's cells: this cell doesn't say
	 * the highlight left, so the item stays lit, with Always Show Highlight on or off, as the pointer on one of the item's cells is on all of
	 * them.
	 */
	bool bFocusStaysOnItem = false;

	/** The player's navigation input, and whether their game window is the active one, watched while the cell is constructed. */
	FDelegateHandle NavigationInputHandle;
	FDelegateHandle GameWindowHandle;
	TWeakObjectPtr<UModularUICursorSubsystem> WatchedCursor;

#if WITH_EDITORONLY_DATA
	// Removed: no cell has a look of its own under the pointer any more, as the pointer moves the highlight. Loaded only so a cell that had
	// one is warned about. Its value is dropped as the cell is next saved.
	UPROPERTY()
	TSubclassOf<UCommonButtonStyle> MouseStyle_DEPRECATED;
#endif
};
