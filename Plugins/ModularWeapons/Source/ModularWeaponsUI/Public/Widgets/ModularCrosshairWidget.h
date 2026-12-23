#pragma once

#include "CoreMinimal.h"

#include "GameplayEffectTypes.h"

#include "Widgets/ModularWeaponWidgetBase.h"

#include "ModularCrosshairWidget.generated.h"

class SWidget;
class UWidget;


/**
 * A crosshair for the owning player's pawn: a dot, and four lines that open as the weapon's shots stray further. Put it in the middle of the
 * HUD. It follows the player from pawn to pawn. With several weapons out, it goes by the first.
 * It shows by tags, such as only while aiming, or not while aiming down a sight. Its color, its size and whether the dot always
 * shows are for the player's own settings to change. When a player turns it off, set the widget's own Visibility to Collapsed.
 * Every part is optional. Center all of them in the same place, as the widget moves the lines apart itself. What a part has of its own counts on
 * top of that, such as a Render Opacity, an angle, or an animation. Give the images a dark outline, so they can be read against bright and dark
 * places.
 */
UCLASS(Abstract, Blueprintable)
class MODULARWEAPONSUI_API UModularCrosshairWidget : public UModularWeaponWidgetBase
{
	GENERATED_BODY()

public:
	UModularCrosshairWidget(const FObjectInitializer& ObjectInitializer);

#if WITH_EDITOR
	virtual void ValidateCompiledWidgetTree(const UWidgetTree& BlueprintWidgetTree, class IWidgetCompilerLog& CompileLog) const override;
#endif

	/** Tints the crosshair, such as with the player's choice. */
	UFUNCTION(BlueprintCallable, Category = "Crosshair")
	void SetCrosshairColor(FLinearColor NewColor);

	/** Scales the crosshair, such as 1.5 for a player who wants it larger. How far the lines are apart still shows where shots can land. */
	UFUNCTION(BlueprintCallable, Category = "Crosshair")
	void SetCrosshairSize(float NewSize);

	/**
	 * Keeps the Dot shown while the widget is visible, even with empty hands, as a fixed point to look at. That helps some players against motion
	 * sickness.
	 */
	UFUNCTION(BlueprintCallable, Category = "Crosshair")
	void SetAlwaysShowDot(bool bNewAlwaysShowDot);

	/**
	 * Whether the crosshair shows now, or fades in. The dot of Set Always Show Dot doesn't count. While the widget itself is Collapsed or Hidden,
	 * this stays as it was.
	 */
	UFUNCTION(BlueprintPure, Category = "Crosshair")
	bool IsCrosshairShown() const { return bShown; }

protected:
#if WITH_EDITOR
	//~ Begin UWidget Interface
	virtual void OnWidgetRebuilt() override;
	//~ End UWidget Interface
#endif

	//~ Begin UUserWidget Interface
	virtual void NativeConstruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
	//~ End UUserWidget Interface

	/**
	 * How far from the middle of a view a shot that strays this many degrees can land, in pixels. For C++ children, such as one that draws a
	 * circle.
	 */
	static float GetSpreadRadius(float SpreadDegrees, const FMatrix& Projection, float ViewWidth);

	/** The crosshair starts to show or to fade out, such as to play an animation of its own. */
	UFUNCTION(BlueprintImplementableEvent, Category = "Crosshair")
	void OnCrosshairShownChanged(bool bNowShown);

	/**
	 * Tags the pawn and its weapon must have or must not have between them for the crosshair to show while a weapon is out, such as must have
	 * Weapon.Action.Aim to show it only while aiming, or must not have Weapon.Type.Melee. None shows it whenever a weapon is out.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Crosshair")
	FGameplayTagRequirements ShowWhile;

	/** How far each line is from the middle with no spread, in pixels on a screen 1080 high. Spread adds to it, by where shots can land. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Crosshair", meta = (ClampMin = "0"))
	float Gap = 6.0f;

	/** Seconds it takes to show or to go away. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Crosshair", meta = (ClampMin = "0", Units = "s"))
	float FadeTime = 0.1f;

#if WITH_EDITORONLY_DATA
	/** The spread that the designer shows the lines for. */
	UPROPERTY(EditAnywhere, Category = "Crosshair", meta = (ClampMin = "0", Units = "deg"))
	float PreviewSpread = 1.5f;
#endif

	UPROPERTY(BlueprintReadOnly, Category = "Crosshair", meta = (BindWidgetOptional))
	TObjectPtr<UWidget> Dot;

	UPROPERTY(BlueprintReadOnly, Category = "Crosshair", meta = (BindWidgetOptional))
	TObjectPtr<UWidget> TopLine;

	UPROPERTY(BlueprintReadOnly, Category = "Crosshair", meta = (BindWidgetOptional))
	TObjectPtr<UWidget> BottomLine;

	UPROPERTY(BlueprintReadOnly, Category = "Crosshair", meta = (BindWidgetOptional))
	TObjectPtr<UWidget> LeftLine;

	UPROPERTY(BlueprintReadOnly, Category = "Crosshair", meta = (BindWidgetOptional))
	TObjectPtr<UWidget> RightLine;

private:
	/** Moves, scales and fades every part, for shots that can land so many pixels from the middle. */
	void PlaceParts(float SpreadRadius, float ShownOpacity) const;

	/** Does so for one part. The direction is the way it goes from the middle, and zero for the dot, which stays there. */
	void PlacePart(const UWidget* Part, const FVector2f& Direction, float SpreadRadius, float ShownOpacity) const;

	/** How many pixels of the player's screen a part goes as it moves by 1 in a direction. */
	float FindPixelsPerUnit(const SWidget& Part, const FVector2f& Direction) const;

	/** How far from the middle of the player's view a shot can land now, in pixels. */
	float FindSpreadRadius() const;
	bool ShouldShow() const;
	void SetShown(bool bNewShown);

	bool bShown = false;
	bool bAlwaysShowDot = false;
	float Size = 1.0f;

	/** How far it has faded in, from 0 to 1. */
	float ShownFraction = 0.0f;

	/** The spread of the weapon that is out, or was last, so the lines don't close while they fade out. */
	float Spread = 0.0f;
};
