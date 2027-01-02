#pragma once

#include "CoreMinimal.h"

#include "Blueprint/UserWidget.h"
#include "GameplayTagContainer.h"

#include "ModularVitalTypes.h"

#include "ModularVitalWidget.generated.h"

class APawn;
class UModularSegmentedMeter;
class UModularVitalDefinition;
class UModularVitalsComponent;
class UTextBlock;


/**
 * Shows one vital of the owning player's pawn, such as health or stamina: the numbers, the name of the status that shows in its color, and a
 * segmented meter that leaves a trail behind what was just lost.
 * Vital says which vital. As the game runs, the statuses come from the definition the pawn's Vitals Component lists for that vital; in the
 * designer, from Vital's own. The widget follows the player from pawn to pawn.
 * Every part is optional: leave out what the layout doesn't want, such as Value Text to keep exact numbers hidden.
 */
UCLASS(Abstract)
class MODULARVITALSUI_API UModularVitalWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	UModularVitalWidget(const FObjectInitializer& ObjectInitializer);

#if WITH_EDITOR
	virtual void ValidateCompiledWidgetTree(const UWidgetTree& BlueprintWidgetTree, class IWidgetCompilerLog& CompileLog) const override;
	virtual void ValidateCompiledDefaults(class IWidgetCompilerLog& CompileLog) const override;
#endif

	/** The Vitals Component of the pawn it shows. Null while the pawn has none. */
	UFUNCTION(BlueprintPure, Category = "Vital")
	UModularVitalsComponent* GetVitalsComponent() const;

	/** The value it shows. 0 while the pawn doesn't have the vital. */
	UFUNCTION(BlueprintPure, Category = "Vital")
	float GetValue() const { return Value; }

	/** The maximum it shows. 0 while the pawn doesn't have the vital. */
	UFUNCTION(BlueprintPure, Category = "Vital")
	float GetMaxValue() const { return MaxValue; }

	/** The value as a part of the maximum, from 0 to 1. */
	UFUNCTION(BlueprintPure, Category = "Vital")
	float GetFraction() const;

	/** The tag of the status that shows. Empty when none does. */
	UFUNCTION(BlueprintPure, Category = "Vital")
	FGameplayTag GetStatus() const { return CurrentStatus; }

protected:
	//~ Begin UUserWidget Interface
	virtual void NativePreConstruct() override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
	//~ End UUserWidget Interface

	/** For C++ children, at the moments On Value Changed fires. Calls it. */
	virtual void NativeOnValueChanged(float NewValue, float NewMaxValue, float OldValue);

	/** For C++ children, at the moments On Status Changed fires. Status is null when none shows. Calls On Status Changed. */
	virtual void NativeOnStatusChanged(FGameplayTag NewStatus, const FModularVitalStatus* Status);

	/** The value or the maximum changed, including as the widget first shows, when Old Value is New Value. */
	UFUNCTION(BlueprintImplementableEvent, Category = "Vital")
	void OnValueChanged(float NewValue, float NewMaxValue, float OldValue);

	/**
	 * Another status shows, such as to play a sound as stamina runs low, including as the widget first shows. New Status is empty, and Status
	 * has its defaults, when none shows.
	 */
	UFUNCTION(BlueprintImplementableEvent, Category = "Vital")
	void OnStatusChanged(FGameplayTag NewStatus, const FModularVitalStatus& Status);

	/** Which vital it shows, such as DA_Vital_Health. A copy placed in another widget can show another one with the same widget class. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Vital")
	TObjectPtr<const UModularVitalDefinition> Vital;

#if WITH_EDITORONLY_DATA
	/** The fill, from 0 to 1, that the designer shows Vital's statuses for, so their names and colors can be seen while editing them. */
	UPROPERTY(EditAnywhere, Category = "Vital", meta = (ClampMin = "0", ClampMax = "1"))
	float PreviewFraction = 1.0f;
#endif

	/** What Value Text says. {Value} and {Max} are the numbers, rounded up, and {Percent} the value out of 100, such as {Value} / {Max}. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Vital")
	FText ValueFormat;

	/** Tints the Meter's lit segments with the status's Color. Off, they keep the color the Meter has. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Vital")
	bool bTintMeter = true;

	/** The numbers, as Value Format says. Leave it out to keep exact numbers hidden. */
	UPROPERTY(BlueprintReadOnly, Category = "Vital", meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> ValueText;

	/** The status's Display Name, in its Color. */
	UPROPERTY(BlueprintReadOnly, Category = "Vital", meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> StatusText;

	/** The value out of the maximum, such as a row of segments. */
	UPROPERTY(BlueprintReadOnly, Category = "Vital", meta = (BindWidgetOptional))
	TObjectPtr<UModularSegmentedMeter> Meter;

private:
	UFUNCTION()
	void HandlePawnChanged(APawn* OldPawn, APawn* NewPawn);

	UFUNCTION()
	void HandleVitalChanged(UModularVitalsComponent* Component, const FModularVitalChange& Change);

	void BindVitalsComponent(UModularVitalsComponent* NewComponent);
	void UnbindVitalsComponent();

	/** Shows the vital as it is now. Animate leaves a trail on the meter behind what was lost. */
	void Refresh(bool bAnimate);

	/** Shows a status's name and color on Status Text and its color on the Meter. Null clears Status Text. */
	void ApplyStatus(const FModularVitalStatus* Status);

	/** Vital's tag, such as Vital.Health. Empty while Vital is unset. */
	FGameplayTag GetVitalTag() const;

	TWeakObjectPtr<UModularVitalsComponent> VitalsComponent;

	float Value = 0.0f;
	float MaxValue = 0.0f;
	FGameplayTag CurrentStatus;
	int32 StatusIndex = INDEX_NONE;
	bool bShownOnce = false;

	/** The pawn's Vitals Component doesn't have the vital yet, such as before its Begin Play, so the widget looks again each frame. */
	bool bWaitingForVital = false;

	/** The log said so, once its Begin Play was over and it still didn't. */
	bool bLoggedMissingVital = false;
};
