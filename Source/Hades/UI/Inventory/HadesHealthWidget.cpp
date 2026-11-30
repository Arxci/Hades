#include "HadesHealthWidget.h"

#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "Components/TextBlock.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"

#include "Hades/AbilitySystem/Attributes/HadesHealthSet.h"

#include "Widgets/ModularDrivenImage.h"
#include "Widgets/ModularSegmentedMeter.h"

#define LOCTEXT_NAMESPACE "HadesHealth"

namespace
{
	/** Fills a curve with straight lines between points, each health from 0 to 1 and its value. */
	void SetLinearKeys(FRuntimeFloatCurve& Curve, const TArray<FVector2f>& Points)
	{
		FRichCurve* Rich = Curve.GetRichCurve();
		Rich->Reset();
		for (const FVector2f& Point : Points)
		{
			Rich->SetKeyInterpMode(Rich->AddKey(Point.X, Point.Y), RCIM_Linear);
		}
	}
}

UHadesHealthWidget::UHadesHealthWidget(const FObjectInitializer& ObjectInitializer) : Super(ObjectInitializer)
{
	// Bone white while steady, ochre once hurt, arterial red near death; the heart speeds up with each.
	FHadesHealthStatus Stable;
	Stable.MinFraction = 0.6f;
	Stable.Label = LOCTEXT("Stable", "Stable");
	Stable.Color = FLinearColor(0.80f, 0.76f, 0.66f);
	Stable.BeatsPerMinute = 62.0f;

	FHadesHealthStatus Wounded;
	Wounded.MinFraction = 0.3f;
	Wounded.Label = LOCTEXT("Wounded", "Wounded");
	Wounded.Color = FLinearColor(0.78f, 0.45f, 0.14f);
	Wounded.BeatsPerMinute = 94.0f;

	FHadesHealthStatus Critical;
	Critical.MinFraction = 0.0f;
	Critical.Label = LOCTEXT("Critical", "Critical");
	Critical.Color = FLinearColor(0.70f, 0.07f, 0.05f);
	Critical.BeatsPerMinute = 128.0f;

	Statuses = { Stable, Wounded, Critical };
	ValueFormat = LOCTEXT("ValueFormat", "{Percent}%");

	// Nearly calm while healthy, rising steeply as health drops, and erratic below 8%: ((1 - health) / 0.92) ^ 1.1, in straight lines.
	SetLinearKeys(AgitationByHealth, { FVector2f(0.0f, 1.0f), FVector2f(0.08f, 1.0f), FVector2f(0.2f, 0.86f), FVector2f(0.4f, 0.62f),
		FVector2f(0.6f, 0.4f), FVector2f(0.8f, 0.19f), FVector2f(0.9f, 0.09f), FVector2f(1.0f, 0.0f) });

	// One look while healthy, turning into the other from 80% health down to 20%.
	SetLinearKeys(ShapeByHealth, { FVector2f(0.0f, 1.0f), FVector2f(0.2f, 1.0f), FVector2f(0.8f, 0.0f), FVector2f(1.0f, 0.0f) });
}

void UHadesHealthWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();

	// Statuses belong to the widget's class. A copy placed in another widget can have been saved with statuses of its own, which would
	// otherwise hide what the class says from then on.
	Statuses = GetDefault<UHadesHealthWidget>(GetClass())->Statuses;
}

void UHadesHealthWidget::NativePreConstruct()
{
	Super::NativePreConstruct();

#if WITH_EDITOR
	// The designer has no health to read, so it shows the status Preview Health Fraction meets.
	if (IsDesignTime())
	{
		const int32 PreviewIndex = FindStatus(PreviewHealthFraction);
		ApplyStatus(Statuses.IsValidIndex(PreviewIndex) ? &Statuses[PreviewIndex] : nullptr);
		if (Meter)
		{
			Meter->SetPercentImmediately(PreviewHealthFraction);
		}
	}
#endif
}

void UHadesHealthWidget::SetStatuses(const TArray<FHadesHealthStatus>& InStatuses)
{
	Statuses = InStatuses;
	Refresh(true);
}

void UHadesHealthWidget::NativeConstruct()
{
	Super::NativeConstruct();

	// A HUD is often made before the pawn exists, so health is found again as the pawn changes.
	if (APlayerController* Player = GetOwningPlayer())
	{
		Player->OnPossessedPawnChanged.AddUniqueDynamic(this, &ThisClass::HandlePawnChanged);
	}
	BindAbilitySystem(UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(GetOwningPlayerPawn()));
}

void UHadesHealthWidget::NativeDestruct()
{
	if (APlayerController* Player = GetOwningPlayer())
	{
		Player->OnPossessedPawnChanged.RemoveDynamic(this, &ThisClass::HandlePawnChanged);
	}
	UnbindAbilitySystem();

	Super::NativeDestruct();
}

