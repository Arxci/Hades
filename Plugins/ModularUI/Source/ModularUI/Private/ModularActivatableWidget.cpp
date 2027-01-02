#include "ModularActivatableWidget.h"

#include "Animation/WidgetAnimation.h"
#include "Blueprint/WidgetTree.h"
#include "CommonAnimatedSwitcher.h"
#include "CommonButtonBase.h"
#include "CommonUITypes.h"
#include "Components/TextBlock.h"
#include "CoreGlobals.h"
#include "Engine/GameViewportClient.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "Framework/Application/IInputProcessor.h"
#include "Framework/Application/SlateApplication.h"
#include "Framework/Application/SlateUser.h"
#include "HAL/PlatformTime.h"
#include "Input/CommonUIActionRouterBase.h"
#include "Input/CommonUIInputTypes.h"
#include "Input/UIActionBinding.h"
#include "InputAction.h"
#include "InputCoreTypes.h"
#include "Kismet/GameplayStatics.h"
#include "Layout/WidgetPath.h"
#include "Slate/SObjectWidget.h"
#include "Sound/SoundBase.h"
#include "UObject/UnrealType.h"
#include "Widgets/CommonActivatableWidgetContainer.h"
#include "Widgets/SViewport.h"

#if WITH_EDITOR
#include "Editor/WidgetCompilerLog.h"
#endif

#include "ModularUI.h"
#include "ModularUIClosingPicture.h"
#include "ModularUICursorSubsystem.h"
#include "ModularUIFocus.h"
#include "ModularUIHoldSubsystem.h"
#include "ModularUIInput.h"
#include "ModularUIPauseSubsystem.h"
#include "ModularUISettings.h"
#include "Widgets/ModularButton.h"
#include "Widgets/ModularTabListWidget.h"

#define LOCTEXT_NAMESPACE "ModularActivatableWidget"

namespace
{
	/** Whether a widget's level is going, such as as another one loads, so nothing should happen in it any more. */
	bool IsLevelGoing(const UWidget& Widget)
	{
		const UWorld* World = Widget.GetWorld();
		return World && World->bIsTearingDown;
	}
}

/**
 * Keeps double-clicks from an open widget, and from everything on it, as Slate gives no preview of them, which the widget keeps other presses
 * with:
 * - In the half second after it opened, a left double-click: the second click of the click that opened it. Slate sends the second of two
 *   quick presses as a double-click, which goes straight to what's under the cursor and bubbles up from there, and a button takes it as a
 *   press, such as a dialog's answer that opened under the cursor. The widget's Native On Opening Double Click gets it first.
 * - Any it keeps from its content itself, as Keeps Press From Content says, such as on a prompt's answers until the pointer moves.
 * Only one Slate would send into the widget: one on something drawn over it, or under it past its empty space, goes where it would anyway.
 * But in the frame the widget opened in, it isn't drawn yet, and what opened it is still under the cursor and would open it again; and until
 * Common UI gives a menu the input, no press reaches what's under it (see UModularUIHoldSubsystem). So till then it's kept wherever it is.
 */
class FModularUIInputGuard final : public IInputProcessor
{
public:
	explicit FModularUIInputGuard(UModularActivatableWidget& InWidget) : Widget(&InWidget)
	{
	}

	//~ Begin IInputProcessor Interface
	virtual void Tick(const float DeltaTime, FSlateApplication& SlateApp, TSharedRef<ICursor> Cursor) override
	{
	}

	virtual bool HandleMouseButtonDoubleClickEvent(FSlateApplication& SlateApp, const FPointerEvent& MouseEvent) override
	{
		UModularActivatableWidget* Guarded = Widget.Get();
		if (!Guarded)
		{
			return false;
		}

		// Decided before the widgets under the cursor are found, as most double-clicks aren't kept.
		const bool bLeftButton = MouseEvent.GetEffectingButton() == EKeys::LeftMouseButton;
		const bool bOpening = ModularUI::ShouldKeepDoubleClick(FPlatformTime::Seconds() - Guarded->OpenedTime, bLeftButton);
		const bool bAwaitsInput = AwaitsInput(*Guarded, MouseEvent);
		if (!bOpening && !bAwaitsInput && !Guarded->KeepsPressFromContent(MouseEvent))
		{
			return false;
		}
		const bool bAnywhere = bAwaitsInput || (bOpening && Guarded->OpenedFrame == GFrameCounter);
		if (!bAnywhere && !IsOnPointerPath(SlateApp, MouseEvent, *Guarded))
		{
			return false;
		}

		// The second click of the click that opened it: the widget may use it, such as to pass it on to what it opened for.
		if (bOpening)
		{
			Guarded->NativeOnOpeningDoubleClick(MouseEvent);
		}
		return true;
	}

	virtual const TCHAR* GetDebugName() const override { return TEXT("ModularUIInputGuard"); }
	//~ End IInputProcessor Interface

private:
	/** Whether the widget is a menu that still waits for the input, and the press is its own player's. */
	static bool AwaitsInput(const UModularActivatableWidget& Guarded, const FPointerEvent& MouseEvent)
	{
		const UModularUIHoldSubsystem* Holds = UModularUIHoldSubsystem::Get(Guarded);
		const UModularUICursorSubsystem* CursorSubsystem = UModularUICursorSubsystem::Get(Guarded.GetOwningLocalPlayer());
		return Holds && Holds->IsMenuOpening(Guarded) && CursorSubsystem && CursorSubsystem->IsOwnInput(MouseEvent);
	}

	/** Whether the widget is among those a pointer event would go to, found as Slate finds them. */
	static bool IsOnPointerPath(FSlateApplication& SlateApp, const FPointerEvent& MouseEvent, const UModularActivatableWidget& Guarded)
	{
		const TSharedPtr<SWidget> SlateWidget = Guarded.GetCachedWidget();
		if (!SlateWidget)
		{
			return false;
		}
		const FWidgetPath Path = SlateApp.LocateWindowUnderMouse(FVector2D(MouseEvent.GetScreenSpacePosition()), SlateApp.GetInteractiveTopLevelWindows(),
			/*bIgnoreEnabledStatus*/ false, static_cast<int32>(MouseEvent.GetUserIndex()));
		return Path.ContainsWidget(SlateWidget.Get());
	}

	TWeakObjectPtr<UModularActivatableWidget> Widget;
};

UModularActivatableWidget::UModularActivatableWidget(const FObjectInitializer& ObjectInitializer) : Super(ObjectInitializer)
{
	// Without Close Reverses Open, everything fades out together, where it is.
	CloseTransition.Duration = 0.2f;
	CloseTransition.bSlide = false;
}

void UModularActivatableWidget::PostLoad()
{
	Super::PostLoad();

#if WITH_EDITORONLY_DATA
	// Keep Last Description became Always Show Highlight, one setting for every menu, so there's nothing to carry over: a widget that had it off
	// is named, once as its class loads, until it's saved again, which drops the old value.
	if (!bKeepLastDescription_DEPRECATED && HasAnyFlags(RF_ClassDefaultObject))
	{
		UE_LOG(LogModularUI, Warning, TEXT("[Modular UI] %s had Keep Last Description off. It's gone: Always Show Highlight, in Project Settings > Plugins > Modular UI > Highlight, decides it for every menu. Off, the description line goes back to Default Description while the pointer is over nothing. Save the widget to stop this warning."),
			*GetPathNameSafe(GetClass()));
	}
#endif
}

TOptional<FUIInputConfig> UModularActivatableWidget::GetDesiredInputConfig() const
{
	switch (InputConfig)
	{
	case EModularUIInputMode::GameAndMenu:
		return FUIInputConfig(ECommonInputMode::All, GameMouseCaptureMode);
	case EModularUIInputMode::Game:
		return FUIInputConfig(ECommonInputMode::Game, GameMouseCaptureMode);
	case EModularUIInputMode::Menu:
		return FUIInputConfig(ECommonInputMode::Menu, EMouseCaptureMode::NoCapture);
	case EModularUIInputMode::Default:
		break;
	}
	return TOptional<FUIInputConfig>();
}

#if WITH_EDITOR
void UModularActivatableWidget::ValidateCompiledWidgetTree(const UWidgetTree& BlueprintWidgetTree, IWidgetCompilerLog& CompileLog) const
{
	Super::ValidateCompiledWidgetTree(BlueprintWidgetTree, CompileLog);

	// A Modular Activatable Widget placed inside this one, such as a page, stops the keys at its edges with Stop or Wrap, so they can't reach
	// the rest of this widget.
	TArray<UWidget*> Placed;
	if (UWidget* Root = BlueprintWidgetTree.RootWidget.Get())
	{
		Placed.Add(Root);
		UWidgetTree::ForWidgetAndChildren(Root, [&Placed](UWidget* Widget)
		{
			Placed.Add(Widget);
		});
	}
	for (const UWidget* Widget : Placed)
	{
		const UModularActivatableWidget* Nested = Cast<UModularActivatableWidget>(Widget);
		if (Nested && Nested->GetNavigationEdge() != EModularNavigationEdge::Leave)
		{
			CompileLog.Note(FText::Format(LOCTEXT("NestedNavigationEdge", "{0} is a Modular Activatable Widget placed inside this one, and its Navigation Edge, {1}, keeps the arrow keys, Tab and a gamepad inside it, so they can't reach the rest of this widget. Set its Navigation Edge to Leave, unless it should keep them, as a menu over the rest does."),
				FText::FromName(Widget->GetFName()), StaticEnum<EModularNavigationEdge>()->GetDisplayNameTextByValue(static_cast<int64>(Nested->GetNavigationEdge()))));
		}
	}

	// Unreal only tells of a part of the wrong class when it's a variable, which a Widget Switcher isn't unless its author ticks it.
	const UWidget* TabsPart = BlueprintWidgetTree.FindWidget(GET_MEMBER_NAME_CHECKED(UModularActivatableWidget, TabList));
	const UWidget* PagesPart = BlueprintWidgetTree.FindWidget(GET_MEMBER_NAME_CHECKED(UModularActivatableWidget, Pages));
	const bool bWrongTabs = TabsPart && !TabsPart->IsA<UModularTabListWidget>();
	const bool bWrongPages = PagesPart && !PagesPart->IsA<UCommonAnimatedSwitcher>();
	if (TabsPart && PagesPart && (bWrongTabs || bWrongPages))
	{
		const UWidget* Wrong = bWrongTabs ? TabsPart : PagesPart;
		CompileLog.Warning(FText::Format(LOCTEXT("WrongPagesPart", "{0} is a {1}, so TabList's tabs don't open Pages' pages. TabList has to be a Modular Tab List, and Pages a Modular Page Switcher, or another Common Animated Switcher. Replace {0}, or give it another name if it's something else."),
			FText::FromName(Wrong->GetFName()), Wrong->GetClass()->GetDisplayNameText()));
	}

	// What a button says it does shows in Description Text, or for a button on a page, in that of the screen the page is on.
	UWidget* const* Described = Placed.FindByPredicate([](const UWidget* Widget)
	{
		const UModularButton* Button = Cast<UModularButton>(Widget);
		return Button && !Button->GetDescription().IsEmpty();
	});
	if (Described && !HasDescriptionWidget(BlueprintWidgetTree) && !GetClass()->IsFunctionImplementedInScript(GET_FUNCTION_NAME_CHECKED(UModularActivatableWidget, OnDescriptionChanged)))
	{
		CompileLog.Note(FText::Format(LOCTEXT("DescriptionShownNowhere", "{0} has a Description, but the designer has no Text Block named DescriptionText to say it in, so it never shows. Add one, such as along the bottom. A page on a screen that has one needs none of its own."),
			FText::FromName((*Described)->GetFName())));
	}

	// A menu that forgets its Input Config opens like any other, and then nothing on it works. A page on another widget leaves it alone on purpose.
	if (InputConfig == EModularUIInputMode::Default && !GetDesiredInputConfig().IsSet())
	{
		CompileLog.Note(LOCTEXT("DefaultInputConfig", "Input Config is Default, so this widget leaves the input to whatever had it: opened over the game, no key works on it, not even Back, and the game goes on getting them. Set it to Menu for a menu. Default is right for a page placed on another widget, which has an Input Config of its own."));
	}

	// Only menus need somewhere for gamepad focus to start, and a menu without one starts on its first control. Subclasses in C++, such as
	// context menus, usually find it themselves.
	if (InputConfig != EModularUIInputMode::Menu || GetClass()->IsFunctionImplementedInScript(GET_FUNCTION_NAME_CHECKED(UModularActivatableWidget, BP_GetDesiredFocusTarget)))
	{
		return;
	}
	CompileLog.Note(LOCTEXT("NoFocusTarget", "Get Desired Focus Target isn't implemented, so the keys and a gamepad start on this menu's first button, slider or other control, in the designer's order, looking inside the user widgets on it too. Implement it to start somewhere else. If its C++ parent finds a start of its own, that one is used."));
}

