#pragma once

#include "CoreMinimal.h"

#include "InventoryTypes.h"
#include "ModularActivatableWidget.h"

#include "HadesHUDLayout.generated.h"

class APawn;
class UCommonActivatableWidget;
class UHadesAmmoCounterWidget;
class UHadesQuickSlotComponent;
class UImage;
class UInputAction;
class UModularAutoHideBox;
struct FStreamableHandle;

/**
 * The player's HUD, pushed onto the Game layer by the player controller. Pause Input Action opens Pause Menu Class on the Menu layer,
 * Inventory Input Action opens Inventory Screen Class on the GameMenu layer, and Crafting Input Action opens it there on its Crafting Tab.
 * They only work while the HUD is the top of what's open, as in gameplay: each screen they open binds its own keys to close it, in its
 * Close Input Actions, and the Crafting tab's in its Shortcut Input Action. Both classes load as the HUD appears, and stay loaded while it's
 * there, so the first press opens them as fast as any later one.
 * The pause menu also opens by itself, unless a menu is open already: when the gamepad the player uses is disconnected, which a notice says,
 * and when another window takes the keyboard, such as with Alt+Tab. In the editor's own play mode, another window doesn't open it, as every
 * click into the editor would.
 * Its input config defaults to Game and Menu: with Game alone, Common UI ignores those actions.
 * Lay a Modular Message Feed in it for each kind of message that belongs to play: hints on UI.Message.Hint, items taken on UI.Message.Pickup
 * and objectives on UI.Message.Objective. The HUD hides while menus pause the game, and those with it. Notices on UI.Message.Notice go in the
 * root layout instead, over the menus, as the inventory sends some too.
 * The quick slots and the ammo counter come and go, each in a Modular Auto Hide Box: Quick Slot Box and Ammo Counter Box. How they come, how
 * long they stay and how they go is set on the boxes. The player's Quick Slots and Ammo Counter settings can keep either on screen, or off it.
 * Center Dot is the dot of a player who wants one all the time.
 */
UCLASS(Abstract, BlueprintType, Blueprintable, PrioritizeCategories = ("HUD", "ModularUI|Input"),
	HideCategories = ("ModularUI|Navigation", "ModularUI|Pause", "ModularUI|Transition", "ModularUI|Sound", "ModularUI|Description"))
class HADES_API UHadesHUDLayout : public UModularActivatableWidget
{
	GENERATED_BODY()

public:
	UHadesHUDLayout(const FObjectInitializer& ObjectInitializer);

	/**
	 * Shows the quick slots for a moment, as pressing a quick slot's key does, such as when something happens that the player should look at them
	 * for. While they're on screen it only starts their Stay Time again, so they never blink. Called while the game is paused, when the HUD is
	 * hidden, they show once play carries on. A player who turned them off doesn't see them, and neither does one with no weapon on any slot.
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
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
	//~ End UUserWidget Interface

	//~ Begin UModularActivatableWidget Interface
	virtual void NativeOnActivated() override;
	virtual void NativeOnGameWindowActiveChanged(bool bActive) override;
	virtual void NativeOnGamepadDisconnected() override;
	//~ End UModularActivatableWidget Interface

	/** The pause menu, which Pause Input Action opens. Give it a Close Input Action that's only the gamepad's Start, such as IA_UI_Resume. */
	UPROPERTY(EditDefaultsOnly, Category = "HUD")
	TSoftClassPtr<UCommonActivatableWidget> PauseMenuClass;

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
	 * The box around the quick slots and whatever shows with them. It shows them when a quick slot's key is pressed, and when something on them
	 * changes, and it stays away while there's no weapon on any of them. Nothing in it takes clicks, hover or focus.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "HUD|Quick Slots", meta = (BindWidgetOptional))
	TObjectPtr<UModularAutoHideBox> QuickSlotBox;

	/**
	 * The quick slots also show when something on them changes: a weapon lands on a slot or leaves one, or the weapon in hand changes. Off,
	 * only a quick slot's key and Show Quick Slots show them.
	 */
	UPROPERTY(EditDefaultsOnly, Category = "HUD|Quick Slots")
	bool bShowQuickSlotsOnChange = true;

