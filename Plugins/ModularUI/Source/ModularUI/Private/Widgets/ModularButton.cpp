#include "Widgets/ModularButton.h"

#include "CommonInputSettings.h"
#include "CommonTextBlock.h"
#include "Components/BorderSlot.h"
#include "Components/ButtonSlot.h"
#include "Components/Image.h"
#include "Components/OverlaySlot.h"
#include "Components/PanelWidget.h"
#include "Components/TextBlock.h"
#include "Engine/Texture2D.h"
#include "ICommonInputModule.h"
#include "Input/UIActionBinding.h"

#include "ModularActivatableWidget.h"
#include "ModularUIFocus.h"
#include "Widgets/ModularInputKeyWidget.h"

void UModularButton::SetLabelText(const FText& InText)
{
	LabelText = InText;
	if (Label)
	{
		Label->SetText(LabelText);
	}
}

void UModularButton::SetIconTexture(UTexture2D* InTexture)
{
	IconTexture = InTexture;
	if (Icon && IconTexture)
	{
		// Keeps the designer's Image Size, whatever the texture's size.
		Icon->SetBrushFromTexture(IconTexture, /*bMatchSize*/ false);
	}

	// What holds the icon beside the label, such as a Size Box, hides with it, so its space and padding go too and the label isn't pushed over.
	const ESlateVisibility Shown = IconTexture ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed;
	if (Icon)
	{
		Icon->SetVisibility(Shown);
	}
	UWidget* IconInRow = FindIconInRow();
	if (IconInRow && IconInRow != Icon)
	{
		IconInRow->SetVisibility(Shown);
	}
}

UWidget* UModularButton::FindIconInRow() const
{
	const UPanelWidget* Row = Label ? Label->GetParent() : nullptr;
	UWidget* InRow = Icon;
	while (InRow && Row && InRow->GetParent() != Row)
	{
		InRow = InRow->GetParent();
	}
	return InRow ? InRow : Icon.Get();
}

void UModularButton::NativePreConstruct()
{
	Super::NativePreConstruct();

	SetLabelText(LabelText);
	SetIconTexture(IconTexture);
	SetHoverLit(false);
	ApplyTextStyle();
	ApplyJustification();

	// In the designer too, so Hold Fill shows while Requires Hold is ticked.
	Hold.SetFill(HoldFill, HoldProgressParameter, CompletedFillTime, [this](float Progress)
	{
		OnHoldProgress(Progress);
	});
	Hold.SetRequiresHold(GetRequiresHold());
	FitHoldFill();
}

void UModularButton::NativeConstruct()
{
	Super::NativeConstruct();

	// Menus are reused, and a row can be left lit when its menu closed under the mouse, or filled when it closed as a hold completed.
	SetHoverLit(false);
	ApplyTextStyle();
	ApplyJustification();
	RefreshKeyWidget();
	Hold.SetRequiresHold(GetRequiresHold());
}

void UModularButton::NativeDestruct()
{
	Hold.Clear();

	Super::NativeDestruct();
}

// Hold: Common UI times presses of the button itself and clicks it once a hold completes. The fill shows its progress, and the button's own
// key, which Common UI would press at once and then refuse, holds through Modular UI instead (see FModularButtonHold).
void UModularButton::UpdateHoldData(ECommonInputType CurrentInputType)
{
	// Common UI only gives a button without Hold Data of its own the project's Default Hold Data as it's constructed, so a hold asked for
	// before then, such as by a menu listing its entries as it's pushed, would have no hold time yet.
	if (!HoldData && ICommonInputModule::GetSettings().GetDefaultHoldData())
	{
		HoldData = ICommonInputModule::GetSettings().GetDefaultHoldData();
	}

	// Common UI calls this whenever Requires Hold is set, and as the input method changes.
	Super::UpdateHoldData(CurrentInputType);
	Hold.SetRequiresHold(GetRequiresHold());
}

void UModularButton::BindTriggeringInputActionToClick()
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

void UModularButton::HandleTriggeringActionCommited(bool& bPassthrough)
{
	Super::HandleTriggeringActionCommited(bPassthrough);
}

void UModularButton::HandleTriggeringActionCommited()
{
	// Common UI calls this as soon as the button's own key goes down, and for a button that requires a hold, then refuses the press, as no hold
	// completed. So the key holds through Modular UI, for the button's hold time, and presses the button once that completes. A hold that just
	// completed, of a press of the button or of the key, presses it.
	if (GetRequiresHold() && CurrentHoldProgress < 1.0f && IsInteractionEnabled())
	{
		FModularButtonHold::HoldKey(*this, TriggeringBindingHandle, GetRequiredHoldTime(), FSimpleDelegate::CreateUObject(this, &ThisClass::PressAfterKeyHold));
		return;
	}
	Super::HandleTriggeringActionCommited();
}

void UModularButton::PressAfterKeyHold()
{
	CurrentHoldProgress = 1.0f;
	Super::HandleTriggeringActionCommited();
}

void UModularButton::HandleButtonPressed()
{
	// A press while the button's own hold runs, such as Accept repeating as it's held, carries on with that hold rather than starting over.
	if (GetRequiresHold() && HoldTickerHandle.IsValid())
	{
		return;
	}
	Super::HandleButtonPressed();
}

void UModularButton::NativeOnActionProgress(float HeldPercent)
{
	Super::NativeOnActionProgress(HeldPercent);

	Hold.ShowProgress(HeldPercent);
}

void UModularButton::HoldReset()
{
	Super::HoldReset();

	// Common UI resets a hold let go early, and a completed one, without reporting it.
	Hold.ShowReset();
}

