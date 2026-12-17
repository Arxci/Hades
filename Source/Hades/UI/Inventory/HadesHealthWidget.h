#pragma once

#include "CoreMinimal.h"

#include "Blueprint/UserWidget.h"
#include "Curves/CurveFloat.h"

#include "HadesHealthWidget.generated.h"

class APawn;
class UAbilitySystemComponent;
class UModularDrivenImage;
class UModularSegmentedMeter;
class UTextBlock;
struct FOnAttributeChangeData;


/** How the player's condition reads at some health, such as Wounded below 60%. */
USTRUCT(BlueprintType)
struct FHadesHealthStatus
{
	GENERATED_BODY()

	/** Shown while health is at least this part of Max Health, from 0 to 1, unless a status with a higher Min Fraction is also met. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Health", meta = (ClampMin = "0", ClampMax = "1"))
	float MinFraction = 0.0f;

	/** What Status Text says, such as Stable. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Health")
	FText Label;

	/** Tints Status Text, the Meter's lit segments and the Condition Visual. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Health")
	FLinearColor Color = FLinearColor::White;

	/**
	 * How fast the heart beats, in beats per minute: the Condition Visual's Beat swells and brightens it on each beat, and On Heartbeat fires,
	 * such as for a heartbeat sound. 0 keeps it still.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Health", meta = (ClampMin = "0", ClampMax = "240"))
	float BeatsPerMinute = 60.0f;
};


/**
 * The player's condition, read from Modular Health Set on the owning player's pawn, such as in the inventory: a word for how hurt they are, a
 * segmented meter that leaves a trail behind what was just lost, and a living picture of the condition: smoke that drifts calmly at full
 * health and grows erratic as health drops. The word, the meter and the picture all say the same thing, so it reads without telling colors
 * apart.
 * Statuses, set in the widget's Class Defaults, decides the words, colors and heart rates. The heart grows uneven as health drops, with beats
 * early, late, skipped and doubled.
 * Every part is optional: leave out what the layout doesn't want, such as Value Text to keep exact numbers hidden. Everything moves in real
 * time, so it keeps moving behind a paused game's menus.
 */
UCLASS(Abstract)
class HADES_API UHadesHealthWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	UHadesHealthWidget(const FObjectInitializer& ObjectInitializer);

	UFUNCTION(BlueprintPure, Category = "Health")
	float GetHealth() const { return Health; }

	UFUNCTION(BlueprintPure, Category = "Health")
	float GetMaxHealth() const { return MaxHealth; }

	/** Health as a part of Max Health, from 0 to 1. */
	UFUNCTION(BlueprintPure, Category = "Health")
	float GetHealthFraction() const;

	/** Which of Statuses shows; -1 while the pawn has no health. */
	UFUNCTION(BlueprintPure, Category = "Health")
	int32 GetStatusIndex() const { return StatusIndex; }

	/** How agitated the condition is now, from 0, calm, to 1, erratic: Agitation By Health, eased toward as health changes. */
	UFUNCTION(BlueprintPure, Category = "Health")
	float GetAgitation() const { return Agitation; }

	/** Replaces Statuses while the game runs, such as for a story moment, and shows them at once. */
	UFUNCTION(BlueprintCallable, Category = "Health")
	void SetStatuses(const TArray<FHadesHealthStatus>& InStatuses);

protected:
	//~ Begin UUserWidget Interface
	virtual void NativeOnInitialized() override;
	virtual void NativePreConstruct() override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
	//~ End UUserWidget Interface

	/** Health or Max Health changed, including as the widget first shows, when Old Health is Health. */
	UFUNCTION(BlueprintImplementableEvent, Category = "Health")
	void OnHealthChanged(float NewHealth, float NewMaxHealth, float OldHealth);

	/** Another of Statuses shows, such as to play a sting as the player becomes Critical. Index is -1 while the pawn has no health. */
	UFUNCTION(BlueprintImplementableEvent, Category = "Health")
	void OnStatusChanged(int32 NewStatusIndex, const FHadesHealthStatus& Status);

