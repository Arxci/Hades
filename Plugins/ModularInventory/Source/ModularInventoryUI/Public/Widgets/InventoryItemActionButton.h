#pragma once

#include "CoreMinimal.h"

#include "Widgets/ModularButton.h"

#include "InventoryItemActionButton.generated.h"

class UInventoryItemAction;
class UTextBlock;


/**
 * One entry of an item menu, made for an item action: a Modular Button showing the action's name in Label, its icon in Icon and its key in Key
 * Widget, and the highlight as every Modular Button does, with Highlight Style. An action that can't run locks it, when the action says to
 * list it at all: it shows Unavailable Style, as every locked Modular Button does, and Reason Text, and can still be highlighted, so the player
 * sees why.
 * For an action that confirms by being held, the menu makes it require a hold: Hold Fill shows the hold, and the action's key holds too, as on
 * any Modular Button.
 */
UCLASS(Abstract)
class MODULARINVENTORYUI_API UInventoryItemActionButton : public UModularButton
{
	GENERATED_BODY()

public:
	/**
	 * Shows the action, and whether it can run now and why not. The button keeps its own name and picture where the label is empty and the action
	 * has no Icon. Item menus call it, for the buttons they make and those placed in their designer.
	 */
	void SetAction(UInventoryItemAction* InAction, const FText& InLabel, bool bInAvailable, const FText& UnavailableReason);

	UFUNCTION(BlueprintPure, Category = "Inventory|Action Button")
	UInventoryItemAction* GetAction() const { return Action; }

	UFUNCTION(BlueprintPure, Category = "Inventory|Action Button")
	bool IsActionAvailable() const { return !GetLocked(); }

protected:
	//~ Begin UUserWidget Interface
	virtual void NativePreConstruct() override;
	//~ End UUserWidget Interface

	//~ Begin UCommonButtonBase Interface
	virtual void NativeOnCurrentTextStyleChanged() override;
	//~ End UCommonButtonBase Interface

	/** The action shown changed, or whether it can run did. Show anything else about it here. */
	UFUNCTION(BlueprintImplementableEvent, Category = "Inventory|Action Button")
	void OnActionChanged(bool bIsAvailable);

	/**
	 * The action's name, for a button made before it was a Modular Button, whose name Text is named NameText: Set Action fills it as it fills
	 * Label. New buttons name their Common Text Label instead, which takes the button Style's text styles.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Inventory|Action Button", meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> NameText;

	/** Why the action can't run, shown only while it can't. */
	UPROPERTY(BlueprintReadOnly, Category = "Inventory|Action Button", meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> ReasonText;

private:
	/** Name Text takes the button Style's text style for the button's state, as Label does. */
	void ApplyNameTextStyle();

	UPROPERTY(Transient)
	TObjectPtr<UInventoryItemAction> Action;
};
