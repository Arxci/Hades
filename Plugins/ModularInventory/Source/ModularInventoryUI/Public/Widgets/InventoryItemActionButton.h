#pragma once

#include "CoreMinimal.h"

#include "CommonButtonBase.h"

#include "ModularButtonHold.h"

#include "InventoryItemActionButton.generated.h"

class UImage;
class UInventoryItemAction;
class UTextBlock;


/**
 * One entry of an item menu, made for an item action: it shows the action's name and icon, and its hotkey through Input Action Widget.
 * An action that can't run shows disabled, with its reason, when the action says to. It can still be highlighted, so the player sees why.
 * For an action that confirms by being held, the menu makes it require a hold: Hold Fill shows the hold, and the action's key holds too, as
 * on a Modular Button.
 */
UCLASS(Abstract)
class MODULARINVENTORYUI_API UInventoryItemActionButton : public UCommonButtonBase
{
	GENERATED_BODY()

public:
	/** Shows the action, and whether it can run now and why not. Item menus call it for the buttons they make. */
	void SetAction(UInventoryItemAction* InAction, const FText& Label, bool bInAvailable, const FText& UnavailableReason);

	UFUNCTION(BlueprintPure, Category = "Inventory|Action Button")
	UInventoryItemAction* GetAction() const { return Action; }

	UFUNCTION(BlueprintPure, Category = "Inventory|Action Button")
	bool IsActionAvailable() const { return bAvailable; }

	/** What Hold Fill shows now, from 0 to 1: the hold's progress while the button is held, and full for a moment once a hold completes. */
	UFUNCTION(BlueprintPure, Category = "Inventory|Action Button|Hold")
	float GetHoldProgress() const { return Hold.GetProgress(); }

protected:
	//~ Begin UUserWidget Interface
	virtual void NativeOnInitialized() override;
	virtual void NativePreConstruct() override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;
	//~ End UUserWidget Interface

	//~ Begin UCommonButtonBase Interface
	virtual void NativeOnCurrentTextStyleChanged() override;
	virtual void UpdateHoldData(ECommonInputType CurrentInputType) override;
	virtual void BindTriggeringInputActionToClick() override;
	virtual void HandleTriggeringActionCommited(bool& bPassthrough) override;
	virtual void HandleTriggeringActionCommited() override;
	virtual void HandleButtonPressed() override;
	virtual void NativeOnActionProgress(float HeldPercent) override;
	virtual void HoldReset() override;
	//~ End UCommonButtonBase Interface

	/** The action shown changed, or whether it can run did. Style the button here, such as greying out one that can't run. */
	UFUNCTION(BlueprintImplementableEvent, Category = "Inventory|Action Button")
	void OnActionChanged(bool bIsAvailable);

	/**
	 * What Hold Fill shows changed, from 0 to 1: a hold's progress, its drop to 0 when it's let go early, and its emptying Completed Fill Time
	 * after it completed. For anything else that shows the hold, such as a sound that rises with it.
	 */
	UFUNCTION(BlueprintImplementableEvent, Category = "Inventory|Action Button|Hold")
	void OnHoldProgress(float Progress);

	/**
	 * Shows the hold while the button requires one: an Image, whose material's Hold Progress Parameter goes from 0 to 1 as the button is held,
	 * or a Progress Bar, whose Percent does. Collapsed while it doesn't require a hold. Letting go early empties it at once, and a completed
	 * hold stays full for Completed Fill Time. Lay it over the button's background and under its content, as the first child of the button's
	 * root Overlay, filling it, with an Image Size of 1 x 1 so it never sizes the button.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Inventory|Action Button|Hold", meta = (BindWidgetOptional))
	TObjectPtr<UWidget> HoldFill;

	/**
	 * Hold Fill covers the button's whole background, under the button Style's Button Padding, while the name, icon and reason stay padded.
	 * Its slot's own Padding still applies, counted from the button's edges, and it follows the Style whenever it changes, such as to
	 * Unavailable Style. Off, it stays inside Button Padding with the content. Only for a Hold Fill in an Overlay.
	 */
	UPROPERTY(EditAnywhere, Category = "Inventory|Action Button|Hold")
	bool bHoldFillCoversPadding = true;

	/** The scalar parameter of Hold Fill's material that follows the hold, from 0 to 1, when Hold Fill is an Image. */
	UPROPERTY(EditAnywhere, Category = "Inventory|Action Button|Hold")
	FName HoldProgressParameter = TEXT("Progress");

	/** How long Hold Fill stays full once a hold completes, so the player sees it finish. 0 empties it at once. */
	UPROPERTY(EditAnywhere, Category = "Inventory|Action Button|Hold", meta = (ClampMin = "0", Units = "s"))
	float CompletedFillTime = 0.25f;

	/** The action's name, in the button Style's text style for the button's state. Make it a Common Text, which text styles need. */
	UPROPERTY(BlueprintReadOnly, Category = "Inventory|Action Button", meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> NameText;

	/** The action's icon. Collapsed when it has none. */
	UPROPERTY(BlueprintReadOnly, Category = "Inventory|Action Button", meta = (BindWidgetOptional))
	TObjectPtr<UImage> Icon;

	/** Why the action can't run, shown only while it can't. */
	UPROPERTY(BlueprintReadOnly, Category = "Inventory|Action Button", meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> ReasonText;

	/** Used instead of Style while the action can't run, such as a greyed-out look. */
	UPROPERTY(EditAnywhere, Category = "Inventory|Action Button")
	TSubclassOf<UCommonButtonStyle> UnavailableStyle;

private:
	void ApplyTextStyle();

	/** Presses the button once its key's hold completed, which Common UI only allows with a hold complete. */
	void PressAfterKeyHold();

	/** Fits Hold Fill to the button Style's Button Padding, as Hold Fill Covers Padding says. */
	void FitHoldFill();

	UPROPERTY(Transient)
	TObjectPtr<UInventoryItemAction> Action;

	TSubclassOf<UCommonButtonStyle> AvailableStyle;
	bool bAvailable = true;

	FModularButtonHold Hold;
};