bool UModularActivatableWidget::HasDescriptionWidget(const UWidgetTree& BlueprintWidgetTree) const
{
	return BlueprintWidgetTree.FindWidget(GET_MEMBER_NAME_CHECKED(UModularActivatableWidget, DescriptionText)) != nullptr;
}

void UModularActivatableWidget::ValidateCompiledDefaults(IWidgetCompilerLog& CompileLog) const
{
	Super::ValidateCompiledDefaults(CompileLog);

	bool bHasCloseInputAction = false;
	for (const UInputAction* CloseInputAction : CloseInputActions)
	{
		if (!CloseInputAction)
		{
			CompileLog.Note(LOCTEXT("EmptyCloseInputAction", "Close Input Actions has an empty entry, which closes nothing."));
			continue;
		}
		bHasCloseInputAction = true;
		if (bShowCloseInputActions && CloseInputAction->ActionDescription.IsEmpty())
		{
			CompileLog.Warning(FText::Format(LOCTEXT("NamelessCloseInputAction", "{0}, in Close Input Actions, shows in action bars without a name. Give it a Description."),
				FText::FromString(CloseInputAction->GetName())));
		}
	}
	// Show Close Input Actions shows only what Close Input Actions holds: never the project's Extra Back Keys.
	if (bShowCloseInputActions && !bHasCloseInputAction)
	{
		CompileLog.Note(LOCTEXT("NoCloseInputActionShown", "Show Close Input Actions is ticked, but Close Input Actions has no input action, so nothing shows in action bars. The project's Extra Back Keys never show in action bars."));
	}
	if (bHasCloseInputAction && !ModularUI::IsEnhancedInputSupportEnabled())
	{
		CompileLog.Warning(LOCTEXT("CloseInputActionsIgnored", "Close Input Actions do nothing while Common UI's Enable Enhanced Input Support is off, in Project Settings > Game > Common Input Settings."));
	}
	// Common UI only runs menu actions while the input mode is Menu or All, and this widget sets it while it's on top.
	if (bHasCloseInputAction && InputConfig == EModularUIInputMode::Game)
	{
		CompileLog.Warning(LOCTEXT("CloseInputActionsInGame", "Close Input Actions do nothing while this widget is on top, as its Input Config is Game and Common UI ignores menu actions then. Use Game And Menu, or Menu."));
	}
	// Common UI shows every action a widget binds when its own Display in Action Bar is ticked.
	if (bHasCloseInputAction && !bShowCloseInputActions && bDisplayInActionBar)
	{
		CompileLog.Note(LOCTEXT("DisplaysEveryAction", "Display in Action Bar, under Input, is ticked, so Common UI shows every action this widget binds in action bars, Close Input Actions included, whatever Show Close Input Actions says."));
	}
	if (!ConfirmDisplayName.IsEmpty() && !ModularUI::HasAcceptAction())
	{
		CompileLog.Warning(LOCTEXT("NoAccept", "Confirm Display Name is set, but the project's Common UI Input Data has no Accept to show it beside: give it a Default Click Action, or an Enhanced Input Click Action."));
	}

	// While the game takes input, a captured mouse can't point at anything, which is right for a HUD the player plays through, and wrong for a
	// widget meant to be stepped through, as a Desired Focus Target suggests.
	const bool bGameInput = InputConfig == EModularUIInputMode::Game || InputConfig == EModularUIInputMode::GameAndMenu;
	const bool bCapturesMouse = GameMouseCaptureMode == EMouseCaptureMode::CapturePermanently || GameMouseCaptureMode == EMouseCaptureMode::CapturePermanently_IncludingInitialMouseDown;
	if (bGameInput && bCapturesMouse && GetClass()->IsFunctionImplementedInScript(GET_FUNCTION_NAME_CHECKED(UModularActivatableWidget, BP_GetDesiredFocusTarget)))
	{
		CompileLog.Note(LOCTEXT("CapturedWithFocusTarget", "Game Mouse Capture Mode captures the mouse while the game takes input, so the cursor is hidden and the mouse can't point at this widget's buttons, yet it has a Desired Focus Target. Right for a HUD the player plays through; for a widget the player points at, use Input Config Menu, or set Game Mouse Capture Mode to No Capture."));
	}

	// The world stops while the game still takes input.
	if (bPauseGame && InputConfig == EModularUIInputMode::GameAndMenu)
	{
		CompileLog.Note(LOCTEXT("PauseWithGameInput", "Pause Game is on while Input Config is Game And Menu, so the world stops while the game still takes input: the player can't move while this is open. Use Input Config Menu for a widget that pauses, or turn Pause Game off for one the player keeps playing through."));
	}

#if WITH_EDITORONLY_DATA
	if (!bKeepLastDescription_DEPRECATED)
	{
		CompileLog.Warning(LOCTEXT("KeepLastDescriptionGone", "Keep Last Description was off on this widget, and it's gone: Always Show Highlight, in Project Settings > Plugins > Modular UI > Highlight, decides it for every menu now. Off, the description line goes back to Default Description while the pointer is over nothing; on, it keeps describing the highlight. Save the widget to stop this warning."));
	}
#endif
}
#endif

void UModularActivatableWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();

	// The reveal adds to the render opacity and transform the parts have now, as set in the designer.
	Reveal.Init(*this, OpenReveal);
	AddRevealParts(Reveal);

	RegisterConfirmAction();
	RegisterPresenceBinding();
	for (const UInputAction* CloseInputAction : CloseInputActions)
	{
		RegisterInputAction(CloseInputAction, bShowCloseInputActions, FSimpleDelegate::CreateUObject(this, &ThisClass::CloseWidget));
	}

	// Description Panel starts as it should, hidden while there's nothing to say, even for a widget shown before it's activated.
	RefreshDescription();
}

void UModularActivatableWidget::NativeConstruct()
{
	// The tab list is built by now, so it makes its tabs as it's linked: before Event Construct, and before anything opens this widget or a page of
	// it. Unreal binds a part that isn't a variable by its name alone, whatever its class, so both are asked what they are.
	UModularTabListWidget* Tabs = Cast<UModularTabListWidget>(static_cast<UObject*>(TabList.Get()));
	UCommonAnimatedSwitcher* TabPages = Cast<UCommonAnimatedSwitcher>(static_cast<UObject*>(Pages.Get()));
	if (Tabs && TabPages && !Tabs->GetLinkedSwitcher())
	{
		Tabs->SetLinkedSwitcher(TabPages);
	}

	Super::NativeConstruct();

	// Back on screen while it's open: its input is guarded again.
	if (IsActivated())
	{
		AddInputGuard();
	}
}

void UModularActivatableWidget::NativeDestruct()
{
	// Off screen, there's nothing to guard, and nothing left to show of a close.
	RemoveInputGuard();
	StopWatchingNavigationInput();
	CloseWhileCovered();
	if (bClosing)
	{
		// The close ends with the next tick: whoever is told can open this again, and Slate is still taking it apart. With its level going, there's
		// no next tick for it, and it ends now.
		StopPlaying();
		if (IsLevelGoing(*this))
		{
			FinishClosing(/*bOpensAgain*/ false);
		}
		else
		{
			StartTicker();
		}
	}

	Super::NativeDestruct();
}

void UModularActivatableWidget::RegisterPresenceBinding()
{
	// Accept is bound already with Confirm, or with a subclass's own Accept while it let go of this one. A widget showing every action it
	// binds, with Display in Action Bar, would show this one too.
	if (PresenceHandle.IsValid() || bPresenceLetGo || HasConfirmAction() || bDisplayInActionBar || !ModularUI::HasAcceptAction())
	{
		return;
	}

	// Not consuming it, and doing nothing, lets Accept reach the focused button, as Confirm's binding does.
	FBindUIActionArgs PresenceArgs = ModularUI::MakeAcceptBindArgs(/*bShouldDisplayInActionBar*/ false, FSimpleDelegate::CreateWeakLambda(this, [] {}));
	PresenceArgs.bConsumeInput = false;
	PresenceHandle = RegisterUIActionBinding(PresenceArgs);
}

void UModularActivatableWidget::SetPresenceBindingBound(bool bBound)
{
	// Set before the binding goes, as Common UI says at once that the widget's bindings changed, and the widget may bind nothing for a moment.
	bPresenceLetGo = !bBound;
	if (bBound)
	{
		RegisterPresenceBinding();
	}
	else if (PresenceHandle.IsValid())
	{
		PresenceHandle.Unregister();
		PresenceHandle = FUIActionBindingHandle();
	}
}

