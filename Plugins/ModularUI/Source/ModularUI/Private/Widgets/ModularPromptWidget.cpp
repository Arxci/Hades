#include "Widgets/ModularPromptWidget.h"

#include "CommonButtonBase.h"
#include "CommonInputSubsystem.h"
#include "Components/Slider.h"
#include "Components/TextBlock.h"
#include "InputCoreTypes.h"

#include "ModularUICursorSubsystem.h"
#include "ModularUISettings.h"

#define LOCTEXT_NAMESPACE "ModularPromptWidget"

UModularPromptWidget::UModularPromptWidget(const FObjectInitializer& ObjectInitializer) : Super(ObjectInitializer)
{
	bIsBackHandler = true;
	bIsModal = true;
	InputConfig = EModularUIInputMode::Menu;

	// As the same question asked inline in a context menu: the keys go round its answers, and action bars show Select and Back.
	NavigationEdge = EModularNavigationEdge::Wrap;
	ConfirmDisplayName = LOCTEXT("Select", "Select");
	bIsBackActionDisplayedInActionBar = true;
}

void UModularPromptWidget::PostLoad()
{
	Super::PostLoad();

#if WITH_EDITORONLY_DATA
	// Dialogs saved before Right Click replaced Right Click Cancels. Only a dialog that turned it off saved it, so only that's carried over.
	if (!bRightClickCancels_DEPRECATED)
	{
		RightClick = EModularPromptRightClick::Ignore;
		bRightClickCancels_DEPRECATED = true;
	}
#endif
}

void UModularPromptWidget::SetRightClickForQuestion(EModularPromptRightClick InRightClick)
{
	RightClickForQuestion = InRightClick;
}

bool UModularPromptWidget::DoesRightClickCancel() const
{
	switch (RightClickForQuestion.Get(RightClick))
	{
	case EModularPromptRightClick::Cancel:
		return true;
	case EModularPromptRightClick::Ignore:
		return false;
	case EModularPromptRightClick::ProjectDefault:
		break;
	}
	return GetDefault<UModularUISettings>()->ExtraBackKeys.Contains(EKeys::RightMouseButton);
}

void UModularPromptWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();

	View.TitleText = TitleText;
	View.MessageText = PromptText;
	View.ConfirmButton = ConfirmButton;
	View.CancelButton = CancelButton;
	View.QuantitySlider = QuantitySlider;
	View.QuantityText = QuantityText;
	View.QuantityFormat = QuantityFormat;

	if (ConfirmButton)
	{
		ConfirmButton->OnClicked().AddUObject(this, &ThisClass::Confirm);
	}
	if (CancelButton)
	{
		CancelButton->OnClicked().AddUObject(this, &ThisClass::Cancel);
	}
	if (QuantitySlider)
	{
		QuantitySlider->OnValueChanged.AddUniqueDynamic(this, &ThisClass::HandleQuantityChanged);
	}
}

void UModularPromptWidget::SetRequest(const FModularPromptRequest& InRequest)
{
	View.Show(InRequest);
	OnRequestChanged(View.GetRequest());
}

void UModularPromptWidget::SetOnAnswered(TFunction<void(bool bConfirmed, int32 Count)>&& InOnAnswered)
{
	OnAnsweredNative = MoveTemp(InOnAnswered);
}

FModularPromptRequest UModularPromptWidget::GetRequest() const
{
	return View.GetRequest();
}

int32 UModularPromptWidget::GetChosenCount() const
{
	return View.GetCount();
}

void UModularPromptWidget::HandleQuantityChanged(float Value)
{
	View.Refresh();
}

void UModularPromptWidget::NativeOnActivated()
{
	// Dialogs are reused, so each opening waits for an answer of its own; shown again from under another widget, it still waits for this one.
	if (!IsCovered())
	{
		bAnswered = false;
	}

	Super::NativeOnActivated();

	// The question appears under a still cursor, such as where the button that asked it was clicked: its answers take mouse presses only
	// once the pointer moves.
	const UModularUICursorSubsystem* CursorSubsystem = UModularUICursorSubsystem::Get(GetOwningLocalPlayer());
	const TOptional<FVector2D> CursorPosition = CursorSubsystem ? CursorSubsystem->GetCursorPosition() : TOptional<FVector2D>();
	if (CursorPosition.IsSet())
	{
		PressWait.Start(CursorPosition.GetValue());
	}
	else
	{
		PressWait.Stop();
	}
}

void UModularPromptWidget::NativeOnDeactivated()
{
	// Only covered by a widget pushed over it on its layer, such as another question, it still waits for its answer.
	if (!IsClosing() && IsCoveredOnLayer())
	{
		Super::NativeOnDeactivated();
		return;
	}

	// Closed without an answer, such as by its layer being cleared: that's a no.
	if (!bAnswered)
	{
		Answer(false, /*bClose*/ false);
	}
	OnAnsweredNative = TFunction<void(bool, int32)>();

	// Layers reuse dialogs, so the next question starts as the dialog was made.
	RightClickForQuestion.Reset();
	PressWait.Stop();

	Super::NativeOnDeactivated();
}

void UModularPromptWidget::NativeDestruct()
{
	// Taken off its layer while covered, it never shows again to be answered: that's a no.
	if (IsCovered() && !bAnswered)
	{
		Answer(false, /*bClose*/ false);
		OnAnsweredNative = TFunction<void(bool, int32)>();
		RightClickForQuestion.Reset();
		PressWait.Stop();
	}

	Super::NativeDestruct();
}

