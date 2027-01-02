#pragma once

#include "CoreMinimal.h"

#include "Blueprint/UserWidget.h"
#include "GameplayTagContainer.h"

#include "ModularWorldMarkerWidget.generated.h"

class AActor;
class USceneComponent;
class UWidget;
class UWidgetAnimation;
class UModularWorldMarker;


/** What a world marker does as its anchor nears the edge of the screen, or leaves it. */
UENUM(BlueprintType)
enum class EModularWorldMarkerEdgeMode : uint8
{
	/** Slides off the screen with its anchor. */
	None,
	/** Fades out as its anchor nears the screen edge. */
	Fade,
	/** Pins to the screen edge while its anchor is off screen, including behind the camera. */
	Clamp,
};


/** How a world marker that fades at the screen edge measures the way to it. */
UENUM(BlueprintType)
enum class EModularWorldMarkerEdgeFadeShape : uint8
{
	/** Along an ellipse through the middle of each edge, so it fades sooner toward the corners. */
	Ellipse,
	/** The same distance in from every edge, corners included. */
	Rectangle,
};


/**
 * Drawn over a Modular World Marker by the HUD's Modular World Marker Layer. The marker's owner drives it with state tags, progress and
 * one-shot event tags; subclasses react in the events below, such as showing a button prompt while the player is looking at its thing.
 */
UCLASS(Abstract, PrioritizeCategories = ("WorldMarker|Screen"))
class MODULARUI_API UModularWorldMarkerWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	// Context
	/** Called by the layer when the widget is taken from its pool. Starts hidden, so it fades or animates in. */
	void SetMarker(UModularWorldMarker* InMarker);

	UFUNCTION(BlueprintPure, Category = "World Marker|Context")
	UModularWorldMarker* GetMarker() const { return Marker.Get(); }

	UFUNCTION(BlueprintPure, Category = "World Marker|Context")
	USceneComponent* GetAnchor() const;

	UFUNCTION(BlueprintPure, Category = "World Marker|Context")
	UObject* GetContextObject() const;

	/** The anchor's owner. */
	UFUNCTION(BlueprintPure, Category = "World Marker|Context")
	AActor* GetContextActor() const;

	// State
	UFUNCTION(BlueprintPure, Category = "World Marker|State")
	bool HasStateTag(FGameplayTag Tag) const;

	UFUNCTION(BlueprintPure, Category = "World Marker|State")
	float GetProgress() const;

	// Screen
	float GetMarkerScale() const { return MarkerScale; }
	FVector2D GetAnchorAlignment() const { return AnchorAlignment; }
	FVector2D GetScreenOffset() const { return ScreenOffset; }
	EModularWorldMarkerEdgeMode GetEdgeMode() const { return bForceClamp || bReleasingClamp ? EModularWorldMarkerEdgeMode::Clamp : EdgeMode; }
	const FMargin& GetEdgePadding() const { return EdgePadding; }

	/** NormalizedPosition runs from -1 to 1 between opposite screen edges. */
	void UpdateEdgeFade(const FVector2D& NormalizedPosition);

	/** Angle is in degrees, the way from where the marker is placed to its anchor. 0 points right and 90 points down. */
	void SetClampedToEdge(bool bClamped, float Angle);

	// Visibility
	/** Fades or animates toward shown or hidden. Returns true while the marker should stay on screen. */
	bool UpdateShowHide(bool bShow, float DeltaTime);

