#include "Widgets/ModularContextMenuWidget.h"

#include "Blueprint/SlateBlueprintLibrary.h"
#include "Blueprint/WidgetLayoutLibrary.h"
#include "Blueprint/WidgetTree.h"
#include "CommonButtonBase.h"
#include "CommonInputSubsystem.h"
#include "CommonInputTypeEnum.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/PanelWidget.h"
#include "Components/Slider.h"
#include "Components/TextBlock.h"
#include "Engine/LocalPlayer.h"
#include "Engine/Texture2D.h"
#include "Framework/Application/SlateApplication.h"
#include "Framework/Application/SlateUser.h"
#include "Input/CommonUIInputTypes.h"
#include "InputCoreTypes.h"
#include "Layout/ArrangedChildren.h"
#include "Layout/WidgetPath.h"
#include "UObject/ObjectKey.h"
#include "Widgets/SWindow.h"

#if WITH_EDITOR
#include "Editor/WidgetCompilerLog.h"
#endif

#include "Layers/ModularUISubsystem.h"
#include "ModularUI.h"
#include "ModularUICompile.h"
#include "ModularUICursorSubsystem.h"
#include "ModularUIFocus.h"
#include "ModularUISettings.h"
#include "Widgets/ModularButton.h"
#include "Widgets/ModularPromptWidget.h"

#define LOCTEXT_NAMESPACE "ModularContextMenuWidget"

namespace
{
	/** How long a menu goes along with an anchor that moves, in seconds, so it comes to rest beside one that never does, such as one that pulses. */
	constexpr float MaxFollowTime = 1.0f;

	/**
	 * Where a widget is laid out now, whatever has moved it since it was last drawn, such as a screen that slides in, so it's where it will be drawn
	 * next. Where it was last drawn, if it's hidden.
	 */
	FGeometry ArrangeNow(const TSharedRef<SWidget>& Widget)
	{
		if (Widget->Advanced_IsWindow())
		{
			return StaticCastSharedRef<SWindow>(Widget)->GetWindowGeometryInScreen();
		}
		if (const TSharedPtr<SWidget> Parent = Widget->GetParentWidget())
		{
			FArrangedChildren Arranged(EVisibility::Visible);
			Parent->ArrangeChildren(ArrangeNow(Parent.ToSharedRef()), Arranged);
			for (int32 Index = 0; Index < Arranged.Num(); ++Index)
			{
				if (Arranged[Index].Widget == Widget)
				{
					return Arranged[Index].Geometry;
				}
			}
		}
		return Widget->GetTickSpaceGeometry();
	}

	FBox2D GetAbsoluteBox(const TSharedPtr<SWidget>& Widget)
	{
		const FGeometry Geometry = Widget ? ArrangeNow(Widget.ToSharedRef()) : FGeometry();
		return FBox2D(Geometry.GetAbsolutePosition(), Geometry.LocalToAbsolute(Geometry.GetLocalSize()));
	}

	/** Top Left moved in as far as it takes for something of Size to fit inside Bounds, or onto their top or left edge where it's bigger. */
	FVector2D KeepIn(const FVector2D& TopLeft, const FVector2D& Size, const FBox2D& Bounds)
	{
		const FVector2D LastTopLeft = (Bounds.Max - Size).ComponentMax(Bounds.Min);
		return FVector2D(FMath::Clamp(TopLeft.X, Bounds.Min.X, LastTopLeft.X), FMath::Clamp(TopLeft.Y, Bounds.Min.Y, LastTopLeft.Y));
	}

	/** The first button that can take focus in Root, skipping whatever is hidden, such as a prompt that isn't asking. */
	UCommonButtonBase* FindFirstButtonIn(UWidget* Root)
	{
		if (!Root || !Root->IsVisible())
		{
			return nullptr;
		}
		if (UCommonButtonBase* Button = Cast<UCommonButtonBase>(Root))
		{
			return Button->GetIsEnabled() ? Button : nullptr;
		}
		if (const UPanelWidget* Panel = Cast<UPanelWidget>(Root))
		{
			for (int32 Index = 0; Index < Panel->GetChildrenCount(); ++Index)
			{
				if (UCommonButtonBase* Found = FindFirstButtonIn(Panel->GetChildAt(Index)))
				{
					return Found;
				}
			}
		}
		return nullptr;
	}

	/** Whether the widget is on the path, such as the path to the widget taking focus. */
	bool IsOnPath(const FWidgetPath& Path, const SWidget& Widget)
	{
		for (int32 Index = 0; Index < Path.Widgets.Num(); ++Index)
		{
			if (&Path.Widgets[Index].Widget.Get() == &Widget)
			{
				return true;
			}
		}
		return false;
	}

	/** Has Slate work out again what's under the still cursor at the end of the frame, such as after the entries gave way to a prompt. */
	void RefreshHoverUnderCursor(const ULocalPlayer* LocalPlayer)
	{
		if (UModularUICursorSubsystem* CursorSubsystem = UModularUICursorSubsystem::Get(LocalPlayer))
		{
			CursorSubsystem->RefreshHoverUnderCursor();
		}
	}

	/** Whether a widget was hidden in the designer, so it's shown as Visibility once something asks for it. */
	ESlateVisibility GetShownVisibility(const UWidget& Widget, ESlateVisibility Visibility)
	{
		const ESlateVisibility Designed = Widget.GetVisibility();
		const bool bDesignedHidden = Designed == ESlateVisibility::Collapsed || Designed == ESlateVisibility::Hidden;
		return bDesignedHidden ? Visibility : Designed;
	}
}

UModularContextMenuWidget::UModularContextMenuWidget(const FObjectInitializer& ObjectInitializer) : Super(ObjectInitializer)
{
	bIsBackHandler = true;

	// The arrow keys and a gamepad stay on the menu, going round from its last entry to its first, as menus do.
	NavigationEdge = EModularNavigationEdge::Wrap;

	// Whatever is under the menu keeps its actions to itself while the menu is open, even in a stack inside a screen.
	bIsModal = true;
	InputConfig = EModularUIInputMode::Menu;
}

void UModularContextMenuWidget::PostLoad()
{
	Super::PostLoad();

#if WITH_EDITORONLY_DATA
	// Keep Entry Highlighted became Always Show Highlight, one setting for every menu, so there's nothing to carry over: a menu that had it on
	// is named, once as its class loads, until it's saved again, which drops the old value.
	if (bKeepEntryHighlighted_DEPRECATED && HasAnyFlags(RF_ClassDefaultObject))
	{
		UE_LOG(LogModularUI, Warning, TEXT("[Modular UI] %s had Keep Entry Highlighted on. It's gone: Always Show Highlight, in Project Settings > Plugins > Modular UI > Highlight, keeps one entry highlighted in every menu, shown with its Modular Button's Highlight Style rather than the Selected look. Save the menu to stop this warning."),
			*GetPathNameSafe(GetClass()));
	}
#endif
}

