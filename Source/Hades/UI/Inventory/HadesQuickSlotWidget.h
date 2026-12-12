#pragma once

#include "CoreMinimal.h"

#include "InventoryUITypes.h"
#include "Widgets/InventoryShortcutWidget.h"

#include "HadesQuickSlotWidget.generated.h"

class UTextBlock;
class UWidgetAnimation;


/**
 * One of the player's quick slots, such as in the HUD: the plugin's shortcut slot, with a gun's rounds and whether its weapon is in hand.
 * Its tile is as big as the weapon's cells, up to two cells wide and one tall, with Item Cell Size set, and one cell while it's empty.
 * While its weapon is in hand, a widget named InHandMarker shows, an animation named InHandAnimation loops, and the slot is drawn over the
 * slots beside it in a Canvas Panel, so the lit look needs no graph.
 * Putting a held item on it, by dropping it or pressing Accept, assigns the item to the slot. Right-click empties it.
 */
UCLASS(Abstract)
class HADES_API UHadesQuickSlotWidget : public UInventoryShortcutWidget
{
	GENERATED_BODY()

public:
	UHadesQuickSlotWidget(const FObjectInitializer& ObjectInitializer);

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
	virtual bool ShouldRefreshFor(const FInventoryChangeSet& Changes) const override;
	//~ End UInventoryShortcutWidget Interface

	/**
	 * The slot's weapon was taken in hand, or put away. For anything In Hand Marker and In Hand Animation can't do: both work without it.
	 */
	UFUNCTION(BlueprintImplementableEvent, Category = "Quick Slot")
	void OnInHandChanged(bool bIsInHand);

	/**
	 * Shown only while the slot's weapon is in hand, such as a lit background and a glow. Hidden, not collapsed, the rest of the time, so
	 * nothing moves. In the designer it shows as it was left. Keep whatever it holds no bigger than the smallest tile, or it makes the tile
	 * bigger: give its images an Image Size of one cell.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Quick Slot", meta = (BindWidgetOptional))
	TObjectPtr<UWidget> InHandMarker;

	/**
	 * Loops while the slot's weapon is in hand, from its start, such as a slow pulse of In Hand Marker's glow. As it stops, everything it
	 * moved goes back to how it was before it played.
	 */
	UPROPERTY(Transient, BlueprintReadOnly, Category = "Quick Slot", meta = (BindWidgetAnimOptional))
	TObjectPtr<UWidgetAnimation> InHandAnimation;

	/** The rounds in a gun on the slot, colored by how full it is. Collapsed for anything else. */
	UPROPERTY(BlueprintReadOnly, Category = "Quick Slot", meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> AmmoText;

	/** The rounds for that gun in the inventory, such as "/30". */
	UPROPERTY(BlueprintReadOnly, Category = "Quick Slot", meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> SpareAmmoText;

	UPROPERTY(EditAnywhere, Category = "Quick Slot")
	FInventoryMeterColors AmmoColors;

private:
	/** Shows In Hand Marker, plays In Hand Animation and draws the slot over the ones beside it, or undoes all three, as In Hand says. */
	void ShowInHand();

	bool bInHand = false;

	/** Its ZOrder in a Canvas Panel is one higher than in the designer, while its weapon is in hand. */
	bool bDrawnOnTop = false;
};