protected:
	/** Also called when the widget is reused for another marker, so derive everything from the current marker. */
	virtual void NativeOnContextChanged();
	virtual void NativeOnStateTagChanged(const FGameplayTag& Tag, bool bAdded);
	virtual void NativeOnProgressChanged(float NewProgress);
	virtual void NativeOnEventReceived(const FGameplayTag& EventTag);
	virtual void NativeOnEdgeClampChanged(bool bClamped);

	/** Called as the marker starts to appear or to go, before Fade In Time, Fade Out Time or Show Animation. */
	virtual void NativeOnShowChanged(bool bShow);

	/** While set, the marker clamps to the screen edge whatever its Edge Mode. */
	void SetForceClamp(bool bInForceClamp);

	/**
	 * True while a transition that should finish on screen is playing, such as parts of the widget fading on their own. A marker starting to go
	 * waits for it where it is, its opacity untouched, before it fades or plays Show Animation in reverse; a marker leaving a forced clamp waits
	 * for it before moving off screen, since UMG animations don't advance on widgets that aren't drawn.
	 */
	virtual bool IsTransitionPlaying() const { return false; }

	UFUNCTION(BlueprintImplementableEvent, Category = "World Marker|Context")
	void OnContextChanged();

	UFUNCTION(BlueprintImplementableEvent, Category = "World Marker|State")
	void OnStateTagChanged(FGameplayTag Tag, bool bAdded);

	/** 0 to 1. */
	UFUNCTION(BlueprintImplementableEvent, Category = "World Marker|State")
	void OnProgressChanged(float NewProgress);

	/** A one-shot moment, such as an interaction completing. Arrives before the state changes it causes. */
	UFUNCTION(BlueprintImplementableEvent, Category = "World Marker|Events")
	void OnEventReceived(FGameplayTag EventTag);

	UFUNCTION(BlueprintImplementableEvent, Category = "World Marker|Screen")
	void OnEdgeClampChanged(bool bClamped);

	/** The marker starts to appear or to go, before Fade In Time, Fade Out Time or Show Animation, for parts that show or hide their own way. */
	UFUNCTION(BlueprintImplementableEvent, Category = "World Marker|Visibility")
	void OnShowChanged(bool bShow);

	/** Scales the whole marker while keeping text and images sharp. Edge Padding scales with it, so set that as if this were 1. */
	UPROPERTY(EditDefaultsOnly, Category = "World Marker|Screen", meta = (ClampMin = "0.1"))
	float MarkerScale = 1.0f;

	/**
	 * The point of the widget placed on the anchor, from (0, 0) at the top left to (1, 1) at the bottom right. (0.5, 1) suits markers that
	 * point down at their anchor.
	 */
	UPROPERTY(EditDefaultsOnly, Category = "World Marker|Screen")
	FVector2D AnchorAlignment = FVector2D(0.5, 0.5);

	/** Moves the marker from its anchor on screen, in pixels, such as up above what it points at. Positive Y is down. */
	UPROPERTY(EditDefaultsOnly, Category = "World Marker|Screen")
	FVector2D ScreenOffset = FVector2D::ZeroVector;

	/** What the marker does as its anchor nears the edge of the screen: None slides off with it, Fade fades out, and Clamp stays at the edge. */
	UPROPERTY(EditDefaultsOnly, Category = "World Marker|Screen")
	EModularWorldMarkerEdgeMode EdgeMode = EModularWorldMarkerEdgeMode::None;

	/** Distance from the screen center, measured by Edge Fade Shape. 1 is the middle of each screen edge; with Ellipse, the corners are past 1. */
	UPROPERTY(EditDefaultsOnly, Category = "World Marker|Screen", meta = (EditCondition = "EdgeMode == EModularWorldMarkerEdgeMode::Fade", EditConditionHides, ClampMin = "0"))
	float EdgeFadeStart = 0.6f;

	/** Where the fade that begins at Edge Fade Start is over and the marker is gone, measured the same way. */
	UPROPERTY(EditDefaultsOnly, Category = "World Marker|Screen", meta = (EditCondition = "EdgeMode == EModularWorldMarkerEdgeMode::Fade", EditConditionHides, ClampMin = "0"))
	float EdgeFadeEnd = 0.95f;

	/** Ellipse fades sooner toward the corners; Rectangle fades the same distance in from every edge, corners included. */
	UPROPERTY(EditDefaultsOnly, Category = "World Marker|Screen", meta = (EditCondition = "EdgeMode == EModularWorldMarkerEdgeMode::Fade", EditConditionHides))
	EModularWorldMarkerEdgeFadeShape EdgeFadeShape = EModularWorldMarkerEdgeFadeShape::Ellipse;

	/**
	 * Distance kept between the anchor point and each screen edge while clamped. Give a side more room when more of the marker's visible
	 * content is on that side of the anchor.
	 */
	UPROPERTY(EditDefaultsOnly, Category = "World Marker|Screen")
	FMargin EdgePadding = FMargin(48.0f);

	/** How long the marker takes to fade in as it appears. Show Animation plays in place of both fades. */
	UPROPERTY(EditDefaultsOnly, Category = "World Marker|Visibility", meta = (ClampMin = "0", Units = "s"))
	float FadeInTime = 0.15f;

	/** Also how long a marker takes to fade out at the screen edge when its forced clamp ends. */
	UPROPERTY(EditDefaultsOnly, Category = "World Marker|Visibility", meta = (ClampMin = "0", Units = "s"))
	float FadeOutTime = 0.2f;

	/** Played forward when the marker appears and in reverse when it disappears, in place of the fades. */
	UPROPERTY(Transient, BlueprintReadOnly, Category = "World Marker|Visibility", meta = (BindWidgetAnimOptional))
	TObjectPtr<UWidgetAnimation> ShowAnimation;

	/**
	 * Shown while clamped, rotated around its own center to point at the anchor: the way from where the marker is placed, its anchor point
	 * moved by Screen Offset, to the anchor. Draw it as it looks on screen, pointing down.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "World Marker|Screen", meta = (BindWidgetOptional))
	TObjectPtr<UWidget> EdgeArrow;

	/** Keeps Edge Arrow visible while the marker is on screen, pointing down, instead of only while clamped. */
	UPROPERTY(EditDefaultsOnly, Category = "World Marker|Screen")
	bool bShowEdgeArrowOnScreen = false;

private:
	friend class UModularWorldMarker;

	void ApplyOpacity();
	void ResetEdgeState();
	void UpdateClampRelease(float DeltaTime);

	TWeakObjectPtr<UModularWorldMarker> Marker;

	float VisibilityAlpha = 0.0f;
	/** Whether the layer last asked for it shown. */
	bool bShouldShow = false;
	/** Asked to go while Is Transition Playing, so it waits where it is. */
	bool bHideWaiting = false;
	/** Whether Show Animation was last played forward. */
	bool bShownByAnimation = false;
	float EdgeAlpha = 1.0f;
	bool bClampedToEdge = false;
	bool bForceClamp = false;
	bool bReleasingClamp = false;
};


namespace ModularUI
{
	/**
	 * Moves a point given as its offset from the screen center back toward the center until it's Padding inside a screen of Half Size, the
	 * padding of the sides it's toward. Returns true when it was further out and has moved.
	 */
	MODULARUI_API bool PinToScreenEdge(FVector2D& FromCenter, const FVector2D& HalfSize, const FMargin& Padding);

	/** In degrees, 0 pointing right and 90 down: the way from From to To, or the way of Fallback when the two are too close to tell. */
	MODULARUI_API float GetEdgeArrowAngle(const FVector2D& From, const FVector2D& To, const FVector2D& Fallback);

	/** How far a point is from the screen center, from its position running -1 to 1 between opposite edges: 1 at the middle of each edge. */
	MODULARUI_API float GetEdgeFadeDistance(const FVector2D& NormalizedPosition, EModularWorldMarkerEdgeFadeShape Shape);
}