#if WITH_EDITOR
void UModularContextMenuWidget::ValidateCompiledWidgetTree(const UWidgetTree& BlueprintWidgetTree, IWidgetCompilerLog& CompileLog) const
{
	Super::ValidateCompiledWidgetTree(BlueprintWidgetTree, CompileLog);

	// The menu is moved beside its anchor through its slot in the canvas.
	const UWidget* Panel = BlueprintWidgetTree.FindWidget(GET_MEMBER_NAME_CHECKED(UModularContextMenuWidget, MenuPanel));
	if (Panel && Placement != EModularMenuPlacement::AsDesigned && !Cast<UCanvasPanelSlot>(Panel->Slot))
	{
		CompileLog.Warning(LOCTEXT("PanelOutsideCanvas", "MenuPanel isn't directly in a Canvas Panel, so Placement, Menu Gap and Screen Padding do nothing: the menu opens where the designer has it, rather than beside what it's for. Put MenuPanel in a Canvas Panel that fills the screen, or set Placement to As Designed."));
	}

	// A menu laid out in its parent class has no widgets of its own here, and one that asks in a dialog needs none for it.
	const bool bAsksInDialog = PromptPresentation == EModularPromptPresentation::Dialog && PromptClass && PromptLayer.IsValid();
	if (!BlueprintWidgetTree.RootWidget || bAsksInDialog)
	{
		return;
	}

	// Without a question's widgets, a menu does what asks first at once, on purpose. With some of them, but not the two that it takes, one was left
	// out, or its name misspelled. A menu whose questions all list their answers needs no Confirm Button, and has no Cancel Button either.
	const auto Has = [&BlueprintWidgetTree](const FName Name) { return BlueprintWidgetTree.FindWidget(Name) != nullptr; };
	const FName PromptPanelName = GET_MEMBER_NAME_CHECKED(UModularContextMenuWidget, PromptPanel);
	const FName ConfirmButtonName = GET_MEMBER_NAME_CHECKED(UModularContextMenuWidget, ConfirmButton);
	const bool bHasCancelButton = Has(GET_MEMBER_NAME_CHECKED(UModularContextMenuWidget, CancelButton));
	const bool bListsAnswers = AnswerButtonClass && !bHasCancelButton && Has(GET_MEMBER_NAME_CHECKED(UModularContextMenuWidget, AnswerPanel));
	const bool bHasPanel = Has(PromptPanelName);
	const bool bHasYes = Has(ConfirmButtonName) || bListsAnswers;
	const bool bHasSome = bHasPanel || bHasYes || bHasCancelButton
		|| Has(GET_MEMBER_NAME_CHECKED(UModularContextMenuWidget, PromptBackdrop))
		|| Has(GET_MEMBER_NAME_CHECKED(UModularContextMenuWidget, PromptTitleText))
		|| Has(GET_MEMBER_NAME_CHECKED(UModularContextMenuWidget, PromptText))
		|| Has(GET_MEMBER_NAME_CHECKED(UModularContextMenuWidget, AnswerPanel))
		|| Has(GET_MEMBER_NAME_CHECKED(UModularContextMenuWidget, QuantitySlider))
		|| Has(GET_MEMBER_NAME_CHECKED(UModularContextMenuWidget, QuantityText));
	if (bHasSome && !(bHasPanel && bHasYes))
	{
		CompileLog.Warning(FText::Format(LOCTEXT("CannotAsk", "The menu has some of the widgets that ask a question, but none named {0}, so it can't ask one: what asks first, such as throwing something away, happens at once, as if the player had said yes. Give it a widget of that name, or remove the others if it never asks."),
			FText::FromName(bHasPanel ? ConfirmButtonName : PromptPanelName)));
	}

	// Without a Confirm Button it still asks the questions that list their answers, so a misspelled one only shows in what happens unasked.
	const bool bMayHaveMisnamed = bHasPanel && bListsAnswers && !Has(ConfirmButtonName);
	const UCommonButtonBase* Misnamed = bMayHaveMisnamed ? ModularUI::FindUnheardButton(BlueprintWidgetTree.FindWidget(PromptPanelName), GetClass()) : nullptr;
	if (Misnamed)
	{
		CompileLog.Warning(FText::Format(LOCTEXT("MisnamedConfirmButton", "{0}, a button in PromptPanel, does nothing, and no button there is named {1}, so the menu only asks the questions that list their answers: what asks for a plain yes or no, such as throwing something away, happens at once, as if the player had said yes. If {0} says yes, name it {1}. If it's for something else, give it an On Clicked event in the graph."),
			FText::FromName(Misnamed->GetFName()), FText::FromName(ConfirmButtonName)));
	}
}

bool UModularContextMenuWidget::HasDescriptionWidget(const UWidgetTree& BlueprintWidgetTree) const
{
	// The screen the menu opened from says what its entries do.
	return bShowDescriptionOnScreen || Super::HasDescriptionWidget(BlueprintWidgetTree);
}

void UModularContextMenuWidget::ValidateCompiledDefaults(IWidgetCompilerLog& CompileLog) const
{
	Super::ValidateCompiledDefaults(CompileLog);

#if WITH_EDITORONLY_DATA
	if (bKeepEntryHighlighted_DEPRECATED)
	{
		CompileLog.Warning(LOCTEXT("KeepEntryHighlightedGone", "Keep Entry Highlighted was on for this menu, and it's gone: Always Show Highlight, in Project Settings > Plugins > Modular UI > Highlight, keeps one entry highlighted in every menu now. Leave it on, and give the entry buttons, Modular Buttons, a Highlight Style: the highlight no longer shows with the Selected look. Save the menu to stop this warning."));
	}
#endif

	// A Dialog prompt needs a dialog and a layer to push it onto; without either, the question is asked Inline.
	if (PromptPresentation == EModularPromptPresentation::Dialog && (!PromptClass || !PromptLayer.IsValid()))
	{
		CompileLog.Warning(LOCTEXT("DialogWithoutClassOrLayer", "Prompt Presentation is Dialog, but Prompt Class or Prompt Layer is empty, so its prompts ask Inline instead, in Prompt Panel. Set both, or pick Inline or Overlay."));
	}

	// Open Transition fades the whole menu and moves Menu Panel, or Menu Content, as one part of the reveal: a step of Open Reveal on any of
	// them comes first and takes its place.
	const FName MenuPanelName = GET_MEMBER_NAME_CHECKED(UModularContextMenuWidget, MenuPanel);
	const FName MenuContentName = GET_MEMBER_NAME_CHECKED(UModularContextMenuWidget, MenuContent);
	for (const FModularUIRevealStep& Step : OpenReveal)
	{
		if (Step.Widget.IsNone() || Step.Widget == MenuPanelName || Step.Widget == MenuContentName)
		{
			CompileLog.Warning(FText::Format(LOCTEXT("RevealStepReplacesOpenTransition", "Open Reveal has a step for {0}, which Open Transition already fades or moves, so that step replaces Open Transition. Reveal the parts inside Menu Content instead, or leave the menu's coming in to Open Transition."),
				Step.Widget.IsNone() ? LOCTEXT("TheWholeMenu", "the whole menu") : FText::FromName(Step.Widget)));
		}
	}
}
#endif

void UModularContextMenuWidget::NativeOnInitialized()
{
	// Before the base makes the reveal, so the entries and the prompt are known by then.
	if (ConfirmButton)
	{
		ConfirmButton->OnClicked().AddUObject(this, &ThisClass::HandlePromptConfirmed);
	}
	if (CancelButton)
	{
		CancelButton->OnClicked().AddUObject(this, &ThisClass::HandlePromptCancelled);
	}
	if (QuantitySlider)
	{
		QuantitySlider->OnValueChanged.AddUniqueDynamic(this, &ThisClass::HandleQuantityChanged);
	}

	PromptView.Owner = this;
	PromptView.TitleText = PromptTitleText;
	PromptView.MessageText = PromptText;
	PromptView.ConfirmButton = ConfirmButton;
	PromptView.CancelButton = CancelButton;
	PromptView.AnswerPanel = AnswerPanel;
	PromptView.AnswerButtonClass = AnswerButtonClass;
	PromptView.OnAnswerPicked = [this](int32 Answer) { HandlePromptAnswerPicked(Answer); };
	PromptView.QuantitySlider = QuantitySlider;
	PromptView.QuantityText = QuantityText;
	PromptView.QuantityFormat = QuantityFormat;

	// The panels show again as the designer left them, or plainly if they were left hidden.
	if (const UWidget* Entries = GetEntriesWidget())
	{
		EntriesVisibility = Entries->GetVisibility();
	}
	if (PromptPanel)
	{
		PromptPanelVisibility = GetShownVisibility(*PromptPanel, ESlateVisibility::SelfHitTestInvisible);
		PromptPanel->SetVisibility(ESlateVisibility::Collapsed);
	}
	if (PromptBackdrop)
	{
		PromptBackdropVisibility = GetShownVisibility(*PromptBackdrop, ESlateVisibility::Visible);
		PromptBackdrop->SetVisibility(ESlateVisibility::Collapsed);
	}

	// Sliding from behind the anchor, Menu Panel stays where the menu ends up, and it, or Menu Clip inside it, clips what slides inside it, so
	// the part still behind the anchor's edge isn't drawn over the anchor.
	if (SlidesFromBehindAnchor())
	{
		UWidget* ClipWidget = GetSlideClipWidget();
		ClipWidget->SetClipping(EWidgetClipping::ClipToBounds);
		if (MenuClip && ClipWidget != MenuClip.Get())
		{
			UE_LOG(LogModularUI, Warning, TEXT("[Modular UI] %s has a Menu Clip that isn't inside Menu Panel, around Menu Content, so Menu Panel clips the slide instead, and whatever reaches past its edge with it."),
				*GetPathNameSafe(this));
		}
	}
	else if (bSlideFromBehindAnchor)
	{
		UE_LOG(LogModularUI, Warning, TEXT("[Modular UI] %s has Slide From Behind Anchor on, but no Menu Content inside Menu Panel to slide, so it slides as Open Transition says."),
			*GetPathNameSafe(this));
	}

	Super::NativeOnInitialized();
}

