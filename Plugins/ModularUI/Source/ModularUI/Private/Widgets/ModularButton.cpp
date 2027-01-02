#include "Widgets/ModularButton.h"

#include "Blueprint/WidgetTree.h"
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
#include "Kismet/GameplayStatics.h"
#include "Sound/SlateSound.h"
#include "Sound/SoundBase.h"

#if WITH_EDITOR
#include "Editor/WidgetCompilerLog.h"
#endif

#include "ModularActivatableWidget.h"
#include "ModularUICompile.h"
#include "ModularUICursorSubsystem.h"
#include "ModularUIFocus.h"
#include "ModularUISettings.h"
#include "Widgets/ModularInputKeyWidget.h"

#define LOCTEXT_NAMESPACE "ModularButton"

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

#if WITH_EDITOR
void UModularButton::ValidateCompiledWidgetTree(const UWidgetTree& BlueprintWidgetTree, IWidgetCompilerLog& CompileLog) const
{
	Super::ValidateCompiledWidgetTree(BlueprintWidgetTree, CompileLog);

	// Only a Common Text takes a text style, and a label of any other kind is left as it is, without a word.
	const UWidget* LabelPart = BlueprintWidgetTree.FindWidget(GET_MEMBER_NAME_CHECKED(UModularButton, Label));
	const auto HasTextStyle = [](const UCommonButtonStyle* Look)
	{
		return Look && (Look->NormalTextStyle || Look->NormalHoveredTextStyle || Look->SelectedTextStyle || Look->SelectedHoveredTextStyle || Look->DisabledTextStyle);
	};
	const bool bHasTextStyle = HasTextStyle(GetStyle()) || HasTextStyle(HighlightStyle.GetDefaultObject()) || HasTextStyle(UnavailableStyle.GetDefaultObject())
		|| HasTextStyle(UnavailableHighlightStyle.GetDefaultObject());
	if (LabelPart && !LabelPart->IsA<UCommonTextBlock>() && bHasTextStyle)
	{
		CompileLog.Warning(FText::Format(LOCTEXT("LabelWithoutStyle", "Label is a {0}, which takes no text style, so its words keep the designer's look whatever the button's styles say, such as white words on a highlight that turns white. Replace it with a Common Text, or a Modular Text."),
			LabelPart->GetClass()->GetDisplayNameText()));
	}

	// Highlight shows only while the button is the highlight, so on a button that never is, it would never show, without a word.
	const bool bHasHighlightWidget = HasHighlightWidget(BlueprintWidgetTree);
	if (!CanBeHighlighted())
	{
		if (bHasHighlightWidget)
		{
			CompileLog.Warning(LOCTEXT("HighlightNeverShown", "The designer has a widget named Highlight, but this kind of button is never the highlight, as it takes no focus, so that widget never shows. Remove it, or give it another name and show it yourself."));
		}
		return;
	}

	// Something has to show the highlight: Highlight Style, a widget named Highlight, or both. Only where the Blueprint has a designer of its
	// own: one made from another button's Blueprint shows that one's designer, which was checked as it compiled.
	if (BlueprintWidgetTree.RootWidget && !HighlightStyle && !bHasHighlightWidget && GetDefault<UModularUISettings>()->bAlwaysShowHighlight)
	{
		CompileLog.Note(LOCTEXT("NoHighlightStyle", "Always Show Highlight is on (Project Settings > Plugins > Modular UI > Highlight), but Highlight Style is empty and the designer has no widget named Highlight, so this button shows the highlight only through Style's hovered look, while the pointer, or the cursor hidden on it while the keys or a gamepad step, is on it: a menu opening on it with the mouse shows nothing. Give it a Highlight Style, a widget named Highlight, or both."));
	}
}

bool UModularButton::HasHighlightWidget(const UWidgetTree& BlueprintWidgetTree) const
{
	return BlueprintWidgetTree.FindWidget(GET_MEMBER_NAME_CHECKED(UModularButton, Highlight)) != nullptr;
}

