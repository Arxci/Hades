#pragma once

#include "CoreMinimal.h"

#include "Widgets/ModularVitalWidget.h"

#include "HadesConditionWidget.generated.h"

class APawn;
class UHadesConditionComponent;
class UModularDrivenImage;


/**
 * The condition panel of the inventory and the pause menu: the hero's health as a Modular Vital Widget shows it, with the status's name, the
 * meter and the numbers, and behind them a living picture of the condition in Condition Visual: a heart monitor trace beating with the heart
 * of the hero's Condition Component, calm and even at full health, quicker and rougher as health drops, with a burst at each hit, in the
 * status's color.
 * Set Vital to the health definition, such as DA_Vital_Health. Condition Visual's material gets three vector parameters, Heart, Look and Tint,
 * named and filled as Shaders/ConditionMonitor.ush documents them. Without a Condition Component on the pawn, the picture keeps still.
 */
UCLASS(Abstract)
class HADES_API UHadesConditionWidget : public UModularVitalWidget
{
	GENERATED_BODY()

public:
	UHadesConditionWidget(const FObjectInitializer& ObjectInitializer);

protected:
	//~ Begin UUserWidget Interface
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
	//~ End UUserWidget Interface

	//~ Begin UModularVitalWidget Interface
	virtual void NativeOnStatusChanged(FGameplayTag NewStatus, const FModularVitalStatus* Status) override;
	//~ End UModularVitalWidget Interface

	/**
	 * A living picture of the condition, such as a heart monitor trace behind the words: a Modular Driven Image whose material, such as
	 * M_UI_Condition_Monitor, reads Heart, Look and Tint as Shaders/ConditionMonitor.ush says. Optional.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Condition", meta = (BindWidgetOptional))
	TObjectPtr<UModularDrivenImage> ConditionVisual;

private:
	/** Gives Condition Visual the heart, the look and the tint for now. */
	void DriveConditionVisual(const UHadesConditionComponent& Condition);

	/** The pawn the picture last followed, so a new pawn's tint shows at once rather than easing there. */
	TWeakObjectPtr<APawn> ConditionPawn;

	/** The color of the status that showed last, for Tint. It stays while no status shows. */
	FLinearColor ConditionTint = FLinearColor::White;
	bool bHasConditionTint = false;

	/** The next Tint is set at once, such as the first time and on a new pawn. */
	bool bSnapConditionTint = true;

	/** Condition Visual's size on screen, once it has been laid out. */
	FVector2D ConditionVisualSize = FVector2D::ZeroVector;
};