bool UModularContextMenuWidget::SlidesFromBehindAnchor() const
{
	return bSlideFromBehindAnchor && MenuPanel && MenuContent && MenuContent != MenuPanel && MenuContent->IsChildOf(MenuPanel.Get());
}

UWidget* UModularContextMenuWidget::GetSlideClipWidget() const
{
	// Menu Clip only stands in where it can do Menu Panel's work: inside it, so it stays where the menu ends up, and around Menu Content, so
	// it clips what slides.
	const bool bMenuClipHoldsContent = MenuClip && MenuContent && MenuClip != MenuContent && MenuClip->IsChildOf(MenuPanel.Get()) && MenuContent->IsChildOf(MenuClip.Get());
	return bMenuClipHoldsContent ? MenuClip.Get() : MenuPanel.Get();
}

void UModularContextMenuWidget::AddRevealParts(FModularUIReveal& InReveal)
{
	if (!MenuPanel)
	{
		return;
	}

	// The whole menu fades, a full-screen backdrop included. Sliding from behind the anchor, Menu Content moves inside Menu Panel, by its own
	// width or height, so it starts all the way behind Menu Panel's edge nearest the anchor; otherwise Menu Panel moves, as it alone is laid
	// out around the anchor.
	if (SlidesFromBehindAnchor())
	{
		FModularUITransition FromBehind = OpenTransition;
		FromBehind.bSlide = true;
		FromBehind.SlideFrom = EModularUISlide::FromOrigin;
		FromBehind.SlideUnit = EModularUISlideUnit::OwnSize;
		FromBehind.SlideDistance = 1.0f;
		InReveal.Add(*this, *MenuContent, FromBehind);
		return;
	}
	InReveal.Add(*this, *MenuPanel, OpenTransition);
}

void UModularContextMenuWidget::RegisterConfirmAction()
{
	// Bound once, and never changed while the menu is open, so action bars showing it stay as they are. It only shows what Accept does:
	// not consuming it lets Accept go on to the focused entry, the highlight, which the pointer moves too.
	if (HasConfirmAction())
	{
		FBindUIActionArgs ConfirmArgs = MakeConfirmBindArgs(true, FSimpleDelegate::CreateUObject(this, &ThisClass::HandleConfirmAction));
		ConfirmArgs.bConsumeInput = false;
		RegisterUIActionBinding(ConfirmArgs);
	}
}

// Anchor
void UModularContextMenuWidget::SetAnchorWidget(UWidget* InAnchorWidget)
{
	if (!InAnchorWidget)
	{
		SetAnchorToFocusOrCursor();
		return;
	}

	AnchorWidget = InAnchorWidget;
	MovingAnchor = InAnchorWidget->GetCachedWidget();
	AnchorBox = GetAbsoluteBox(MovingAnchor.Pin());
	OpeningCursor = GetPointerPosition();
	bHasAnchor = true;
	PlaceMenu();
}

void UModularContextMenuWidget::SetAnchorBox(FVector2D AbsolutePosition, FVector2D AbsoluteSize)
{
	AnchorWidget.Reset();
	MovingAnchor.Reset();
	AnchorBox = FBox2D(AbsolutePosition, AbsolutePosition + AbsoluteSize.ComponentMax(FVector2D::ZeroVector));
	OpeningCursor = GetPointerPosition();
	bHasAnchor = true;
	PlaceMenu();
}

void UModularContextMenuWidget::SetAnchorToFocusOrCursor()
{
	AnchorWidget.Reset();
	MovingAnchor.Reset();
	AnchorBox = FBox2D(ForceInit);
	OpeningCursor = GetPointerPosition();

	// Beside the highlight while the keys or a gamepad step, as the cursor is hidden on it, or wasn't put there by the player; at the pointer
	// while the player points.
	ULocalPlayer* LocalPlayer = GetOwningLocalPlayer();
	const TSharedPtr<FSlateUser> SlateUser = LocalPlayer ? LocalPlayer->GetSlateUser() : TSharedPtr<FSlateUser>();
	if (SlateUser)
	{
		const TSharedPtr<SWidget> Focused = SlateUser->GetFocusedWidget();
		if (Focused && !OpeningCursor.IsSet())
		{
			MovingAnchor = Focused;
			AnchorBox = GetAbsoluteBox(Focused);
		}
		else
		{
			const FVector2D CursorPosition = SlateUser->GetCursorPosition();
			AnchorBox = FBox2D(CursorPosition, CursorPosition);
		}
	}
	bHasAnchor = true;
	PlaceMenu();
}

// Entries
UCommonButtonBase* UModularContextMenuWidget::AddEntry(const FModularMenuEntry& Entry)
{
	UCommonButtonBase* Button = EntryButtonClass && EntryPanel ? CreateWidget<UCommonButtonBase>(this, EntryButtonClass) : nullptr;
	if (!Button)
	{
		UE_LOG(LogModularUI, Warning, TEXT("[Modular UI] %s: nowhere to add the entry %s. Give the menu an Entry Panel and an Entry Button Class."),
			*GetPathNameSafe(this), *Entry.Id.ToString());
		return nullptr;
	}

	EntryPanel->AddChild(Button);
	if (UModularButton* ModularButton = Cast<UModularButton>(Button))
	{
		ModularButton->SetLabelText(Entry.Label);
		ModularButton->SetIconTexture(Entry.Icon);
	}
	Button->SetIsEnabled(Entry.bEnabled);
	Button->OnClicked().AddUObject(this, &ThisClass::HandleMadeEntryClicked, MadeEntries.Num());

	// A yes or no can be asked by holding the entry instead, as Confirm Style says. A hold can't pick one of several answers.
	const bool bWantsHold = Entry.bEnabled && Entry.bAskFirst && Entry.Prompt.Answers.IsEmpty()
		&& ModularUI::ConfirmsByHold(Entry.Prompt.Kind, Entry.ConfirmStyle, ConfirmStyle);

	FMadeEntry& Made = MadeEntries.AddDefaulted_GetRef();
	Made.Button = Button;
	Made.Entry = Entry;
	Made.bConfirmsByHold = SetEntryConfirmsByHold(*Button, bWantsHold);
	MadeEntryButtons.Add(Button);

	// Added while open: placed again for its new size, and the first entry on screen is highlighted if none was.
	if (IsActivated() && !IsClosing())
	{
		PlaceMenu();
		if (!HighlightedEntry.IsValid())
		{
			HighlightEntry(Cast<UCommonButtonBase>(FindFocusTarget()), /*bFocus*/ false);
			FocusDesiredTarget();
		}
	}
	return Button;
}

void UModularContextMenuWidget::ClearEntries()
{
	for (UCommonButtonBase* Button : MadeEntryButtons)
	{
		if (Button)
		{
			if (Button == HighlightedEntry.Get())
			{
				ClearHighlight();
			}
			Button->OnClicked().RemoveAll(this);
			Button->RemoveFromParent();
		}
	}
	MadeEntryButtons.Reset();
	MadeEntries.Reset();
}

void UModularContextMenuWidget::HandleMadeEntryClicked(int32 Index)
{
	if (IsClosing() || bPrompting || !MadeEntries.IsValidIndex(Index))
	{
		return;
	}

	const FModularMenuEntry& Entry = MadeEntries[Index].Entry;
	if (!Entry.bEnabled)
	{
		return;
	}

	// An entry that confirms by being held was held to be clicked at all, so it's chosen without its question.
	if (!Entry.bAskFirst || MadeEntries[Index].bConfirmsByHold)
	{
		ChooseEntry(Entry.Id, 0, NAME_None, Entry.bKeepsMenuOpen);
		return;
	}

	const TWeakObjectPtr<ThisClass> WeakThis = this;
	const FName EntryId = Entry.Id;
	const bool bKeepsMenuOpen = Entry.bKeepsMenuOpen;
	ShowPrompt(Entry.Prompt, [WeakThis, EntryId, bKeepsMenuOpen](bool bConfirmed, int32 Count, FName Answer)
	{
		ThisClass* Menu = WeakThis.Get();
		if (Menu && bConfirmed)
		{
			Menu->ChooseEntry(EntryId, Count, Answer, bKeepsMenuOpen);
		}
	});
}

void UModularContextMenuWidget::ChooseEntry(FName EntryId, int32 Count, FName Answer, bool bKeepsMenuOpen)
{
	// The menu closes first, so it takes no more input, and a menu opened for the entry has it at once, over what still shows of this one.
	if (!bKeepsMenuOpen)
	{
		CloseMenu();
	}
	OnEntryChosen.Broadcast(EntryId, Count, Answer);
}