void UModularButton::ValidateCompiledDefaults(IWidgetCompilerLog& CompileLog) const
{
	Super::ValidateCompiledDefaults(CompileLog);

	// Only a widget named Label shows Label Text, unless a graph of the button's own takes it from Get Label Text.
	if (!LabelText.IsEmpty() && !ModularUI::HasInDesigner(*this, GET_MEMBER_NAME_CHECKED(UModularButton, Label))
		&& !ModularUI::IsCalledInGraph(GetClass(), FindFunction(GET_FUNCTION_NAME_CHECKED(UModularButton, GetLabelText))))
	{
		ModularUI::ReportMissing(*this, StaticClass(), FText::Format(LOCTEXT("LabelShownNowhere", "{0} has a Label Text, but its Blueprint has no widget named Label in the designer, so the button shows no words. Add a Modular Text there and name it Label, or clear Label Text."),
			ModularUI::GetNameInMessage(*this)), CompileLog);
	}

	// Common UI takes how long to hold from Hold Data, or else from the project. With neither, no hold is ever long enough, and it says nothing.
	if (GetRequiresHold() && !HoldData && !ICommonInputModule::GetSettings().GetDefaultHoldData())
	{
		CompileLog.Warning(FText::Format(LOCTEXT("NoHoldData", "{0} has Requires Hold ticked and no Hold Data, which says how long to hold, and the project's Common UI Input Data has no Default Hold Data either, so the button can never be pressed. Set one of the two, or untick Requires Hold."),
			ModularUI::GetNameInMessage(*this)));
	}

	if (!CanBeHighlighted())
	{
		return;
	}

	// Common UI plays a style's Hovered sound each time the cursor enters the button, the cursor hidden on the highlight included, so it ticks
	// again as the pointer comes back onto the highlight, and, with Highlight Style, plays the other style's sound for the pointer and the keys.
	const UCommonButtonStyle* HighlightLook = HighlightStyle ? GetDefault<UCommonButtonStyle>(HighlightStyle.Get()) : nullptr;
	const UCommonButtonStyle* BaseLook = GetStyle();
	const bool bStyleSounds = BaseLook && BaseLook->HoveredSlateSound.GetResourceObject() != nullptr;
	const bool bHighlightStyleSounds = HighlightLook && HighlightLook->HoveredSlateSound.GetResourceObject() != nullptr;
	if (bStyleSounds || bHighlightStyleSounds)
	{
		CompileLog.Note(LOCTEXT("HoveredSound", "Style or Highlight Style has a Hovered sound, which Common UI plays each time the cursor enters the button, the cursor hidden on the highlight included, so it can tick twice for one highlight change. Move it to Highlight Sound, so it plays once each time the player makes the button the highlight."));
	}

	// Highlight Style shows the highlight; Style is the look it goes back to, so it can't light a button the pointer only rests on.
	UCommonButtonStyle* DesignedStyle = GetStyle();
	if ((HighlightStyle || UnavailableStyle || UnavailableHighlightStyle) && !DesignedStyle)
	{
		CompileLog.Warning(LOCTEXT("HighlightStyleWithoutStyle", "Highlight Style or Unavailable Style is set, but Style isn't, so the button has no look to go back to and never shows them. Give it a Style."));
	}
	else if (HighlightStyle)
	{
		// Never for a Style with Single Material ticked: Common UI draws every state of it with its one material brush, so its Normal Base and
		// Normal Hovered aren't used, and whatever changes its look under the pointer is the material's to say.
		FSlateBrush BaseBrush;
		FSlateBrush HoveredBrush;
		DesignedStyle->GetNormalBaseBrush(BaseBrush);
		DesignedStyle->GetNormalHoveredBrush(HoveredBrush);
		if (!DesignedStyle->bSingleMaterial && !(BaseBrush == HoveredBrush))
		{
			CompileLog.Note(LOCTEXT("StyleHoverLights", "Style's Normal Hovered differs from its Normal Base, so a button under a still pointer looks lit without being the highlight, beside the button Highlight Style lights. Set Style's Normal Hovered to its Normal Base, and leave the lit look to Highlight Style."));
		}
	}

	// A button with neither a Highlight Style nor a widget named Highlight is noted where its designer is checked, in Validate Compiled Widget
	// Tree, as only there is it known whether the designer has that widget.
}
#endif

void UModularButton::NativeOnInitialized()
{
	Super::NativeOnInitialized();

	// The look the highlight goes back to, as the button was made.
	BaseStyle = GetStyle() ? GetStyle()->GetClass() : nullptr;
}

