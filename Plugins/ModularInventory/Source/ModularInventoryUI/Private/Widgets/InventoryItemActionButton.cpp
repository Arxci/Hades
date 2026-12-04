#include "Widgets/InventoryItemActionButton.h"

#include "CommonButtonBase.h"
#include "CommonTextBlock.h"
#include "Components/TextBlock.h"
#include "Engine/Texture2D.h"

#include "Actions/InventoryItemAction.h"

void UInventoryItemActionButton::NativeOnInitialized()
{
	Super::NativeOnInitialized();

	// Style as the button was made, which Modular Button keeps as its base look: the look an action that can run has.
	AvailableStyle = GetBaseStyle();
}

void UInventoryItemActionButton::NativePreConstruct()
{
	Super::NativePreConstruct();

	ApplyNameTextStyle();
}

void UInventoryItemActionButton::NativeOnCurrentTextStyleChanged()
{
	// Modular Button styles Label and fits Hold Fill each time Common UI applies the Style, such as when Set Action changes it.
	Super::NativeOnCurrentTextStyleChanged();

	ApplyNameTextStyle();
}

void UInventoryItemActionButton::ApplyNameTextStyle()
{
	// A button Style without text styles leaves the name as it is in the designer.
	UCommonTextBlock* CommonName = Cast<UCommonTextBlock>(NameText);
	const TSubclassOf<UCommonTextStyle> TextStyle = GetCurrentTextStyleClass();
	if (CommonName && TextStyle)
	{
		CommonName->SetStyle(TextStyle);
	}
}

TSubclassOf<UCommonButtonStyle> UInventoryItemActionButton::GetHighlightStyleToShow() const
{
	// An action that can't run lights up in a look of its own, when it has one.
	return !bAvailable && UnavailableHighlightStyle ? UnavailableHighlightStyle : Super::GetHighlightStyleToShow();
}

void UInventoryItemActionButton::SetAction(UInventoryItemAction* InAction, const FText& InLabel, bool bInAvailable, const FText& UnavailableReason)
{
	Action = InAction;
	bAvailable = bInAvailable;

	// The name goes in Modular Button's Label, and in Name Text too while the button still has one, from before it was a Modular Button.
	SetLabelText(InLabel);
	if (NameText)
	{
		NameText->SetText(InLabel);
	}
	SetIconTexture(Action ? Action->Icon.Get() : nullptr);
	if (ReasonText)
	{
		const bool bShowReason = !bAvailable && !UnavailableReason.IsEmpty();
		ReasonText->SetText(bShowReason ? UnavailableReason : FText::GetEmpty());
		ReasonText->SetVisibility(bShowReason ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	}

	// The look while it isn't the highlight. Modular Button shows Get Highlight Style To Show while it is, which follows whether it can run.
	SetBaseStyle(!bAvailable && UnavailableStyle ? UnavailableStyle : AvailableStyle);
	OnActionChanged(bAvailable);
}
