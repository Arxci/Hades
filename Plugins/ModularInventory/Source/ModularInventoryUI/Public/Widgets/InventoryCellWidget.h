#pragma once

#include "CoreMinimal.h"

#include "CommonButtonBase.h"

#include "InventoryTypes.h"

#include "InventoryCellWidget.generated.h"

class UInventoryUISubsystem;
enum class ECommonInputType : uint8;


/**
 * A focusable spot in a container: one grid cell, or one slot. Common UI handles its focus, hover and Accept, so the gamepad
 * and mouse behave like every other menu. Hovering or focusing it aims the held item here; Accept picks up the item here or
 * puts the held one down. Style it like any Common UI button.
 * Focus aims while a gamepad is in use, or as the keyboard navigates. With a mouse, focus moved by a screen or menu opening or
 * closing doesn't, so the hover stays where the mouse put it. For the same reason, with the mouse in use, Accept on a focused cell,
 * such as Enter, acts on what the mouse aims at instead of on the cell (Activate Aimed). After the keyboard aimed, the mouse takes over
 * once it moves, wherever it is, not as what's under a still cursor changes, such as when a menu over it closes; focus coming back to the
 * cell before then aims again.
 * The cell keyboard or gamepad focus aims at shows Focus Style. In a grid, the arrow keys, a gamepad's D-pad and stick, Tab and Shift+Tab
 * treat an item bigger than one cell as one stop while nothing is held: one press leaves it. On an inventory screen, the first of them
 * after the mouse can only show where focus is, as Modular UI's First Press Shows Focus says.
 */
UCLASS(Abstract)
class MODULARINVENTORYUI_API UInventoryCellWidget : public UCommonButtonBase
{
	GENERATED_BODY()

public:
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
	 * Locks or unlocks the cell. A locked cell, past its container's capacity, is disabled: it draws with its style's Disabled brush,
	 * can't be clicked and takes no gamepad focus. Locked Marker shows, if the cell has one, and On Cell Locked Changed fires. Grids and slot
	 * widgets lock their cells as their container's capacity says.
	 */
	void SetLocked(bool bInLocked);

	UFUNCTION(BlueprintPure, Category = "Inventory|Cell")
	bool IsLocked() const { return bLocked; }

	/**
	 * Whether keyboard or gamepad focus aims here now, rather than the mouse: the cell has focus and is aimed at, and a gamepad is in use, or
	 * focus aims and the mouse hasn't taken over since: the keyboard aimed here, or the screen aimed here as it opened.
	 */
	UFUNCTION(BlueprintPure, Category = "Inventory|Cell")
	bool IsAimedByFocus() const;

	/**
	 * Shows keyboard or gamepad focus on this cell, which has focus, as a press arriving here would: aims here, hovers its item, and with the
	 * mouse in use, makes the keyboard the one aiming. Inventory screens call it for a first press that only shows where focus is.
	 */
	void ShowFocusAim();

	/** Whether the cell shows that focus is on it: aimed at by focus, as Is Aimed By Focus says, while nothing is held, and no other item is hovered. Focus Style shows meanwhile. */
	UFUNCTION(BlueprintPure, Category = "Inventory|Cell")
	bool IsFocusShown() const { return bFocusShown; }

#if WITH_EDITOR
	virtual void ValidateCompiledWidgetTree(const UWidgetTree& BlueprintWidgetTree, class IWidgetCompilerLog& CompileLog) const override;
#endif

protected:
	//~ Begin UUserWidget Interface
	virtual void NativeOnInitialized() override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;
	virtual void NativeOnAddedToFocusPath(const FFocusEvent& InFocusEvent) override;
	virtual void NativeOnRemovedFromFocusPath(const FFocusEvent& InFocusEvent) override;
	virtual FReply NativeOnPreviewKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;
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

	/** The cell started or stopped showing that focus is on it, as Is Focus Shown says, for whatever a style can't show, such as an animated frame. */
	UFUNCTION(BlueprintImplementableEvent, Category = "Inventory|Cell")
	void OnFocusShownChanged(bool bShown);

	/**
	 * Optional. Shown only while the cell is locked, on top of the style's Disabled brush, such as a padlock or a hatched tile. Leave it out
	 * when the Disabled brush alone sets locked cells apart, such as a plain dark tile beside empty ones marked with a cross.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Inventory|Cell", meta = (BindWidgetOptional))
	TObjectPtr<UWidget> LockedMarker;

	/** Used instead of Style while an item is held, such as one without a hover outline, as the held item shows where it goes. */
	UPROPERTY(EditAnywhere, Category = "Inventory|Cell")
	TSubclassOf<UCommonButtonStyle> HoldingStyle;

	/**
	 * Used instead of Style while the player uses the mouse, such as one without a hover look, so empty cells don't react to the mouse.
	 * On a gamepad, Style's hover look shows which cell is focused unless Focus Style is set. Holding Style and Focus Style win over it.
	 * The keyboard counts as the mouse. Give it Style's Disabled brush too if the grid has locked cells.
	 */
	UPROPERTY(EditAnywhere, Category = "Inventory|Cell")
	TSubclassOf<UCommonButtonStyle> MouseStyle;

	/**
	 * Used instead of Style and Mouse Style on the one cell keyboard or gamepad focus aims at, or the screen aimed at as it opened, while
	 * nothing is held and no other item is hovered, such as a darker tint, so an empty cell shows focus too. Give its Normal Base and Normal
	 * Hovered the focus look: a gamepad's hidden cursor sits on the focused cell, and so does the keyboard's while Modular UI's Keyboard
	 * Cursor moves it onto focus. Holding Style wins while an item is held. Optional: without it, the cell looks as it did.
	 */
	UPROPERTY(EditAnywhere, Category = "Inventory|Cell")
	TSubclassOf<UCommonButtonStyle> FocusStyle;

private:
	UFUNCTION()
	void HandleHeldItemChanged();

	UFUNCTION()
	void HandleTargetChanged();

	UFUNCTION()
	void HandleHoveredItemChanged(FInventoryItemHandle Item);

	void HandleFocusAimChanged();
	void HandleCellInputMethodChanged(ECommonInputType InputType);

	/** Holding Style while an item is held, Focus Style while focus shows on the cell, Mouse Style while the mouse is in use, and Style otherwise, each when it's set. */
	void ApplyCellStyle();

	/** Works out Is Focus Shown again, and restyles the cell and tells On Focus Shown Changed if it changed. */
	void RefreshFocusShown();

	/**
	 * Navigation in Direction from the far edge of the cell's item, in Out Reply, so one press leaves the item, and true. False to navigate
	 * as usual: no item here, an item held, the item's edge already, or a cell outside a grid.
	 */
	bool NavigateOffItem(const FNavigationEvent& Event, FNavigationReply& OutReply) const;

	void RefreshLockedMarker();

	void HandleHovered();

	/** Aims the held item here and hovers this spot's item. The mouse over an empty spot keeps the hover with Keep Last Hovered Item. */
	void Aim(bool bByFocus);
	void StopAiming();
	void HandleClicked();

	FInventoryContainerHandle Container;
	FInventoryPlacement Placement;
	TSubclassOf<UCommonButtonStyle> IdleStyle;
	bool bLocked = false;

	/** Focus is on the cell, or on the button inside it. */
	bool bHasFocus = false;
	bool bFocusShown = false;
};