void UModularButton::NativePreConstruct()
{
	Super::NativePreConstruct();

	SetLabelText(LabelText);
	SetIconTexture(IconTexture);
	RefreshIconColor();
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

	// The highlight follows the player stepping or pointing too, such as the first arrow key after the mouse showing it, and goes while
	// another window has the keyboard.
	if (UModularUICursorSubsystem* CursorSubsystem = CanBeHighlighted() ? UModularUICursorSubsystem::Get(GetOwningLocalPlayer()) : nullptr)
	{
		NavigationInputHandle = CursorSubsystem->OnNavigationInputChangedNative.AddUObject(this, &ThisClass::HandleNavigationInputChanged);
		GameWindowHandle = CursorSubsystem->OnGameWindowActiveChangedNative.AddUObject(this, &ThisClass::HandleGameWindowActiveChanged);
		WatchedCursor = CursorSubsystem;
	}

	// Menus are reused, and a row can be left lit when its menu closed under the mouse, or filled when it closed as a hold completed.
	bHovered = false;
	RefreshHighlight();
	ApplyTextStyle();
	ApplyJustification();
	RefreshKeyWidget();
	Hold.SetRequiresHold(GetRequiresHold());
}

void UModularButton::NativeDestruct()
{
	Hold.Clear();
	HighlightHold.End();
	if (UModularUICursorSubsystem* CursorSubsystem = WatchedCursor.Get())
	{
		CursorSubsystem->OnNavigationInputChangedNative.Remove(NavigationInputHandle);
		CursorSubsystem->OnGameWindowActiveChangedNative.Remove(GameWindowHandle);
	}
	NavigationInputHandle.Reset();
	GameWindowHandle.Reset();
	WatchedCursor.Reset();

	// Off screen, it has no focus or pointer; the next construct starts from there. A button that leaves as the highlight says it stopped
	// being it, so whatever On Highlight Changed started, such as a looping animation, isn't left running on a menu that's reused.
	bInFocusPath = false;
	bHovered = false;
	if (bHighlighted)
	{
		bHighlighted = false;
		RefreshHighlightWidget();
		ReportHighlightChanged();
	}
	RefreshHoverDescription();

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

	// Only the button's own key, never Accept's: none without one, and none while the button can't be pressed, unless Common UI's Display Input
	// Action When Not Interactable says to show it then too.
	const bool bPressable = GetIsEnabled() && IsInteractionEnabled();
	const UInputAction* ShownAction = bPressable || bDisplayInputActionWhenNotInteractable ? GetEnhancedInputAction() : nullptr;
	if (KeyWidget->GetInputAction() != ShownAction)
	{
		KeyWidget->SetInputAction(ShownAction);
	}
}

// Highlight: the button is the highlight while it has focus, or something inside it does, and the player steps, the pointer is on it, or Always
// Show Highlight is on. Slate tells a button of a focus change before it records it, so the button goes by its own focus and hover events.
void UModularButton::NativeOnHovered()
{
	Super::NativeOnHovered();

	bHovered = true;
	const bool bWasHighlighted = bHighlighted;
	RefreshHighlight();
	RefreshHoverDescription();

	// The player's own pointer lighting the button focus is on, with Always Show Highlight off: the first time, such as after a menu opened on
	// it with the pointer elsewhere, or again, after its highlight went out as the pointer left for something that takes no highlight, such
	// as a gap. Never for a move Slate or Modular UI makes where the cursor already is, as when a menu over it closes.
	if (HighlightSound && bInFocusPath && !bWasHighlighted && bHighlighted)
	{
		const UModularUICursorSubsystem* CursorSubsystem = UModularUICursorSubsystem::Get(GetOwningLocalPlayer());
		if (CursorSubsystem && CursorSubsystem->IsPlayerMovingPointer())
		{
			UGameplayStatics::PlaySound2D(this, HighlightSound);
		}
	}
}

void UModularButton::NativeOnUnhovered()
{
	Super::NativeOnUnhovered();

	bHovered = false;
	RefreshHighlight();
	RefreshHoverDescription();
}

void UModularButton::RefreshHoverDescription(bool bDescriptionChanged)
{
	if (CanBeHighlighted() || IsDesignTime())
	{
		return;
	}
	UModularActivatableWidget* Screen = ModularUI::FindDescriptionOwner(*this);
	if (!Screen)
	{
		return;
	}

	// Whatever shows the highlight on the screen keeps the line, so it never describes something that isn't lit.
	const UWidget* Focused = ModularUI::FindFocusedWidgetIn(*Screen, GetOwningLocalPlayer());
	const bool bSomethingHighlighted = Focused && Focused != Screen && ModularUI::IsHighlightShown(*Focused);
	const bool bDescribes = bHovered && !Description.IsEmpty() && !bSomethingHighlighted;
	if (bDescribes == bDescribingOnHover && !(bDescribes && bDescriptionChanged))
	{
		return;
	}
	bDescribingOnHover = bDescribes;
	if (bDescribes)
	{
		Screen->HighlightForDescription(this);
	}
	else
	{
		Screen->ClearHighlightedDescription(this, /*bEvenIfKept*/ true);
	}
}