FText UModularContextMenuWidget::GetEntryDescription(UCommonButtonBase* Entry) const
{
	const FMadeEntry* Made = MadeEntries.FindByPredicate([Entry](const FMadeEntry& Candidate) { return Candidate.Button.Get() == Entry; });
	return Made ? Made->Entry.Description : FText::GetEmpty();
}

UWidget* UModularContextMenuWidget::GetEntriesWidget() const
{
	return EntryPanel;
}

// Closing
void UModularContextMenuWidget::CloseMenu()
{
	CloseWidget();
}

void UModularContextMenuWidget::CloseMenuNow()
{
	CloseWidgetNow();
}

void UModularContextMenuWidget::NativeOnActivated()
{
	// Placed before the base plays the open transition, so it comes out of wherever it opened. A menu pushed without an anchor opens beside
	// the focus, or at the cursor.
	if (!bHasAnchor)
	{
		SetAnchorToFocusOrCursor();
	}
	else
	{
		PlaceMenu();
	}

	Super::NativeOnActivated();

	// The first entry is highlighted at once, and takes focus once the menu is laid out: Common UI focuses it as the menu activates, but
	// that can be before the menu was ever drawn, when it can't take focus yet. A menu shown again from under another keeps its entry,
	// highlighted afresh so its description shows again.
	UCommonButtonBase* Entry = Cast<UCommonButtonBase>(FindFocusTarget());
	FocusedEntry = Cast<UCommonButtonBase>(ModularUI::FindFocusedWidgetIn(*this, GetOwningLocalPlayer()));
	ClearHighlight();
	HighlightEntry(Entry, /*bFocus*/ false);
	FocusDesiredTarget();
}

void UModularContextMenuWidget::NativeOnDeactivated()
{
	FTSTicker::GetCoreTicker().RemoveTicker(PlaceHandle);
	PlaceHandle = FTSTicker::FDelegateHandle();
	MovingAnchor.Reset();

	// The screen says its own description again, if it didn't as the close started, such as for a menu closed at once.
	StopSayingOnScreen();
	DescriptionScreen.Reset();
	FocusedEntry.Reset();
	ShownEntry.Reset();

	// A question still asked goes unanswered: its dialog closes with the menu, and the prompt is ready for the next opening.
	PromptAnswer = nullptr;
	if (UModularPromptWidget* Dialog = PromptDialog.Get())
	{
		PromptDialog.Reset();
		Dialog->CloseWidgetNow();
	}
	bPrompting = false;

	// Anchored afresh the next time it opens, and highlighted afresh on its first entry, as Common UI may reuse this widget for the next menu
	// of its class, unless a widget pushed over it on its layer only covers it, as it shows again where it was, on the entry it had. The base
	// has the hover under the cursor worked out again, so the entries it goes from under stop looking hovered and don't come back lit.
	if (IsClosing() || !IsCoveredOnLayer())
	{
		bHasAnchor = false;
		AnchorWidget.Reset();
		PromptEntry.Reset();
		ClearHighlight();
	}
	else
	{
		// Back on its entries as it shows again.
		HidePrompt();
	}

	Super::NativeOnDeactivated();
}

void UModularContextMenuWidget::NativeOnClosed()
{
	// Its entries take their place again only now, so a menu that closed for a prompt's answer goes with the question.
	HidePrompt();

	Super::NativeOnClosed();
}

UWidget* UModularContextMenuWidget::FindFocusTarget() const
{
	// What the Blueprint says, then the menu's own start. The menu keeps where its highlight was itself, below, so it doesn't ask the base
	// class, which would answer with the widget that had focus last.
	if (UWidget* Target = GetBlueprintFocusTarget())
	{
		return Target;
	}

	// While a prompt asks here: its button the mouse or focus reached last, or else where it starts: the count to choose, then the safe
	// answer to a confirmation, or the prompt's first button.
	UCommonButtonBase* Highlighted = HighlightedEntry.Get();
	const bool bHighlightUsable = Highlighted && Highlighted->IsVisible() && Highlighted->GetIsEnabled();
	if (bPromptShown)
	{
		if (bHighlightUsable && IsPromptButton(Highlighted))
		{
			return Highlighted;
		}
		if (PromptView.GetRequest().Kind == EModularPromptKind::Quantity && QuantitySlider && QuantitySlider->IsVisible())
		{
			return QuantitySlider.Get();
		}
		UCommonButtonBase* Safe = PromptView.GetAnswerButton(PromptView.GetCancelAnswer());
		if (bConfirmStartsOnCancel && Safe && Safe->IsVisible())
		{
			return Safe;
		}
		if (UCommonButtonBase* First = FindFirstButtonIn(PromptPanel.Get()))
		{
			return First;
		}
		return ConfirmButton.Get();
	}

	// The highlighted entry, such as the one a prompt was answered for, or else the first.
	if (bHighlightUsable)
	{
		return Highlighted;
	}
	return FindFirstButtonIn(MenuPanel.Get());
}

bool UModularContextMenuWidget::NativeOnHandleBackAction()
{
	if (!bIsBackHandler)
	{
		return Super::NativeOnHandleBackAction();
	}

	// Back answers a prompt first, then closes the menu, as the base does, with its close transition and Close Animation.
	if (!IsClosing() && bPrompting)
	{
		CancelPrompt();
	}
	else if (!IsClosing() && !BP_OnHandleBackAction())
	{
		CloseMenu();
	}
	return true;
}

void UModularContextMenuWidget::GoBack()
{
	if (IsClosing())
	{
		return;
	}
	if (bPrompting)
	{
		CancelPrompt();
	}
	else if (!BP_OnHandleBackAction())
	{
		CloseMenu();
	}
}

// Highlight
void UModularContextMenuWidget::SetHighlightedEntry(UCommonButtonBase* Entry, bool bFocus)
{
	HighlightEntry(Entry, bFocus);
}

void UModularContextMenuWidget::HighlightEntry(UCommonButtonBase* Entry, bool bFocus)
{
	if (IsClosing() || !IsEntry(Entry))
	{
		return;
	}

	if (Entry != HighlightedEntry.Get())
	{
		HighlightedEntry = Entry;
		RefreshShownEntry();
	}

	// Also for the entry already highlighted, so focus that left the menu, such as for something behind it, comes back to it.
	if (bFocus && !Entry->HasAnyUserFocus() && !Entry->HasFocusedDescendants())
	{
		Entry->SetFocus();
	}
}

void UModularContextMenuWidget::ClearHighlight()
{
	HighlightedEntry.Reset();
	ShownEntry.Reset();
}

void UModularContextMenuWidget::RefreshShownEntry()
{
	// The prompt's buttons say nothing of their own: the question is on screen, and the screen keeps saying what the entry that asked does.
	UCommonButtonBase* Entry = HighlightedEntry.Get();
	if (Entry && IsPromptButton(Entry))
	{
		return;
	}

	// With Always Show Highlight on, the highlighted entry stays described while the pointer crosses gaps, and while a dialog over the menu has
	// focus. Off, only while it has focus, with the game's window the active one, and the player steps to it or points at it, as its Highlight
	// Style shows.
	const ULocalPlayer* LocalPlayer = GetOwningLocalPlayer();
	const UModularUICursorSubsystem* CursorSubsystem = UModularUICursorSubsystem::Get(LocalPlayer);
	const bool bStepping = CursorSubsystem && CursorSubsystem->IsStepping();
	const bool bFocused = FocusedEntry.Get() == Entry && ModularUI::IsGameWindowActive(LocalPlayer);
	const bool bShown = Entry && IsActivated() && !IsClosing() && (GetDefault<UModularUISettings>()->bAlwaysShowHighlight
		|| ModularUI::ShouldShowHighlight(bFocused, bStepping, Entry->IsHovered(), /*bAlwaysShowHighlight*/ false));
	UCommonButtonBase* Shown = bShown ? Entry : nullptr;
	UCommonButtonBase* WasShown = ShownEntry.Get();
	if (Shown == WasShown)
	{
		return;
	}

	// Off means off everywhere at once: the menu's line, the screen's line and whatever On Entry Highlighted shows clear together.
	ShownEntry = Shown;
	const FText Description = Shown ? GetDescriptionOf(*Shown) : FText::GetEmpty();
	if (Shown)
	{
		SetHighlightedDescription(Description, Shown);
		SayOnScreen(Description);
	}
	else
	{
		ClearHighlightedDescription(WasShown, /*bEvenIfKept*/ true);
		StopSayingOnScreen();
	}
	NativeOnEntryHighlighted(Shown, Description);
	OnEntryHighlighted(Shown, Description);
}

