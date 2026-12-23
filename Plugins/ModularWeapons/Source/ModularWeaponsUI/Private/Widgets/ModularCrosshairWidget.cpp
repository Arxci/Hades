#include "Widgets/ModularCrosshairWidget.h"

#include "AbilitySystemComponent.h"
#include "Algo/AnyOf.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Widget.h"
#include "Engine/GameViewportClient.h"
#include "Engine/LocalPlayer.h"
#include "SceneView.h"
#include "Slate/WidgetTransform.h"
#include "Widgets/SWidget.h"

#if WITH_EDITOR
#include "Editor/WidgetCompilerLog.h"
#endif

#include "ModularWeapon.h"
#include "ModularWeaponComponent.h"

#define LOCTEXT_NAMESPACE "ModularCrosshairWidget"

namespace
{
	/** Without a view, such as in the designer, the screen is 1920 wide and shows 90 degrees. */
	constexpr float DefaultViewWidth = 1920.0f;

	/** A shot that strays further is beside any screen, or behind it. */
	constexpr float MaxSpread = 89.0f;

	/** The Render Opacity a part is set to. Unreal's own getter gives back the one it's painted with, which fades along with the crosshair. */
	float GetOwnOpacity(const UWidget& Part)
	{
		static const FFloatProperty* OpacityProperty = FindFProperty<FFloatProperty>(UWidget::StaticClass(), TEXT("RenderOpacity"));
		return OpacityProperty ? OpacityProperty->GetPropertyValue_InContainer(&Part) : 1.0f;
	}
}


UModularCrosshairWidget::UModularCrosshairWidget(const FObjectInitializer& ObjectInitializer) : Super(ObjectInitializer)
{
}

#if WITH_EDITOR
void UModularCrosshairWidget::ValidateCompiledWidgetTree(const UWidgetTree& BlueprintWidgetTree, IWidgetCompilerLog& CompileLog) const
{
	Super::ValidateCompiledWidgetTree(BlueprintWidgetTree, CompileLog);

	if (ShowsParentsDesigner(BlueprintWidgetTree))
	{
		return;
	}

	const FName PartNames[] = {
		GET_MEMBER_NAME_CHECKED(UModularCrosshairWidget, Dot),
		GET_MEMBER_NAME_CHECKED(UModularCrosshairWidget, TopLine),
		GET_MEMBER_NAME_CHECKED(UModularCrosshairWidget, BottomLine),
		GET_MEMBER_NAME_CHECKED(UModularCrosshairWidget, LeftLine),
		GET_MEMBER_NAME_CHECKED(UModularCrosshairWidget, RightLine)
	};
	const bool bHasPart = Algo::AnyOf(PartNames, [&BlueprintWidgetTree](const FName& PartName) { return BlueprintWidgetTree.FindWidget(PartName) != nullptr; });
	const bool bHasEvent = GetClass()->IsFunctionImplementedInScript(GET_FUNCTION_NAME_CHECKED(UModularCrosshairWidget, OnCrosshairShownChanged));
	if (!bHasPart && !bHasEvent)
	{
		ReportShowsNothing(StaticClass(), LOCTEXT("ShownNowhere", "The designer has no widget named Dot, TopLine, BottomLine, LeftLine or RightLine, and On Crosshair Shown Changed isn't used, so this Blueprint shows no crosshair. Name an Image Dot for a point in the middle, and four more after the lines."), CompileLog);
	}
}
#endif

void UModularCrosshairWidget::SetCrosshairColor(FLinearColor NewColor)
{
	SetColorAndOpacity(NewColor);
}

void UModularCrosshairWidget::SetCrosshairSize(float NewSize)
{
	Size = FMath::Max(NewSize, 0.0f);
}

void UModularCrosshairWidget::SetAlwaysShowDot(bool bNewAlwaysShowDot)
{
	bAlwaysShowDot = bNewAlwaysShowDot;
}

#if WITH_EDITOR
void UModularCrosshairWidget::OnWidgetRebuilt()
{
	Super::OnWidgetRebuilt();

	if (IsDesignTime())
	{
		// The designer never ticks a widget. Slate's own timer runs each time it's painted there, so the preview goes by Gap and Preview Spread at once.
		GetCachedWidget()->RegisterActiveTimer(0.0f, FWidgetActiveTimerDelegate::CreateWeakLambda(this, [this](double CurrentTime, float DeltaTime)
		{
			PlaceParts(GetSpreadRadius(PreviewSpread, FMatrix::Identity, DefaultViewWidth), 1.0f);
			return EActiveTimerReturnType::Continue;
		}));
	}
}
#endif

void UModularCrosshairWidget::NativeConstruct()
{
	Super::NativeConstruct();

	// Put on the screen again, it starts anew.
	bShown = false;
	ShownFraction = 0.0f;
	Spread = 0.0f;
	PlaceParts(Spread, ShownFraction);
	SetShown(ShouldShow());
}

void UModularCrosshairWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);

	SetShown(ShouldShow());
	const float Wanted = bShown ? 1.0f : 0.0f;
	ShownFraction = FadeTime > 0.0f ? FMath::FInterpConstantTo(ShownFraction, Wanted, InDeltaTime, 1.0f / FadeTime) : Wanted;

	const UModularWeaponComponent* Component = GetWeaponComponent();
	const UModularWeapon* Weapon = Component ? Component->GetDrawnWeapon() : nullptr;
	Spread = Weapon ? Component->GetSpread(Weapon) : Spread;
	PlaceParts(FindSpreadRadius(), ShownFraction);
}

