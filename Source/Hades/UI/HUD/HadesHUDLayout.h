#pragma once

#include "CoreMinimal.h"

#include "Containers/Ticker.h"

#include "InventoryTypes.h"
#include "ModularActivatableWidget.h"
#include "ModularUITransition.h"

#include "HadesHUDLayout.generated.h"

class APawn;
class UCommonActivatableWidget;
class UHadesQuickSlotComponent;
class UInputAction;

/**
 * The player's HUD, pushed onto the Game layer by the player controller. Pause Input Action opens Escape Menu Class on the Menu layer,
 * Inventory Input Action opens Inventory Screen Class on the GameMenu layer, and Crafting Input Action opens it there on its Crafting Tab.
 * They only work while the HUD is the top of what's open, as in gameplay: each screen they open binds its own keys to close it, in its
 * Close Input Actions, and the Crafting tab's in its Shortcut Input Action.
 * Its input config defaults to Game and Menu: with Game alone, Common UI ignores those actions.
 * Lay a Modular Message Feed for UI.Message.Prompt in it to show what the player looks at, such as an item's icon and name over the key that
 * takes it: the HUD hides while menus pause the game, and the prompt with it.
 * Quick Slot Group, the panel holding the quick slots, is hidden during play. It fades in when a quick slot's key is pressed, and when
 * something on the slots changes, stays for Quick Slot Stay Time, and fades out again. The player's Always Show Quick Slots setting keeps it
 * on screen instead.
 */
UCLASS(Abstract, BlueprintType, Blueprintable)
class HADES_API UHadesHUDLayout : public UModularActivatableWidget
{
	GENERATED_BODY()

public:
	UHadesHUDLayout(const FObjectInitializer& ObjectInitializer);

	/**
	 * Shows the quick slots for Quick Slot Stay Time, as pressing a quick slot's key does, such as when something happens that the player
	 * should look at them for. While they're on screen it only starts the stay time again, so they never blink. Called while the game is
	 * paused, when the HUD is hidden, they show once play carries on.
	 */
	UFUNCTION(BlueprintCallable, Category = "HUD|Quick Slots")
	void ShowQuickSlots();

#if WITH_EDITOR
	virtual void ValidateCompiledWidgetTree(const UWidgetTree& BlueprintWidgetTree, class IWidgetCompilerLog& CompileLog) const override;
#endif

protected:
	//~ Begin UUserWidget Interface
	virtual void NativeOnInitialized() override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;
	//~ End UUserWidget Interface

	/** The pause menu, which Pause Input Action opens. Give it a Close Input Action that's only the gamepad's Start, such as IA_UI_Resume. */
	UPROPERTY(EditDefaultsOnly, Category = "HUD")
	TSoftClassPtr<UCommonActivatableWidget> EscapeMenuClass;

	UPROPERTY(EditDefaultsOnly, Category = "HUD")
	TSoftClassPtr<UCommonActivatableWidget> InventoryScreenClass;

	/**
	 * The Tab Id of the inventory screen's crafting tab, in its Tab List, which Crafting Input Action opens it on. Give that tab the same
	 * input action as its Shortcut Input Action, so the key also switches to it, and closes the screen from it, while the screen is open.
	 */
	UPROPERTY(EditDefaultsOnly, Category = "HUD")
	FName CraftingTab = TEXT("Crafting");

	// Quick slots
	/**
	 * The panel holding the quick slots and whatever shows with them. As it looks in the designer is how it looks while shown: the HUD hides
	 * it as play starts, and fades it in and out from then on, up to the Render Opacity it has in the designer. Nothing in it takes clicks,
	 * hover or focus.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "HUD|Quick Slots", meta = (BindWidgetOptional))
	TObjectPtr<UWidget> QuickSlotGroup;

	/**
	 * How long the quick slots stay on screen once they have faded in, in seconds, before they fade out. Whatever shows them again meanwhile
	 * starts it again. It doesn't run while the game is paused. Not used while the player's Always Show Quick Slots setting is on.
	 */
	UPROPERTY(EditDefaultsOnly, Category = "HUD|Quick Slots", meta = (ClampMin = "0", Units = "s"))
	float QuickSlotStayTime = 3.0f;

