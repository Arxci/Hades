#include "ModularButtonHold.h"

#include "CommonButtonBase.h"
#include "Components/Image.h"
#include "Components/OverlaySlot.h"
#include "Components/ProgressBar.h"
#include "Components/Widget.h"
#include "InputAction.h"
#include "Materials/MaterialInstanceDynamic.h"

#include "ModularUIHoldSubsystem.h"

FModularButtonHold::~FModularButtonHold()
{
	StopCompletedTimer();
}

void FModularButtonHold::SetFill(UWidget* InFill, FName InParameter, float InCompletedFillTime, TFunction<void(float)>&& InOnProgress)
{
	// Buttons set their fill each time they're constructed. Only another fill has its slot's Padding taken afresh.
	if (Fill.Get() != InFill)
	{
		GivenPadding.Reset();
	}
	Fill = InFill;
	Parameter = InParameter;
	CompletedFillTime = FMath::Max(InCompletedFillTime, 0.0f);
	OnProgress = MoveTemp(InOnProgress);
}

void FModularButtonHold::SetButtonPadding(const FMargin& ButtonPadding, bool bCoverPadding)
{
	UWidget* FillWidget = Fill.Get();
	UOverlaySlot* FillSlot = FillWidget ? Cast<UOverlaySlot>(FillWidget->Slot) : nullptr;
	if (!FillSlot)
	{
		return;
	}

	// Padding this didn't give the slot is the slot's own, such as the designer's.
	const FMargin Current = FillSlot->GetPadding();
	if (!GivenPadding.IsSet() || Current != GivenPadding.GetValue())
	{
		LaidOutPadding = Current;
	}

	const FMargin Wanted = GetFillPadding(LaidOutPadding, ButtonPadding, bCoverPadding);
	GivenPadding = Wanted;
	if (Wanted != Current)
	{
		FillSlot->SetPadding(Wanted);
	}
}

FMargin FModularButtonHold::GetFillPadding(const FMargin& LaidOut, const FMargin& ButtonPadding, bool bCoverPadding)
{
	// An Overlay slot set to Fill places its child at the slot's Padding, sized to the Overlay less it, so a negative Padding reaches past the
	// Overlay by that much. The Overlay adds the Padding to the child's desired size, so a negative one never makes the button bigger.
	if (!bCoverPadding)
	{
		return LaidOut;
	}
	return FMargin(LaidOut.Left - ButtonPadding.Left, LaidOut.Top - ButtonPadding.Top, LaidOut.Right - ButtonPadding.Right, LaidOut.Bottom - ButtonPadding.Bottom);
}

void FModularButtonHold::SetRequiresHold(bool bInRequiresHold)
{
	bRequiresHold = bInRequiresHold;

	// Never hit-testable, so it never takes a press meant for the button. Buttons that don't hold look as they did without it.
	if (UWidget* FillWidget = Fill.Get())
	{
		FillWidget->SetVisibility(bRequiresHold ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	}
	Clear();
}

void FModularButtonHold::ShowProgress(float Progress)
{
	Progress = FMath::Clamp(Progress, 0.0f, 1.0f);
	if (bShowingCompleted)
	{
		// What's reported after a hold completes, such as its drop to 0, waits until the fill has shown it complete. A hold starting again cuts
		// that short.
		if (Progress <= 0.0f || Progress >= 1.0f)
		{
			return;
		}
		StopCompletedTimer();
	}

	Apply(Progress);
	if (Progress >= 1.0f && CompletedFillTime > 0.0f)
	{
		bShowingCompleted = true;
		CompletedHandle = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([this](float)
		{
			CompletedHandle = FTSTicker::FDelegateHandle();
			bShowingCompleted = false;
			Apply(0.0f);
			return false;
		}), CompletedFillTime);
	}
}

void FModularButtonHold::ShowReset()
{
	if (!bShowingCompleted)
	{
		Apply(0.0f);
	}
}

void FModularButtonHold::Clear()
{
	StopCompletedTimer();
	Apply(0.0f);
}

void FModularButtonHold::Apply(float Progress)
{
	const bool bChanged = Progress != Shown;
	Shown = Progress;

	// Set even when unchanged, as the material starts at whatever its parameter's default is. Not in the designer, where the material is left
	// as it's made.
	UWidget* FillWidget = Fill.Get();
	if (FillWidget && !FillWidget->IsDesignTime())
	{
		if (UImage* Image = Cast<UImage>(FillWidget))
		{
			if (UMaterialInstanceDynamic* Material = Image->GetDynamicMaterial())
			{
				Material->SetScalarParameterValue(Parameter, Progress);
			}
		}
		else if (UProgressBar* Bar = Cast<UProgressBar>(FillWidget))
		{
			Bar->SetPercent(Progress);
		}
	}

	if (bChanged && OnProgress)
	{
		OnProgress(Progress);
	}
}

void FModularButtonHold::StopCompletedTimer()
{
	if (CompletedHandle.IsValid())
	{
		FTSTicker::GetCoreTicker().RemoveTicker(CompletedHandle);
		CompletedHandle = FTSTicker::FDelegateHandle();
	}
	bShowingCompleted = false;
}

bool FModularButtonHold::HoldKey(const UCommonButtonBase& Button, FUIActionBindingHandle Binding, float HoldSeconds, const FSimpleDelegate& OnComplete)
{
	const UInputAction* InputAction = Button.GetEnhancedInputAction();
	UModularUIHoldSubsystem* Holds = UModularUIHoldSubsystem::Get(Button);
	if (!InputAction || !Holds || !Binding.IsValid() || HoldSeconds <= 0.0f)
	{
		return false;
	}

	Holds->StartHold(*InputAction, Binding, HoldSeconds, OnComplete);
	return true;
}
