#pragma once

#include "CoreMinimal.h"

#include "Blueprint/UserWidget.h"

#include "HadesConditionOverlayWidget.generated.h"

class UModularDrivenImage;


/**
 * The low-health look's part on the HUD, over the whole screen: red light leaking in at the edges and blood stains along the border, coming in
 * as health drops and swelling with each beat of the heart of the hero's Condition Component, and a short flare from the side each hit came
 * from. The rest of the look, such as the darkened edges and drained color, is post-processing that the Condition Component blends in itself.
 * Don't place it in a layout: set it as the Condition Component's Overlay Widget Class, and the component puts it on the player's whole
 * screen, under the HUD, so it reaches the edges of a screen of any shape. Overlay Image's material gets three vector parameters, Pulse, Layers
 * and Hit, named and filled as Shaders/ConditionOverlay.ush documents them. The image is collapsed while there is nothing to draw, so a healthy
 * player pays nothing for it, and while the game is paused, as the rest of the HUD is hidden then. It never takes clicks, hover or focus.
 */
UCLASS(Abstract)
class HADES_API UHadesConditionOverlayWidget : public UUserWidget
{
	GENERATED_BODY()

public:
#if WITH_EDITOR
	virtual void ValidateCompiledWidgetTree(const UWidgetTree& BlueprintWidgetTree, class IWidgetCompilerLog& CompileLog) const override;
#endif

protected:
	//~ Begin UUserWidget Interface
	virtual void NativeOnInitialized() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
	//~ End UUserWidget Interface

	/**
	 * The look itself: a Modular Driven Image filling the widget, whose material, such as M_UI_ConditionOverlay, reads Pulse, Layers and Hit as
	 * Shaders/ConditionOverlay.ush says.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Condition", meta = (BindWidgetOptional))
	TObjectPtr<UModularDrivenImage> OverlayImage;

private:
	/** Overlay Image's size on screen, once it has been laid out. */
	FVector2D OverlayImageSize = FVector2D::ZeroVector;
};