	/** The heart beat, such as for a faint heartbeat sound while Critical. Not for a skipped beat. */
	UFUNCTION(BlueprintImplementableEvent, Category = "Health")
	void OnHeartbeat(float BeatsPerMinute);

	/** Which status shows at a part of Max Health: the one with the highest Min Fraction it meets. */
	UFUNCTION(BlueprintNativeEvent, Category = "Health")
	int32 FindStatus(float HealthFraction) const;

	/**
	 * The words, colors and heart rates for each level of health. Set them in the widget's Class Defaults: every copy of the widget placed in
	 * another widget uses its class's, even one saved with statuses of its own. The designer shows the one Preview Health Fraction meets.
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Health", meta = (TitleProperty = "{Label} from {MinFraction}"))
	TArray<FHadesHealthStatus> Statuses;

#if WITH_EDITORONLY_DATA
	/** The health, as a part of Max Health, that the designer shows Statuses for, so their words and colors can be seen while editing them. */
	UPROPERTY(EditAnywhere, Category = "Health", meta = (ClampMin = "0", ClampMax = "1"))
	float PreviewHealthFraction = 1.0f;
#endif

	/** What Value Text says. {Health} and {MaxHealth} are the numbers, rounded up, and {Percent} health out of 100. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Health")
	FText ValueFormat;

	/** Tints the Meter's lit segments with the status's color. Off, they keep the color the Meter has. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Health")
	bool bTintMeter = true;

	/**
	 * How agitated the Condition Visual is at each part of Max Health: health from 0 to 1 along, agitation from 0, calm, to 1, erratic, up.
	 * Agitation speeds the visual's time, makes its pace stall and surge, and makes the heart uneven; the material can use it for anything else,
	 * such as finer, torn detail. By default nearly calm at full health, rising steeply as health drops, erratic below 8%.
	 */
	UPROPERTY(EditAnywhere, Category = "Health|Condition Visual")
	FRuntimeFloatCurve AgitationByHealth;

	/**
	 * The Condition Visual's Shape at each part of Max Health: health from 0 to 1 along, Shape up, such as 0 for one look and 1 for another, the
	 * material blending between them. By default 0 above 80% health, rising to 1 by 20%. Make it 0 everywhere, or 1 everywhere, to keep one look.
	 */
	UPROPERTY(EditAnywhere, Category = "Health|Condition Visual")
	FRuntimeFloatCurve ShapeByHealth;

	/** How quickly agitation and shape follow a change of health, per second: higher is quicker. 0 follows at once. */
	UPROPERTY(EditAnywhere, Category = "Health|Condition Visual", meta = (ClampMin = "0"))
	float ConditionEaseRate = 1.6f;

	/** How quickly the Condition Visual's tint follows the status's Color, per second: higher is quicker. 0 follows at once. */
	UPROPERTY(EditAnywhere, Category = "Health|Condition Visual", meta = (ClampMin = "0"))
	float TintEaseRate = 4.0f;

	/** How long the flare on each loss of health takes to fade: the visual brighter, faster and briefly more agitated. 0 gives no flare. */
	UPROPERTY(EditAnywhere, Category = "Health|Condition Visual", meta = (ClampMin = "0", Units = "s"))
	float FlareFadeTime = 0.45f;

	/** How fast the Condition Visual's time runs while calm, in its material's units per second. A full flare adds one and a half times this. */
	UPROPERTY(EditAnywhere, Category = "Health|Condition Visual", meta = (ClampMin = "0"))
	float CalmSpeed = 0.3f;

	/** How fast the Condition Visual's time runs at full agitation, in its material's units per second. */
	UPROPERTY(EditAnywhere, Category = "Health|Condition Visual", meta = (ClampMin = "0"))
	float AgitatedSpeed = 0.78f;

	/** The Condition Visual's material parameter for agitation, from 0 to 1. */
	UPROPERTY(EditAnywhere, Category = "Health|Condition Visual|Parameters")
	FName AgitationParameter = TEXT("Agitation");

