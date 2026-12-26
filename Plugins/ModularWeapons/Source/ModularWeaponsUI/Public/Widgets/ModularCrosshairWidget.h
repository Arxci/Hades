#pragma once

#include "CoreMinimal.h"

#include "GameplayEffectTypes.h"
#include "Kismet/KismetMathLibrary.h"

#include "Widgets/ModularWeaponWidgetBase.h"

#include "ModularCrosshairWidget.generated.h"

class SWidget;
class UImage;
class UMaterialInterface;
class UWidget;


/**
 * A crosshair for the owning player's pawn, which opens as the weapon's shots stray further. Put it in the middle of the HUD. It follows the
 * player from pawn to pawn. With several weapons out, it goes by the first.
 * Make it from a dot and four lines, or from one Image named Reticle, whose material can draw any shape. Every part is optional. Center all of
 * them in the same place, as the widget moves the lines apart itself. What a part has of its own counts on top of that, such as a Render Opacity,
 * an angle, or an animation. Give it a dark outline, so it can be read against bright and dark places.
 * It shows by tags, such as only while aiming, or not while aiming down a sight. For a crosshair of its own for each kind of weapon, place one for
 * each, and give each the tag of its weapon under Show While. Its color, its size and its dot are for the player's own settings to change. When a
 * player turns it off, set the widget's own Visibility to Collapsed.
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
	 * Keeps the widget named Dot shown while the crosshair is visible, even with empty hands, as a fixed point to look at. That helps some players
	 * against motion sickness. A dot that a Reticle draws comes and goes with it.
	 */
	UFUNCTION(BlueprintCallable, Category = "Crosshair")
	void SetAlwaysShowDot(bool bNewAlwaysShowDot);

	/**
	 * Whether the crosshair has a dot, such as off for a player who doesn't want one. It's for the widget named Dot, which then stays away with Set
	 * Always Show Dot too, and for a dot that a Reticle draws.
	 */
	UFUNCTION(BlueprintCallable, Category = "Crosshair")
	void SetShowDot(bool bNewShowDot);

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
	virtual void NativePreConstruct() override;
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

	/**
	 * What the Reticle shows here, such as another material for each kind of weapon. Empty leaves it the one that it has in the designer.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Crosshair", meta = (DesignerRebuild))
	TObjectPtr<UMaterialInterface> ReticleMaterial;

	/**
	 * Seconds until the Reticle shows that the weapon got as accurate as it gets, such as 0.1 to let it snap together. It lets go at once, such as
	 * with the next shot. 0 shows it at once too.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Crosshair", meta = (ClampMin = "0", Units = "s"))
	float FocusTime = 0.0f;

	/**
	 * Shows the spread as a camera with this Field of View would, whatever the player's camera shows now. So the crosshair stays as it is while the
	 * camera zooms in. 0 goes by the player's camera, so the crosshair always shows where shots can land.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Crosshair", meta = (ClampMin = "0", ClampMax = "170", Units = "deg"))
	float ViewAngle = 0.0f;

	/** Seconds it takes to show or to go away. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Crosshair", meta = (ClampMin = "0", Units = "s"))
	float FadeTime = 0.1f;

	/**
	 * How it speeds up and slows down as it fades in: Linear keeps one pace, and Ease Out starts quick and settles. It fades out the same way
	 * backwards.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Crosshair")
	TEnumAsByte<EEasingFunc::Type> FadeEasing = EEasingFunc::Linear;

#if WITH_EDITORONLY_DATA
	/** The spread that the designer shows the lines for. A Reticle shows its material there as it is. */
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

	/**
	 * An Image whose material draws the crosshair, such as a ring or two arcs. The material gets these Scalar Parameters all the time:
	 * Spread is how far from the middle shots can land, as a part of the image's width. 0.5 is its edge.
	 * Focus is 1 while the weapon is as accurate as it gets, and 0 otherwise. Focus Time is how long it takes from 0 to 1.
	 * Dot is 1 while the crosshair has a dot, and 0 without one, as Set Show Dot says.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Crosshair", meta = (BindWidgetOptional))
	TObjectPtr<UImage> Reticle;

private:
	/** Moves, scales and fades every part, for shots that can land so many pixels from the middle. */
	void PlaceParts(float Radius, float ShownOpacity) const;

	/** Does so for one part. The direction is the way it goes from the middle, and zero for what stays there, such as the dot. */
	void PlacePart(const UWidget* Part, const FVector2f& Direction, float Radius, float ShownOpacity) const;

	/** Tells the Reticle's material what to draw. */
	void DrawReticle(float Radius) const;

	/** How many pixels of the player's screen a part goes as it moves by 1 in a direction. */
	float FindPixelsPerUnit(const SWidget& Part, const FVector2f& Direction) const;

	/** How far from the middle of the player's view a shot that strays this many degrees can land, in pixels. */
	float FindSpreadRadius(float SpreadDegrees) const;
	bool ShouldShow() const;
	void SetShown(bool bNewShown);

	bool bShown = false;
	bool bAlwaysShowDot = false;
	bool bShowDot = true;
	float Size = 1.0f;

	/** How far it has faded in, from 0 to 1. */
	float ShownFraction = 0.0f;

	/** How far from the middle shots can land, in pixels, and how focused the Reticle is, from 0 to 1. Both stay as they were last while it fades out. */
	float SpreadRadius = 0.0f;
	float FocusFraction = 0.0f;
};
