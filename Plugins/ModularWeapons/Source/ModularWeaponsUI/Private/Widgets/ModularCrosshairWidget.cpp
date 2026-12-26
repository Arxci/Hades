#include "Widgets/ModularCrosshairWidget.h"

#include "AbilitySystemComponent.h"
#include "Algo/AnyOf.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Image.h"
#include "Components/Widget.h"
#include "Engine/GameViewportClient.h"
#include "Engine/LocalPlayer.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Math/PerspectiveMatrix.h"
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
	/** Without a view, such as in the designer, the screen is this large and shows 90 degrees across. */
	const FIntPoint DefaultViewSize(1920, 1080);

	/** The screen that a camera's Field of View is for. On a wider one, Unreal shows more to the sides by default. */
	constexpr float CameraWidth = 16.0f;
	constexpr float CameraHeight = 9.0f;

	/** A shot that strays further is beside any screen, or behind it. */
	constexpr float MaxSpread = 89.0f;

	/** The Scalar Parameters that a Reticle's material gets. */
	const FName SpreadParameter(TEXT("Spread"));
	const FName FocusParameter(TEXT("Focus"));
	const FName DotParameter(TEXT("Dot"));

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
		GET_MEMBER_NAME_CHECKED(UModularCrosshairWidget, RightLine),
		GET_MEMBER_NAME_CHECKED(UModularCrosshairWidget, Reticle)
	};
	const bool bHasPart = Algo::AnyOf(PartNames, [&BlueprintWidgetTree](const FName& PartName) { return BlueprintWidgetTree.FindWidget(PartName) != nullptr; });
	const bool bHasEvent = GetClass()->IsFunctionImplementedInScript(GET_FUNCTION_NAME_CHECKED(UModularCrosshairWidget, OnCrosshairShownChanged));
	if (!bHasPart && !bHasEvent)
	{
		ReportShowsNothing(StaticClass(), LOCTEXT("ShownNowhere", "The designer has no widget named Dot, TopLine, BottomLine, LeftLine, RightLine or Reticle, and On Crosshair Shown Changed isn't used, so this Blueprint shows no crosshair. Name an Image Dot for a point in the middle, and four more after the lines. Or name one Image Reticle, and give it a material that draws all of it."), CompileLog);
	}
	if (ReticleMaterial && !BlueprintWidgetTree.FindWidget(GET_MEMBER_NAME_CHECKED(UModularCrosshairWidget, Reticle)))
	{
		CompileLog.Warning(LOCTEXT("NoReticle", "Reticle Material does nothing, because the designer has no Image named Reticle. Add one, or clear Reticle Material."));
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

void UModularCrosshairWidget::SetShowDot(bool bNewShowDot)
{
	bShowDot = bNewShowDot;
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
			PlaceParts(FindSpreadRadius(PreviewSpread), 1.0f);
			return EActiveTimerReturnType::Continue;
		}));
	}
}
#endif

void UModularCrosshairWidget::NativePreConstruct()
{
	Super::NativePreConstruct();

	if (Reticle && ReticleMaterial)
	{
		Reticle->SetBrushFromMaterial(ReticleMaterial);
	}
}

void UModularCrosshairWidget::NativeConstruct()
{
	Super::NativeConstruct();

	// Put on the screen again, it starts anew.
	bShown = false;
	ShownFraction = 0.0f;
	SpreadRadius = 0.0f;
	FocusFraction = 0.0f;
	PlaceParts(SpreadRadius, ShownFraction);
	SetShown(ShouldShow());
}

void UModularCrosshairWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);

	SetShown(ShouldShow());
	const bool bWasGone = ShownFraction <= 0.0f;
	const float Wanted = bShown ? 1.0f : 0.0f;
	ShownFraction = FadeTime > 0.0f ? FMath::FInterpConstantTo(ShownFraction, Wanted, InDeltaTime, 1.0f / FadeTime) : Wanted;

	// While it fades out, it stands still. By then the weapon may be lowered, so that its shots stray further, and the camera may zoom out.
	const UModularWeaponComponent* Component = bShown ? GetWeaponComponent() : nullptr;
	if (const UModularWeapon* Weapon = Component ? Component->GetDrawnWeapon() : nullptr)
	{
		SpreadRadius = FindSpreadRadius(Component->GetSpread(Weapon));

		// As it comes up, it shows the weapon as it is by then. Only a change takes time.
		const bool bFocused = Component->GetFocus(Weapon) >= 1.0f;
		const float NewFocus = bWasGone || FocusTime <= 0.0f ? 1.0f : FMath::Min(FocusFraction + InDeltaTime / FocusTime, 1.0f);
		FocusFraction = bFocused ? NewFocus : 0.0f;
	}
	PlaceParts(SpreadRadius, static_cast<float>(UKismetMathLibrary::Ease(0.0, 1.0, ShownFraction, FadeEasing)));
}

