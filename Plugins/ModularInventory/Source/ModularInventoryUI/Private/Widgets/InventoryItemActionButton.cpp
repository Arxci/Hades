#include "Widgets/InventoryItemActionButton.h"

#include "CommonButtonBase.h"
#include "CommonTextBlock.h"
#include "Components/TextBlock.h"
#include "Engine/Texture2D.h"

#include "Actions/InventoryItemAction.h"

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

void UInventoryItemActionButton::SetAction(UInventoryItemAction* InAction, const FText& InLabel, bool bInAvailable, const FText& UnavailableReason)
{
	Action = InAction;

	// Without a name or a picture to show, the button keeps its own. The name goes in Modular Button's Label, and in Name Text too while the
	// button still has one, from before it was a Modular Button.
	if (!InLabel.IsEmpty())
	{
		SetLabelText(InLabel);
		if (NameText)
		{
			NameText->SetText(InLabel);
		}
	}
	if (Action && Action->Icon)
	{
		SetIconTexture(Action->Icon);
	}
	if (ReasonText)
	{
		const bool bShowReason = !bInAvailable && !UnavailableReason.IsEmpty();
		ReasonText->SetText(bShowReason ? UnavailableReason : FText::GetEmpty());
		ReasonText->SetVisibility(bShowReason ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	}

	// Locked, it can still be the highlight and be pressed, so its menu can say why it can't run.
	SetIsLocked(!bInAvailable);
	OnActionChanged(bInAvailable);
}