void UHadesHealthWidget::HandlePawnChanged(APawn* OldPawn, APawn* NewPawn)
{
	BindAbilitySystem(UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(NewPawn));
}

void UHadesHealthWidget::BindAbilitySystem(UAbilitySystemComponent* NewAbilitySystem)
{
	UnbindAbilitySystem();

	if (NewAbilitySystem && NewAbilitySystem->HasAttributeSetForAttribute(UHadesHealthSet::GetHealthAttribute()))
	{
		AbilitySystem = NewAbilitySystem;
		HealthChangedHandle = NewAbilitySystem->GetGameplayAttributeValueChangeDelegate(UHadesHealthSet::GetHealthAttribute()).AddUObject(this, &ThisClass::HandleAttributeChanged);
		MaxHealthChangedHandle = NewAbilitySystem->GetGameplayAttributeValueChangeDelegate(UHadesHealthSet::GetMaxHealthAttribute()).AddUObject(this, &ThisClass::HandleAttributeChanged);
	}

	// A new pawn's health shows as it is, without a trail from the last one's.
	Refresh(false);
}

void UHadesHealthWidget::UnbindAbilitySystem()
{
	if (UAbilitySystemComponent* Previous = AbilitySystem.Get())
	{
		Previous->GetGameplayAttributeValueChangeDelegate(UHadesHealthSet::GetHealthAttribute()).Remove(HealthChangedHandle);
		Previous->GetGameplayAttributeValueChangeDelegate(UHadesHealthSet::GetMaxHealthAttribute()).Remove(MaxHealthChangedHandle);
	}
	AbilitySystem.Reset();
	HealthChangedHandle.Reset();
	MaxHealthChangedHandle.Reset();
}

void UHadesHealthWidget::HandleAttributeChanged(const FOnAttributeChangeData& Data)
{
	Refresh(true);
}

float UHadesHealthWidget::GetHealthFraction() const
{
	return MaxHealth > 0.0f ? FMath::Clamp(Health / MaxHealth, 0.0f, 1.0f) : 0.0f;
}

int32 UHadesHealthWidget::FindStatus_Implementation(float HealthFraction) const
{
	int32 Found = INDEX_NONE;
	for (int32 Index = 0; Index < Statuses.Num(); ++Index)
	{
		if (HealthFraction >= Statuses[Index].MinFraction && (Found == INDEX_NONE || Statuses[Index].MinFraction > Statuses[Found].MinFraction))
		{
			Found = Index;
		}
	}
	return Found;
}

void UHadesHealthWidget::Refresh(bool bAnimate)
{
	const UAbilitySystemComponent* Current = AbilitySystem.Get();
	const float OldHealth = Health;
	const float OldMaxHealth = MaxHealth;
	Health = Current ? Current->GetNumericAttribute(UHadesHealthSet::GetHealthAttribute()) : 0.0f;
	MaxHealth = Current ? Current->GetNumericAttribute(UHadesHealthSet::GetMaxHealthAttribute()) : 0.0f;

	const float Fraction = GetHealthFraction();
	const int32 NewStatusIndex = Current ? FindStatus(Fraction) : INDEX_NONE;
	const FHadesHealthStatus* Status = Statuses.IsValidIndex(NewStatusIndex) ? &Statuses[NewStatusIndex] : nullptr;

	// A loss of health flares the condition visual. Health shown as it is, such as as the widget first shows or the pawn changes, puts the
	// visual where it is at once, rather than easing there.
	if (bAnimate && bShownOnce && Health < OldHealth)
	{
		Flare = 1.0f;
	}
	if (!bAnimate || !bShownOnce)
	{
		bSnapCondition = true;
	}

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
		// Rounded up, so a sliver of health never reads as none.
		FFormatNamedArguments Args;
		Args.Add(TEXT("Health"), FMath::CeilToInt32(Health));
		Args.Add(TEXT("MaxHealth"), FMath::CeilToInt32(MaxHealth));
		Args.Add(TEXT("Percent"), FMath::CeilToInt32(Fraction * 100.0f - UE_KINDA_SMALL_NUMBER));
		ValueText->SetText(Current ? FText::Format(ValueFormat, Args) : FText::GetEmpty());
	}

	const bool bFirstShow = !bShownOnce;
	bShownOnce = true;
	if (bFirstShow || Health != OldHealth || MaxHealth != OldMaxHealth)
	{
		OnHealthChanged(Health, MaxHealth, bFirstShow ? Health : OldHealth);
	}
	if (bFirstShow || NewStatusIndex != StatusIndex)
	{
		StatusIndex = NewStatusIndex;
		OnStatusChanged(NewStatusIndex, Status ? *Status : FHadesHealthStatus());
	}
}