	/** The parameter for the heartbeat's brightness, from 0 between beats to 1 at a beat's peak. */
	UPROPERTY(EditAnywhere, Category = "Health|Condition Visual|Parameters")
	FName BeatParameter = TEXT("Beat");

	/** The parameter for the flare after a loss of health, 1 at the loss, fading to 0. */
	UPROPERTY(EditAnywhere, Category = "Health|Condition Visual|Parameters")
	FName FlareParameter = TEXT("Flare");

	/** The parameter for Shape By Health. */
	UPROPERTY(EditAnywhere, Category = "Health|Condition Visual|Parameters")
	FName ShapeParameter = TEXT("Shape");

	/** The vector parameter for the status's Color. */
	UPROPERTY(EditAnywhere, Category = "Health|Condition Visual|Parameters")
	FName TintParameter = TEXT("Tint");

	/** The status's Label, in its color. */
	UPROPERTY(BlueprintReadOnly, Category = "Health", meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> StatusText;

	/** Health out of Max Health, such as a row of segments. */
	UPROPERTY(BlueprintReadOnly, Category = "Health", meta = (BindWidgetOptional))
	TObjectPtr<UModularSegmentedMeter> Meter;

	/**
	 * A living picture of the condition, such as smoke behind Label and Status Text: a Modular Driven Image whose material reads its Time,
	 * which runs faster and more irregularly with agitation, and the parameters under Condition Visual: agitation, the heartbeat, the flare
	 * after a loss, Shape By Health, and the status's Color, eased.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Health", meta = (BindWidgetOptional))
	TObjectPtr<UModularDrivenImage> ConditionVisual;

	/** The numbers, as Value Format says. Leave it out to keep exact health hidden. */
	UPROPERTY(BlueprintReadOnly, Category = "Health", meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> ValueText;

private:
	UFUNCTION()
	void HandlePawnChanged(APawn* OldPawn, APawn* NewPawn);

	void HandleAttributeChanged(const FOnAttributeChangeData& Data);

	void BindAbilitySystem(UAbilitySystemComponent* NewAbilitySystem);
	void UnbindAbilitySystem();

	/** Shows health as it is now. Animate leaves a trail on the meter behind what was lost. */
	void Refresh(bool bAnimate);

	/** Shows a status's word and color on Status Text and its color on the Meter. Null clears Status Text. */
	void ApplyStatus(const FHadesHealthStatus* Status);

	/** A heartbeat's brightness at a point of its cycle, from 0 to 1: a strong beat, then a weaker one just after it. */
	static float GetBeatIntensity(float Phase);

	/** Moves the heart on, uneven as agitation says, and its brightness now, from 0 to 1. */
	float TickHeart(float DeltaTime, const FHadesHealthStatus* Status);

	/** Gives the Condition Visual its speed, irregularity and parameters for now. */
	void DriveConditionVisual(const FHadesHealthStatus* Status, float BeatIntensity);

	TWeakObjectPtr<UAbilitySystemComponent> AbilitySystem;
	FDelegateHandle HealthChangedHandle;
	FDelegateHandle MaxHealthChangedHandle;

	float Health = 0.0f;
	float MaxHealth = 0.0f;
	int32 StatusIndex = INDEX_NONE;
	bool bShownOnce = false;

	/** Where the heart is in its cycle, from 0 to 1. */
	float BeatPhase = 0.0f;

	/** How much longer than its status's rate this beat lasts: uneven as agitation rises. */
	float BeatStretch = 1.0f;

	/** The coming beat is skipped, or followed by an extra one, as happens more as agitation rises. Decided half a beat early. */
	bool bSkipBeat = false;
	bool bExtraBeat = false;

	float Agitation = 0.0f;

	/** The flare after a loss of health, 1 at the loss, fading to 0. */
	float Flare = 0.0f;

	/** Health shows as it is, rather than easing there, such as as the widget first shows or the pawn changes. */
	bool bSnapCondition = true;
};