void UModularActivatableWidget::SetPushedLayer(UCommonActivatableWidgetContainerBase* Layer)
{
	// Pushed afresh, such as a widget its layer reuses: whatever it was covered under before is over, and so is a close that still shows.
	PushedLayer = Layer;
	const bool bWasCovered = bCovered;
	CloseWhileCovered();
	FinishClosing(/*bOpensAgain*/ !bWasCovered);
}

bool UModularActivatableWidget::IsCoveredOnLayer() const
{
	// Covered when it's deactivated while another widget sits above it in its stack's list: a stack lists the widget pushed onto it before
	// deactivating the one below, and one going away is still the last in the list as it's deactivated. A queue shows the first in its list,
	// with the rest waiting, so it never covers.
	const UCommonActivatableWidgetStack* Stack = Cast<UCommonActivatableWidgetStack>(PushedLayer.Get());
	if (!Stack)
	{
		return false;
	}
	const auto& Listed = Stack->GetWidgetList();
	for (int32 Index = 0; Index < Listed.Num(); ++Index)
	{
		const UCommonActivatableWidget* Entry = Listed[Index];
		if (Entry == this)
		{
			return Index < Listed.Num() - 1;
		}
	}
	return false;
}

FUIActionBindingHandle UModularActivatableWidget::RegisterInputAction(const UInputAction* InputAction, bool bShouldDisplayInActionBar, const FSimpleDelegate& OnExecuteAction)
{
	return ModularUI::RegisterInputAction([this](const FBindUIActionArgs& Args) { return RegisterUIActionBinding(Args); }, *this, InputAction, bShouldDisplayInActionBar,
		OnExecuteAction);
}

bool UModularActivatableWidget::HasConfirmAction() const
{
	return !ConfirmDisplayName.IsEmpty() && ModularUI::HasAcceptAction();
}

FBindUIActionArgs UModularActivatableWidget::MakeConfirmBindArgs(bool bShouldDisplayInActionBar, const FSimpleDelegate& OnExecuteAction) const
{
	FBindUIActionArgs Args = ModularUI::MakeAcceptBindArgs(bShouldDisplayInActionBar, OnExecuteAction);
	Args.OverrideDisplayName = ConfirmDisplayName;
	return Args;
}

void UModularActivatableWidget::RegisterConfirmAction()
{
	if (HasConfirmAction())
	{
		// Not consuming it lets Accept reach the focused button.
		FBindUIActionArgs ConfirmArgs = MakeConfirmBindArgs(true, FSimpleDelegate::CreateWeakLambda(this, [] {}));
		ConfirmArgs.bConsumeInput = false;
		RegisterUIActionBinding(ConfirmArgs);
	}
}

void UModularActivatableWidget::NativeOnActivated()
{
	// Opened again while its close still showed: that close is over, and what shows of it comes back in from there. Unless whoever was told of
	// it closed this again.
	FinishClosing(/*bOpensAgain*/ true);
	if (!IsActivated())
	{
		return;
	}

	Super::NativeOnActivated();

	// Shown again as the widget pushed over it on its layer went: it was only put aside, so it comes back as it was, without its opening.
	const bool bUncovered = bCovered;
	bCovered = false;

	SetPauseRequested(bPauseGame);
	OpenedTime = FPlatformTime::Seconds();
	OpenedFrame = GFrameCounter;
	if (!bUncovered)
	{
		if (OpenSound)
		{
			UGameplayStatics::PlaySound2D(this, OpenSound);
		}
		PlayOpening();

		// From here until Common UI gives it the input, no press reaches what's under it.
		UModularUIHoldSubsystem* Holds = IsMenuOfItsOwn() ? UModularUIHoldSubsystem::Get(*this) : nullptr;
		if (Holds)
		{
			Holds->NoteMenuOpened(*this);
		}
	}
	StartTicker();
	RefreshDescription();
	StartKeepingFocus();
	StartWatchingNavigationInput();
	StartWatchingBoundActions();
	AddInputGuard();

	// Covered, it took no input, so taking it again brings focus back too, should Common UI route input to it only later.
	bLostInput = bUncovered;

	// Back where focus was before it was covered, once that's drawn: Common UI gives focus there too, as Find Focus Target answers with it,
	// but before it may be drawn. Opening afresh, a menu without a Desired Focus Target starts on its first control, unless something has focus
	// on it by then.
	if (bUncovered)
	{
		ReturnFocusWhenDrawn(/*bOnlyIfLost*/ false);
	}
	else if (!FindFocusTarget())
	{
		ReturnFocusWhenDrawn(/*bOnlyIfLost*/ true);
	}

	// What it covers under a still pointer stops looking hovered, and what's under the pointer on it does.
	if (UModularUICursorSubsystem* CursorSubsystem = UModularUICursorSubsystem::Get(GetOwningLocalPlayer()))
	{
		CursorSubsystem->RefreshHoverUnderCursor();
	}
}

FNavigationReply UModularActivatableWidget::NativeOnNavigation(const FGeometry& MyGeometry, const FNavigationEvent& InNavigationEvent, const FNavigationReply& InDefaultReply)
{
	// Reached only when nothing inside it set navigation for the press. A probe only asks how navigation is bounded, so it changes nothing.
	if (!ModularUI::IsProbingNavigation())
	{
		FNavigationReply HighlightReply = InDefaultReply;
		if (SendPressToHighlight(HighlightReply) || ShowHighlightForFirstPress(nullptr, HighlightReply))
		{
			return HighlightReply;
		}
	}

	// Navigation Edge keeps focus on it, or wraps it.
	const FNavigationReply Reply = Super::NativeOnNavigation(MyGeometry, InNavigationEvent, InDefaultReply);
	return ModularUI::MakeEdgeReply(NavigationEdge, InNavigationEvent.GetNavigationType(), Reply);
}

// The first press: the first arrow key, Tab or gamepad direction after the player pointed with the mouse. With First Press Shows Highlight,
// and Always Show Highlight off, it only shows the highlight where it is when the player couldn't see it there, as the pointer was over
// nothing; otherwise it moves, as every press does.
bool UModularActivatableWidget::ShowHighlightForFirstPress(const UWidget* From, FNavigationReply& OutReply)
{
	ULocalPlayer* LocalPlayer = GetOwningLocalPlayer();
	UModularUICursorSubsystem* CursorSubsystem = UModularUICursorSubsystem::Get(LocalPlayer);
	const TSharedPtr<FSlateUser> SlateUser = LocalPlayer ? LocalPlayer->GetSlateUser() : TSharedPtr<FSlateUser>();
	if (!CursorSubsystem || !SlateUser || !CursorSubsystem->IsFirstPressPending() || !IsActivated() || bClosing || ModularUI::IsProbingNavigation())
	{
		return false;
	}

	// With Always Show Highlight on, the highlight shows wherever it is, so the press moves at once.
	const UModularUISettings* Settings = GetDefault<UModularUISettings>();
	if (Settings->bAlwaysShowHighlight || !Settings->bFirstPressShowsFocus)
	{
		CursorSubsystem->ConsumeFirstPress();
		return false;
	}

	// Where the highlight is. While it isn't drawn, such as a cell on a page still coming in, the press is left for whatever asks next.
	UWidget* Target = FindFirstPressTarget();
	const TSharedPtr<SWidget> TargetSlate = Target && Target != this && ModularUI::IsWidgetDrawn(*Target) ? Target->GetCachedWidget() : TSharedPtr<SWidget>();
	if (!TargetSlate)
	{
		return false;
	}
	CursorSubsystem->ConsumeFirstPress();

	// The player saw the highlight there, such as on the button under the pointer, so the press moves on from it.
	const bool bFocused = Target == From || SlateUser->IsWidgetInFocusPath(TargetSlate);
	if (bFocused && IsHighlightShownOn(*Target))
	{
		return false;
	}

	// It shows there: where focus is already, going to the widget it's on moves it nowhere; elsewhere, focus goes there as navigation.
	const TSharedPtr<SWidget> Focused = SlateUser->GetFocusedWidget();
	OutReply = FNavigationReply::Explicit(bFocused && Focused ? Focused : TargetSlate);
	return true;
}

bool UModularActivatableWidget::SendPressToHighlight(FNavigationReply& OutReply)
{
	// Focus on this widget itself, rather than anything on it, such as after a click on its empty space while it doesn't keep its focus,
	// reaches nothing in any direction, so the press goes to where the highlight should be, as Keep Focus would send focus at the end of the
	// frame. Never on a widget the game takes input through too, such as a HUD, whose buttons must not take focus from play.
	const ULocalPlayer* LocalPlayer = GetOwningLocalPlayer();
	const bool bMenu = InputConfig == EModularUIInputMode::Menu || InputConfig == EModularUIInputMode::Default;
	if (!bMenu || !IsActivated() || bClosing || ModularUI::GetFocusPlace(*this, LocalPlayer) != ModularUI::EFocusPlace::WidgetItself)
	{
		return false;
	}
	UWidget* Target = FindFirstPressTarget();
	if (!Target || Target == this || !ModularUI::IsWidgetDrawn(*Target))
	{
		return false;
	}

	// The press shows the highlight there, so it answers a first press too.
	if (UModularUICursorSubsystem* CursorSubsystem = UModularUICursorSubsystem::Get(LocalPlayer))
	{
		CursorSubsystem->ConsumeFirstPress();
	}
	OutReply = FNavigationReply::Explicit(Target->GetCachedWidget());
	return true;
}

UWidget* UModularActivatableWidget::FindFirstPressTarget() const
{
	UWidget* Focused = ModularUI::FindFocusedWidgetIn(*this, GetOwningLocalPlayer());
	return Focused && Focused != this ? Focused : GetFocusReturnTarget();
}

UWidget* UModularActivatableWidget::GetFocusReturnTarget() const
{
	// Where focus was, while it's still there to take it, such as the button that opened a dialog over this widget.
	if (UWidget* Remembered = GetRememberedFocusTarget())
	{
		return Remembered;
	}
	if (UWidget* Target = FindFocusTarget())
	{
		return Target;
	}

	// A menu that names no start starts on its first control. Never a widget the game takes input through too, such as a HUD, whose buttons
	// must not take focus from play.
	return InputConfig == EModularUIInputMode::Menu ? ModularUI::FindFirstFocusableWidget(*this) : nullptr;
}