void UModularContextMenuWidget::NativeOnNavigationInputChanged(EModularNavigationInput NavigationInput)
{
	Super::NativeOnNavigationInputChanged(NavigationInput);

	// Stepping shows the focused entry's highlight, and pointing shows it only under the pointer, with Always Show Highlight off.
	RefreshShownEntry();
}

void UModularContextMenuWidget::NativeOnGameWindowActiveChanged(bool bActive)
{
	Super::NativeOnGameWindowActiveChanged(bActive);

	// With Always Show Highlight off, no entry shows the highlight while another window has the keyboard, so its descriptions clear with it.
	RefreshShownEntry();
}

void UModularContextMenuWidget::DescribeHighlightedEntry(const FText& Description)
{
	UCommonButtonBase* Highlighted = HighlightedEntry.Get();
	SetHighlightedDescription(Description, Highlighted ? static_cast<const UObject*>(Highlighted) : this);
	SayOnScreen(Description);
}

// Description: the screen the menu opened from says what the highlighted entry does too, along its bottom, from as the menu opens until it
// starts to close. It's said on the menu's behalf, so a menu closing never clears what a newer one says.
void UModularContextMenuWidget::SetDescriptionScreen(UModularActivatableWidget* Screen)
{
	DescriptionScreen = Screen;
}

UModularActivatableWidget* UModularContextMenuWidget::FindDescriptionScreen() const
{
	UModularActivatableWidget* Screen = DescriptionScreen.Get();
	if (!Screen)
	{
		UWidget* Anchor = AnchorWidget.Get();
		Screen = Anchor ? ModularUI::FindDescriptionOwner(*Anchor) : nullptr;
	}
	return Screen != this ? Screen : nullptr;
}

void UModularContextMenuWidget::SayOnScreen(const FText& Description)
{
	UModularActivatableWidget* Screen = bShowDescriptionOnScreen && IsActivated() && !IsClosing() ? FindDescriptionScreen() : nullptr;
	UModularActivatableWidget* SaidOn = DescribedScreen.Get();
	if (SaidOn && SaidOn != Screen)
	{
		SaidOn->ClearDescriptionFrom(this);
	}
	DescribedScreen = Screen;
	if (Screen)
	{
		Screen->ShowDescriptionFrom(this, Description);
	}
}

void UModularContextMenuWidget::StopSayingOnScreen()
{
	if (UModularActivatableWidget* SaidOn = DescribedScreen.Get())
	{
		SaidOn->ClearDescriptionFrom(this);
	}
	DescribedScreen.Reset();
}

void UModularContextMenuWidget::NativeOnCloseStarted()
{
	// The screen says its own description again as the menu starts to go, or what a menu opening in its place says.
	StopSayingOnScreen();
	Super::NativeOnCloseStarted();
}

FText UModularContextMenuWidget::GetDescriptionOf(const UWidget& Widget) const
{
	// An entry says what Get Entry Description says for it, or else what its button says for itself. The prompt's buttons say nothing,
	// as the question is on screen.
	UCommonButtonBase* Entry = const_cast<UCommonButtonBase*>(Cast<UCommonButtonBase>(&Widget));
	if (Entry && IsPromptButton(Entry))
	{
		return FText::GetEmpty();
	}
	const bool bEntry = Entry && IsEntry(Entry);
	const FText EntryDescription = bEntry ? GetEntryDescription(Entry) : FText::GetEmpty();
	const FText Description = !EntryDescription.IsEmpty() ? EntryDescription : Super::GetDescriptionOf(Widget);

	// An entry that has to be held says so, as Hold Description Format puts it, so the player knows before pressing it.
	if (bEntry && Entry->GetRequiresHold())
	{
		return FText::TrimPrecedingAndTrailing(FText::FormatNamed(HoldDescriptionFormat, TEXT("Description"), Description));
	}
	return Description;
}

bool UModularContextMenuWidget::SetEntryConfirmsByHold(UCommonButtonBase& Entry, bool bConfirmsByHold)
{
	// The Requires Hold the button had before the menu first changed it, such as one ticked in the designer, to go back to. Buttons that went,
	// such as entries made for the last opening, are forgotten.
	for (auto It = DesignedRequiresHold.CreateIterator(); It; ++It)
	{
		if (!It.Key().IsValid())
		{
			It.RemoveCurrent();
		}
	}
	const TWeakObjectPtr<UCommonButtonBase> Key(&Entry);
	const bool* Found = DesignedRequiresHold.Find(Key);
	const bool bDesigned = Found ? *Found : DesignedRequiresHold.Add(Key, Entry.GetRequiresHold());

	if (!bConfirmsByHold)
	{
		Entry.SetRequiresHold(bDesigned);
		return false;
	}

	// The hold time is the one for the input method in use, from the button's Hold Data, or else the project's Default Hold Data.
	Entry.SetRequiresHold(true);
	if (Entry.GetRequiredHoldTime() > 0.0f)
	{
		return true;
	}

	// Without a hold time, Common UI never completes a hold and refuses every click, so the button could never be pressed.
	Entry.SetRequiresHold(bDesigned);
	static TSet<FObjectKey> Warned;
	bool bAlreadyWarned = false;
	Warned.Add(FObjectKey(Entry.GetClass()), &bAlreadyWarned);
	if (!bAlreadyWarned)
	{
		UE_LOG(LogModularUI, Warning, TEXT("[Modular UI] %s: %s has no hold time, so its entry asks with the prompt instead of being held. Give it Hold Data, or set Default Hold Data in Project Settings > Game > Common Input Settings, with a Hold Time for each input method."),
			*GetPathNameSafe(this), *GetNameSafe(Entry.GetClass()));
	}
	return false;
}

bool UModularContextMenuWidget::IsEntry(UCommonButtonBase* Button) const
{
	return Button && ((MenuPanel && Button->IsChildOf(MenuPanel.Get())) || IsPromptButton(Button));
}

bool UModularContextMenuWidget::IsPromptButton(UCommonButtonBase* Button) const
{
	return Button && (Button == ConfirmButton || Button == CancelButton || (PromptPanel && Button->IsChildOf(PromptPanel.Get())));
}

void UModularContextMenuWidget::ForEachEntry(TFunctionRef<void(UCommonButtonBase&)> Callback) const
{
	// The prompt's buttons are usually inside Menu Panel, but needn't be, so each button is visited once wherever it is.
	TSet<const UCommonButtonBase*> Visited;
	for (UWidget* Root : { static_cast<UWidget*>(MenuPanel.Get()), static_cast<UWidget*>(PromptPanel.Get()),
		static_cast<UWidget*>(ConfirmButton.Get()), static_cast<UWidget*>(CancelButton.Get()) })
	{
		if (!Root)
		{
			continue;
		}
		UWidgetTree::ForWidgetAndChildren(Root, [&Visited, &Callback](UWidget* Widget)
		{
			UCommonButtonBase* Button = Cast<UCommonButtonBase>(Widget);
			bool bAlreadyVisited = false;
			if (Button)
			{
				Visited.Add(Button, &bAlreadyVisited);
			}
			if (Button && !bAlreadyVisited)
			{
				Callback(*Button);
			}
		});
	}
}

void UModularContextMenuWidget::FocusDesiredTarget()
{
	// Chosen once it's drawn rather than now, as what shows can still change this frame, such as entries listed again.
	CallWhenDrawn(MenuPanel.Get(), [this](UWidget&)
	{
		if (UWidget* Target = FindFocusTarget())
		{
			Target->SetFocus();
		}
	});
}

void UModularContextMenuWidget::NativeOnFocusChanging(const FWeakWidgetPath& PreviousFocusPath, const FWidgetPath& NewWidgetPath, const FFocusEvent& InFocusEvent)
{
	Super::NativeOnFocusChanging(PreviousFocusPath, NewWidgetPath, InFocusEvent);

	// Focus highlights the entry it reaches, by the pointer, the keys or a gamepad, the prompt's buttons included. Focus on anything else, such
	// as Quantity Slider, leaves the highlight where it was. Slate records the new focus only after this, so the new path says where it went.
	UCommonButtonBase* Focused = nullptr;
	ForEachEntry([&Focused, &NewWidgetPath](UCommonButtonBase& Button)
	{
		const TSharedPtr<SWidget> SlateButton = Button.GetCachedWidget();
		if (!Focused && SlateButton && IsOnPath(NewWidgetPath, *SlateButton))
		{
			Focused = &Button;
		}
	});
	FocusedEntry = Focused;
	HighlightEntry(Focused, /*bFocus*/ false);
	RefreshShownEntry();
}

