#include "Widgets/ModularPromptTypes.h"

#include "CommonButtonBase.h"
#include "Components/Slider.h"
#include "Components/TextBlock.h"

#include "ModularUINavigationState.h"
#include "Widgets/ModularButton.h"

namespace ModularUI
{
	EModularConfirmStyle ResolveConfirmStyle(EModularEntryConfirmStyle EntryStyle, EModularConfirmStyle MenuStyle)
	{
		switch (EntryStyle)
		{
		case EModularEntryConfirmStyle::Prompt:
			return EModularConfirmStyle::Prompt;
		case EModularEntryConfirmStyle::Hold:
			return EModularConfirmStyle::Hold;
		case EModularEntryConfirmStyle::MenuDefault:
			break;
		}
		return MenuStyle;
	}

	bool ConfirmsByHold(EModularPromptKind Kind, EModularEntryConfirmStyle EntryStyle, EModularConfirmStyle MenuStyle)
	{
		// A hold can't choose a count.
		return Kind == EModularPromptKind::Confirm && ResolveConfirmStyle(EntryStyle, MenuStyle) == EModularConfirmStyle::Hold;
	}
}

void FModularPromptView::Show(const FModularPromptRequest& InRequest)
{
	// Whatever the request says, there's a range to choose from.
	Request = InRequest;
	Request.MinCount = FMath::Max(0, Request.MinCount);
	Request.MaxCount = FMath::Max(Request.MinCount, Request.MaxCount);
	Request.DefaultCount = FMath::Clamp(Request.DefaultCount, Request.MinCount, Request.MaxCount);
	const bool bQuantity = Request.Kind == EModularPromptKind::Quantity;

	if (USlider* Slider = QuantitySlider.Get())
	{
		Slider->SetMinValue(static_cast<float>(Request.MinCount));
		Slider->SetMaxValue(static_cast<float>(Request.MaxCount));
		Slider->SetStepSize(1.0f);
		Slider->SetValue(static_cast<float>(Request.DefaultCount));
		Slider->SetVisibility(bQuantity ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
	}
	if (UTextBlock* Count = QuantityText.Get())
	{
		Count->SetVisibility(bQuantity ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	}
	if (UTextBlock* Title = TitleText.Get())
	{
		Title->SetText(Request.Title);
		Title->SetVisibility(Request.Title.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
	}
	if (UTextBlock* Message = MessageText.Get())
	{
		// It shows as its designer left it, and only goes while there's nothing to say.
		if (Request.Message.IsEmpty() && !OwnMessageVisibility.IsSet())
		{
			OwnMessageVisibility = Message->GetVisibility();
			Message->SetVisibility(ESlateVisibility::Collapsed);
		}
		else if (!Request.Message.IsEmpty() && OwnMessageVisibility.IsSet())
		{
			Message->SetVisibility(OwnMessageVisibility.GetValue());
			OwnMessageVisibility.Reset();
		}
	}
	ShowLabel(ConfirmButton.Get(), Request.ConfirmLabel, OwnConfirmLabel);
	ShowLabel(CancelButton.Get(), Request.CancelLabel, OwnCancelLabel);

	Refresh();
}

void FModularPromptView::ShowLabel(UCommonButtonBase* Button, const FText& Label, TOptional<FText>& OwnLabel)
{
	UModularButton* LabelledButton = Cast<UModularButton>(Button);
	if (!LabelledButton)
	{
		return;
	}
	if (!Label.IsEmpty())
	{
		// Only the first of several questions with a label finds the button's own on it.
		if (!OwnLabel.IsSet())
		{
			OwnLabel = LabelledButton->GetLabelText();
		}
		LabelledButton->SetLabelText(Label);
	}
	else if (OwnLabel.IsSet())
	{
		LabelledButton->SetLabelText(OwnLabel.GetValue());
		OwnLabel.Reset();
	}
}

void FModularPromptView::Refresh() const
{
	const int32 Count = Request.Kind == EModularPromptKind::Quantity ? GetCount() : 0;
	if (UTextBlock* Message = MessageText.Get())
	{
		Message->SetText(FText::FormatNamed(Request.Message, TEXT("Count"), FText::AsNumber(Count), TEXT("Max"), FText::AsNumber(Request.MaxCount)));
	}
	if (UTextBlock* Quantity = QuantityText.Get())
	{
		Quantity->SetText(FText::FormatNamed(QuantityFormat, TEXT("Count"), FText::AsNumber(Count), TEXT("Max"), FText::AsNumber(Request.MaxCount)));
	}
}

int32 FModularPromptView::GetCount() const
{
	if (Request.Kind != EModularPromptKind::Quantity)
	{
		return 0;
	}
	const USlider* Slider = QuantitySlider.Get();
	return Slider ? FMath::Clamp(FMath::RoundToInt32(Slider->GetValue()), Request.MinCount, Request.MaxCount) : Request.DefaultCount;
}

void FModularPromptPressWait::Start(const FVector2D& CursorPosition)
{
	StartPosition = CursorPosition;
	bWaiting = true;
}

void FModularPromptPressWait::Stop()
{
	bWaiting = false;
}

void FModularPromptPressWait::OnPointerAt(const FVector2D& CursorPosition)
{
	// As far as the mouse takes over from the keys: a cursor that's only nudged, or content changing under a still one, isn't the player
	// pointing at an answer.
	if (bWaiting && ModularUI::HasMouseMoved(StartPosition, CursorPosition))
	{
		bWaiting = false;
	}
}