void UModularButton::NativeOnFocusChanging(const FWeakWidgetPath& PreviousFocusPath, const FWidgetPath& NewWidgetPath, const FFocusEvent& InFocusEvent)
{
	// The base class says from here that focus left the button. Decided first: whether the button's menu is about to give focus back, as
	// after a press on a tab or an entry of an action bar, so the highlight stays lit meanwhile.
	HighlightHold.PrepareForFocusChange(*this, bInFocusPath, NewWidgetPath, InFocusEvent);
	Super::NativeOnFocusChanging(PreviousFocusPath, NewWidgetPath, InFocusEvent);
	HighlightHold.ClearPrepared();
}

void UModularButton::NativeOnAddedToFocusPath(const FFocusEvent& InFocusEvent)
{
	Super::NativeOnAddedToFocusPath(InFocusEvent);

	// Focus back on a button that kept its highlight through its absence changes nothing: it's the highlight still, so nothing plays.
	HighlightHold.End();
	bInFocusPath = true;
	const bool bWasHighlighted = bHighlighted;
	RefreshHighlight();

	// The player made it the highlight, the pointer moving onto it or a step: never the game setting focus, such as as a menu opens.
	const EFocusCause Cause = InFocusEvent.GetCause();
	const bool bByPlayer = Cause == EFocusCause::Mouse || Cause == EFocusCause::Navigation;
	if (HighlightSound && bByPlayer && !bWasHighlighted && bHighlighted)
	{
		UGameplayStatics::PlaySound2D(this, HighlightSound);
	}
}

void UModularButton::NativeOnRemovedFromFocusPath(const FFocusEvent& InFocusEvent)
{
	Super::NativeOnRemovedFromFocusPath(InFocusEvent);

	// Its menu is about to give focus back: the button goes on counting itself focused, so it stays the highlight, until focus is back on it
	// or the hold is let go, as focus goes somewhere else or the menu gives it back to another widget.
	const bool bHeld = HighlightHold.BeginIfPrepared(*this, [this](const FWidgetPath* /*NewFocusPath*/)
	{
		bInFocusPath = false;
		RefreshHighlight();
	});
	if (!bHeld)
	{
		bInFocusPath = false;
		RefreshHighlight();
	}
}

void UModularButton::HandleNavigationInputChanged(EModularNavigationInput NavigationInput)
{
	RefreshHighlight();
}

void UModularButton::HandleGameWindowActiveChanged(bool bActive)
{
	RefreshHighlight();
}

void UModularButton::RefreshHighlight()
{
	// What was lit as its menu closed stays lit for as long as the close shows, though the focus and the pointer have moved on.
	if (ModularUI::FindClosingMenu(*this))
	{
		return;
	}

	// Focus counts only while the game's window is the active one: with the keyboard in another window, no menu shows the highlight.
	ULocalPlayer* LocalPlayer = GetOwningLocalPlayer();
	const UModularUICursorSubsystem* CursorSubsystem = !IsDesignTime() && CanBeHighlighted() ? UModularUICursorSubsystem::Get(LocalPlayer) : nullptr;
	const bool bFocused = bInFocusPath && ModularUI::IsGameWindowActive(LocalPlayer);
	const bool bNowHighlighted = CursorSubsystem && ModularUI::ShouldShowHighlight(bFocused, CursorSubsystem->IsStepping(), bHovered,
		GetDefault<UModularUISettings>()->bAlwaysShowHighlight);
	const bool bChanged = bNowHighlighted != bHighlighted;
	if (bChanged)
	{
		bHighlighted = bNowHighlighted;
		SetHighlightedForDescription(bHighlighted);
	}
	RefreshHighlightStyle();
	RefreshIconColor();

	// Each time, so a button made lit in the designer starts unlit.
	RefreshHighlightWidget();
	if (bChanged)
	{
		ReportHighlightChanged();
	}
}

