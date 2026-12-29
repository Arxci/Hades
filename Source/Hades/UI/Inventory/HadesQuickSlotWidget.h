#pragma once

#include "CoreMinimal.h"

#include "Widgets/InventoryShortcutWidget.h"

#include "HadesQuickSlotWidget.generated.h"

class UWidgetAnimation;


/**
 * One of the player's quick slots, such as a row in the HUD with the slot's key and its weapon's name and rounds: the plugin's shortcut slot,
 * with whether its weapon is in hand.
 * While its weapon is in hand, a widget named InHandMarker shows and an animation named InHandAnimation loops, so the lit look needs no graph.
 * Putting a held item on it, by dropping it or pressing Accept, assigns the item to the slot. Right-click empties it.
 */
UCLASS(Abstract)
class HADES_API UHadesQuickSlotWidget : public UInventoryShortcutWidget
{
	GENERATED_BODY()

public:
#if WITH_EDITOR
	virtual void ValidateCompiledWidgetTree(const UWidgetTree& BlueprintWidgetTree, class IWidgetCompilerLog& CompileLog) const override;
#endif

protected:
	//~ Begin UUserWidget Interface
	virtual void NativeDestruct() override;
	//~ End UUserWidget Interface

	//~ Begin UInventoryShortcutWidget Interface
	virtual void NativeOnRefresh(FInventoryItemHandle Item) override;
	virtual void NativeOnAssignRefused(FInventoryItemHandle Item) override;
	//~ End UInventoryShortcutWidget Interface

	/**
	 * The slot's weapon was taken in hand, or put away. For anything In Hand Marker and In Hand Animation can't do, such as dark words while the
	 * light marker is behind them: both work without it. It also fires with false as a slot whose weapon is in hand leaves the screen, so
	 * whatever it changed on true is put back on a HUD that's shown again.
	 */
	UFUNCTION(BlueprintImplementableEvent, Category = "Quick Slot")
	void OnInHandChanged(bool bIsInHand);

	/**
	 * Shown only while the slot's weapon is in hand, such as a lit background and a glow. Hidden, not collapsed, the rest of the time, so
	 * nothing moves. In the designer it shows as it was left. Give its images an Image Size no bigger than the slot, or they make the slot
	 * bigger.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Quick Slot", meta = (BindWidgetOptional))
	TObjectPtr<UWidget> InHandMarker;

	/**
	 * Loops while the slot's weapon is in hand, from its start, such as a slow pulse of In Hand Marker's glow. As it stops, everything it
	 * moved goes back to how it was before it played.
	 */
	UPROPERTY(Transient, BlueprintReadOnly, Category = "Quick Slot", meta = (BindWidgetAnimOptional))
	TObjectPtr<UWidgetAnimation> InHandAnimation;

private:
	/** Shows In Hand Marker and plays In Hand Animation, or undoes both, as In Hand says. */
	void ShowInHand();

	bool bInHand = false;
};
