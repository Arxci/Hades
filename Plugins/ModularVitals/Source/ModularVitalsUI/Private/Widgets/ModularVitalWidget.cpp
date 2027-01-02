#include "Widgets/ModularVitalWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/TextBlock.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"

#if WITH_EDITOR
#include "Editor/WidgetCompilerLog.h"
#endif

#include "ModularVitalDefinition.h"
#include "ModularVitalRules.h"
#include "ModularUICompile.h"
#include "ModularVitals.h"
#include "ModularVitalsComponent.h"
#include "Widgets/ModularSegmentedMeter.h"

#define LOCTEXT_NAMESPACE "ModularVitalWidget"

UModularVitalWidget::UModularVitalWidget(const FObjectInitializer& ObjectInitializer) : Super(ObjectInitializer)
{
	ValueFormat = LOCTEXT("ValueFormat", "{Percent}%");
}

#if WITH_EDITOR
void UModularVitalWidget::ValidateCompiledWidgetTree(const UWidgetTree& BlueprintWidgetTree, IWidgetCompilerLog& CompileLog) const
{
	Super::ValidateCompiledWidgetTree(BlueprintWidgetTree, CompileLog);

	// Only where the Blueprint has a designer of its own: one made from another vital widget's Blueprint shows that one's designer, which was
	// checked as it compiled.
	if (!BlueprintWidgetTree.RootWidget)
	{
		return;
	}

	// The vital shows only in the named widgets, or through the events, so without any of them it shows nowhere, without a word as the game runs.
	const bool bHasValueText = BlueprintWidgetTree.FindWidget(GET_MEMBER_NAME_CHECKED(UModularVitalWidget, ValueText)) != nullptr;
	const bool bHasStatusText = BlueprintWidgetTree.FindWidget(GET_MEMBER_NAME_CHECKED(UModularVitalWidget, StatusText)) != nullptr;
	const bool bHasMeter = BlueprintWidgetTree.FindWidget(GET_MEMBER_NAME_CHECKED(UModularVitalWidget, Meter)) != nullptr;
	const bool bHasEvent = GetClass()->IsFunctionImplementedInScript(GET_FUNCTION_NAME_CHECKED(UModularVitalWidget, OnValueChanged))
		|| GetClass()->IsFunctionImplementedInScript(GET_FUNCTION_NAME_CHECKED(UModularVitalWidget, OnStatusChanged));
	if (!bHasValueText && !bHasStatusText && !bHasMeter && !bHasEvent)
	{
		ModularUI::ReportMissing(*this, StaticClass(), LOCTEXT("ShownNowhere", "The designer has no Text Block named ValueText or StatusText and no Modular Segmented Meter named Meter, and On Value Changed and On Status Changed aren't used, so the widget shows nothing. Name a Modular Segmented Meter Meter for a bar, or a Text Block ValueText for the numbers."), CompileLog);
	}
}

void UModularVitalWidget::ValidateCompiledDefaults(IWidgetCompilerLog& CompileLog) const
{
	Super::ValidateCompiledDefaults(CompileLog);

	if (!Vital)
	{
		CompileLog.Warning(LOCTEXT("NoVital", "Vital is empty, so the widget shows nothing. Pick a vital's definition, such as DA_Vital_Health. A copy placed in another widget can still pick another one."));
	}
}
#endif

UModularVitalsComponent* UModularVitalWidget::GetVitalsComponent() const
{
	return VitalsComponent.Get();
}

float UModularVitalWidget::GetFraction() const
{
	return ModularVitalRules::GetFraction(Value, MaxValue);
}

void UModularVitalWidget::NativePreConstruct()
{
	Super::NativePreConstruct();

#if WITH_EDITOR
	// The designer has no pawn to read, so it shows the status of Vital's own that Preview Fraction meets.
	if (IsDesignTime())
	{
		ApplyStatus(Vital ? Vital->FindStatus(PreviewFraction) : nullptr);
		if (Meter)
		{
			Meter->SetPercentImmediately(PreviewFraction);
		}
	}
#endif
}

void UModularVitalWidget::NativeConstruct()
{
	Super::NativeConstruct();

	// A HUD is often made before the pawn exists, so the vital is found again as the pawn changes.
	if (APlayerController* Player = GetOwningPlayer())
	{
		Player->OnPossessedPawnChanged.AddUniqueDynamic(this, &ThisClass::HandlePawnChanged);
	}
	BindVitalsComponent(UModularVitalsComponent::FindVitalsComponent(GetOwningPlayerPawn()));
}

void UModularVitalWidget::NativeDestruct()
{
	if (APlayerController* Player = GetOwningPlayer())
	{
		Player->OnPossessedPawnChanged.RemoveDynamic(this, &ThisClass::HandlePawnChanged);
	}
	UnbindVitalsComponent();

	Super::NativeDestruct();
}

void UModularVitalWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);

	// The pawn's Vitals Component can start after the widget, such as when the widget is made before the pawn's Begin Play.
	if (bWaitingForVital)
	{
		const UModularVitalsComponent* Component = VitalsComponent.Get();
		if (!Component)
		{
			bWaitingForVital = false;
		}
		else if (Component->HasVital(GetVitalTag()))
		{
			bWaitingForVital = false;
			Refresh(false);
		}
		else if (Component->HasStarted() && !Component->GetDefinition(GetVitalTag()) && !bLoggedMissingVital)
		{
			// A listed vital that's missing has no attribute set, which the component has said as it started.
			bLoggedMissingVital = true;
			UE_LOG(LogVitals, Warning, TEXT("[Vitals] %s has nothing to show, as %s has no vital named %s. List its definition in Vitals, on the Vitals Component."),
				*GetPathNameSafe(this), *GetNameSafe(Component->GetOwner()), *GetVitalTag().ToString());
		}
	}
}