void UModularButton::RefreshHighlightWidget()
{
	// Hidden, not collapsed, so nothing moves. It never takes the pointer from the button. In the designer it stays as it was left.
	if (Highlight && !IsDesignTime())
	{
		Highlight->SetVisibility(bHighlighted ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Hidden);
	}
}

void UModularButton::ReportHighlightChanged()
{
	NativeOnHighlightChanged(bHighlighted);
	OnHighlightChanged(bHighlighted);
}

void UModularButton::SetBaseStyle(TSubclassOf<UCommonButtonStyle> InStyle)
{
	// The look shown now is the button's own, its last base look or highlight look, so it isn't taken for a style set some other way, which
	// would put it back in place of the one just given.
	BaseStyle = InStyle;
	ApplyHighlightStyle(/*bAdoptStyleSetElsewhere*/ false);
}

void UModularButton::RefreshHighlightStyle()
{
	ApplyHighlightStyle(/*bAdoptStyleSetElsewhere*/ true);
}

TSubclassOf<UCommonButtonStyle> UModularButton::GetHighlightStyleToShow() const
{
	return GetLocked() && UnavailableHighlightStyle ? UnavailableHighlightStyle : HighlightStyle;
}

void UModularButton::ApplyHighlightStyle(bool bAdoptStyleSetElsewhere)
{
	if (IsDesignTime())
	{
		return;
	}

	// A style set some other way, such as with Set Style, becomes the look the highlight goes back to.
	const UCommonButtonStyle* Current = GetStyle();
	const UClass* CurrentClass = Current ? Current->GetClass() : nullptr;
	if (bAdoptStyleSetElsewhere && CurrentClass && CurrentClass != BaseStyle.Get() && CurrentClass != ShownInstead.Get())
	{
		BaseStyle = Current->GetClass();
	}

	// Without a base look to go back to, the button never takes another one.
	TSubclassOf<UCommonButtonStyle> Instead;
	if (bHighlighted && BaseStyle)
	{
		Instead = GetHighlightStyleToShow();
	}
	if (!Instead && GetLocked() && BaseStyle)
	{
		Instead = UnavailableStyle;
	}
	ShownInstead = Instead;
	const TSubclassOf<UCommonButtonStyle> Wanted = Instead ? Instead : BaseStyle;
	if (Wanted && CurrentClass != Wanted.Get())
	{
		SetStyle(Wanted);
	}
}

void UModularButton::SetDescription(const FText& InDescription)
{
	Description = InDescription;
	if (bHighlighted)
	{
		SetHighlightedForDescription(true);
	}
	else
	{
		// A button that can't be the highlight, such as a tab, says the new one at once while the pointer is on it.
		RefreshHoverDescription(/*bDescriptionChanged*/ true);
	}
}

void UModularButton::SetHighlightedForDescription(bool bInHighlighted)
{
	// Buttons without a description leave the screen's Description Text as it is, such as the last option's while the mouse crosses them.
	UModularActivatableWidget* Screen = !IsDesignTime() ? ModularUI::FindDescriptionOwner(*this) : nullptr;
	if (!Screen)
	{
		return;
	}
	if (!bInHighlighted)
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

	// Common UI calls this each time it applies the Style, such as when Set Style changes it, and as the button is locked or unlocked, which it
	// tells C++ in no other way.
	if (bShownLocked != GetLocked())
	{
		bShownLocked = GetLocked();
		RefreshHighlightStyle();
	}
	ApplyTextStyle();
	RefreshIconColor();
	FitHoldFill();
}

void UModularButton::FitHoldFill()
{
	FMargin ButtonPadding;
	GetCurrentButtonPadding(ButtonPadding);
	Hold.SetButtonPadding(ButtonPadding, bHoldFillCoversPadding);
}

void UModularButton::RefreshIconColor()
{
	// In a look for a button that can't be used now, the icon is as dim as the words, so nothing in the button looks as if it could be.
	const UCommonTextStyle* LockedText = GetLocked() ? GetCurrentTextStyle() : nullptr;
	const bool bUnavailableLook = LockedText && ShownInstead && (ShownInstead == UnavailableStyle || ShownInstead == UnavailableHighlightStyle);

	// The highlight, not the pointer resting on it, lights the icon, so only one button's icon is ever lit.
	if (Icon)
	{
		Icon->SetColorAndOpacity(bUnavailableLook ? LockedText->Color : bHighlighted || GetSelected() ? LitIconColor : IconColor);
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

#undef LOCTEXT_NAMESPACE