FReply UModularContextMenuWidget::NativeOnMouseMove(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	// A prompt's answers take presses once the pointer has moved.
	const UModularUICursorSubsystem* CursorSubsystem = UModularUICursorSubsystem::Get(GetOwningLocalPlayer());
	PromptPressWait.OnPointerAt(FVector2D(InMouseEvent.GetScreenSpacePosition()), CursorSubsystem && CursorSubsystem->IsCursorAsPlaced());

	// The base gives the entry the pointer moves onto focus, which highlights it. Off the entries, the last one stays highlighted, and with
	// Always Show Highlight off, it stops showing, so its descriptions clear.
	const FReply Reply = Super::NativeOnMouseMove(InGeometry, InMouseEvent);
	RefreshShownEntry();
	return Reply;
}

bool UModularContextMenuWidget::KeepsPressFromContent(const FPointerEvent& MouseEvent) const
{
	if (!bPromptShown || !PromptPressWait.IsWaiting() || MouseEvent.GetEffectingButton() != EKeys::LeftMouseButton)
	{
		return Super::KeepsPressFromContent(MouseEvent);
	}

	// Until the pointer moves, the prompt's answers take no left-click, the press that answers them, though a gamepad's Accept, a press Common
	// UI makes at the hidden cursor, still answers. Other buttons, such as a right-click going Back, are left to the menu.
	const UCommonInputSubsystem* Input = UCommonInputSubsystem::Get(GetOwningLocalPlayer());
	if (Input && Input->GetIsGamepadSimulatedClick())
	{
		return false;
	}
	return PromptView.IsOnAnswerButton(FVector2D(MouseEvent.GetScreenSpacePosition()));
}

TOptional<FVector2D> UModularContextMenuWidget::GetPointerPosition() const
{
	const UModularUICursorSubsystem* CursorSubsystem = UModularUICursorSubsystem::Get(GetOwningLocalPlayer());
	return CursorSubsystem && CursorSubsystem->IsPointing() ? GetCursorPosition() : TOptional<FVector2D>();
}

// Mouse: Right Click and Outside Click decide what presses do, on the menu and off it. While a prompt asks over the menu, presses off it never
// close the menu: the question has to be answered, or gone back from.
bool UModularContextMenuWidget::IsOnMenu(const FVector2D& ScreenPosition) const
{
	const bool bOnPanel = MenuPanel && MenuPanel->GetCachedGeometry().IsUnderLocation(ScreenPosition);
	const bool bOnPrompt = bPromptShown && PromptPanel && PromptPanel->GetCachedGeometry().IsUnderLocation(ScreenPosition);
	return bOnPanel || bOnPrompt;
}

FReply UModularContextMenuWidget::NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	if (IsClosing())
	{
		return FReply::Handled();
	}

	// A press that leaves the menu open, such as one it blocks or ignores, keeps focus on the highlighted entry, and so does one that closes
	// the menu, so the entry stays lit until the menu has gone, as it does when a key closes it.
	const FKey Button = InMouseEvent.GetEffectingButton();
	const bool bOnMenu = IsOnMenu(InMouseEvent.GetScreenSpacePosition());
	const bool bOverlayAsks = bPromptShown && ShownPresentation == EModularPromptPresentation::Overlay;
	if (Button == EKeys::RightMouseButton)
	{
		switch (GetEffectiveRightClick())
		{
		case EModularMenuRightClick::Back:
			GoBack();
			return KeepFocusThroughPress(FReply::Handled(), InMouseEvent);
		case EModularMenuRightClick::PassThrough:
			return bOnMenu || bOverlayAsks ? KeepFocusThroughPress(FReply::Handled(), InMouseEvent) : PressOutside(InGeometry, InMouseEvent, /*bPassThrough*/ true);
		case EModularMenuRightClick::Ignore:
		case EModularMenuRightClick::ProjectDefault:
			break;
		}
		return KeepFocusThroughPress(FReply::Handled(), InMouseEvent);
	}

	if (bOnMenu)
	{
		return Super::NativeOnMouseButtonDown(InGeometry, InMouseEvent);
	}
	if (bOverlayAsks)
	{
		return KeepFocusThroughPress(FReply::Handled(), InMouseEvent);
	}

	switch (OutsideClick)
	{
	case EModularMenuOutsideClick::Close:
		return PressOutside(InGeometry, InMouseEvent, /*bPassThrough*/ false);
	case EModularMenuOutsideClick::PassThrough:
		return PressOutside(InGeometry, InMouseEvent, /*bPassThrough*/ true);
	case EModularMenuOutsideClick::Block:
		break;
	}
	return KeepFocusThroughPress(FReply::Handled(), InMouseEvent);
}

FReply UModularContextMenuWidget::NativeOnMouseButtonDoubleClick(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	// A double-click is a press like any other.
	return NativeOnMouseButtonDown(InGeometry, InMouseEvent);
}

EModularMenuRightClick UModularContextMenuWidget::GetEffectiveRightClick() const
{
	if (RightClick != EModularMenuRightClick::ProjectDefault)
	{
		return RightClick;
	}
	const bool bRightClickIsBack = GetDefault<UModularUISettings>()->ExtraBackKeys.Contains(EKeys::RightMouseButton);
	return bRightClickIsBack ? EModularMenuRightClick::Back : EModularMenuRightClick::PassThrough;
}

FReply UModularContextMenuWidget::PressOutside(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent, bool bPassThrough)
{
	// A press passed through that asks for no focus, such as one that may start a drag, keeps it on the highlighted entry while the menu is open.
	FReply Reply = FReply::Handled();
	if (bPassThrough && PassPressThrough(InGeometry, InMouseEvent, Reply))
	{
		return KeepFocusThroughPress(Reply, InMouseEvent);
	}

	// The press that closes the menu keeps focus on the highlighted entry too, while the menu goes.
	CloseMenu();
	return KeepFocusThroughPress(FReply::Handled(), InMouseEvent);
}

bool UModularContextMenuWidget::PassPressThrough(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent, FReply& OutReply)
{
	return false;
}

// Accept goes to the focused button, the highlight, before any action binding sees the key, and the pointer moves focus, so Accept picks the
// entry the player sees, whatever moved the highlight there. The menu sees the key before its buttons do.
FReply UModularContextMenuWidget::NativeOnPreviewKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	if (IsClosing())
	{
		return FReply::Handled();
	}

	// A held Accept never presses an entry: its repeats are kept from the entries, such as Enter held on what opened the menu, so letting go
	// never runs the entry the menu starts on. An entry that has to be held holds from a press of its own.
	if (InKeyEvent.IsRepeat() && FSlateApplication::Get().GetNavigationActionFromKey(InKeyEvent) == EUINavigationAction::Accept)
	{
		return FReply::Handled();
	}
	return Super::NativeOnPreviewKeyDown(InGeometry, InKeyEvent);
}

// Confirm: Common UI only runs action bindings for a key nothing focused took first, so with focus on an entry, Accept presses that entry
// and never gets here. It gets here only when focus has left the entries, such as for something behind the menu: the highlighted entry, or
// else the first, takes focus, so the next Accept picks the entry the player sees rather than whatever had focus.
void UModularContextMenuWidget::HandleConfirmAction()
{
	if (!IsActivated() || IsClosing() || PromptDialog.IsValid() || HasAnyUserFocus() || HasFocusedDescendants())
	{
		return;
	}
	if (UWidget* Target = FindFocusTarget())
	{
		Target->SetFocus();
	}
}

// Prompt
void UModularContextMenuWidget::K2_ShowPrompt(const FModularPromptRequest& Request)
{
	const TWeakObjectPtr<ThisClass> WeakThis = this;
	ShowPrompt(Request, [WeakThis](bool bConfirmed, int32 Count, FName Answer)
	{
		if (ThisClass* Menu = WeakThis.Get())
		{
			Menu->OnPromptAnswered(bConfirmed, Count, Answer);
		}
	});
}