UWidget* UModularActivatableWidget::GetRememberedFocusTarget() const
{
	// While this widget isn't drawn, such as as it shows again from under another, whether the remembered widget is drawn can't be told yet,
	// so it's trusted.
	UWidget* Remembered = RememberedFocus.Get();
	const bool bRememberedShown = Remembered && Remembered != this && Remembered->IsVisible() && Remembered->GetIsEnabled();
	return bRememberedShown && (!ModularUI::IsWidgetDrawn(*this) || ModularUI::IsWidgetDrawn(*Remembered)) ? Remembered : nullptr;
}

UWidget* UModularActivatableWidget::NativeGetDesiredFocusTarget() const
{
	const TOptional<UWidget*> Kept = GetFocusKeptThroughInputChange();
	return Kept.IsSet() ? Kept.GetValue() : FindFocusTarget();
}

UWidget* UModularActivatableWidget::FindFocusTarget() const
{
	// Common UI asks as this widget takes input again, such as once a dialog over it closes, and gives focus to the answer. That focus lands
	// on this widget while it takes input, so it's remembered in turn: answered with the Blueprint's start, the start would replace where
	// focus was, and focus would come back to the start. Focus is somewhere else then, on the dialog still or on nothing. Asked while focus
	// is on this widget already, the Blueprint's start is what's wanted, such as by a Blueprint refreshing focus as it changes what it shows.
	UWidget* Remembered = GetRememberedFocusTarget();
	if (Remembered && ModularUI::DoesFocusComeBackToRemembered(/*bRememberedUsable*/ true, ModularUI::GetFocusPlace(*this, GetOwningLocalPlayer())))
	{
		return Remembered;
	}
	return GetBlueprintFocusTarget();
}

void UModularActivatableWidget::StartOnPage(UWidget& Page)
{
	// Slate leaves focus on a page that's no longer shown, and goes on sending it the keys.
	const ULocalPlayer* LocalPlayer = GetOwningLocalPlayer();
	const ModularUI::EFocusPlace Place = ModularUI::GetFocusPlace(*this, LocalPlayer);
	const bool bHasPlayer = Place == ModularUI::EFocusPlace::InsideWidget || (IsMenuNow() && IsFocusLostIn(Place));
	if (!bHasPlayer || !IsActivated() || bClosing || !IsTakingInput()
		|| ModularUI::GetFocusPlace(Page, LocalPlayer) == ModularUI::EFocusPlace::InsideWidget)
	{
		return;
	}

	UWidget* Start = ModularUI::FindFirstFocusableWidget(Page);
	if (!Start)
	{
		if (ModularUI::FindFocusedWidgetIn(*this, LocalPlayer))
		{
			return;
		}
		Start = ModularUI::FindFirstFocusableWidget(*this);
	}
	if (Start)
	{
		Start->SetFocus();
		return;
	}

	// It takes focus itself, or what it's on does when it can't.
	if (const TSharedPtr<FSlateUser> SlateUser = GetOwningLocalPlayer()->GetSlateUser())
	{
		FSlateApplication::Get().SetUserFocus(static_cast<uint32>(SlateUser->GetUserIndex()), GetCachedWidget(), EFocusCause::SetDirectly);
	}
}

void UModularActivatableWidget::ForgetHiddenHighlight()
{
	const UWidget* Described = Cast<UWidget>(HighlightedSource.Get());
	if (Described && !ModularUI::IsWidgetDrawn(*Described))
	{
		ClearHighlightedDescription(Described, /*bEvenIfKept*/ true);
	}
}

TOptional<UWidget*> UModularActivatableWidget::GetFocusKeptThroughInputChange() const
{
	const ULocalPlayer* LocalPlayer = GetOwningLocalPlayer();
	const UModularUICursorSubsystem* CursorSubsystem = UModularUICursorSubsystem::Get(LocalPlayer);
	if (!CursorSubsystem || !CursorSubsystem->HasInputMethodJustChanged())
	{
		return TOptional<UWidget*>();
	}

	// Common UI asks only the innermost widget that's open, such as a page, while what's lit can be beside it, on the screen it's on.
	const UModularActivatableWidget* Screen = this;
	while (const UModularActivatableWidget* Enclosing = ModularUI::FindEnclosing<UModularActivatableWidget>(*Screen))
	{
		Screen = Enclosing;
	}
	if (ModularUI::GetFocusPlace(*Screen, LocalPlayer) != ModularUI::EFocusPlace::InsideWidget)
	{
		return TOptional<UWidget*>();
	}

	// Not on a page that the same press leaves for this one: what was lit there goes out of sight with it, or has already.
	UWidget* Focused = ModularUI::FindFocusedWidgetIn(*Screen, LocalPlayer);
	const UCommonActivatableWidget* FocusedPage = Focused ? ModularUI::FindEnclosing<UCommonActivatableWidget>(*Focused) : nullptr;
	if (!Focused || (FocusedPage && !FocusedPage->IsActivated()))
	{
		return TOptional<UWidget*>();
	}
	const TSharedPtr<SWidget> FocusedSlate = Focused->GetCachedWidget();
	const bool bTakesFocus = Focused != Screen && FocusedSlate && FocusedSlate->SupportsKeyboardFocus();
	return TOptional<UWidget*>(bTakesFocus ? Focused : nullptr);
}

UWidget* UModularActivatableWidget::GetBlueprintFocusTarget() const
{
	// Common UI's own answer is the Blueprint's Get Desired Focus Target.
	return Super::NativeGetDesiredFocusTarget();
}

bool UModularActivatableWidget::IsHighlightShownOn(const UWidget& Widget) const
{
	return GetDefault<UModularUISettings>()->bAlwaysShowHighlight || Widget.IsHovered();
}

void UModularActivatableWidget::NativeOnDeactivated()
{
	// Deactivated as a widget is pushed over it on its own layer, rather than closed: it's only put aside, so it keeps its pause request, where
	// focus was and what it says, plays no sound, and comes back as it was.
	bCovered = !bClosing && IsCoveredOnLayer();

	StopKeepingFocus();
	StopWatchingNavigationInput();
	StopWatchingBoundActions();
	RemoveInputGuard();
	ModularUI::CancelCallWhenDrawn(DrawnHandle);

	// Closed without Close Widget, such as with Close Widget Now: it goes at once.
	const bool bAtOnce = !bCovered && !bClosing;
	if (bCovered)
	{
		// Shown in full, as it comes back without its opening.
		FTSTicker::GetCoreTicker().RemoveTicker(TickHandle);
		TickHandle = FTSTicker::FDelegateHandle();
		Reveal.Finish();
		RefreshDescription();
	}
	else
	{
		bClosing = true;
		SetPauseRequested(false);
		ForgetFocus();
		UModularUIHoldSubsystem* Holds = IsMenuOfItsOwn() ? UModularUIHoldSubsystem::Get(*this) : nullptr;
		if (Holds)
		{
			Holds->NoteMenuClosed();
		}
	}
	if (bAtOnce && CloseSound)
	{
		UGameplayStatics::PlaySound2D(this, CloseSound);
	}

	// What it uncovers under a still pointer looks hovered as it is, and nothing on it does any more.
	if (UModularUICursorSubsystem* CursorSubsystem = UModularUICursorSubsystem::Get(GetOwningLocalPlayer()))
	{
		CursorSubsystem->RefreshHoverUnderCursor();
	}

	Super::NativeOnDeactivated();

	// Unless whoever was told opened it again. A page closes with its screen, and shows for as long as that does.
	if (bAtOnce && !IsActivated())
	{
		if (UModularActivatableWidget* Screen = ModularUI::FindClosingMenu(*this))
		{
			Screen->ClosingPages.Add(this);
		}
		else
		{
			FinishClosing(/*bOpensAgain*/ false);
		}
	}
}

bool UModularActivatableWidget::NativeOnHandleBackAction()
{
	if (!bIsBackHandler)
	{
		return Super::NativeOnHandleBackAction();
	}

	// Back closes it as the base class does, but with its close transition and animation.
	if (!bClosing && !BP_OnHandleBackAction())
	{
		CloseWidget();
	}
	return true;
}

void UModularActivatableWidget::CloseWidget()
{
	CloseWidgetThen(TFunction<void()>());
}

void UModularActivatableWidget::CloseWidgetThen(TFunction<void()>&& AfterClose, bool bPlayCloseSound)
{
	if (bClosing || !IsActivated())
	{
		return;
	}
	bClosing = true;
	AfterClosing = MoveTemp(AfterClose);

	// Where it's drawn is found while it still is, on its layer.
	const TSharedRef<FModularUIClosingPicture> Picture = MakeShared<FModularUIClosingPicture>(*this);

	// The world starts again, so it comes back while this goes.
	ModularUI::CancelCallWhenDrawn(DrawnHandle);
	SetPauseRequested(false);
	if (CloseSound && bPlayCloseSound)
	{
		UGameplayStatics::PlaySound2D(this, CloseSound);
	}

	if (bCloseReversesOpen)
	{
		Reveal.ReverseIn();
	}
	else
	{
		Reveal.PlayOut(CloseTransition);
	}

	// Close Animation, or else Open Animation going back. Either turns round where it is, should it still play from the opening.
	UWidgetAnimation* Closing = CloseAnimation ? CloseAnimation.Get() : bCloseReversesOpen ? OpenAnimation.Get() : nullptr;
	AwaitedAnimation = Closing;
	if (Closing && IsAnimationPlaying(Closing))
	{
		ReverseAnimation(Closing);
	}
	else if (CloseAnimation)
	{
		PlayAnimation(CloseAnimation);
	}
	else if (Closing)
	{
		PlayAnimationReverse(Closing);
	}

	NativeOnCloseStarted();
	OnCloseStarted();

	// Closed for everything but the eye: from here on, what's under it has the input, the focus and the pointer, and only the rest of the close
	// still shows. Unless whoever was told opened it again, or closed it at once.
	DeactivateWidget();
	if (bClosing && !IsActivated() && !ClosingPicture)
	{
		if (IsPlaying() && Picture->Show())
		{
			ClosingPicture = Picture;
			StartTicker();
		}
		else
		{
			FinishClosing(/*bOpensAgain*/ false);
		}
	}
}

void UModularActivatableWidget::CloseWidgetNow()
{
	if (IsActivated())
	{
		DeactivateWidget();
	}
	FinishClosing(/*bOpensAgain*/ false);
}

void UModularActivatableWidget::FocusWhenDrawn(UWidget* Target)
{
	CallWhenDrawn(Target, [](UWidget& Drawn)
	{
		Drawn.SetFocus();
	});
}

