#pragma once

#include "CoreMinimal.h"

#include "Blueprint/UserWidget.h"
#include "Styling/SlateBrush.h"

#include "HadesQuickSlotPadWidget.generated.h"

class APawn;
class UHadesQuickSlotComponent;
class UImage;
class UTexture2D;


/**
 * The D-pad in the middle of the quick slots: one image that shows which slot's weapon is in hand, by the arm it lights.
 * Pad Image as it's laid out in the designer is the plain look, shown while the hands are empty, and while the weapon in hand is on no
 * slot. Slot Textures, in Class Defaults, holds the look for each slot.
 * It reads the Hades Quick Slot Component of the owning player's pawn by itself, so the same widget serves the HUD and Register
 * Shortcut's overlay, and needs nothing set where it's placed.
 */
UCLASS(Abstract)
class HADES_API UHadesQuickSlotPadWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	UHadesQuickSlotPadWidget(const FObjectInitializer& ObjectInitializer);

#if WITH_EDITOR
	virtual void ValidateCompiledWidgetTree(const UWidgetTree& BlueprintWidgetTree, class IWidgetCompilerLog& CompileLog) const override;
#endif

protected:
	//~ Begin UUserWidget Interface
	virtual void NativeOnInitialized() override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;
	//~ End UUserWidget Interface

	/** The D-pad. The image it has in the designer is the plain look, and its size and tint there are kept for every look. */
	UPROPERTY(BlueprintReadOnly, Category = "Quick Slot Pad", meta = (BindWidgetOptional))
	TObjectPtr<UImage> PadImage;

	/**
	 * The D-pad with one arm lit, for each quick slot in slot order: the first is shown while slot 1's weapon is in hand, so it lights the
	 * arm pointing at slot 1, the second is for slot 2, and so on for every slot. A slot without a texture shows the plain look.
	 */
	UPROPERTY(EditDefaultsOnly, Category = "Quick Slot Pad")
	TArray<TObjectPtr<UTexture2D>> SlotTextures;

private:
	UFUNCTION()
	void HandlePawnChanged(APawn* OldPawn, APawn* NewPawn);

	UFUNCTION()
	void HandleQuickSlotsChanged();

	/** Listens to the quick slots of Pawn, rather than those it listened to, and shows what they say. */
	void BindQuickSlots(APawn* Pawn);

	/** Shows the look of the slot whose weapon is in hand, or the plain look. */
	void Refresh();

	TWeakObjectPtr<UHadesQuickSlotComponent> QuickSlots;

	/** Pad Image's brush in the designer: the plain look. */
	FSlateBrush PlainBrush;
};