void UModularContextMenuWidget::ShowPrompt(const FModularPromptRequest& Request, TFunction<void(bool bConfirmed, int32 Count, FName Answer)>&& OnAnswered)
{
	if (IsClosing() || !IsActivated())
	{
		return;
	}

	// A question still waiting goes without an answer.
	if (bPrompting)
	{
		PromptAnswer = nullptr;
		CancelPrompt();
	}

	// A dialog of its own, on a layer above the menu. A right-click this menu takes as Back answers its question no there too, as it would
	// here.
	UModularUISubsystem* UI = UModularUISubsystem::Get(GetOwningLocalPlayer());
	const bool bWantsDialog = PromptPresentation == EModularPromptPresentation::Dialog && PromptClass && PromptLayer.IsValid();
	const bool bRightClickIsBack = GetEffectiveRightClick() == EModularMenuRightClick::Back;
	UModularPromptWidget* Dialog = bWantsDialog && UI ? UI->PushWidgetToLayer<UModularPromptWidget>(PromptLayer, PromptClass.Get(), [&Request, bRightClickIsBack](UModularPromptWidget& Prompt)
	{
		Prompt.SetRequest(Request);
		if (bRightClickIsBack)
		{
			Prompt.SetRightClickForQuestion(EModularPromptRightClick::Cancel);
		}
	}) : nullptr;
	if (Dialog)
	{
		bPrompting = true;
		ShownPresentation = EModularPromptPresentation::Dialog;
		PromptAnswer = MoveTemp(OnAnswered);
		PromptEntry = HighlightedEntry;
		PromptDialog = Dialog;

		const TWeakObjectPtr<ThisClass> WeakThis = this;
		Dialog->SetOnAnswered([WeakThis](bool bConfirmed, int32 Count, FName Answer)
		{
			if (ThisClass* Menu = WeakThis.Get())
			{
				Menu->HandleDialogAnswered(bConfirmed, Count, Answer);
			}
		});
		return;
	}
	if (bWantsDialog)
	{
		UE_LOG(LogModularUI, Warning, TEXT("[Modular UI] %s: no layer %s to push its prompt dialog onto, so it asks here instead."), *GetPathNameSafe(this), *PromptLayer.ToString());
	}

	// Without anywhere to ask, it's as if the question were answered yes at once, with the count it starts at.
	PromptView.Show(Request);
	const int32 Yes = PromptView.GetConfirmAnswer();
	if (!PromptPanel || !PromptView.GetAnswerButton(Yes))
	{
		if (OnAnswered)
		{
			OnAnswered(true, PromptView.GetCount(), PromptView.GetAnswerName(Yes));
		}
		return;
	}

	bPrompting = true;
	PromptAnswer = MoveTemp(OnAnswered);
	PromptEntry = HighlightedEntry;
	ShowPromptHere(PromptPresentation == EModularPromptPresentation::Overlay ? EModularPromptPresentation::Overlay : EModularPromptPresentation::Inline);
}

void UModularContextMenuWidget::ShowPromptHere(EModularPromptPresentation Presentation)
{
	ShownPresentation = Presentation;
	bPromptShown = true;
	PromptPanel->SetVisibility(PromptPanelVisibility);

	// Inline, the question takes the entries' place. Over the menu, the entries stay where they are but can't be picked meanwhile.
	if (UWidget* Entries = GetEntriesWidget())
	{
		if (Presentation == EModularPromptPresentation::Inline)
		{
			Entries->SetVisibility(ESlateVisibility::Collapsed);
		}
		else
		{
			Entries->SetIsEnabled(false);
		}
	}
	if (PromptBackdrop && Presentation == EModularPromptPresentation::Overlay)
	{
		PromptBackdrop->SetVisibility(PromptBackdropVisibility);
	}
	PlaceMenu();

	// Where the prompt starts is highlighted at once, as the menu's first entry is as it opens, and takes focus once it's laid out. The entry
	// just picked was under the cursor as its panel went, so it's told it no longer is.
	HighlightEntry(Cast<UCommonButtonBase>(FindFocusTarget()), /*bFocus*/ false);
	FocusDesiredTarget();
	RefreshHoverUnderCursor(GetOwningLocalPlayer());

	// The question appears under the cursor, where the entry that asked was: its answers take mouse presses only once the pointer moves, so
	// the click that asked, or a quick second one, never answers it.
	if (const UModularUICursorSubsystem* CursorSubsystem = UModularUICursorSubsystem::Get(GetOwningLocalPlayer()))
	{
		const TOptional<FVector2D> CursorPosition = CursorSubsystem->GetCursorPosition();
		if (CursorPosition.IsSet())
		{
			PromptPressWait.Start(CursorPosition.GetValue());
		}
	}
}

void UModularContextMenuWidget::HidePrompt()
{
	const bool bWasShown = bPromptShown;
	bPromptShown = false;
	PromptPressWait.Stop();
	if (PromptPanel)
	{
		PromptPanel->SetVisibility(ESlateVisibility::Collapsed);
	}
	if (PromptBackdrop)
	{
		PromptBackdrop->SetVisibility(ESlateVisibility::Collapsed);
	}
	if (UWidget* Entries = GetEntriesWidget())
	{
		Entries->SetVisibility(EntriesVisibility);
		Entries->SetIsEnabled(true);
	}

	if (bWasShown && IsActivated() && !IsClosing())
	{
		PlaceMenu();

		// Back on the entry that asked, which takes focus again, or if the answer listed the entries again without it, on what's highlighted
		// now. The prompt's buttons went from under the cursor, so they're told they no longer are under it.
		RestoreHighlightAfterPrompt();
		FocusDesiredTarget();
		RefreshHoverUnderCursor(GetOwningLocalPlayer());
	}
	PromptEntry.Reset();
}

void UModularContextMenuWidget::RestoreHighlightAfterPrompt()
{
	UCommonButtonBase* Asked = PromptEntry.Get();
	if (Asked && IsEntry(Asked) && !IsPromptButton(Asked) && Asked->IsVisible())
	{
		ClearHighlight();
		HighlightEntry(Asked, /*bFocus*/ false);
	}
	else if (!HighlightedEntry.IsValid() || IsPromptButton(HighlightedEntry.Get()))
	{
		ClearHighlight();
		HighlightEntry(Cast<UCommonButtonBase>(FindFocusTarget()), /*bFocus*/ false);
	}
}

void UModularContextMenuWidget::CancelPrompt()
{
	if (UModularPromptWidget* Dialog = PromptDialog.Get())
	{
		// The dialog answers through Handle Dialog Answered.
		Dialog->Cancel();
		return;
	}
	AnswerPrompt(PromptView.GetCancelAnswer());
}

void UModularContextMenuWidget::HandlePromptAnswerPicked(int32 Answer)
{
	if (!IsClosing() && bPromptShown)
	{
		AnswerPrompt(Answer);
	}
}

void UModularContextMenuWidget::HandlePromptConfirmed()
{
	HandlePromptAnswerPicked(PromptView.GetConfirmAnswer());
}

void UModularContextMenuWidget::HandlePromptCancelled()
{
	HandlePromptAnswerPicked(PromptView.GetCancelAnswer());
}

void UModularContextMenuWidget::HandleQuantityChanged(float Value)
{
	PromptView.Refresh();
}

void UModularContextMenuWidget::AnswerPrompt(int32 Answer)
{
	if (!bPrompting)
	{
		return;
	}

	bPrompting = false;
	const bool bConfirmed = PromptView.IsConfirmed(Answer);
	const int32 Count = bConfirmed ? PromptView.GetCount() : 0;
	const FName AnswerName = PromptView.GetAnswerName(Answer);
	TFunction<void(bool, int32, FName)> Callback = MoveTemp(PromptAnswer);
	PromptAnswer = nullptr;

	// A no goes back to the entries at once. A yes leaves the question up while its answer runs, so a menu that closes for it goes with the
	// question rather than with its entries coming back; one that stays open shows its entries again after.
	if (!bConfirmed)
	{
		HidePrompt();
	}
	if (Callback)
	{
		Callback(bConfirmed, Count, AnswerName);
	}
	if (bConfirmed && bPromptShown && IsActivated() && !IsClosing())
	{
		HidePrompt();
	}
}

void UModularContextMenuWidget::HandleDialogAnswered(bool bConfirmed, int32 Count, FName Answer)
{
	if (!bPrompting || !PromptDialog.IsValid())
	{
		return;
	}

	bPrompting = false;
	PromptDialog.Reset();
	TFunction<void(bool, int32, FName)> Callback = MoveTemp(PromptAnswer);
	PromptAnswer = nullptr;
	if (Callback)
	{
		Callback(bConfirmed, Count, Answer);
	}

	// The dialog went, so the menu takes focus again, on the entry that asked, unless the answer closed it.
	if (IsActivated() && !IsClosing())
	{
		RestoreHighlightAfterPrompt();
		FocusDesiredTarget();
	}
	PromptEntry.Reset();
}

// Placing
void UModularContextMenuWidget::PlaceMenu()
{
	// Placed as it shows, which can be a while after it was told its anchor, such as on a layer that first fades out what it showed before.
	if (!IsActivated())
	{
		return;
	}

	if (const TSharedPtr<SWidget> Anchor = MovingAnchor.Pin())
	{
		AnchorBox = GetAbsoluteBox(Anchor);
	}
	PlaceBeside(AnchorBox);
	PlaceNextFrame();
}

