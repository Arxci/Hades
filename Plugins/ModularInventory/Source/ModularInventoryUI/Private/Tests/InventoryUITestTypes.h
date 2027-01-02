#pragma once

#include "CoreMinimal.h"

#include "Blueprint/DragDropOperation.h"
#include "Engine/Texture2D.h"
#include "Input/DragAndDrop.h"
#include "Input/Events.h"

#include "Actions/InventoryItemAction.h"
#include "InventoryTypes.h"
#include "InventoryUITypes.h"
#include "Widgets/InventoryItemActionButton.h"
#include "Widgets/InventoryItemWidget.h"
#include "Widgets/InventoryListWidget.h"
#include "Widgets/InventoryRecipeMenuWidget.h"
#include "Widgets/InventoryShortcutButton.h"

#include "InventoryUITestTypes.generated.h"

// Classes that tests need, in place of the Blueprints a project makes. A build without tests has none of them, and the editor never offers them.
#if WITH_TESTS

/** An action that can run while a test says so, such as using an herb while the player is hurt. It counts how often it ran. */
UCLASS(NotBlueprintable, HideDropdown)
class UInventoryUITestAction : public UInventoryItemAction
{
	GENERATED_BODY()

public:
	bool bCanRun = true;
	int32 Runs = 0;

protected:
	virtual bool CanRun_Implementation(const FInventoryItemActionContext& Context) const override { return bCanRun; }
	virtual FText GetUnavailableReason_Implementation(const FInventoryItemActionContext& Context) const override { return INVTEXT("You aren't hurt."); }
	virtual void Run_Implementation(const FInventoryItemActionContext& Context) override { ++Runs; }
};


/** The button an item menu makes for an action, with nothing in its designer but a name and a picture to lay it out with. */
UCLASS(NotBlueprintable, HideDropdown)
class UInventoryUITestActionButton : public UInventoryItemActionButton
{
	GENERATED_BODY()

public:
	UInventoryUITestActionButton()
	{
		LabelText = INVTEXT("Name");
		IconTexture = GetMutableDefault<UTexture2D>();
	}

	UTexture2D* GetIconTexture() const { return IconTexture; }
};


/** The entry a recipe menu makes for a recipe, with nothing in its designer. */
UCLASS(NotBlueprintable, HideDropdown)
class UInventoryUITestRecipeEntry : public UInventoryRecipeMenuEntry
{
	GENERATED_BODY()
};


/** Shows an item, with nothing in its designer. */
UCLASS(NotBlueprintable, HideDropdown)
class UInventoryUITestItemWidget : public UInventoryItemWidget
{
	GENERATED_BODY()
};


/** A list of a game's own, which may find its container itself. */
UCLASS(NotBlueprintable, HideDropdown)
class UInventoryUITestListWidget : public UInventoryListWidget
{
	GENERATED_BODY()
};


/** A shortcut slot to fill and empty, which writes down what it refuses. */
UCLASS(NotBlueprintable, HideDropdown)
class UInventoryUITestShortcutButton : public UInventoryShortcutButton
{
	GENERATED_BODY()

public:
	/** Lets go of a drag on it, as Slate tells it. Whether it took it. */
	bool Drop(UDragDropOperation& Operation) { return NativeOnDrop(FGeometry(), FDragDropEvent(FPointerEvent(), nullptr), &Operation); }

	/** Every item so far, in order. */
	TArray<FInventoryItemHandle> Refused;

protected:
	virtual void NativeOnAssignRefused(FInventoryItemHandle Item) override { Refused.Add(Item); }
};


/** Hears what the player does to the items, as an inventory screen does, and only writes it down. */
UCLASS()
class UInventoryUITestListener : public UObject
{
	GENERATED_BODY()

public:
	/** What happened since the last time it was asked, in the order it did, such as "PickedUp, Placed". */
	FString Take()
	{
		const FString Taken = FString::Join(Events, TEXT(", "));
		Events.Reset();
		return Taken;
	}

	UFUNCTION()
	void HandleHoldEvent(EInventoryHoldEvent Event) { Events.Add(StaticEnum<EInventoryHoldEvent>()->GetNameStringByValue(static_cast<int64>(Event))); }

	UFUNCTION()
	void HandleItemMenuRequested(FInventoryItemHandle Item) { Events.Add(TEXT("Menu")); }

	UFUNCTION()
	void HandleItemChosen(FInventoryItemHandle Item, FInventoryItemHandle Chosen) { Events.Add(TEXT("Chosen")); }

private:
	TArray<FString> Events;
};

#endif // WITH_TESTS
