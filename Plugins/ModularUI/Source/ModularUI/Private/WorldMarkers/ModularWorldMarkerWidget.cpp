#include "WorldMarkers/ModularWorldMarkerWidget.h"

#include "Animation/WidgetAnimation.h"
#include "Components/SceneComponent.h"
#include "Components/Widget.h"

#include "WorldMarkers/ModularWorldMarker.h"

// Context
void UModularWorldMarkerWidget::SetMarker(UModularWorldMarker* InMarker)
{
	Marker = InMarker;

	StopAnimation(ShowAnimation);
	VisibilityAlpha = 0.0f;
	bShouldShow = false;
	bHideWaiting = false;
	bShownByAnimation = false;
	bForceClamp = false;
	bReleasingClamp = false;
	ResetEdgeState();

	NativeOnContextChanged();
}

USceneComponent* UModularWorldMarkerWidget::GetAnchor() const
{
	return Marker.IsValid() ? Marker->GetAnchor() : nullptr;
}

UObject* UModularWorldMarkerWidget::GetContextObject() const
{
	return Marker.IsValid() ? Marker->GetContextObject() : nullptr;
}

AActor* UModularWorldMarkerWidget::GetContextActor() const
{
	const USceneComponent* Anchor = GetAnchor();
	return Anchor ? Anchor->GetOwner() : nullptr;
}

void UModularWorldMarkerWidget::NativeOnContextChanged()
{
	OnContextChanged();
}

// State
bool UModularWorldMarkerWidget::HasStateTag(FGameplayTag Tag) const
{
	return Marker.IsValid() && Marker->HasStateTag(Tag);
}

float UModularWorldMarkerWidget::GetProgress() const
{
	return Marker.IsValid() ? Marker->GetProgress() : 0.0f;
}

void UModularWorldMarkerWidget::NativeOnStateTagChanged(const FGameplayTag& Tag, bool bAdded)
{
	OnStateTagChanged(Tag, bAdded);
}

void UModularWorldMarkerWidget::NativeOnProgressChanged(float NewProgress)
{
	OnProgressChanged(NewProgress);
}

// Events
void UModularWorldMarkerWidget::NativeOnEventReceived(const FGameplayTag& EventTag)
{
	OnEventReceived(EventTag);
}

// Screen
void UModularWorldMarkerWidget::UpdateEdgeFade(const FVector2D& NormalizedPosition)
{
	const float NewEdgeAlpha = 1.0f - FMath::SmoothStep(EdgeFadeStart, EdgeFadeEnd, ModularUI::GetEdgeFadeDistance(NormalizedPosition, EdgeFadeShape));
	if (EdgeAlpha != NewEdgeAlpha)
	{
		EdgeAlpha = NewEdgeAlpha;
		ApplyOpacity();
	}
}