void UModularContextMenuWidget::PlaceNextFrame()
{
	// The ticker also moves screens that slide in, by now for the next frame, so that's where the anchor is looked for.
	FTSTicker::GetCoreTicker().RemoveTicker(PlaceHandle);
	PlaceHandle = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateWeakLambda(this, [this, LastBox = TOptional<FBox2D>(), FollowTime = 0.0f](float DeltaTime) mutable
	{
		const TSharedPtr<SWidget> Anchor = MovingAnchor.Pin();
		const bool bPlaces = IsActivated() && !IsClosing();
		if (bPlaces && Anchor)
		{
			AnchorBox = GetAbsoluteBox(Anchor);
		}
		if (bPlaces)
		{
			PlaceBeside(AnchorBox);
		}

		FollowTime += DeltaTime;
		const bool bFollows = bPlaces && Anchor && FollowTime < MaxFollowTime && LastBox != TOptional<FBox2D>(AnchorBox);
		LastBox = AnchorBox;
		if (!bFollows)
		{
			MovingAnchor.Reset();
			PlaceHandle = FTSTicker::FDelegateHandle();
		}
		return bFollows;
	}));
}

void UModularContextMenuWidget::PlaceBeside(const FBox2D& Box)
{
	UCanvasPanelSlot* PanelSlot = MenuPanel ? Cast<UCanvasPanelSlot>(MenuPanel->Slot) : nullptr;
	if (!PanelSlot || Placement == EModularMenuPlacement::AsDesigned || !Box.bIsValid)
	{
		// Not laid out around an anchor, so transitions From Origin come up from below, and grow from the middle.
		SetTransitionOrigin(FVector2D(0.0, -1.0), FVector2D(0.5, 0.5));
		return;
	}

	// In the canvas's own space, where its slots are positioned.
	const FVector2D Min = AbsoluteToCanvas(Box.Min);
	const FVector2D Max = AbsoluteToCanvas(Box.Max);
	const FVector2D ScreenSize = GetCanvasSize();
	const FBox2D ScreenBox(FVector2D::ZeroVector, ScreenSize);
	const FBox2D Inside(FVector2D(ScreenPadding.Left, ScreenPadding.Top), ScreenSize - FVector2D(ScreenPadding.Right, ScreenPadding.Bottom));

	PanelSlot->SetAutoSize(true);
	const FVector2D MenuSize = MeasureMenuPanel();

	// Where the menu goes, by the corner the canvas slot's alignment picks: the top left, unless the menu opens toward the middle.
	FVector2D Alignment = FVector2D::ZeroVector;
	FVector2D Point;

	// For transitions that come From Origin: the way from the anchor to the menu, and the menu's corner nearest the anchor.
	FVector2D Away;
	FVector2D Corner;

	const bool bAtCursor = Placement == EModularMenuPlacement::AtCursor && OpeningCursor.IsSet();
	if (bAtCursor)
	{
		// At the cursor while there was one as the menu opened: down and to the right of it, unless only the other side has room.
		const FVector2D At = AbsoluteToCanvas(OpeningCursor.GetValue());
		const bool bOpenLeft = At.X + MenuGap + MenuSize.X > Inside.Max.X && At.X - MenuGap - MenuSize.X >= Inside.Min.X;
		const bool bOpenUp = At.Y + MenuGap + MenuSize.Y > Inside.Max.Y && At.Y - MenuGap - MenuSize.Y >= Inside.Min.Y;
		Point = FVector2D(bOpenLeft ? At.X - MenuGap - MenuSize.X : At.X + MenuGap, bOpenUp ? At.Y - MenuGap - MenuSize.Y : At.Y + MenuGap);

		// Dropping down from the cursor, or up where it opened above it, as desktop menus do, from the corner at the cursor.
		Away = FVector2D(0.0, bOpenUp ? -1.0 : 1.0);
		Corner = FVector2D(bOpenLeft ? 1.0 : 0.0, bOpenUp ? 1.0 : 0.0);
	}
	else if (Placement == EModularMenuPlacement::TowardCenter || Placement == EModularMenuPlacement::AtCursor)
	{
		// Toward the middle, as At Cursor does without the mouse too, such as on a gamepad. Placed by the corner nearest the anchor, so the
		// menu keeps its edge level with the anchor's as it changes size.
		const FVector2D Middle = Inside.GetCenter();
		const bool bOpenLeft = Max.X > Middle.X;
		const bool bOpenUp = Max.Y > Middle.Y;
		Alignment = FVector2D(bOpenLeft ? 1.0 : 0.0, bOpenUp ? 1.0 : 0.0);
		Point = FVector2D(bOpenLeft ? Min.X - MenuGap : Max.X + MenuGap, bOpenUp ? Max.Y : Min.Y);

		// Out of the anchor's side, from the corner level with its edge.
		Away = FVector2D(bOpenLeft ? -1.0 : 1.0, 0.0);
		Corner = Alignment;
	}
	else
	{
		// On the side asked for, unless only the other side has room. Level with the anchor's top.
		const bool bRoomRight = Max.X + MenuGap + MenuSize.X <= Inside.Max.X;
		const bool bRoomLeft = Min.X - MenuGap - MenuSize.X >= Inside.Min.X;
		const bool bOpenLeft = Placement == EModularMenuPlacement::Left ? bRoomLeft || !bRoomRight : !bRoomRight && bRoomLeft;
		Point = FVector2D(bOpenLeft ? Min.X - MenuGap - MenuSize.X : Max.X + MenuGap, Min.Y);

		// Out of the anchor's side, from the top corner nearest it.
		Away = FVector2D(bOpenLeft ? -1.0 : 1.0, 0.0);
		Corner = FVector2D(bOpenLeft ? 1.0 : 0.0, 0.0);
	}

	// A negative padding can't push the menu off screen.
	FVector2D TopLeft = Point - Alignment * MenuSize;
	TopLeft = KeepIn(TopLeft, MenuSize, Inside);
	TopLeft = KeepIn(TopLeft, MenuSize, ScreenBox);

	PanelSlot->SetAlignment(Alignment);
	PanelSlot->SetPosition(TopLeft + Alignment * MenuSize);
	SetTransitionOrigin(Away, Corner);
}

bool UModularContextMenuWidget::GetCanvasGeometry(FGeometry& OutGeometry) const
{
	const UWidget* Canvas = MenuPanel ? MenuPanel->GetParent() : nullptr;
	if (!Canvas)
	{
		return false;
	}

	OutGeometry = Canvas->GetCachedGeometry();
	const FVector2D Size = OutGeometry.GetLocalSize();
	return Size.X > 0.0 && Size.Y > 0.0;
}

FVector2D UModularContextMenuWidget::AbsoluteToCanvas(const FVector2D& AbsolutePoint)
{
	FGeometry CanvasGeometry;
	if (GetCanvasGeometry(CanvasGeometry))
	{
		return CanvasGeometry.AbsoluteToLocal(AbsolutePoint);
	}

	FVector2D PixelPosition;
	FVector2D ViewportPosition;
	USlateBlueprintLibrary::AbsoluteToViewport(this, AbsolutePoint, PixelPosition, ViewportPosition);
	return ViewportPosition;
}

FVector2D UModularContextMenuWidget::GetCanvasSize()
{
	FGeometry CanvasGeometry;
	if (GetCanvasGeometry(CanvasGeometry))
	{
		return CanvasGeometry.GetLocalSize();
	}
	return UWidgetLayoutLibrary::GetViewportSize(this) / UWidgetLayoutLibrary::GetViewportScale(this);
}

TOptional<FVector2D> UModularContextMenuWidget::GetCursorPosition() const
{
	ULocalPlayer* LocalPlayer = GetOwningLocalPlayer();
	const TSharedPtr<FSlateUser> SlateUser = LocalPlayer ? LocalPlayer->GetSlateUser() : TSharedPtr<FSlateUser>();
	const UCommonInputSubsystem* Input = UCommonInputSubsystem::Get(LocalPlayer);
	if (!SlateUser || !Input || Input->GetCurrentInputType() != ECommonInputType::MouseAndKeyboard)
	{
		return TOptional<FVector2D>();
	}
	return TOptional<FVector2D>(FVector2D(SlateUser->GetCursorPosition()));
}

FVector2D UModularContextMenuWidget::MeasureMenuPanel()
{
	// Pushed menus are placed before they're first drawn, so their size isn't known yet without a layout pass.
	TakeWidget();
	ForceLayoutPrepass();
	return MenuPanel ? MenuPanel->GetDesiredSize() : FVector2D::ZeroVector;
}

#undef LOCTEXT_NAMESPACE