void UHadesHealthWidget::ApplyStatus(const FHadesHealthStatus* Status)
{
	if (Meter && bTintMeter && Status)
	{
		Meter->SetFillColor(Status->Color);
	}
	if (StatusText)
	{
		StatusText->SetText(Status ? Status->Label : FText::GetEmpty());
		if (Status)
		{
			StatusText->SetColorAndOpacity(FSlateColor(Status->Color));
		}
	}
}

float UHadesHealthWidget::GetBeatIntensity(float Phase)
{
	auto Thump = [](float Distance, float Width) { return FMath::Exp(-FMath::Square(Distance / Width)); };

	// The strong beat at the start of the cycle, measured both ways round so it rises just before the cycle ends, then a weaker one after it.
	const float FromFirst = FMath::Min(Phase, 1.0f - Phase);
	const float FromSecond = FMath::Abs(Phase - 0.3f);
	return FMath::Max(Thump(FromFirst, 0.07f), 0.55f * Thump(FromSecond, 0.06f));
}

void UHadesHealthWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);

	// Slate's time, which runs while the game is paused, so it all keeps moving behind a paused game's menus. Calm while there's no health to
	// read.
	const FHadesHealthStatus* Status = Statuses.IsValidIndex(StatusIndex) ? &Statuses[StatusIndex] : nullptr;
	const float TargetAgitation = Status ? FMath::Clamp(AgitationByHealth.GetRichCurveConst()->Eval(GetHealthFraction()), 0.0f, 1.0f) : 0.0f;
	Agitation = bSnapCondition ? TargetAgitation : ModularUI::EaseToward(Agitation, TargetAgitation, ConditionEaseRate, InDeltaTime);
	Flare = FlareFadeTime > 0.0f ? Flare * FMath::Exp(-InDeltaTime / FlareFadeTime) : 0.0f;

	const float Intensity = TickHeart(InDeltaTime, Status);
	if (ConditionVisual)
	{
		DriveConditionVisual(Status, Intensity);
	}
	bSnapCondition = false;
}

float UHadesHealthWidget::TickHeart(float DeltaTime, const FHadesHealthStatus* Status)
{
	const float BeatsPerMinute = Status ? Status->BeatsPerMinute : 0.0f;
	if (BeatsPerMinute <= 0.0f)
	{
		return 0.0f;
	}

	const float PreviousPhase = BeatPhase;
	BeatPhase += DeltaTime * BeatsPerMinute / 60.0f / BeatStretch;

	// Halfway through the cycle the heart is still, so whether the coming beat is skipped, or followed by an extra one, is decided there, and
	// a beat is never cut short. Both happen more as agitation rises.
	if (PreviousPhase < 0.5f && BeatPhase >= 0.5f)
	{
		bSkipBeat = FMath::FRand() < 0.1f * Agitation;
		bExtraBeat = !bSkipBeat && FMath::FRand() < 0.12f * Agitation;
	}
	if (BeatPhase >= 1.0f)
	{
		// The next beat comes early or late, up to about a quarter of a beat at full agitation.
		BeatPhase = FMath::Fractional(BeatPhase);
		BeatStretch = 1.0f + (FMath::FRand() - 0.5f) * 0.55f * Agitation;
		if (!bSkipBeat)
		{
			OnHeartbeat(BeatsPerMinute);
		}
	}

	float Intensity = bSkipBeat ? 0.0f : GetBeatIntensity(BeatPhase);
	if (bExtraBeat)
	{
		Intensity = FMath::Max(Intensity, 0.7f * FMath::Exp(-FMath::Square((BeatPhase - 0.58f) / 0.05f)));
	}
	return Intensity;
}

void UHadesHealthWidget::DriveConditionVisual(const FHadesHealthStatus* Status, float BeatIntensity)
{
	// Faster as agitation rises, and faster still for a moment after a loss. Its pace stalls and surges more, and more often, as it rises.
	ConditionVisual->SetSpeed(FMath::Lerp(CalmSpeed, AgitatedSpeed, Agitation) + 1.5f * CalmSpeed * Flare);
	ConditionVisual->SetIrregularity(Agitation);
	ConditionVisual->SetIrregularityRate(FMath::Lerp(0.7f, 3.5f, Agitation));

	ConditionVisual->SetScalar(AgitationParameter, Agitation);
	ConditionVisual->SetScalar(BeatParameter, BeatIntensity);
	ConditionVisual->SetScalar(FlareParameter, Flare);
	if (Status)
	{
		ConditionVisual->SetScalar(ShapeParameter, ShapeByHealth.GetRichCurveConst()->Eval(GetHealthFraction()), bSnapCondition ? 0.0f : ConditionEaseRate);
		ConditionVisual->SetColor(TintParameter, Status->Color, bSnapCondition ? 0.0f : TintEaseRate);
	}
}

#undef LOCTEXT_NAMESPACE
