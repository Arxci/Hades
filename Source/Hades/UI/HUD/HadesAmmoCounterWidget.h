#pragma once

#include "CoreMinimal.h"

#include "Containers/Ticker.h"

#include "Widgets/InventoryEquippedItemWidget.h"

#include "HadesAmmoCounterWidget.generated.h"

class UInventoryEquipmentComponent;
class UModularAutoHideBox;


/**
 * The ammo counter on the HUD: the rounds in the gun in hand, and the rounds left in the inventory to load it with.
 * Its numbers are Inventory Stat Widgets placed in its designer, which the plugin's equipped item widget gives the item in hand: one whose
 * Stats has a Tag Value stat for Item.Stat.Rounds, and a Hades Stat Widget whose Stats has a Custom stat for Item.Stat.SpareRounds. Neither
 * shows for anything but a gun.
 * It comes and goes with the Modular Auto Hide Box around it, which the HUD gives it. The box shows it for a moment when a gun comes into the
 * hand, and when the rounds in it or the rounds left for it change. It also shows for as long as the player aims. A gun carried into a level
 * doesn't count as a change, so by itself it doesn't show the counter. With no gun in hand it's gone at once. The player's Ammo Counter setting
 * can keep it on screen for as long as a gun is in hand, or off it. It never takes clicks, hover or focus.
 */
UCLASS(Abstract)
class HADES_API UHadesAmmoCounterWidget : public UInventoryEquippedItemWidget
{
	GENERATED_BODY()

public:
	UHadesAmmoCounterWidget(const FObjectInitializer& ObjectInitializer);

	/** The box around the counter, which the counter shows and hides from now on. Without one, the counter is always there. */
	void SetBox(UModularAutoHideBox* NewBox);

	/**
	 * Shows the counter for a moment, as a change to the gun's rounds does, such as when the player checks the gun. While it's on screen it only
	 * starts its box's Stay Time again, so it never blinks. Without a gun in hand it shows nothing, nor for a player who turned it off. Called
	 * while the game is paused, when the HUD is hidden, it shows once play carries on.
	 */
	UFUNCTION(BlueprintCallable, Category = "Ammo Counter")
	void ShowCounter();

	/**
	 * Keeps the counter on screen for as long as this is on and a gun is in hand, such as while a tutorial explains it. Turned off, the
	 * counter stays for a moment once more, and then goes.
	 */
	UFUNCTION(BlueprintCallable, Category = "Ammo Counter")
	void SetKeepShown(bool bKeep);

#if WITH_EDITOR
	virtual void ValidateCompiledWidgetTree(const UWidgetTree& BlueprintWidgetTree, class IWidgetCompilerLog& CompileLog) const override;
#endif

protected:
	//~ Begin UUserWidget Interface
	virtual void NativeOnInitialized() override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;
	//~ End UUserWidget Interface

	//~ Begin UInventoryEquippedItemWidget Interface
	virtual void NativeOnRefresh(FInventoryItemHandle Item) override;
	virtual bool ShouldRefreshFor(const FInventoryChangeSet& Changes) const override;
	//~ End UInventoryEquippedItemWidget Interface

private:
	/** Keeps the box shown or hidden, as the gun, the aim and the player's setting say. */
	void UpdateBox();

	/** Whether there's anything to show: only a gun has rounds to count, and a player can turn the counter off. */
	bool CanShow() const;

	/** Looks after the gun and the aim. It comes from the core ticker, as a widget doesn't tick while its box hides it. */
	bool TickCounter(float DeltaTime);

	/** Takes note of the gun in hand, the rounds in it and the rounds left for it. True when any of the three changed. */
	bool NoteGun();

	/** Takes note of whether the player aims. */
	void NoteAim();

	UPROPERTY(Transient)
	TObjectPtr<UModularAutoHideBox> Box;

	FTSTicker::FDelegateHandle CounterTickHandle;

	/** Kept on screen while a gun is in hand, as Set Keep Shown says. */
	bool bKeepShown = false;

	/** The player aims, which keeps it on screen too: that's when they need to know what's left. */
	bool bAiming = false;

	/**
	 * What the counter showed when last noted, to tell a change in it from anything else the inventory reports: the gun in hand, unset for
	 * anything else, and its two numbers. Not noted until the pawn has begun play, so a gun carried into a level doesn't show the counter.
	 */
	FInventoryItemHandle NotedGun;
	int32 NotedLoaded = 0;
	int32 NotedSpare = 0;
	bool bGunNoted = false;

	/** Whose gun was noted. Another pawn's is noted afresh. */
	TWeakObjectPtr<UInventoryEquipmentComponent> NotedEquipment;
};