float UModularCrosshairWidget::GetSpreadRadius(float SpreadDegrees, const FMatrix& Projection, float ViewWidth)
{
	// M[0][0] is how many times larger things look than in a view 90 degrees across, where 45 degrees to the side is at the edge.
	const double Tangent = FMath::Tan(FMath::DegreesToRadians(FMath::Clamp<double>(SpreadDegrees, 0.0, MaxSpread)));
	return static_cast<float>(Tangent * Projection.M[0][0] * ViewWidth * 0.5);
}

void UModularCrosshairWidget::PlaceParts(float Radius, float ShownOpacity) const
{
	const float DotOpacity = bAlwaysShowDot ? 1.0f : ShownOpacity;
	PlacePart(Dot, FVector2f::ZeroVector, Radius, bShowDot ? DotOpacity : 0.0f);
	PlacePart(TopLine, FVector2f(0.0f, -1.0f), Radius, ShownOpacity);
	PlacePart(BottomLine, FVector2f(0.0f, 1.0f), Radius, ShownOpacity);
	PlacePart(LeftLine, FVector2f(-1.0f, 0.0f), Radius, ShownOpacity);
	PlacePart(RightLine, FVector2f(1.0f, 0.0f), Radius, ShownOpacity);
	PlacePart(Reticle, FVector2f::ZeroVector, Radius, ShownOpacity);
	DrawReticle(Radius);
}

void UModularCrosshairWidget::DrawReticle(float Radius) const
{
	// The designer leaves the material alone, as a copy of it would show up there in place of the one that was picked.
	const TSharedPtr<SWidget> Painted = Reticle && !IsDesignTime() ? Reticle->GetCachedWidget() : nullptr;
	UMaterialInstanceDynamic* Material = Painted.IsValid() ? Reticle->GetDynamicMaterial() : nullptr;
	if (!Material)
	{
		return;
	}

	// The spread is told as a part of the image's width, so a material needs to know neither the image nor the screen. The width is the one it's
	// painted with, in pixels, also when the image is turned or scaled itself.
	const FVector2f ImageSize = FVector2f(Painted->GetTickSpaceGeometry().GetLocalSize());
	const FVector2f Across = Reticle->GetRenderTransform().ToSlateRenderTransform().TransformVector(FVector2f(ImageSize.X, 0.0f)) * Size;
	const float Width = Across.Size() * FindPixelsPerUnit(*Painted, Across.GetSafeNormal());
	Material->SetScalarParameterValue(SpreadParameter, Width > UE_KINDA_SMALL_NUMBER ? Radius / Width : 0.0f);
	Material->SetScalarParameterValue(FocusParameter, FocusFraction);
	Material->SetScalarParameterValue(DotParameter, bShowDot ? 1.0f : 0.0f);
}

void UModularCrosshairWidget::PlacePart(const UWidget* Part, const FVector2f& Direction, float Radius, float ShownOpacity) const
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
	const float SpreadInUnits = PixelsPerUnit > UE_KINDA_SMALL_NUMBER ? Radius / PixelsPerUnit : 0.0f;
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

float UModularCrosshairWidget::FindSpreadRadius(float SpreadDegrees) const
{
	// What the player sees, and not the camera's field of view: Unreal keeps the vertical one by default, so on a wide screen the camera's
	// number is wrong.
	FSceneViewProjectionData View;
	const ULocalPlayer* Player = GetOwningLocalPlayer();
	const bool bHasView = Player && Player->ViewportClient && Player->GetProjectionData(Player->ViewportClient->Viewport, View);
	const FIntPoint ViewSize = bHasView ? View.GetConstrainedViewRect().Size() : DefaultViewSize;
	if (ViewAngle <= 0.0f)
	{
		return GetSpreadRadius(SpreadDegrees, bHasView ? View.ProjectionMatrix : FMatrix::Identity, ViewSize.X);
	}

	// For the same reason, a fixed angle goes by the height: a wide screen shows it as large as one of 16 to 9.
	const FMatrix FixedView = FPerspectiveMatrix(FMath::DegreesToRadians(ViewAngle * 0.5f), CameraWidth, CameraHeight, UE_KINDA_SMALL_NUMBER);
	return GetSpreadRadius(SpreadDegrees, FixedView, ViewSize.Y * CameraWidth / CameraHeight);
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