UWidget* UModularPromptWidget::FindFocusTarget() const
{
	// What the Blueprint says, then the prompt's own start, each time it's asked: a prompt always starts on the answer below, so it doesn't
	// ask the base class, which would answer with the widget that had focus last.
	if (UWidget* Target = GetBlueprintFocusTarget())
	{
		return Target;
	}

	// The count to choose, then the safe answer to a confirmation, or else the yes.
	if (View.GetRequest().Kind == EModularPromptKind::Quantity && QuantitySlider && QuantitySlider->IsVisible())
	{
		return QuantitySlider.Get();
	}
	if (bConfirmStartsOnCancel && CancelButton && CancelButton->IsVisible())
	{
		return CancelButton.Get();
	}
	return ConfirmButton ? static_cast<UWidget*>(ConfirmButton.Get()) : static_cast<UWidget*>(CancelButton.Get());
}

bool UModularPromptWidget::NativeOnHandleBackAction()
{
	if (!IsClosing() && !BP_OnHandleBackAction())
	{
		Cancel();
	}
	return true;
}

FReply UModularPromptWidget::NativeOnPreviewMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	// A press where the pointer has moved to counts as the move it took, before the base asks whether the answers take it.
	PressWait.OnPointerAt(FVector2D(InMouseEvent.GetScreenSpacePosition()));
	return Super::NativeOnPreviewMouseButtonDown(InGeometry, InMouseEvent);
}

FReply UModularPromptWidget::NativeOnMouseMove(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	PressWait.OnPointerAt(FVector2D(InMouseEvent.GetScreenSpacePosition()));
	return Super::NativeOnMouseMove(InGeometry, InMouseEvent);
}

bool UModularPromptWidget::KeepsPressFromContent(const FPointerEvent& MouseEvent) const
{
	if (!PressWait.IsWaiting() || MouseEvent.GetEffectingButton() != EKeys::LeftMouseButton)
	{
		return Super::KeepsPressFromContent(MouseEvent);
	}

	// Until the pointer moves, the answers take no left-click, the press that answers them, though a gamepad's Accept, a press Common UI makes
	// at the hidden cursor, still answers. Other buttons, such as a right-click that cancels, are left to the dialog.
	const UCommonInputSubsystem* Input = UCommonInputSubsystem::Get(GetOwningLocalPlayer());
	if (Input && Input->GetIsGamepadSimulatedClick())
	{
		return false;
	}
	return IsOnAnswer(FVector2D(MouseEvent.GetScreenSpacePosition()));
}

bool UModularPromptWidget::IsOnAnswer(const FVector2D& ScreenPosition) const
{
	const auto IsOn = [&ScreenPosition](const UCommonButtonBase* Button)
	{
		return Button && Button->IsVisible() && Button->GetCachedGeometry().IsUnderLocation(ScreenPosition);
	};
	return IsOn(ConfirmButton) || IsOn(CancelButton);
}

FText UModularPromptWidget::GetDescriptionOf(const UWidget& Widget) const
{
	// The answers say nothing of their own, as the question is on screen, as they don't inline in a context menu.
	if (&Widget == ConfirmButton.Get() || &Widget == CancelButton.Get())
	{
		return FText::GetEmpty();
	}
	return Super::GetDescriptionOf(Widget);
}

FReply UModularPromptWidget::NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	if (IsClosing())
	{
		return FReply::Handled();
	}

	// A press that leaves the dialog open, such as on its empty space, keeps focus on the answer it's on, and so does one that cancels it, so
	// the answer stays lit until the dialog has gone, as it does when a key cancels it.
	const FKey Button = InMouseEvent.GetEffectingButton();
	if (Button == EKeys::RightMouseButton)
	{
		if (DoesRightClickCancel())
		{
			Cancel();
		}
		return KeepFocusThroughPress(FReply::Handled(), InMouseEvent);
	}

	// The project's Extra Back Keys answer no, as Back does, on the dialog or off it. Right Click decides the right mouse button.
	if (Button != EKeys::LeftMouseButton && GetDefault<UModularUISettings>()->ExtraBackKeys.Contains(Button))
	{
		Cancel();
		return KeepFocusThroughPress(FReply::Handled(), InMouseEvent);
	}

	// Only a left-click off the dialog cancels it, as Click Outside Cancels says.
	const bool bOnPanel = PromptPanel && PromptPanel->GetCachedGeometry().IsUnderLocation(InMouseEvent.GetScreenSpacePosition());
	if (!bOnPanel && PromptPanel && bClickOutsideCancels && Button == EKeys::LeftMouseButton)
	{
		Cancel();
	}

	// Presses on the dialog reach its buttons first, so whatever comes here goes no further.
	return KeepFocusThroughPress(FReply::Handled(), InMouseEvent);
}

FReply UModularPromptWidget::NativeOnMouseButtonDoubleClick(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	// The second of two quick presses comes as a double-click: a press like the first.
	return NativeOnMouseButtonDown(InGeometry, InMouseEvent);
}

void UModularPromptWidget::Confirm()
{
	Answer(true, /*bClose*/ true);
}

void UModularPromptWidget::Cancel()
{
	Answer(false, /*bClose*/ true);
}

void UModularPromptWidget::Answer(bool bConfirmed, bool bClose)
{
	if (bAnswered)
	{
		return;
	}

	// Answered once: who's told is noted first, as an answer can lead to another question on this same dialog, which someone else waits for.
	bAnswered = true;
	const int32 Count = bConfirmed ? View.GetCount() : 0;
	TFunction<void(bool, int32)> Callback = MoveTemp(OnAnsweredNative);
	OnAnsweredNative = TFunction<void(bool, int32)>();
	const FModularPromptAnsweredSignature Answered = OnAnswered;
	if (bClose && !IsClosing())
	{
		CloseWidget();
	}

	if (Callback)
	{
		Callback(bConfirmed, Count);
	}
	Answered.Broadcast(bConfirmed, Count);
}

#undef LOCTEXT_NAMESPACE