void UModularButton::NativeOnEnabled()
{
	Super::NativeOnEnabled();

	RefreshKeyWidget();
}

void UModularButton::NativeOnDisabled()
{
	Super::NativeOnDisabled();

	RefreshKeyWidget();
}

void UModularButton::UpdateInputActionWidget()
{
	// Common UI updates its own Input Action Widget here, such as when the button's triggering action changes.
	Super::UpdateInputActionWidget();

	RefreshKeyWidget();
}

void UModularButton::RefreshKeyWidget()
{
	if (!KeyWidget)
	{
		return;
	}

	// Only the button's own key, never Accept's: none without a triggering action, and none while the button can't be pressed, unless
	// Common UI's Display Input Action When Not Interactable says to show it then too.
	const bool bPressable = GetIsEnabled() && IsInteractionEnabled();
	const UInputAction* ShownAction = bPressable || bDisplayInputActionWhenNotInteractable ? GetEnhancedInputAction() : nullptr;
	if (KeyWidget->GetInputAction() != ShownAction)
	{
		KeyWidget->SetInputAction(ShownAction);
	}
}

void UModularButton::NativeOnHovered()
{
	Super::NativeOnHovered();

	SetHoverLit(true);
	SetHighlightedForDescription(true);
}

void UModularButton::NativeOnUnhovered()
{
	Super::NativeOnUnhovered();

	SetHoverLit(false);
	SetHighlightedForDescription(false);
}

void UModularButton::NativeOnAddedToFocusPath(const FFocusEvent& InFocusEvent)
{
	Super::NativeOnAddedToFocusPath(InFocusEvent);

	SetHighlightedForDescription(true);
}

void UModularButton::NativeOnRemovedFromFocusPath(const FFocusEvent& InFocusEvent)
{
	Super::NativeOnRemovedFromFocusPath(InFocusEvent);

	SetHighlightedForDescription(false);
}

void UModularButton::SetDescription(const FText& InDescription)
{
	Description = InDescription;
	if (IsHovered() || HasAnyUserFocus())
	{
		SetHighlightedForDescription(true);
	}
}

void UModularButton::SetHighlightedForDescription(bool bHighlighted)
{
	// Buttons without a description leave the screen's Description Text as it is, such as the last option's while the mouse crosses them.
	UModularActivatableWidget* Screen = !IsDesignTime() ? ModularUI::FindDescriptionOwner(*this) : nullptr;
	if (!Screen)
	{
		return;
	}
	if (!bHighlighted)
	{
		Screen->UnhighlightForDescription(this);
	}
	else if (!Description.IsEmpty())
	{
		Screen->HighlightForDescription(this);
	}
}

void UModularButton::NativeOnSelected(bool bBroadcast)
{
	Super::NativeOnSelected(bBroadcast);

	RefreshIconColor();
}

void UModularButton::NativeOnDeselected(bool bBroadcast)
{
	Super::NativeOnDeselected(bBroadcast);

	RefreshIconColor();
}

void UModularButton::NativeOnCurrentTextStyleChanged()
{
	Super::NativeOnCurrentTextStyleChanged();

	ApplyTextStyle();

	// Common UI calls this each time it applies the Style, such as when Set Style changes it.
	FitHoldFill();
}

void UModularButton::FitHoldFill()
{
	FMargin ButtonPadding;
	GetCurrentButtonPadding(ButtonPadding);
	Hold.SetButtonPadding(ButtonPadding, bHoldFillCoversPadding);
}

void UModularButton::SetHoverLit(bool bInHoverLit)
{
	bHoverLit = bInHoverLit;
	RefreshIconColor();
}

void UModularButton::RefreshIconColor()
{
	if (Icon)
	{
		Icon->SetColorAndOpacity(bHoverLit || GetSelected() ? LitIconColor : IconColor);
	}
}

void UModularButton::ApplyTextStyle()
{
	// As Common Bound Action Button does for its label. A button Style without text styles leaves the label as it is in the designer.
	UCommonTextBlock* CommonLabel = Cast<UCommonTextBlock>(Label);
	const TSubclassOf<UCommonTextStyle> TextStyle = GetCurrentTextStyleClass();
	if (CommonLabel && TextStyle)
	{
		CommonLabel->SetStyle(TextStyle);
	}
}

void UModularButton::ApplyJustification()
{
	// The designer's layout stands.
	if (Justification == EModularButtonJustify::AsDesigned)
	{
		return;
	}

	const EHorizontalAlignment RowAlignment = Justification == EModularButtonJustify::Center ? HAlign_Center
		: Justification == EModularButtonJustify::Right ? HAlign_Right
		: HAlign_Left;
	if (Label)
	{
		Label->SetJustification(Justification == EModularButtonJustify::Center ? ETextJustify::Center
			: Justification == EModularButtonJustify::Right ? ETextJustify::Right
			: ETextJustify::Left);
	}

	// The Horizontal Box holding the icon and label moves as one: in an Overlay or a Border, or in the button itself when it's the root.
	const UWidget* Row = Label ? Label->GetParent() : Icon ? Icon->GetParent() : nullptr;
	UPanelSlot* RowSlot = Row ? Row->Slot.Get() : nullptr;
	if (UOverlaySlot* InOverlay = Cast<UOverlaySlot>(RowSlot))
	{
		InOverlay->SetHorizontalAlignment(RowAlignment);
	}
	else if (UBorderSlot* InBorder = Cast<UBorderSlot>(RowSlot))
	{
		InBorder->SetHorizontalAlignment(RowAlignment);
	}
	else if (UButtonSlot* InButton = Cast<UButtonSlot>(RowSlot))
	{
		InButton->SetHorizontalAlignment(RowAlignment);
	}
}
