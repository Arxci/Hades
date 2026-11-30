#include "Widgets/InventoryItemActionButton.h"

#include "CommonButtonBase.h"
#include "CommonInputSettings.h"
#include "CommonTextBlock.h"
#include "Components/Image.h"
#include "Components/TextBlock.h"
#include "Engine/Texture2D.h"
#include "ICommonInputModule.h"
#include "Input/UIActionBinding.h"

#include "Actions/InventoryItemAction.h"

void UInventoryItemActionButton::NativeOnInitialized()
{
	Super::NativeOnInitialized();

	AvailableStyle = GetStyle() ? GetStyle()->GetClass() : nullptr;
}

void UInventoryItemActionButton::NativePreConstruct()
{
	Super::NativePreConstruct();

	ApplyTextStyle();

	// In the designer too, so Hold Fill shows while Requires Hold is ticked.
	Hold.SetFill(HoldFill, HoldProgressParameter, CompletedFillTime, [this](float Progress)
	{
		OnHoldProgress(Progress);
	});
	Hold.SetRequiresHold(GetRequiresHold());
	FitHoldFill();
}

void UInventoryItemActionButton::NativeConstruct()
{
	Super::NativeConstruct();

	Hold.SetRequiresHold(GetRequiresHold());
}

void UInventoryItemActionButton::NativeDestruct()
{
	Hold.Clear();

	Super::NativeDestruct();
}

// Hold: as on a Modular Button (see FModularButtonHold).
void UInventoryItemActionButton::UpdateHoldData(ECommonInputType CurrentInputType)
{
	// Common UI only gives a button without Hold Data of its own the project's Default Hold Data as it's constructed, and item menus ask for
	// a hold as they list their actions, before then.
	if (!HoldData && ICommonInputModule::GetSettings().GetDefaultHoldData())
	{
		HoldData = ICommonInputModule::GetSettings().GetDefaultHoldData();
	}

	// Common UI calls this whenever Requires Hold is set, and as the input method changes.
	Super::UpdateHoldData(CurrentInputType);
	Hold.SetRequiresHold(GetRequiresHold());
}

void UInventoryItemActionButton::BindTriggeringInputActionToClick()
{
	Super::BindTriggeringInputActionToClick();

	// Modular UI's holds report their progress through the binding. Common UI's button listens to its own binding, so this only adds itself
	// should an engine version not.
	if (const TSharedPtr<FUIActionBinding> Binding = FUIActionBinding::FindBinding(TriggeringBindingHandle))
	{
		if (!Binding->OnHoldActionProgressed.IsBoundToObject(this))
		{
			Binding->OnHoldActionProgressed.AddUObject(this, &ThisClass::NativeOnActionProgress);
		}
	}
}

void UInventoryItemActionButton::HandleTriggeringActionCommited(bool& bPassthrough)
{
	Super::HandleTriggeringActionCommited(bPassthrough);
}

void UInventoryItemActionButton::HandleTriggeringActionCommited()
{
	// Common UI presses a button that requires a hold as soon as its own key goes down, then refuses the press, as no hold completed. So the
	// key holds through Modular UI instead, for the button's hold time, and presses it once that completes.
	if (GetRequiresHold() && CurrentHoldProgress < 1.0f && IsInteractionEnabled())
	{
		FModularButtonHold::HoldKey(*this, TriggeringBindingHandle, GetRequiredHoldTime(), FSimpleDelegate::CreateUObject(this, &ThisClass::PressAfterKeyHold));
		return;
	}
	Super::HandleTriggeringActionCommited();
}

void UInventoryItemActionButton::PressAfterKeyHold()
{
	CurrentHoldProgress = 1.0f;
	Super::HandleTriggeringActionCommited();
}

void UInventoryItemActionButton::HandleButtonPressed()
{
	// A press while the button's own hold runs, such as Accept repeating as it's held, carries on with that hold rather than starting over.
	if (GetRequiresHold() && HoldTickerHandle.IsValid())
	{
		return;
	}
	Super::HandleButtonPressed();
}

void UInventoryItemActionButton::NativeOnActionProgress(float HeldPercent)
{
	Super::NativeOnActionProgress(HeldPercent);

	Hold.ShowProgress(HeldPercent);
}

void UInventoryItemActionButton::HoldReset()
{
	Super::HoldReset();

	// Common UI resets a hold let go early, and a completed one, without reporting it.
	Hold.ShowReset();
}

void UInventoryItemActionButton::NativeOnCurrentTextStyleChanged()
{
	Super::NativeOnCurrentTextStyleChanged();

	ApplyTextStyle();

	// Common UI calls this each time it applies the Style, such as when Set Action changes it to Unavailable Style and back.
	FitHoldFill();
}

void UInventoryItemActionButton::FitHoldFill()
{
	FMargin ButtonPadding;
	GetCurrentButtonPadding(ButtonPadding);
	Hold.SetButtonPadding(ButtonPadding, bHoldFillCoversPadding);
}

void UInventoryItemActionButton::ApplyTextStyle()
{
	// A button Style without text styles leaves the name as it is in the designer.
	UCommonTextBlock* CommonName = Cast<UCommonTextBlock>(NameText);
	const TSubclassOf<UCommonTextStyle> TextStyle = GetCurrentTextStyleClass();
	if (CommonName && TextStyle)
	{
		CommonName->SetStyle(TextStyle);
	}
}

void UInventoryItemActionButton::SetAction(UInventoryItemAction* InAction, const FText& Label, bool bInAvailable, const FText& UnavailableReason)
{
	Action = InAction;
	bAvailable = bInAvailable;

	if (NameText)
	{
		NameText->SetText(Label);
	}
	if (Icon)
	{
		UTexture2D* Texture = Action ? Action->Icon.Get() : nullptr;
		if (Texture)
		{
			Icon->SetBrushFromTexture(Texture);
		}
		Icon->SetVisibility(Texture ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	}
	if (ReasonText)
	{
		const bool bShowReason = !bAvailable && !UnavailableReason.IsEmpty();
		ReasonText->SetText(bShowReason ? UnavailableReason : FText::GetEmpty());
		ReasonText->SetVisibility(bShowReason ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	}

	const TSubclassOf<UCommonButtonStyle> Wanted = !bAvailable && UnavailableStyle ? UnavailableStyle : AvailableStyle;
	const UCommonButtonStyle* Current = GetStyle();
	if (Wanted && (!Current || Current->GetClass() != Wanted))
	{
		SetStyle(Wanted);
	}
	OnActionChanged(bAvailable);
}