// Focus: each focus change is watched while it's open. Where focus goes on it is remembered, so focus can come back there: as a dialog over it
// closes, as a widget pushed over it on its layer goes, and when focus is lost. Slate sends a key only along the focused path, so a menu whose
// focus is on nothing, on the game viewport, on the menu itself, which reaches nothing focusable in any direction, or on a widget under it,
// ignores the arrow keys, Tab and the gamepad, or sends them where nothing should act: with Keep Focus or Always Show Highlight, focus goes
// back then. Focus set this way isn't navigation, so it doesn't move the mouse's hover.
void UModularActivatableWidget::StartKeepingFocus()
{
	StopKeepingFocus();
	if (!FSlateApplication::IsInitialized())
	{
		return;
	}

	FocusChangingHandle = FSlateApplication::Get().OnFocusChanging().AddUObject(this, &ThisClass::HandleSlateFocusChanging);

	// As it opens, its Desired Focus Target may not be drawn yet, such as a cell on a page a switcher is still bringing in, and Common UI
	// focuses something else then.
	ScheduleFocusCheck();
}

void UModularActivatableWidget::StopKeepingFocus()
{
	if (FocusChangingHandle.IsValid() && FSlateApplication::IsInitialized())
	{
		FSlateApplication::Get().OnFocusChanging().Remove(FocusChangingHandle);
	}
	FocusChangingHandle.Reset();
	if (FocusCheckHandle.IsValid())
	{
		FTSTicker::GetCoreTicker().RemoveTicker(FocusCheckHandle);
	}
	FocusCheckHandle = FTSTicker::FDelegateHandle();
	ModularUI::CancelCallWhenDrawn(FocusReturnHandle);
	if (StillPointerHandle.IsValid())
	{
		FTSTicker::GetCoreTicker().RemoveTicker(StillPointerHandle);
	}
	StillPointerHandle = FTSTicker::FDelegateHandle();
}

void UModularActivatableWidget::HandleSlateFocusChanging(const FFocusEvent& FocusEvent, const FWeakWidgetPath& OldFocusedWidgetPath,
	const TSharedPtr<SWidget>& OldFocusedWidget, const FWidgetPath& NewFocusedWidgetPath, const TSharedPtr<SWidget>& NewFocusedWidget)
{
	ULocalPlayer* LocalPlayer = GetOwningLocalPlayer();
	const TSharedPtr<FSlateUser> SlateUser = LocalPlayer ? LocalPlayer->GetSlateUser() : TSharedPtr<FSlateUser>();
	if (SlateUser && FocusEvent.GetUser() == SlateUser->GetUserIndex())
	{
		RememberFocus(NewFocusedWidgetPath, NewFocusedWidget);
		ScheduleFocusCheck();
	}
}

void UModularActivatableWidget::RememberFocus(const FWidgetPath& NewFocusedWidgetPath, const TSharedPtr<SWidget>& NewFocusedWidget)
{
	// Only focus going onto something on it while it takes input, so never focus that Tab or a click sent under a menu over it.
	const TSharedPtr<SWidget> SlateWidget = GetCachedWidget();
	if (!NewFocusedWidget || !SlateWidget || NewFocusedWidget == SlateWidget || !NewFocusedWidgetPath.ContainsWidget(SlateWidget.Get()) || !IsTakingInput())
	{
		return;
	}

	// The user widget focus goes to, such as a button or a row, or a widget placed straight on this one, such as a slider.
	UWidget* Focused = ModularUI::FindUserWidgetOnPath(NewFocusedWidgetPath, *this);
	if (Focused == this && WidgetTree)
	{
		Focused = nullptr;
		WidgetTree->ForEachWidget([&Focused, &NewFocusedWidget](UWidget* Widget)
		{
			if (!Focused && Widget && Widget->GetCachedWidget() == NewFocusedWidget)
			{
				Focused = Widget;
			}
		});
	}
	if (Focused && Focused != this)
	{
		RememberedFocus = Focused;
		RememberedFocusSlate = NewFocusedWidget;
	}
}

void UModularActivatableWidget::ForgetFocus()
{
	RememberedFocus.Reset();
	RememberedFocusSlate.Reset();
}

void UModularActivatableWidget::ScheduleFocusCheck()
{
	// From the core ticker, at the end of this engine frame, after it's drawn, or later in the same pass when asked from the core ticker itself,
	// so focus never changes in the middle of Slate changing it, and whatever changed it has finished.
	if (FocusCheckHandle.IsValid())
	{
		return;
	}
	FocusCheckHandle = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateWeakLambda(this, [this](float)
	{
		FocusCheckHandle = FTSTicker::FDelegateHandle();
		ReturnFocusIfLost();
		return false;
	}));
}

void UModularActivatableWidget::ReturnFocusIfLost()
{
	if (ShouldKeepFocusNow() && HasLostFocus())
	{
		ReturnFocusWhenDrawn(/*bOnlyIfLost*/ true);
	}
}

void UModularActivatableWidget::ReturnFocusWhenDrawn(bool bOnlyIfLost)
{
	// Once it can take focus. Whether it should is asked again then, as something else, such as the player or a dialog over it, may have
	// taken focus meanwhile. Never while the game takes input too, so focus isn't taken from play, and only for the outermost of widgets
	// placed one inside another, which remembers focus for both.
	UWidget* Target = GetFocusReturnTarget();
	if (Target && Target != this)
	{
		ModularUI::CallWhenDrawn(FocusReturnHandle, *this, Target, [this, bOnlyIfLost](UWidget& Drawn)
		{
			const bool bReturns = IsActivated() && !bClosing && IsMenuNow() && IsTakingInput() && !LeavesFocusToEnclosing();
			if (bReturns && (!bOnlyIfLost || HasLostFocus()))
			{
				GiveFocusTo(Drawn);
			}
		}, ModularUI::PageDrawnTimeout);
	}

	// As a menu or dialog over it closed, the pointer resting on something takes the highlight from there, with either Always Show Highlight
	// setting.
	if (!bOnlyIfLost)
	{
		MoveHighlightToStillPointerWhenDrawn();
	}
}

void UModularActivatableWidget::MoveHighlightToStillPointerWhenDrawn()
{
	if (StillPointerHandle.IsValid())
	{
		FTSTicker::GetCoreTicker().RemoveTicker(StillPointerHandle);
	}
	StillPointerHandle = FTSTicker::FDelegateHandle();

	const UModularUICursorSubsystem* CursorSubsystem = UModularUICursorSubsystem::Get(GetOwningLocalPlayer());
	if (!CursorSubsystem || !ModularUI::DoesStillPointerTakeHighlight(CursorSubsystem->IsPointing(), /*bReturning*/ true, CursorSubsystem->IsCursorAsPlaced()))
	{
		return;
	}

	// Only once a frame has been drawn since, so what's under the pointer is found from a frame without the menu or dialog that closed, even
	// one that closed from the core ticker, after this frame was drawn; and only once focus has come back, so focus coming back doesn't undo
	// it. Whether it still should is asked again then, as the player may have stepped meanwhile, or a dialog opened over it.
	const uint64 AskedFrame = GFrameCounter;
	const double GiveUpTime = FPlatformTime::Seconds() + ModularUI::PageDrawnTimeout;
	StillPointerHandle = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateWeakLambda(this, [this, AskedFrame, GiveUpTime](float)
	{
		const bool bTimedOut = FPlatformTime::Seconds() > GiveUpTime;
		if (!bTimedOut && (GFrameCounter == AskedFrame || FocusReturnHandle.IsValid()))
		{
			return true;
		}
		StillPointerHandle = FTSTicker::FDelegateHandle();

		// Named apart from UWidget's Cursor property and the enclosing function's locals, so nothing is shadowed.
		UModularUICursorSubsystem* CursorSubsystemNow = UModularUICursorSubsystem::Get(GetOwningLocalPlayer());
		const bool bMenuTakingInput = IsActivated() && !bClosing && IsMenuNow() && IsTakingInput() && !LeavesFocusToEnclosing();
		if (!bTimedOut && CursorSubsystemNow && bMenuTakingInput
			&& ModularUI::DoesStillPointerTakeHighlight(CursorSubsystemNow->IsPointing(), /*bReturning*/ true, CursorSubsystemNow->IsCursorAsPlaced()))
		{
			CursorSubsystemNow->MoveHighlightToStillPointer();
		}
		return false;
	}));
}

void UModularActivatableWidget::GiveFocusTo(UWidget& Target) const
{
	// The very Slate widget that had focus inside the remembered widget, such as a slider inside a row, while it's still drawn inside it.
	const TSharedPtr<SWidget> Exact = &Target == RememberedFocus.Get() ? RememberedFocusSlate.Pin() : TSharedPtr<SWidget>();
	const TSharedPtr<SWidget> TargetSlate = Target.GetCachedWidget();
	ULocalPlayer* LocalPlayer = GetOwningLocalPlayer();
	const TSharedPtr<FSlateUser> SlateUser = LocalPlayer && FSlateApplication::IsInitialized() ? LocalPlayer->GetSlateUser() : TSharedPtr<FSlateUser>();
	FWidgetPath ExactPath;
	if (Exact && TargetSlate && SlateUser && Exact != TargetSlate && FSlateApplication::Get().FindPathToWidget(Exact.ToSharedRef(), ExactPath)
		&& ExactPath.ContainsWidget(TargetSlate.Get()))
	{
		FSlateApplication::Get().SetUserFocus(static_cast<uint32>(SlateUser->GetUserIndex()), Exact, EFocusCause::SetDirectly);
		return;
	}
	Target.SetFocus();
}

bool UModularActivatableWidget::ShouldKeepFocusNow() const
{
	// With Always Show Highlight on, every menu keeps its focus, so one highlight always shows, whatever Keep Focus says. Never while the game
	// takes input too, so focus isn't taken from the game viewport during play. Only while this takes input, so a widget under a dialog leaves
	// focus to the dialog, and only for the outermost of widgets placed one inside another, which keeps it for both.
	const bool bKeeps = bKeepFocus || GetDefault<UModularUISettings>()->bAlwaysShowHighlight;
	return bKeeps && IsActivated() && !bClosing && IsMenuNow() && IsTakingInput() && !LeavesFocusToEnclosing();
}

bool UModularActivatableWidget::LeavesFocusToEnclosing() const
{
	const UModularActivatableWidget* Enclosing = ModularUI::FindEnclosing<UModularActivatableWidget>(*this);
	return Enclosing && Enclosing->IsActivated() && Enclosing->IsMenuNow() && Enclosing->IsTakingInput();
}

