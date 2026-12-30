#include "HadesConditionWidget.h"

#include "GameFramework/Pawn.h"

#include "Hades/Condition/HadesConditionComponent.h"

#include "Widgets/ModularDrivenImage.h"

namespace
{
	/** Condition Visual's material parameters, as Shaders/ConditionMonitor.ush documents them. */
	const FName MonitorHeartParameter(TEXT("Heart"));
	const FName MonitorLookParameter(TEXT("Look"));
	const FName MonitorTintParameter(TEXT("Tint"));

	/** How quickly Tint follows a new status's color, per second. */
	constexpr float MonitorTintEaseRate = 4.0f;
}

UHadesConditionWidget::UHadesConditionWidget(const FObjectInitializer& ObjectInitializer) : Super(ObjectInitializer)
{
}

void UHadesConditionWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);

	// Slate ticks the widget while the game is paused, so the trace keeps moving in the inventory. Without a Condition Component on the pawn,
	// nothing is sent and the picture keeps still.
	APawn* Pawn = GetOwningPlayerPawn();
	const UHadesConditionComponent* Condition = UHadesConditionComponent::FindConditionComponent(Pawn);
	if (!ConditionVisual || !Condition)
	{
		return;
	}

	if (Pawn != ConditionPawn.Get())
	{
		ConditionPawn = Pawn;
		bSnapConditionTint = true;
	}
	DriveConditionVisual(*Condition);
}

void UHadesConditionWidget::NativeOnStatusChanged(FGameplayTag NewStatus, const FModularVitalStatus* Status)
{
	Super::NativeOnStatusChanged(NewStatus, Status);

	// While no status shows, the tint stays as it was.
	if (Status)
	{
		ConditionTint = Status->Color;
		bHasConditionTint = true;
	}
}

void UHadesConditionWidget::DriveConditionVisual(const UHadesConditionComponent& Condition)
{
	ConditionVisual->SetColor(MonitorHeartParameter, FLinearColor(Condition.GetPhase(), Condition.GetHitAge(), Condition.GetPanelBeat(), Condition.GetFlare()), 0.0f);

	// The trace is drawn for the image's size on screen, which is known once it has been laid out.
	const FVector2D Size(ConditionVisual->GetCachedGeometry().GetLocalSize());
	if (Size.X > 0.0 && Size.Y > 0.0)
	{
		ConditionVisualSize = Size;
	}
	if (ConditionVisualSize.X > 0.0 && ConditionVisualSize.Y > 0.0)
	{
		ConditionVisual->SetColor(MonitorLookParameter, FLinearColor(Condition.GetAgitation(), Condition.GetMessAtCritical(),
			static_cast<float>(ConditionVisualSize.X), static_cast<float>(ConditionVisualSize.Y)), 0.0f);
	}

	if (bHasConditionTint)
	{
		ConditionVisual->SetColor(MonitorTintParameter, ConditionTint, bSnapConditionTint ? 0.0f : MonitorTintEaseRate);
		bSnapConditionTint = false;
	}
}
