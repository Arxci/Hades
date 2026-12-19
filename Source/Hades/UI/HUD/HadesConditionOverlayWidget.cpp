#include "HadesConditionOverlayWidget.h"

#include "Blueprint/WidgetTree.h"

#if WITH_EDITOR
#include "Editor/WidgetCompilerLog.h"
#endif

#include "Hades/Condition/HadesConditionComponent.h"
#include "Hades/Player/HadesPlayerSettings.h"

#include "Widgets/ModularDrivenImage.h"

#define LOCTEXT_NAMESPACE "HadesConditionOverlayWidget"

namespace
{
	/** Overlay Image's material parameters, as Shaders/ConditionOverlay.ush documents them. */
	const FName OverlayPulseParameter(TEXT("Pulse"));
	const FName OverlayLayersParameter(TEXT("Layers"));
	const FName OverlayHitParameter(TEXT("Hit"));
}

#if WITH_EDITOR
void UHadesConditionOverlayWidget::ValidateCompiledWidgetTree(const UWidgetTree& BlueprintWidgetTree, IWidgetCompilerLog& CompileLog) const
{
	Super::ValidateCompiledWidgetTree(BlueprintWidgetTree, CompileLog);

	// Only where the Blueprint has a designer of its own.
	if (!BlueprintWidgetTree.RootWidget)
	{
		return;
	}

	if (!BlueprintWidgetTree.FindWidget(GET_MEMBER_NAME_CHECKED(UHadesConditionOverlayWidget, OverlayImage)))
	{
		CompileLog.Warning(LOCTEXT("NoOverlayImage", "The designer has no Modular Driven Image named OverlayImage, so the low-health look shows nothing on the HUD. Place a Modular Driven Image that fills the widget, give it M_UI_ConditionOverlay as its Brush, and name it OverlayImage."));
	}
}
#endif

void UHadesConditionOverlayWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();

	// The widget itself stays shown, as it would stop ticking otherwise, and never takes clicks, hover or focus. Its image waits, collapsed,
	// for something to draw.
	SetVisibility(ESlateVisibility::HitTestInvisible);
	if (OverlayImage)
	{
		OverlayImage->SetVisibility(ESlateVisibility::Collapsed);
	}
}

void UHadesConditionOverlayWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);

	if (!OverlayImage)
	{
		return;
	}

	// The pawn is looked up each frame, so the look follows a new pawn. Without a Condition Component there's nothing to draw.
	const UHadesConditionComponent* Condition = UHadesConditionComponent::FindConditionComponent(GetOwningPlayerPawn());
	const float Strength = Condition ? Condition->GetOverlayStrength() : 0.0f;
	const float HitFlare = Condition ? Condition->GetHitFlare() : 0.0f;

	// Collapsed while there's nothing to draw, so a healthy player pays nothing for it, and while the game is paused, as the HUD is hidden then.
	const bool bShows = Condition && !Condition->IsGamePaused() && (Strength > 0.0f || HitFlare > 0.0f);
	const ESlateVisibility Wanted = bShows ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed;
	if (OverlayImage->GetVisibility() != Wanted)
	{
		OverlayImage->SetVisibility(Wanted);
	}
	if (!Condition)
	{
		return;
	}

	const UHadesPlayerSettings* Settings = UHadesPlayerSettings::Get(GetOwningLocalPlayer());
	const float ScreenEffects = Settings ? Settings->GetScreenEffects() : 1.0f;
	OverlayImage->SetColor(OverlayPulseParameter, FLinearColor(Strength, Condition->GetOverlayBeat(), Condition->GetHeartbeatThrob(), ScreenEffects), 0.0f);

	// The layers are drawn for the image's shape on screen, which is known once it has been laid out.
	const FVector2D Size(OverlayImage->GetCachedGeometry().GetLocalSize());
	if (Size.X > 0.0 && Size.Y > 0.0)
	{
		OverlayImageSize = Size;
	}
	if (OverlayImageSize.X > 0.0 && OverlayImageSize.Y > 0.0)
	{
		OverlayImage->SetColor(OverlayLayersParameter, FLinearColor(Condition->GetEdgeGlow(), Condition->GetBloodStains(), Condition->GetReach(),
			static_cast<float>(OverlayImageSize.X / OverlayImageSize.Y)), 0.0f);
	}

	const FVector2D Side = Condition->GetHitSide();
	OverlayImage->SetColor(OverlayHitParameter, FLinearColor(static_cast<float>(Side.X), static_cast<float>(Side.Y), HitFlare, 0.0f), 0.0f);
}

#undef LOCTEXT_NAMESPACE