namespace
{
	/** Whether the player's cursor is over their game viewport, found as Slate finds what's under it, so not over a window in front of it. */
	bool IsCursorOverGameViewport(ULocalPlayer* LocalPlayer)
	{
		const TSharedPtr<FSlateUser> SlateUser = LocalPlayer && FSlateApplication::IsInitialized() ? LocalPlayer->GetSlateUser() : TSharedPtr<FSlateUser>();
		const TSharedPtr<SViewport> Viewport = LocalPlayer && LocalPlayer->ViewportClient ? LocalPlayer->ViewportClient->GetGameViewportWidget() : TSharedPtr<SViewport>();
		if (!SlateUser || !Viewport)
		{
			return false;
		}
		FSlateApplication& SlateApp = FSlateApplication::Get();
		const FWidgetPath Path = SlateApp.LocateWindowUnderMouse(FVector2D(SlateUser->GetCursorPosition()), SlateApp.GetInteractiveTopLevelWindows(),
			/*bIgnoreEnabledStatus*/ false, SlateUser->GetUserIndex());
		return Path.ContainsWidget(Viewport.Get());
	}
}

bool UModularActivatableWidget::HasLostFocus() const
{
	return IsFocusLostIn(ModularUI::GetFocusPlace(*this, GetOwningLocalPlayer()));
}

bool UModularActivatableWidget::IsFocusLostIn(ModularUI::EFocusPlace Place) const
{
	ULocalPlayer* LocalPlayer = GetOwningLocalPlayer();

	// While the game plays in the editor, it shares the keyboard and, in the editor's own viewport, the window with the editor, so focus on
	// nothing may be the editor's, as after a click on its panels: it's the game's only while the cursor is over the game viewport.
	if (Place == ModularUI::EFocusPlace::Nothing && GIsEditor && !IsCursorOverGameViewport(LocalPlayer))
	{
		return false;
	}
	return ModularUI::ShouldFocusReturn(Place, ModularUI::IsGameWindowActive(LocalPlayer));
}

bool UModularActivatableWidget::TakesFocusBackFrom(const FWidgetPath& NewFocusPath) const
{
	// Only while it watches focus: it heard of this change before any widget did, as Slate tells its listeners first, and a check of where
	// focus went is on its way. The same test as that check makes, for where focus is going rather than where it is. Where it's going is
	// asked first, as most changes move focus from one widget on it to another, and that's the quicker answer.
	return FocusChangingHandle.IsValid() && IsFocusLostIn(ModularUI::GetFocusPlace(*this, GetOwningLocalPlayer(), NewFocusPath))
		&& ShouldKeepFocusNow();
}

bool UModularActivatableWidget::IsReturningFocus() const
{
	return FocusCheckHandle.IsValid() || FocusReturnHandle.IsValid() || StillPointerHandle.IsValid();
}

bool UModularActivatableWidget::TakeFocusBackNow() const
{
	UWidget* Target = ShouldKeepFocusNow() && HasLostFocus() ? GetFocusReturnTarget() : nullptr;
	if (!Target || Target == this || !ModularUI::IsWidgetDrawn(*Target))
	{
		return false;
	}
	GiveFocusTo(*Target);
	return true;
}

// Input: Common UI routes input only to the widgets under nothing modal, and says when that changes. As this widget takes input again, such as
// once a dialog over it closes, focus comes back where it was: Common UI gives focus to its Desired Focus Target, which is where focus was
// while that can take it, and focus is given there again once it's drawn, should it not have been.
void UModularActivatableWidget::StartWatchingBoundActions()
{
	StopWatchingBoundActions();
	const ULocalPlayer* LocalPlayer = GetOwningLocalPlayer();
	if (UCommonUIActionRouterBase* Router = LocalPlayer ? LocalPlayer->GetSubsystem<UCommonUIActionRouterBase>() : nullptr)
	{
		BoundActionsHandle = Router->OnBoundActionsUpdated().AddUObject(this, &ThisClass::HandleBoundActionsUpdated);
		WatchedRouter = Router;
	}
	bWasTakingInput = IsTakingInput();
	bLostInput = false;
}

void UModularActivatableWidget::StopWatchingBoundActions()
{
	if (UCommonUIActionRouterBase* Router = WatchedRouter.Get())
	{
		Router->OnBoundActionsUpdated().Remove(BoundActionsHandle);
	}
	BoundActionsHandle.Reset();
	WatchedRouter.Reset();
}

void UModularActivatableWidget::HandleBoundActionsUpdated()
{
	// While a subclass swaps the hidden Accept for its own, with Set Presence Binding Bound, the widget may bind nothing for a moment, which
	// says nothing about what's open over it. Common UI says the bindings changed as a binding leaves the widget's collection, before its
	// handle stops being valid, so what counts is whether any binding the widget made is still in a collection.
	const auto IsInCollection = [](const FUIActionBindingHandle& Handle)
	{
		const TSharedPtr<FUIActionBinding> Binding = FUIActionBinding::FindBinding(Handle);
		return Binding.IsValid() && Binding->OwningCollection.IsValid();
	};
	if (bPresenceLetGo && !GetActionBindings().ContainsByPredicate(IsInCollection))
	{
		return;
	}

	const bool bTakingInput = IsActivated() && IsTakingInput();
	if (bTakingInput == bWasTakingInput)
	{
		return;
	}
	bWasTakingInput = bTakingInput;

	// Lost, such as as a dialog opens over it, and taken again as it closes: focus comes back to where it was, not to where Common UI starts.
	if (!bTakingInput)
	{
		bLostInput = true;
	}
	else if (bLostInput && !bClosing)
	{
		bLostInput = false;
		ReturnFocusWhenDrawn(/*bOnlyIfLost*/ false);
	}
}

void UModularActivatableWidget::CallWhenDrawn(UWidget* Target, TFunction<void(UWidget&)>&& Callback, float Timeout)
{
	ModularUI::CallWhenDrawn(DrawnHandle, *this, Target, [this, Callback = MoveTemp(Callback)](UWidget& Drawn)
	{
		if (IsActivated() && !bClosing)
		{
			Callback(Drawn);
		}
	}, Timeout);
}

// Description
bool UModularActivatableWidget::HasDescriptionLine() const
{
	return DescriptionText != nullptr || DescriptionPanel != nullptr;
}

void UModularActivatableWidget::ShowDescription(const FText& Description)
{
	ShowDescriptionFrom(this, Description);
}

void UModularActivatableWidget::ShowDescriptionFrom(const UObject* Source, const FText& Description)
{
	if (!Source)
	{
		return;
	}
	if (Description.IsEmpty())
	{
		ClearDescriptionFrom(Source);
		return;
	}

	// A source already saying something says this instead, where it is, so one that started saying something since stays first.
	if (FSaidDescription* Said = SaidDescriptions.FindByPredicate([Source](const FSaidDescription& Other) { return Other.Source.Get() == Source; }))
	{
		Said->Text = Description;
	}
	else
	{
		FSaidDescription& Added = SaidDescriptions.AddDefaulted_GetRef();
		Added.Source = Source;
		Added.Text = Description;
	}
	RefreshDescription();
}

void UModularActivatableWidget::ClearDescriptionFrom(const UObject* Source)
{
	if (Source && SaidDescriptions.RemoveAll([Source](const FSaidDescription& Said) { return Said.Source.Get() == Source; }) > 0)
	{
		RefreshDescription();
	}
}

void UModularActivatableWidget::HighlightForDescription(UWidget* Widget)
{
	if (Widget)
	{
		SetHighlightedDescription(GetDescriptionOf(*Widget), Widget);
	}
}

void UModularActivatableWidget::UnhighlightForDescription(UWidget* Widget)
{
	ClearHighlightedDescription(Widget);
}

void UModularActivatableWidget::SetHighlightedDescription(const FText& Description, const UObject* Source)
{
	HighlightedDescription = Description;
	HighlightedSource = Source;
	RefreshDescription();
}

void UModularActivatableWidget::ClearHighlightedDescription(const UObject* Source, bool bEvenIfKept)
{
	// Only what's described now goes: another widget may have been highlighted since. Always Show Highlight keeps the last highlight, so the
	// line keeps describing it until something else is highlighted, as the pointer crosses a gap.
	const bool bDescribed = Source && HighlightedSource.Get() == Source;
	if (bDescribed && (bEvenIfKept || !GetDefault<UModularUISettings>()->bAlwaysShowHighlight))
	{
		HighlightedDescription = FText::GetEmpty();
		HighlightedSource.Reset();
		RefreshDescription();
	}
}

FText UModularActivatableWidget::GetDescriptionOf(const UWidget& Widget) const
{
	const UModularButton* Button = Cast<UModularButton>(&Widget);
	return Button ? Button->GetDescription() : FText::GetEmpty();
}

void UModularActivatableWidget::RefreshDescription()
{
	// What still shows of a close goes on saying what it said.
	if (bClosing)
	{
		return;
	}

	// What's said on a source's behalf, the newest first, while its source is still there; then what this widget asks of the player; then
	// what's highlighted, while it's still there; then the default.
	SaidDescriptions.RemoveAll([](const FSaidDescription& Said) { return !Said.Source.IsValid(); });
	FText Description = !SaidDescriptions.IsEmpty() ? SaidDescriptions.Last().Text : FText::GetEmpty();
	if (Description.IsEmpty())
	{
		Description = GetHint();
	}
	if (Description.IsEmpty() && HighlightedSource.IsValid())
	{
		Description = HighlightedDescription;
	}
	if (Description.IsEmpty())
	{
		Description = DefaultDescription;
	}

	if (DescriptionText)
	{
		DescriptionText->SetText(Description);
	}
	if (DescriptionPanel)
	{
		// Hidden, not collapsed, so what's around it doesn't move.
		DescriptionPanel->SetVisibility(Description.IsEmpty() ? ESlateVisibility::Hidden : ESlateVisibility::HitTestInvisible);
	}
	if (!Description.EqualTo(ShownDescription))
	{
		ShownDescription = Description;
		NativeOnDescriptionChanged(ShownDescription);
		OnDescriptionChanged(ShownDescription);
	}
}

void UModularActivatableWidget::SetTransitionOrigin(const FVector2D& Away, const FVector2D& Corner)
{
	Reveal.SetOrigin(Away, Corner);
}

void UModularActivatableWidget::PlayOpening()
{
	// From the start, as Common UI reuses widgets from however they last closed; or from how it looks now, should its close still play.
	Reveal.PlayIn();

	const UWidgetAnimation* Closing = AwaitedAnimation.Get();
	AwaitedAnimation.Reset();
	if (Closing && IsAnimationPlaying(Closing))
	{
		ReverseAnimation(Closing);
	}
	else if (OpenAnimation)
	{
		PlayAnimation(OpenAnimation);
	}
}