void UModularVitalWidget::NativeOnValueChanged(float NewValue, float NewMaxValue, float OldValue)
{
	OnValueChanged(NewValue, NewMaxValue, OldValue);
}

void UModularVitalWidget::NativeOnStatusChanged(FGameplayTag NewStatus, const FModularVitalStatus* Status)
{
	OnStatusChanged(NewStatus, Status ? *Status : FModularVitalStatus());
}

void UModularVitalWidget::HandlePawnChanged(APawn* OldPawn, APawn* NewPawn)
{
	BindVitalsComponent(UModularVitalsComponent::FindVitalsComponent(NewPawn));
}

void UModularVitalWidget::HandleVitalChanged(UModularVitalsComponent* Component, const FModularVitalChange& Change)
{
	if (Change.Vital == GetVitalTag())
	{
		Refresh(true);
	}
}

void UModularVitalWidget::BindVitalsComponent(UModularVitalsComponent* NewComponent)
{
	UnbindVitalsComponent();

	VitalsComponent = NewComponent;
	if (NewComponent)
	{
		NewComponent->OnVitalChanged.AddUniqueDynamic(this, &ThisClass::HandleVitalChanged);
	}
	bWaitingForVital = NewComponent && GetVitalTag().IsValid() && !NewComponent->HasVital(GetVitalTag());
	bLoggedMissingVital = false;

	// A new pawn's vital shows as it is, without a trail from the last one's.
	Refresh(false);
}

void UModularVitalWidget::UnbindVitalsComponent()
{
	if (UModularVitalsComponent* Previous = VitalsComponent.Get())
	{
		Previous->OnVitalChanged.RemoveDynamic(this, &ThisClass::HandleVitalChanged);
	}
	VitalsComponent.Reset();
	bWaitingForVital = false;
}

void UModularVitalWidget::Refresh(bool bAnimate)
{
	// Read from the component each time, so the widget shows the vital as it is even when reports arrive out of order.
	const UModularVitalsComponent* Component = VitalsComponent.Get();
	const FGameplayTag VitalTag = GetVitalTag();
	const bool bHasVital = Component && Component->HasVital(VitalTag);
	const float OldValue = Value;
	const float OldMaxValue = MaxValue;
	Value = bHasVital ? Component->GetValue(VitalTag) : 0.0f;
	MaxValue = bHasVital ? Component->GetMaxValue(VitalTag) : 0.0f;

	// The statuses of the definition the pawn's component lists for the vital, which is what its status tags follow.
	const float Fraction = GetFraction();
	const UModularVitalDefinition* Definition = bHasVital ? Component->GetDefinition(VitalTag) : nullptr;
	const int32 NewStatusIndex = Definition ? ModularVitalRules::FindStatus(Definition->Statuses, Fraction) : INDEX_NONE;
	const FModularVitalStatus* Status = Definition && Definition->Statuses.IsValidIndex(NewStatusIndex) ? &Definition->Statuses[NewStatusIndex] : nullptr;
	const FGameplayTag NewStatus = Status ? Status->Tag : FGameplayTag();

	// The value shown as it is, such as as the widget first shows or the pawn changes, puts the meter there at once, without a trail.
	if (Meter)
	{
		if (bAnimate && bShownOnce)
		{
			Meter->SetPercent(Fraction);
		}
		else
		{
			Meter->SetPercentImmediately(Fraction);
		}
	}
	ApplyStatus(Status);
	if (ValueText)
	{
		// Rounded up, so a sliver never reads as none.
		FFormatNamedArguments Args;
		Args.Add(TEXT("Value"), ModularVitalRules::RoundUpForDisplay(Value));
		Args.Add(TEXT("Max"), ModularVitalRules::RoundUpForDisplay(MaxValue));
		Args.Add(TEXT("Percent"), ModularVitalRules::PercentForDisplay(Fraction));
		ValueText->SetText(bHasVital ? FText::Format(ValueFormat, Args) : FText::GetEmpty());
	}

	const bool bFirstShow = !bShownOnce;
	bShownOnce = true;
	if (bFirstShow || Value != OldValue || MaxValue != OldMaxValue)
	{
		NativeOnValueChanged(Value, MaxValue, bFirstShow ? Value : OldValue);
	}
	if (bFirstShow || NewStatusIndex != StatusIndex || NewStatus != CurrentStatus)
	{
		StatusIndex = NewStatusIndex;
		CurrentStatus = NewStatus;
		NativeOnStatusChanged(NewStatus, Status);
	}
}

void UModularVitalWidget::ApplyStatus(const FModularVitalStatus* Status)
{
	if (Meter && bTintMeter && Status)
	{
		Meter->SetFillColor(Status->Color);
	}
	if (StatusText)
	{
		StatusText->SetText(Status ? Status->DisplayName : FText::GetEmpty());
		if (Status)
		{
			StatusText->SetColorAndOpacity(FSlateColor(Status->Color));
		}
	}
}

FGameplayTag UModularVitalWidget::GetVitalTag() const
{
	return Vital ? Vital->Vital : FGameplayTag();
}

#undef LOCTEXT_NAMESPACE
