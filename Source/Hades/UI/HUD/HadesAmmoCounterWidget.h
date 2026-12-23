#pragma once

#include "CoreMinimal.h"

#include "Containers/Ticker.h"

#include "ModularUITransition.h"
#include "Widgets/InventoryEquippedItemWidget.h"

#include "HadesAmmoCounterWidget.generated.h"

class UInventoryEquipmentComponent;


/**
 * The ammo counter on the HUD: the rounds in the gun in hand, and the rounds left in the inventory to load it with.
 * Its numbers are Inventory Stat Widgets placed in its designer, which the plugin's equipped item widget gives the item in hand: one whose
 * Stats has a Tag Value stat for Item.Stat.Rounds, and a Hades Stat Widget whose Stats has a Custom stat for Item.Stat.SpareRounds. Neither
 * shows for anything but a gun.
 * The counter is hidden during play. It fades in when a gun comes into the hand, and when the rounds in it or the rounds left for it change,
 * stays for Stay Time, and fades out again. It also shows for as long as the player aims. A gun carried into a level doesn't count as a change,
 * so by itself it doesn't show the counter. With no gun in hand it's hidden at once. The player's Always Show Ammo Counter setting keeps it on
 * screen instead, for as long as a gun is in hand. As it looks in the designer is how it looks while shown. It never takes clicks, hover or
 * focus.
 */
UCLASS(Abstract)
class HADES_API UHadesAmmoCounterWidget : public UInventoryEquippedItemWidget
{
	GENERATED_BODY()

public:
	UHadesAmmoCounterWidget(const FObjectInitializer& ObjectInitializer);

	/**
	 * Shows the counter for Stay Time, as a change to the gun's rounds does, such as when the player checks the gun. While it's on screen it
	 * only starts the stay time again, so it never blinks. Without a gun in hand it shows nothing. Called while the game is paused, when the
	 * HUD is hidden, it shows once play carries on.
	 */
	UFUNCTION(BlueprintCallable, Category = "Ammo Counter")
	void ShowCounter();

	/**
	 * Keeps the counter on screen for as long as this is on and a gun is in hand, such as while a tutorial explains it. Turned off, the
	 * counter stays for Stay Time once more, and then fades out.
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

	/**
	 * How long the counter stays on screen once it has faded in, in seconds, before it fades out. Whatever shows it again meanwhile starts it
	 * again. It doesn't run while the game is paused, while the player aims, or while Set Keep Shown is on. Not used while the player's Always
	 * Show Ammo Counter setting is on. The HUD's Quick Slot Stay Time is the same thing for the quick slots: the two are set apart, and start
	 * out the same.
	 */
	UPROPERTY(EditDefaultsOnly, Category = "Ammo Counter", meta = (ClampMin = "0", Units = "s"))
	float StayTime = 3.0f;

	/** How long the counter takes to fade in, and to fade out, in seconds. 0 shows and hides it at once. */
	UPROPERTY(EditDefaultsOnly, Category = "Ammo Counter", meta = (ClampMin = "0", Units = "s"))
	float FadeTime = 0.2f;

private:
	/**
	 * Fades the counter in and out and counts its stay time down, from the core ticker, as timers and widget ticks stop with the HUD while
	 * the game is paused. Paused, it waits: a change made in a menu shows the counter once play carries on.
	 */
	bool TickCounter(float DeltaTime);

	/** Starts fading the counter in, or out, from however shown it is now. */
	void FadeCounter(bool bIn);

	/** Takes note of the gun in hand, the rounds in it and the rounds left for it. True when any of the three changed. */
	bool NoteGun();

	/** Takes note of whether the player aims. */
	void NoteAim();

	void HandleAlwaysShowChanged(bool bAlwaysShow);

	FModularUITransitionPlayer CounterPlayer;
	FTSTicker::FDelegateHandle CounterTickHandle;

	/** The counter's Render Opacity where it's placed, which it has when fully shown. */
	float CounterOpacity = 1.0f;

	/** Asked to show, and not yet due to go: the stay time left, in seconds, counts down once it has faded in. */
	bool bCounterWanted = false;
	float CounterStayLeft = 0.0f;

	/** Fading in or shown, rather than fading out or hidden. */
	bool bCounterIn = false;

	/** Kept on screen while a gun is in hand, as Set Keep Shown says. */
	bool bKeepShown = false;

	/** The player aims, which keeps it on screen too: that's when they need to know what's left. */
	bool bAiming = false;

	/** The player's Always Show Ammo Counter setting, which keeps it on screen while a gun is in hand too. */
	bool bAlwaysShowCounter = false;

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