void UModularActivatableWidget::StartTicker()
{
	if (TickHandle.IsValid() || (!IsPlaying() && !bClosing))
	{
		return;
	}

	TickHandle = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateWeakLambda(this, [this](float DeltaTime)
	{
		Reveal.Advance(DeltaTime);
		const UWidgetAnimation* Awaited = AwaitedAnimation.Get();
		if (Awaited && !IsAnimationPlaying(Awaited))
		{
			AwaitedAnimation.Reset();
		}
		if (IsPlaying())
		{
			return true;
		}

		// Cleared before the close ends, as its end can open this again, with a ticker of its own.
		TickHandle = FTSTicker::FDelegateHandle();
		FinishClosing(/*bOpensAgain*/ false);
		return false;
	}));
}

void UModularActivatableWidget::StopPlaying()
{
	FTSTicker::GetCoreTicker().RemoveTicker(TickHandle);
	TickHandle = FTSTicker::FDelegateHandle();
	Reveal.Stop();
	if (const UWidgetAnimation* Awaited = AwaitedAnimation.Get())
	{
		StopAnimation(Awaited);
	}
	AwaitedAnimation.Reset();
}

bool UModularActivatableWidget::IsPlaying() const
{
	return Reveal.IsPlaying() || AwaitedAnimation.IsValid();
}

void UModularActivatableWidget::FinishClosing(bool bOpensAgain)
{
	if (!bClosing)
	{
		return;
	}
	bClosing = false;
	if (!bOpensAgain)
	{
		StopPlaying();
	}

	// What draws it goes once this is over, unless Common UI is about to draw it again: then it lasts until that has it.
	const TSharedPtr<FModularUIClosingPicture> Picture = MoveTemp(ClosingPicture);
	ClosingPicture.Reset();
	const TSharedPtr<SWidget> Drawn = Picture ? Picture->Remove() : TSharedPtr<SWidget>();
	if (bOpensAgain && Drawn)
	{
		FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([Kept = Drawn](float) mutable
		{
			Kept.Reset();
			return false;
		}));
	}

	// Common UI reuses widgets, so what was said on it doesn't carry over to the next opening. Neither does what was highlighted, unless it
	// opens again while that still shows: what was lit stays lit until focus lands on it again, so it stays described too.
	SaidDescriptions.Reset();
	if (!bOpensAgain)
	{
		HighlightedDescription = FText::GetEmpty();
		HighlightedSource.Reset();
	}
	RefreshDescription();

	// Last, as what's told, or what was to happen after, can open it again: first its pages, which closed with it. A close cut short still does
	// what was to happen after it, unless its level is going.
	const TFunction<void()> AfterClose = MoveTemp(AfterClosing);
	AfterClosing = TFunction<void()>();
	const TArray<TWeakObjectPtr<UModularActivatableWidget>> ClosedPages = MoveTemp(ClosingPages);
	ClosingPages.Reset();
	for (const TWeakObjectPtr<UModularActivatableWidget>& Page : ClosedPages)
	{
		if (UModularActivatableWidget* Closed = Page.Get())
		{
			Closed->FinishClosing(bOpensAgain);
		}
	}
	NativeOnClosed();
	OnClosed();
	if (AfterClose && !IsLevelGoing(*this))
	{
		AfterClose();
	}
}

void UModularActivatableWidget::CloseWhileCovered()
{
	if (bCovered)
	{
		bCovered = false;
		bClosing = true;
		SetPauseRequested(false);
		ForgetFocus();
	}
}

void UModularActivatableWidget::AddInputGuard()
{
	if (!InputGuard && FSlateApplication::IsInitialized() && GetCachedWidget().IsValid())
	{
		InputGuard = MakeShared<FModularUIInputGuard>(*this);
		FSlateApplication::Get().RegisterInputPreProcessor(InputGuard);
	}
}

void UModularActivatableWidget::RemoveInputGuard()
{
	if (InputGuard)
	{
		if (FSlateApplication::IsInitialized())
		{
			FSlateApplication::Get().UnregisterInputPreProcessor(InputGuard);
		}
		InputGuard.Reset();
	}
}

void UModularActivatableWidget::SetPauseRequested(bool bRequested)
{
	if (bRequested == bPauseRequested)
	{
		return;
	}

	bPauseRequested = bRequested;
	if (UModularUIPauseSubsystem* Pause = UModularUIPauseSubsystem::Get(this))
	{
		if (bRequested)
		{
			Pause->AddPauseRequest(this);
		}
		else
		{
			Pause->RemovePauseRequest(this);
		}
	}
}

FReply UModularActivatableWidget::NativeOnPreviewMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	// It sees a press before anything on it does, so nothing it keeps presses from now can be pressed, nor anything on it in the rest of the
	// frame it closed in, while what's under the cursor is still found from the last one drawn. Double-clicks have no preview: the input guard
	// keeps those from it.
	if (bClosing || KeepsPressFromContent(InMouseEvent))
	{
		return FReply::Handled();
	}
	return Super::NativeOnPreviewMouseButtonDown(InGeometry, InMouseEvent);
}

FReply UModularActivatableWidget::NativeOnPreviewKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	// It sees a key before anything on it does, so Accept can be kept from a button that isn't the highlight. And focus is still on it in the
	// rest of the frame it closed in.
	if (bClosing || IsAcceptWithoutHighlight(InKeyEvent))
	{
		return FReply::Handled();
	}
	return Super::NativeOnPreviewKeyDown(InGeometry, InKeyEvent);
}

bool UModularActivatableWidget::IsAcceptWithoutHighlight(const FKeyEvent& KeyEvent) const
{
	// Only with Always Show Highlight off, while the player points: the keys and a gamepad always show the highlight, and with it on, the last
	// one stays highlighted.
	if (GetDefault<UModularUISettings>()->bAlwaysShowHighlight || !FSlateApplication::IsInitialized()
		|| FSlateApplication::Get().GetNavigationActionFromKey(KeyEvent) != EUINavigationAction::Accept)
	{
		return false;
	}
	const ULocalPlayer* LocalPlayer = GetOwningLocalPlayer();
	const UModularUICursorSubsystem* CursorSubsystem = UModularUICursorSubsystem::Get(LocalPlayer);
	if (!CursorSubsystem || !CursorSubsystem->IsPointing())
	{
		return false;
	}

	// A button Accept would press, where the pointer isn't. Anything else focused, such as a text box, keeps Accept.
	const UCommonButtonBase* FocusedButton = Cast<UCommonButtonBase>(ModularUI::FindFocusedWidgetIn(*this, LocalPlayer));
	return FocusedButton && !IsHighlightShownOn(*FocusedButton);
}

// Highlight: while the player points, the button the pointer moves onto takes focus, so the highlight, Accept and the keys are where the player
// pointed, in every menu.
FReply UModularActivatableWidget::NativeOnMouseMove(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	const FReply Reply = Super::NativeOnMouseMove(InGeometry, InMouseEvent);
	MoveHighlightToPointer(InMouseEvent);
	return Reply;
}

void UModularActivatableWidget::MoveHighlightToPointer(const FPointerEvent& MouseEvent)
{
	// Only a real move of the player's: content appearing or going under a still pointer, and the moves Slate makes up then, never take the
	// highlight, and neither does what lies where the engine puts the cursor as the menu opens from play. Nor a move with a mouse button held,
	// such as dragging a slider or a scroll bar across buttons, or a press sliding off the button it began on: that's a gesture, not the player
	// pointing at something new. The one exception is the Modular UI Cursor Subsystem's Move Highlight To Still Pointer, as a menu takes input
	// back: the still pointer takes the highlight then, a button held or not.
	ULocalPlayer* LocalPlayer = GetOwningLocalPlayer();
	const UModularUICursorSubsystem* CursorSubsystem = UModularUICursorSubsystem::Get(LocalPlayer);
	const bool bStillPointer = CursorSubsystem && CursorSubsystem->IsMovingHighlightToStillPointer();
	const bool bButtonHeld = MouseEvent.IsMouseButtonDown(EKeys::LeftMouseButton) || MouseEvent.IsMouseButtonDown(EKeys::RightMouseButton)
		|| MouseEvent.IsMouseButtonDown(EKeys::MiddleMouseButton);
	const bool bMoved = !FVector2D(MouseEvent.GetCursorDelta()).IsNearlyZero() && CursorSubsystem && !CursorSubsystem->IsCursorAsPlaced();
	const bool bPointed = bStillPointer || (!bButtonHeld && bMoved);
	if (!IsActivated() || bClosing || !bPointed || !FSlateApplication::IsInitialized() || !TakesPointerFocus())
	{
		return;
	}
	const TSharedPtr<FSlateUser> SlateUser = LocalPlayer ? LocalPlayer->GetSlateUser() : TSharedPtr<FSlateUser>();
	if (!CursorSubsystem || !SlateUser || !CursorSubsystem->IsPointing() || !CursorSubsystem->IsOwnInput(MouseEvent))
	{
		return;
	}

	// Already focused, such as the button the pointer moves about on, it stays as it is. Whether it takes input is asked last, as that
	// gathers the player's bindings: nothing under a menu or dialog over it takes focus.
	UWidget* Target = FindPointerTarget(MouseEvent);
	const TSharedPtr<SWidget> TargetSlate = Target && Target != this ? Target->GetCachedWidget() : TSharedPtr<SWidget>();
	if (!TargetSlate || SlateUser->IsWidgetInFocusPath(TargetSlate) || !IsTakingInput())
	{
		return;
	}

	// Focus by the mouse, which Slate's Navigation Only focus rule doesn't draw a focus rectangle for. The still pointer's is set directly,
	// which no widget takes for the player's own pointing, so nothing plays a sound for it, such as a Modular Button's Highlight Sound.
	const EFocusCause Cause = bStillPointer ? EFocusCause::SetDirectly : EFocusCause::Mouse;
	FSlateApplication::Get().SetUserFocus(static_cast<uint32>(SlateUser->GetUserIndex()), TargetSlate, Cause);
}

bool UModularActivatableWidget::TakesPointerFocus() const
{
	return IsMenuNow();
}

bool UModularActivatableWidget::IsMenuOfItsOwn() const
{
	return InputConfig == EModularUIInputMode::Menu || (IsMenuNow() && !ModularUI::FindEnclosing<UModularActivatableWidget>(*this));
}

bool UModularActivatableWidget::IsMenuNow() const
{
	const bool bMenu = InputConfig == EModularUIInputMode::Menu || InputConfig == EModularUIInputMode::Default;
	const ULocalPlayer* LocalPlayer = bMenu ? GetOwningLocalPlayer() : nullptr;
	const UCommonUIActionRouterBase* Router = LocalPlayer ? LocalPlayer->GetSubsystem<UCommonUIActionRouterBase>() : nullptr;
	return Router && Router->GetActiveInputMode() == ECommonInputMode::Menu;
}