	// Ammo counter
	/** The box around the ammo counter. The counter shows it around a fight. */
	UPROPERTY(BlueprintReadOnly, Category = "HUD|Ammo Counter", meta = (BindWidgetOptional))
	TObjectPtr<UModularAutoHideBox> AmmoCounterBox;

	UPROPERTY(BlueprintReadOnly, Category = "HUD|Ammo Counter", meta = (BindWidgetOptional))
	TObjectPtr<UHadesAmmoCounterWidget> AmmoCounter;

	// Crosshair
	/**
	 * A dot in the middle of the screen. It only shows for a player whose Center Dot setting is Always, in their Crosshair Color and Crosshair
	 * Size. The dot of While Aiming belongs to the crosshair.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "HUD|Crosshair", meta = (BindWidgetOptional))
	TObjectPtr<UImage> CenterDot;

	// Input actions, mapped in an Input Mapping Context in the player controller's Menu Mapping Contexts so they're added and can be rebound.
	/** Opens Pause Menu Class, such as IA_UI_Pause on Escape and the gamepad's Start. Escape is Back in menus, so menus don't use this one. */
	UPROPERTY(EditDefaultsOnly, Category = "HUD|Input")
	TObjectPtr<const UInputAction> PauseInputAction;

	/** Opens Inventory Screen Class. Give the inventory screen the same action in its Close Input Actions, so the key closes it too. */
	UPROPERTY(EditDefaultsOnly, Category = "HUD|Input")
	TObjectPtr<const UInputAction> InventoryInputAction;

	/** Opens Inventory Screen Class on Crafting Tab. Give that tab the same action as its Shortcut Input Action. */
	UPROPERTY(EditDefaultsOnly, Category = "HUD|Input")
	TObjectPtr<const UInputAction> CraftingInputAction;

private:
	/** Loads the menus the HUD opens, in the background, and keeps them loaded. */
	void LoadMenus();

	void HandlePauseAction();
	void HandleInventoryAction();
	void HandleCraftingAction();

	/** Opens Pause Menu Class, unless a menu is open, or it's opening already. Whether it does. */
	bool OpenPauseMenu();

	/** Opens Inventory Screen Class, on the tab with the id, or on its items page for None, unless a menu is open. */
	void OpenInventory(FName TabId);

	/**
	 * Whether a menu is open. The HUD's keys ask it too: Common UI leaves the input with the HUD until the menu has been drawn, and while the game
	 * is minimized, nothing is.
	 */
	bool IsMenuOpen() const;

	/** The HUD is made before the pawn exists, so the quick slots are found once it's possessed. */
	UFUNCTION()
	void HandlePawnChanged(APawn* OldPawn, APawn* NewPawn);

	UFUNCTION()
	void HandleQuickSlotActivated(int32 SlotIndex, FInventoryItemHandle Item);

	UFUNCTION()
	void HandleQuickSlotsChanged();

	/** Shows and hides the quick slots and the dot as the player's settings say. */
	void FollowSettings();

	/** Keeps the quick slots on screen for a player who always wants them, and off it for one who never does, or has no weapon on any slot. */
	void UpdateQuickSlotBox();

	/** Whether a weapon is on any quick slot. */
	bool HasQuickSlotItem() const;

	/** Takes note of what the quick slots show: the weapon on each, and the slot whose weapon is in hand. True when that changed. */
	bool NoteQuickSlots();

	TSharedPtr<FStreamableHandle> MenusHandle;

	/** Pause Menu Class is still loading, to open then. */
	bool bPauseMenuOpening = false;

	TWeakObjectPtr<UHadesQuickSlotComponent> QuickSlots;

	/** The dot's Color And Opacity in the designer, which the player's color tints. */
	FLinearColor CenterDotColor = FLinearColor::White;

	/**
	 * What the quick slots showed when last noted, to tell a change on them from anything else the component reports. Not noted until the
	 * pawn has begun play, so weapons carried into a level, which take their slots as it begins, don't show the quick slots.
	 */
	TArray<FInventoryItemHandle> NotedSlotItems;
	int32 NotedSlotInHand = INDEX_NONE;
	bool bQuickSlotsNoted = false;
};