	/** How long the quick slots take to fade in, and to fade out, in seconds. 0 shows and hides them at once. */
	UPROPERTY(EditDefaultsOnly, Category = "HUD|Quick Slots", meta = (ClampMin = "0", Units = "s"))
	float QuickSlotFadeTime = 0.2f;

	/**
	 * The quick slots also show when something on them changes: a weapon lands on a slot or leaves one, or the weapon in hand changes. Off,
	 * only a quick slot's key and Show Quick Slots show them.
	 */
	UPROPERTY(EditDefaultsOnly, Category = "HUD|Quick Slots")
	bool bShowQuickSlotsOnChange = true;

	// Input actions, mapped in an Input Mapping Context in the player controller's Menu Mapping Contexts so they're added and can be rebound.
	/** Opens Escape Menu Class, such as IA_UI_Pause on Escape and the gamepad's Start. Escape is Back in menus, so menus don't use this one. */
	UPROPERTY(EditDefaultsOnly, Category = "HUD|Input")
	TObjectPtr<const UInputAction> PauseInputAction;

	/** Opens Inventory Screen Class. Give the inventory screen the same action in its Close Input Actions, so the key closes it too. */
	UPROPERTY(EditDefaultsOnly, Category = "HUD|Input")
	TObjectPtr<const UInputAction> InventoryInputAction;

	/** Opens Inventory Screen Class on Crafting Tab. Give that tab the same action as its Shortcut Input Action. */
	UPROPERTY(EditDefaultsOnly, Category = "HUD|Input")
	TObjectPtr<const UInputAction> CraftingInputAction;

private:
	void HandlePauseAction();
	void HandleInventoryAction();
	void HandleCraftingAction();

	/** Opens Inventory Screen Class, on the tab with the id, or on its items page for None. */
	void OpenInventory(FName TabId);

	/** The HUD is made before the pawn exists, so the quick slots are found once it's possessed. */
	UFUNCTION()
	void HandlePawnChanged(APawn* OldPawn, APawn* NewPawn);

	UFUNCTION()
	void HandleQuickSlotActivated(int32 SlotIndex, FInventoryItemHandle Item);

	UFUNCTION()
	void HandleQuickSlotsChanged();

	void HandleAlwaysShowQuickSlotsChanged(bool bAlwaysShow);

	/**
	 * Fades the quick slots in and out and counts their stay time down, from the core ticker, as timers and widget ticks stop with the HUD
	 * while the game is paused. Paused, it waits: a change made in a menu shows the quick slots once play carries on.
	 */
	bool TickQuickSlots(float DeltaTime);

	/** Starts fading the quick slots in, or out, from however shown they are now. */
	void FadeQuickSlots(bool bIn);

	/** Takes note of what the quick slots show: the weapon on each, and the slot whose weapon is in hand. True when that changed. */
	bool NoteQuickSlots();

	TWeakObjectPtr<UHadesQuickSlotComponent> QuickSlots;

	FModularUITransitionPlayer QuickSlotPlayer;
	FTSTicker::FDelegateHandle QuickSlotTickHandle;

	/** Quick Slot Group's Render Opacity in the designer, which it has when fully shown. */
	float QuickSlotOpacity = 1.0f;

	/** Asked to show, and not yet due to go: the stay time left, in seconds, counts down once they have faded in. */
	bool bQuickSlotsWanted = false;
	float QuickSlotStayLeft = 0.0f;

	/** Fading in or shown, rather than fading out or hidden. */
	bool bQuickSlotsIn = false;

	/** The player's Always Show Quick Slots setting. */
	bool bAlwaysShowQuickSlots = false;

	/**
	 * What the quick slots showed when last noted, to tell a change on them from anything else the component reports. Not noted until the
	 * pawn has begun play, so weapons carried into a level, which take their slots as it begins, don't show the quick slots.
	 */
	TArray<FInventoryItemHandle> NotedSlotItems;
	int32 NotedSlotInHand = INDEX_NONE;
	bool bQuickSlotsNoted = false;
};
