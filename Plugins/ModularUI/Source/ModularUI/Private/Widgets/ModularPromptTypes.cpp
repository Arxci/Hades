#include "Widgets/ModularPromptTypes.h"

#include "Algo/Compare.h"
#include "CommonButtonBase.h"
#include "Components/PanelWidget.h"
#include "Components/Slider.h"
#include "Components/TextBlock.h"

#include "ModularUI.h"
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

bool FModularPromptView::Show(const FModularPromptRequest& InRequest)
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
	SetCollapsed(MessageText.Get(), Request.Message.IsEmpty(), OwnMessageVisibility);

	const TArray<FModularPromptAnswer> Before = MoveTemp(Answers);
	Answers = GetAnswers(Request);
	CancelAnswer = Answers.Num() - 1;
	if (!Request.Answers.IsEmpty() && !Request.CancelAnswer.IsNone())
	{
		const int32 Named = Answers.IndexOfByPredicate([this](const FModularPromptAnswer& Answer) { return Answer.Name == Request.CancelAnswer; });
		if (Named != INDEX_NONE)
		{
			CancelAnswer = Named;
		}
		else
		{
			UE_LOG(LogModularUI, Warning, TEXT("[Modular UI] %s: its question has no answer %s to count as Cancel, so the last one does."),
				*GetPathNameSafe(Owner.Get()), *Request.CancelAnswer.ToString());
		}
	}

	// The buttons for a yes and a no make way for those of a question's own answers.
	MakeAnswerButtons();
	SetCollapsed(ConfirmButton.Get(), !MadeButtons.IsEmpty(), OwnConfirmVisibility);
	SetCollapsed(CancelButton.Get(), !MadeButtons.IsEmpty(), OwnCancelVisibility);
	ShowLabel(ConfirmButton.Get(), Answers[GetConfirmAnswer()].Label, OwnConfirmLabel);
	ShowLabel(CancelButton.Get(), Answers[GetCancelAnswer()].Label, OwnCancelLabel);

	Refresh();
	return !Algo::CompareBy(Before, Answers, &FModularPromptAnswer::Name);
}

TArray<FModularPromptAnswer> FModularPromptView::GetAnswers(const FModularPromptRequest& InRequest)
{
	return !InRequest.Answers.IsEmpty() ? InRequest.Answers
		: TArray<FModularPromptAnswer>{ { TEXT("Confirm"), InRequest.ConfirmLabel }, { TEXT("Cancel"), InRequest.CancelLabel } };
}

void FModularPromptView::MakeAnswerButtons()
{
	const bool bHasPlace = Owner.IsValid() && AnswerPanel.IsValid() && AnswerButtonClass;
	if (!Request.Answers.IsEmpty())
	{
		TSet<FName> Names;
		for (const FModularPromptAnswer& Answer : Request.Answers)
		{
			Names.Add(Answer.Name);
		}
		if (Names.Num() < Request.Answers.Num() || Names.Contains(NAME_None))
		{
			UE_LOG(LogModularUI, Warning, TEXT("[Modular UI] %s: each answer of its question needs a Name of its own, or whoever asked can't tell which one was picked."),
				*GetPathNameSafe(Owner.Get()));
		}
		if (!bHasPlace)
		{
			UE_LOG(LogModularUI, Warning, TEXT("[Modular UI] %s: nowhere to put the answers of its question, so it only asks with Confirm Button and Cancel Button. Give it an Answer Panel and an Answer Button Class."),
				*GetPathNameSafe(Owner.Get()));
		}
	}

	// The same buttons show one question after another, so one that's lit stays lit when the question changes while it's open.
	const int32 Needed = bHasPlace ? Request.Answers.Num() : 0;
	while (MadeButtons.Num() > Needed)
	{
		if (UCommonButtonBase* Button = MadeButtons.Pop().Get())
		{
			Button->RemoveFromParent();
		}
	}
	while (MadeButtons.Num() < Needed)
	{
		UCommonButtonBase* Button = CreateWidget<UCommonButtonBase>(Owner.Get(), AnswerButtonClass);
		if (!Button)
		{
			break;
		}
		AnswerPanel->AddChild(Button);
		Button->OnClicked().AddWeakLambda(Owner.Get(), [Picked = OnAnswerPicked, Answer = MadeButtons.Num()]() { Picked(Answer); });
		MadeButtons.Add(Button);
	}
	for (int32 Answer = 0; Answer < MadeButtons.Num(); ++Answer)
	{
		if (UModularButton* LabelledButton = Cast<UModularButton>(MadeButtons[Answer].Get()))
		{
			LabelledButton->SetLabelText(Answers[Answer].Label);
		}
	}
}

void FModularPromptView::SetCollapsed(UWidget* Widget, bool bCollapsed, TOptional<ESlateVisibility>& OwnVisibility)
{
	// It shows as its designer left it otherwise. Only the first of several questions that collapse it finds that on it.
	if (Widget && bCollapsed && !OwnVisibility.IsSet())
	{
		OwnVisibility = Widget->GetVisibility();
		Widget->SetVisibility(ESlateVisibility::Collapsed);
	}
	else if (Widget && !bCollapsed && OwnVisibility.IsSet())
	{
		Widget->SetVisibility(OwnVisibility.GetValue());
		OwnVisibility.Reset();
	}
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

int32 FModularPromptView::GetConfirmAnswer() const
{
	return CancelAnswer == 0 && Answers.Num() > 1 ? 1 : 0;
}

bool FModularPromptView::IsConfirmed(int32 Answer) const
{
	return Answers.IsValidIndex(Answer) && (Answer != CancelAnswer || Answers.Num() == 1);
}

FName FModularPromptView::GetAnswerName(int32 Answer) const
{
	return Answers.IsValidIndex(Answer) ? Answers[Answer].Name : FName();
}

UCommonButtonBase* FModularPromptView::GetAnswerButton(int32 Answer) const
{
	if (!MadeButtons.IsEmpty())
	{
		return MadeButtons.IsValidIndex(Answer) ? MadeButtons[Answer].Get() : nullptr;
	}
	if (Answer == GetConfirmAnswer())
	{
		return ConfirmButton.Get();
	}
	return Answer == GetCancelAnswer() ? CancelButton.Get() : nullptr;
}

bool FModularPromptView::IsAnswerButton(const UWidget& Widget) const
{
	return &Widget == ConfirmButton.Get() || &Widget == CancelButton.Get()
		|| MadeButtons.ContainsByPredicate([&Widget](const TWeakObjectPtr<UCommonButtonBase>& Button) { return Button.Get() == &Widget; });
}

bool FModularPromptView::IsOnAnswerButton(const FVector2D& ScreenPosition) const
{
	const auto IsOn = [&ScreenPosition](const TWeakObjectPtr<UCommonButtonBase>& Button)
	{
		return Button.IsValid() && Button->IsVisible() && Button->GetCachedGeometry().IsUnderLocation(ScreenPosition);
	};
	return IsOn(ConfirmButton) || IsOn(CancelButton) || MadeButtons.ContainsByPredicate(IsOn);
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

void FModularPromptPressWait::OnPointerAt(const FVector2D& CursorPosition, bool bAsPlaced)
{
	// As far as the mouse takes over from the keys: a cursor that's only nudged, or that the engine moved, or content changing under a still
	// one, isn't the player pointing at an answer.
	if (bWaiting && !bAsPlaced && ModularUI::HasMouseMoved(StartPosition, CursorPosition))
	{
		bWaiting = false;
	}
}