UWidget* UModularActivatableWidget::FindPointerTarget(const FPointerEvent& MouseEvent) const
{
	const TSharedPtr<SWidget> Self = GetCachedWidget();
	if (!Self || !FSlateApplication::IsInitialized())
	{
		return nullptr;
	}

	// The widgets under the pointer, found as Slate finds them, so nothing under a menu or dialog drawn over this one counts.
	FSlateApplication& SlateApp = FSlateApplication::Get();
	const FWidgetPath Path = SlateApp.LocateWindowUnderMouse(FVector2D(MouseEvent.GetScreenSpacePosition()), SlateApp.GetInteractiveTopLevelWindows(),
		/*bIgnoreEnabledStatus*/ false, static_cast<int32>(MouseEvent.GetUserIndex()));
	if (!Path.ContainsWidget(Self.Get()))
	{
		return nullptr;
	}

	// The deepest widget on this one that takes focus, as a click would give it, then the user widget it's part of: a Common UI button, such
	// as a Modular Button, or nothing, so a text box or a slider never takes focus from the pointer.
	static const FName ObjectWidgetType(TEXT("SObjectWidget"));
	bool bFocusable = false;
	for (int32 Index = Path.Widgets.Num() - 1; Index >= 0; --Index)
	{
		const TSharedRef<SWidget>& SlateWidget = Path.Widgets[Index].Widget;
		if (&SlateWidget.Get() == Self.Get())
		{
			break;
		}
		bFocusable = bFocusable || SlateWidget->SupportsKeyboardFocus();
		if (bFocusable && SlateWidget->GetType() == ObjectWidgetType)
		{
			// Never a button that takes no focus, such as a tab.
			UCommonButtonBase* Button = Cast<UCommonButtonBase>(StaticCastSharedRef<SObjectWidget>(SlateWidget)->GetWidgetObject());
			const UModularButton* ModularButton = Cast<UModularButton>(Button);
			const bool bTakesHighlight = Button && Button->GetIsEnabled() && Button->IsVisible() && (!ModularButton || ModularButton->CanBeHighlighted());
			return bTakesHighlight ? Button : nullptr;
		}
	}
	return nullptr;
}

void UModularActivatableWidget::StartWatchingNavigationInput()
{
	StopWatchingNavigationInput();
	if (UModularUICursorSubsystem* CursorSubsystem = UModularUICursorSubsystem::Get(GetOwningLocalPlayer()))
	{
		NavigationInputHandle = CursorSubsystem->OnNavigationInputChangedNative.AddUObject(this, &ThisClass::HandleNavigationInputChanged);
		GameWindowHandle = CursorSubsystem->OnGameWindowActiveChangedNative.AddUObject(this, &ThisClass::HandleGameWindowActiveChanged);
		GamepadHandle = CursorSubsystem->OnGamepadDisconnectedNative.AddUObject(this, &ThisClass::HandleGamepadDisconnected);
		WatchedCursor = CursorSubsystem;
	}
}

void UModularActivatableWidget::StopWatchingNavigationInput()
{
	if (UModularUICursorSubsystem* CursorSubsystem = WatchedCursor.Get())
	{
		CursorSubsystem->OnNavigationInputChangedNative.Remove(NavigationInputHandle);
		CursorSubsystem->OnGameWindowActiveChangedNative.Remove(GameWindowHandle);
		CursorSubsystem->OnGamepadDisconnectedNative.Remove(GamepadHandle);
	}
	NavigationInputHandle.Reset();
	GameWindowHandle.Reset();
	GamepadHandle.Reset();
	WatchedCursor.Reset();
}

void UModularActivatableWidget::HandleNavigationInputChanged(EModularNavigationInput NavigationInput)
{
	NativeOnNavigationInputChanged(NavigationInput);
}

void UModularActivatableWidget::HandleGameWindowActiveChanged(bool bActive)
{
	NativeOnGameWindowActiveChanged(bActive);
}

void UModularActivatableWidget::HandleGamepadDisconnected()
{
	NativeOnGamepadDisconnected();
}

// Extra Back Keys: a press reaches here, after whatever is under the cursor or has focus, only when nothing on this widget used it, so a
// widget's own use of the key, such as a quick slot clearing on a right-click, wins, and only a press nothing used goes Back. A press that
// stays here keeps focus where it is, as Keep Focus would give it back anyway, and so does one that goes Back and closes the widget, so what
// was lit stays lit as the widget goes.
FReply UModularActivatableWidget::NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	const FReply Reply = GoBackForUnusedPress(Super::NativeOnMouseButtonDown(InGeometry, InMouseEvent), InMouseEvent.GetEffectingButton());
	return KeepFocusThroughPress(Reply, InMouseEvent);
}

FReply UModularActivatableWidget::NativeOnMouseButtonDoubleClick(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	// The second of two quick presses comes as a double-click, and goes Back as the first did.
	return GoBackForUnusedPress(Super::NativeOnMouseButtonDoubleClick(InGeometry, InMouseEvent), InMouseEvent.GetEffectingButton());
}

FReply UModularActivatableWidget::NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	const FReply Reply = Super::NativeOnKeyDown(InGeometry, InKeyEvent);
	if (!Reply.IsEventHandled() && !InKeyEvent.IsRepeat() && HandleExtraBackKey(InKeyEvent.GetKey()))
	{
		return FReply::Handled();
	}
	return Reply;
}

FReply UModularActivatableWidget::GoBackForUnusedPress(const FReply& Reply, const FKey& Button)
{
	const bool bUsed = Reply.IsEventHandled() && !ConsumesPointerInput();
	return !bUsed && HandleExtraBackKey(Button) ? FReply::Handled() : Reply;
}

FReply UModularActivatableWidget::KeepFocusThroughPress(const FReply& Reply, const FPointerEvent& Press) const
{
	// A press that gives focus to something, such as a text box, moves it there, and one that clears focus clears it. One that closed the
	// widget leaves focus where it is, as a key that closes it does, until Common UI gives it to what's under the widget, at the end of this
	// frame: given to what's under the cursor now, that would light up for the one frame. A widget that closed at once keeps nothing.
	if (Reply.GetUserFocusRecepient().IsValid() || Reply.ShouldReleaseUserFocus() || (!bClosing && !ShouldKeepFocusNow()))
	{
		return Reply;
	}

	// Only this player's own press, as another player's focus is theirs, and only while focus is on something on this widget.
	ULocalPlayer* LocalPlayer = GetOwningLocalPlayer();
	const TSharedPtr<FSlateUser> SlateUser = LocalPlayer && FSlateApplication::IsInitialized() ? LocalPlayer->GetSlateUser() : TSharedPtr<FSlateUser>();
	const bool bOwnPress = SlateUser && SlateUser->GetUserIndex() == static_cast<int32>(Press.GetUserIndex());
	const TSharedPtr<SWidget> Focused = bOwnPress ? SlateUser->GetFocusedWidget() : TSharedPtr<SWidget>();
	if (!Focused || ModularUI::GetFocusPlace(*this, LocalPlayer) != ModularUI::EFocusPlace::InsideWidget)
	{
		return Reply;
	}

	// Where Slate would give the press's focus: the deepest widget on the press's path that takes focus. One inside this widget, such as a
	// focusable list or scroll box, takes it as it always has. This widget itself, or anything outside it, such as the game viewport, doesn't.
	const TSharedPtr<SWidget> Self = GetCachedWidget();
	const FWidgetPath* const PressPath = Press.GetEventPath();
	if (!Self || !PressPath)
	{
		return Reply;
	}
	bool bOnPath = false;
	for (int32 Index = PressPath->Widgets.Num() - 1; Index >= 0; --Index)
	{
		const TSharedRef<SWidget>& SlateWidget = PressPath->Widgets[Index].Widget;
		if (&SlateWidget.Get() == Self.Get())
		{
			bOnPath = true;
			break;
		}
		if (SlateWidget->SupportsKeyboardFocus())
		{
			return Reply;
		}
	}
	if (!bOnPath)
	{
		return Reply;
	}

	// Handled, as Slate reads a focus request only from the reply that ends the press. Focus set on the widget that has it changes nothing, so
	// nothing on this widget hears of it.
	FReply Kept = Reply.IsEventHandled() ? Reply : FReply::Handled();
	return Kept.SetUserFocus(Focused.ToSharedRef(), EFocusCause::Mouse);
}

bool UModularActivatableWidget::ConsumesPointerInput() const
{
	// Common UI keeps the setting private, with a setter and no getter. Found once: a native class's properties last as long as it does.
	static const FBoolProperty* const ConsumeProperty = FindFProperty<FBoolProperty>(UCommonUserWidget::StaticClass(), TEXT("bConsumePointerInput"));
	if (!ConsumeProperty)
	{
		static bool bWarned = false;
		if (!bWarned)
		{
			bWarned = true;
			UE_LOG(LogModularUI, Warning, TEXT("[Modular UI] Common UI's Consume Pointer Input setting wasn't found, so on a widget with it ticked, Extra Back Keys pressed on its empty space don't go Back."));
		}
		return false;
	}
	return ConsumeProperty->GetPropertyValue_InContainer(this);
}

bool UModularActivatableWidget::HandleExtraBackKey(const FKey& Key)
{
	// Only on an open widget that handles Back, so where nothing does, such as in gameplay under a HUD, the key keeps its own use. And only
	// where Common UI's Back would go, not on a widget under a menu or a dialog.
	if (!bIsBackHandler || !IsActivated() || bClosing || !GetDefault<UModularUISettings>()->ExtraBackKeys.Contains(Key) || !IsTakingInput())
	{
		return false;
	}
	NativeOnHandleBackAction();
	return true;
}

bool UModularActivatableWidget::HandlePressDuringDrag(const FPointerEvent& Press)
{
	// Only where Common UI's input would go: on an open widget that takes input, never one under a menu or a dialog.
	if (!IsActivated() || bClosing || !IsTakingInput())
	{
		return false;
	}
	return NativeOnPressDuringDrag(Press);
}

bool UModularActivatableWidget::NativeOnPressDuringDrag(const FPointerEvent& Press)
{
	return HandleExtraBackKey(Press.GetEffectingButton());
}

bool UModularActivatableWidget::IsTakingInput() const
{
	const ULocalPlayer* LocalPlayer = GetOwningLocalPlayer();
	UCommonUIActionRouterBase* Router = LocalPlayer ? LocalPlayer->GetSubsystem<UCommonUIActionRouterBase>() : nullptr;
	if (!Router)
	{
		return false;
	}
	for (const FUIActionBindingHandle& Handle : Router->GatherActiveBindings())
	{
		if (Handle.GetBoundWidget() == this)
		{
			return true;
		}
	}
	return false;
}

#undef LOCTEXT_NAMESPACE
