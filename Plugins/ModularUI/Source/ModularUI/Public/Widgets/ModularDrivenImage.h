#pragma once

#include "CoreMinimal.h"

#include "Components/Image.h"
#include "Containers/Ticker.h"
#include "Math/RandomStream.h"

#include "ModularDrivenImage.generated.h"

class UMaterialInstanceDynamic;


/**
 * The time a Modular Driven Image gives its material: it runs at a speed that can change without the time jumping, and with irregularity,
 * stalls and surges. Never backwards. Kept apart from the widget so it can be tested.
 */
struct MODULARUI_API FModularDrivenTime
{
	/**
	 * Moves the time on by Delta Time real seconds, at Speed. Irregularity, 0 to 1, makes the pace wander, from nearly stalling to nearly twice
	 * Speed, with sudden surges that fade over about a fifth of a second. Irregularity Rate is how often the pace changes, per second.
	 */
	void Advance(float DeltaTime, float Speed, float Irregularity, float IrregularityRate);

	/** The time it has reached. */
	double Time = 0.0;

	/** The real seconds it has run, which the irregularity follows. */
	double Clock = 0.0;

	/** The surge in progress, 0 to 1, fading. */
	float Surge = 0.0f;

	/** How fast it ran in the last Advance, as a multiple of Speed. */
	float LastPace = 1.0f;

	FRandomStream Random = FRandomStream(0x5EED);
};


namespace ModularUI
{
	/**
	 * Value moved toward Target over Delta Time seconds: it closes in quickly at first and slows as it nears, at Rate per second, never going
	 * past, and arrives once it's too close to tell apart. Rate 0 or less arrives at once.
	 */
	MODULARUI_API float EaseToward(float Value, float Target, float Rate, float DeltaTime);
}


/**
 * An Image whose material is driven over time, such as smoke that drifts calmly or erratically, a flickering warning light, or radio static.
 * Give it a material as its Brush, and it gets a dynamic instance of it.
 * - Time Parameter goes up at Speed, in real time, so it keeps moving behind a paused game's menus. A change of speed never makes the time
 *   jump, so the material changes pace smoothly. Irregularity makes the pace stall and surge.
 * - Set Scalar and Set Color ease any other parameter toward a value, at an Ease Rate, so a change reads as a transition rather than a jump.
 * It runs while it's constructed and visible, and keeps still in the designer.
 */
UCLASS(PrioritizeCategories = ("DrivenImage"), meta = (DisplayName = "Modular Driven Image"))
class MODULARUI_API UModularDrivenImage : public UImage
{
	GENERATED_BODY()

public:
	/** How fast Time Parameter goes up, in its units per real second. The time carries on from where it is, so it never jumps. */
	UFUNCTION(BlueprintCallable, Category = "Driven Image")
	void SetSpeed(float InSpeed);

	UFUNCTION(BlueprintPure, Category = "Driven Image")
	float GetSpeed() const { return Speed; }

	/** How irregular the pace is, from 0, steady at Speed, to 1, stalling and surging. */
	UFUNCTION(BlueprintCallable, Category = "Driven Image")
	void SetIrregularity(float InIrregularity);

	UFUNCTION(BlueprintPure, Category = "Driven Image")
	float GetIrregularity() const { return Irregularity; }

	/** How often the pace changes while it's irregular, per second. */
	UFUNCTION(BlueprintCallable, Category = "Driven Image")
	void SetIrregularityRate(float InIrregularityRate);

	/**
	 * Eases a scalar parameter of the material toward Value, at Ease Rate per second: higher is quicker, and 0 sets it at once. The first time
	 * a parameter is set, it takes the value at once.
	 */
	UFUNCTION(BlueprintCallable, Category = "Driven Image")
	void SetScalar(FName Parameter, float Value, float EaseRate = 0.0f);

	/**
	 * Eases a vector parameter of the material toward Color, such as a tint, at Ease Rate per second: higher is quicker, and 0 sets it at once.
	 * The first time a parameter is set, it takes the color at once.
	 */
	UFUNCTION(BlueprintCallable, Category = "Driven Image")
	void SetColor(FName Parameter, FLinearColor Color, float EaseRate = 0.0f);

	/** Where a parameter given to Set Scalar is now, on its way to its value. 0 for one never set. */
	UFUNCTION(BlueprintPure, Category = "Driven Image")
	float GetScalar(FName Parameter) const;

	/** What Time Parameter is now. */
	UFUNCTION(BlueprintPure, Category = "Driven Image")
	float GetDrivenTime() const { return static_cast<float>(DrivenTime.Time); }

	//~ Begin UVisual Interface
	virtual void ReleaseSlateResources(bool bReleaseChildren) override;
	//~ End UVisual Interface

protected:
	//~ Begin UWidget Interface
	virtual TSharedRef<SWidget> RebuildWidget() override;
	//~ End UWidget Interface

	/** The material's scalar parameter that gets the driven time. None gives it none. */
	UPROPERTY(EditAnywhere, Category = "Driven Image")
	FName TimeParameter = TEXT("Time");

	/** How fast Time Parameter goes up, in its units per real second. */
	UPROPERTY(EditAnywhere, Category = "Driven Image", meta = (ClampMin = "0"))
	float Speed = 1.0f;

	/** How irregular the pace is, from 0, steady at Speed, to 1, wandering from nearly stalling to nearly twice Speed, with sudden surges. */
	UPROPERTY(EditAnywhere, Category = "Driven Image", meta = (ClampMin = "0", ClampMax = "1"))
	float Irregularity = 0.0f;

	/** How often the pace changes while it's irregular, per second: how quickly it wanders, and how often surges come. */
	UPROPERTY(EditAnywhere, Category = "Driven Image", meta = (ClampMin = "0"))
	float IrregularityRate = 1.0f;

private:
	struct FEasedScalar
	{
		float Value = 0.0f;
		float Target = 0.0f;
		float Rate = 0.0f;
		bool bSent = false;
	};

	struct FEasedColor
	{
		FLinearColor Value = FLinearColor::White;
		FLinearColor Target = FLinearColor::White;
		float Rate = 0.0f;
		bool bSent = false;
	};

	/** Moves the time and every eased parameter on, and gives them to the material. */
	bool TickDriven(float DeltaTime);
	void StopTicking();

	FModularDrivenTime DrivenTime;
	TMap<FName, FEasedScalar> Scalars;
	TMap<FName, FEasedColor> Colors;

	/** The material instance the parameters were last given to. */
	TWeakObjectPtr<UMaterialInstanceDynamic> LastMaterial;

	FTSTicker::FDelegateHandle TickerHandle;
	bool bWarnedNoMaterial = false;
};