float UModularCrosshairWidget::GetSpreadRadius(float SpreadDegrees, const FMatrix& Projection, float ViewWidth)
{
	// M[0][0] is how many times larger things look than in a view 90 degrees across, where 45 degrees to the side is at the edge.
	const double Tangent = FMath::Tan(FMath::DegreesToRadians(FMath::Clamp<double>(SpreadDegrees, 0.0, MaxSpread)));
	return static_cast<float>(Tangent * Projection.M[0][0] * ViewWidth * 0.5);
}

void UModularCrosshairWidget::PlaceParts(float SpreadRadius, float ShownOpacity) const
{
	PlacePart(Dot, FVector2f::ZeroVector, SpreadRadius, bAlwaysShowDot ? 1.0f : ShownOpacity);
	PlacePart(TopLine, FVector2f(0.0f, -1.0f), SpreadRadius, ShownOpacity);
	PlacePart(BottomLine, FVector2f(0.0f, 1.0f), SpreadRadius, ShownOpacity);
	PlacePart(LeftLine, FVector2f(-1.0f, 0.0f), SpreadRadius, ShownOpacity);
	PlacePart(RightLine, FVector2f(1.0f, 0.0f), SpreadRadius, ShownOpacity);
}

void UModularCrosshairWidget::PlacePart(const UWidget* Part, const FVector2f& Direction, float SpreadRadius, float ShownOpacity) const
{
	// Only what's painted moves. The part itself is never changed, so what the designer, a Blueprint or an animation gives it stays, and counts too.
	const TSharedPtr<SWidget> Painted = Part ? Part->GetCachedWidget() : nullptr;
	if (!Painted.IsValid())
	{
		return;
	}

	FWidgetTransform Transform = Part->GetRenderTransform();
	const FSlateRenderTransform Shape = Transform.ToSlateRenderTransform();
	const FVector2f PartSize = FVector2f(Painted->GetTickSpaceGeometry().GetLocalSize());

	// Where it begins, counted from its own middle: half as long as it looks, also when it's another line that was turned. Turning or scaling it
	// about a pivot that isn't in its middle moves it too.
	const FVector2f Pivot = (FVector2f(Part->GetRenderTransformPivot()) - FVector2f(0.5f, 0.5f)) * PartSize;
	const float HalfLength = 0.5f * (FMath::Abs(Shape.TransformVector(FVector2f(PartSize.X, 0.0f)).Dot(Direction)) + FMath::Abs(Shape.TransformVector(FVector2f(0.0f, PartSize.Y)).Dot(Direction)));
	const float InnerEnd = (Pivot - Shape.TransformVector(Pivot)).Dot(Direction) - HalfLength;

	// The size scales all of it about the middle of the crosshair. Only the spread stays, as it's where shots can land.
	const float PixelsPerUnit = FindPixelsPerUnit(*Painted, Direction);
	const float SpreadInUnits = PixelsPerUnit > UE_KINDA_SMALL_NUMBER ? SpreadRadius / PixelsPerUnit : 0.0f;
	const FVector2f Place = (FVector2f(Transform.Translation) + Direction * (Gap - InnerEnd)) * Size + Pivot * (Size - 1.0f) + Direction * SpreadInUnits;
	Transform.Translation = FVector2D(Place);
	Transform.Scale *= Size;
	Painted->SetRenderTransform(Transform.ToSlateRenderTransform());

	// Before it's laid out for the first time, nobody knows how large it is, so it would show in the wrong place.
	Painted->SetRenderOpacity(PartSize.IsZero() ? 0.0f : GetOwnOpacity(*Part) * ShownOpacity);
}

float UModularCrosshairWidget::FindPixelsPerUnit(const SWidget& Part, const FVector2f& Direction) const
{
	// The designer shows a screen 1080 high, however far it's zoomed in.
	const TSharedPtr<SWidget> Parent = Part.GetParentWidget();
	if (IsDesignTime() || !Parent.IsValid())
	{
		return 1.0f;
	}

	// All that a part is in can scale it, such as the size of the screen, a Scale Box, or a HUD that's stretched to one side.
	const FGeometry& Around = Parent->GetTickSpaceGeometry();
	const float PartScale = Part.GetTickSpaceGeometry().GetAccumulatedLayoutTransform().GetScale() / Around.GetAccumulatedLayoutTransform().GetScale();
	return Around.GetAccumulatedRenderTransform().TransformVector(Direction).Size() * PartScale;
}

float UModularCrosshairWidget::FindSpreadRadius() const
{
	// What the player sees, and not the camera's field of view: Unreal keeps the vertical one by default, so on a wide screen the camera's
	// number is wrong.
	FSceneViewProjectionData View;
	const ULocalPlayer* Player = GetOwningLocalPlayer();
	if (Player && Player->ViewportClient && Player->GetProjectionData(Player->ViewportClient->Viewport, View))
	{
		return GetSpreadRadius(Spread, View.ProjectionMatrix, View.GetConstrainedViewRect().Width());
	}
	return GetSpreadRadius(Spread, FMatrix::Identity, DefaultViewWidth);
}

bool UModularCrosshairWidget::ShouldShow() const
{
	const UModularWeaponComponent* Component = GetWeaponComponent();
	const UModularWeapon* Weapon = Component ? Component->GetDrawnWeapon() : nullptr;
	if (!Weapon)
	{
		return false;
	}

	FGameplayTagContainer Tags = Weapon->GetWeaponTags();
	if (const UAbilitySystemComponent* UserAbilities = Component->GetAbilitySystem())
	{
		Tags.AppendTags(UserAbilities->GetOwnedGameplayTags());
	}
	return ShowWhile.RequirementsMet(Tags);
}

void UModularCrosshairWidget::SetShown(bool bNewShown)
{
	if (bShown != bNewShown)
	{
		bShown = bNewShown;
		OnCrosshairShownChanged(bShown);
	}
}

#undef LOCTEXT_NAMESPACE