void UModularWorldMarkerWidget::SetClampedToEdge(bool bClamped, float Angle)
{
	if (EdgeArrow)
	{
		// The arrow is drawn pointing down, which is 90 degrees.
		EdgeArrow->SetRenderTransformAngle(bClamped ? Angle - 90.0f : 0.0f);
		EdgeArrow->SetVisibility(bClamped || bShowEdgeArrowOnScreen ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	}

	if (bClampedToEdge != bClamped)
	{
		bClampedToEdge = bClamped;
		NativeOnEdgeClampChanged(bClamped);
	}
}

void UModularWorldMarkerWidget::NativeOnEdgeClampChanged(bool bClamped)
{
	OnEdgeClampChanged(bClamped);
}

void UModularWorldMarkerWidget::SetForceClamp(bool bInForceClamp)
{
	const EModularWorldMarkerEdgeMode OldEdgeMode = GetEdgeMode();
	const bool bCancelsRelease = bReleasingClamp && bInForceClamp;
	bForceClamp = bInForceClamp;
	// Released while clamped, the marker fades out at the edge instead of jumping to its off-screen anchor.
	bReleasingClamp = !bInForceClamp && bClampedToEdge;

	if (GetEdgeMode() != OldEdgeMode)
	{
		ResetEdgeState();
	}
	else if (bCancelsRelease)
	{
		EdgeAlpha = 1.0f;
		ApplyOpacity();
	}
}

void UModularWorldMarkerWidget::ResetEdgeState()
{
	EdgeAlpha = 1.0f;
	ApplyOpacity();
	SetClampedToEdge(false, 0.0f);
}

void UModularWorldMarkerWidget::UpdateClampRelease(float DeltaTime)
{
	EdgeAlpha = FadeOutTime > 0.0f ? FMath::FInterpConstantTo(EdgeAlpha, 0.0f, DeltaTime, 1.0f / FadeOutTime) : 0.0f;
	ApplyOpacity();

	if (!bClampedToEdge || (EdgeAlpha == 0.0f && !IsTransitionPlaying()))
	{
		bReleasingClamp = false;
		ResetEdgeState();
	}
}

// Visibility
bool UModularWorldMarkerWidget::UpdateShowHide(bool bShow, float DeltaTime)
{
	if (bReleasingClamp)
	{
		UpdateClampRelease(DeltaTime);
	}

	if (bShow != bShouldShow)
	{
		bShouldShow = bShow;
		bHideWaiting = !bShow;
		NativeOnShowChanged(bShow);
	}

	// Starting to go, it waits where it is for a transition that should finish on screen, such as parts of the widget fading on their own.
	if (bHideWaiting && !IsTransitionPlaying())
	{
		bHideWaiting = false;
	}
	if (bHideWaiting)
	{
		return true;
	}

	bool bShowing;
	float NewVisibilityAlpha;
	if (ShowAnimation)
	{
		// An animation started here can apply its first frame on the next tick, so stay transparent until it has.
		const bool bStartingFromHidden = bShow && !bShownByAnimation && VisibilityAlpha == 0.0f;
		if (bShow != bShownByAnimation)
		{
			bShownByAnimation = bShow;
			if (bShow)
			{
				PlayAnimationForward(ShowAnimation);
			}
			else
			{
				PlayAnimationReverse(ShowAnimation);
			}
		}
		bShowing = bShow || IsAnimationPlaying(ShowAnimation);
		NewVisibilityAlpha = bShowing && !bStartingFromHidden ? 1.0f : 0.0f;
	}
	else
	{
		const float Target = bShow ? 1.0f : 0.0f;
		const float FadeTime = bShow ? FadeInTime : FadeOutTime;
		NewVisibilityAlpha = FadeTime > 0.0f ? FMath::FInterpConstantTo(VisibilityAlpha, Target, DeltaTime, 1.0f / FadeTime) : Target;
		bShowing = NewVisibilityAlpha > 0.0f;
	}

	if (VisibilityAlpha != NewVisibilityAlpha)
	{
		VisibilityAlpha = NewVisibilityAlpha;
		ApplyOpacity();
	}

	return bShowing;
}

void UModularWorldMarkerWidget::NativeOnShowChanged(bool bShow)
{
	OnShowChanged(bShow);
}

void UModularWorldMarkerWidget::ApplyOpacity()
{
	SetRenderOpacity(FMath::SmoothStep(0.0f, 1.0f, VisibilityAlpha) * EdgeAlpha);
}

// Helpers
bool ModularUI::PinToScreenEdge(FVector2D& FromCenter, const FVector2D& HalfSize, const FMargin& Padding)
{
	const FVector2D Bounds = (HalfSize - FVector2D(FromCenter.X > 0.0 ? Padding.Right : Padding.Left, FromCenter.Y > 0.0 ? Padding.Bottom : Padding.Top)).ComponentMax(FVector2D(1.0));
	const double Overshoot = FMath::Max(FMath::Abs(FromCenter.X) / Bounds.X, FMath::Abs(FromCenter.Y) / Bounds.Y);
	if (Overshoot <= 1.0)
	{
		return false;
	}

	// Pulled back toward the center until inside the padded screen.
	FromCenter /= Overshoot;
	return true;
}

float ModularUI::GetEdgeArrowAngle(const FVector2D& From, const FVector2D& To, const FVector2D& Fallback)
{
	// Closer than this, in pixels, the way between them is rounding.
	constexpr double MinDistance = 0.01;

	const FVector2D Way = (To - From).SizeSquared() > MinDistance * MinDistance ? To - From : Fallback;
	return static_cast<float>(FMath::RadiansToDegrees(FMath::Atan2(Way.Y, Way.X)));
}

float ModularUI::GetEdgeFadeDistance(const FVector2D& NormalizedPosition, EModularWorldMarkerEdgeFadeShape Shape)
{
	if (Shape == EModularWorldMarkerEdgeFadeShape::Rectangle)
	{
		return static_cast<float>(FMath::Max(FMath::Abs(NormalizedPosition.X), FMath::Abs(NormalizedPosition.Y)));
	}
	return static_cast<float>(NormalizedPosition.Size());
}
