#include "Widgets/ModularBoundActionBar.h"

#include "Algo/Sort.h"
#include "Blueprint/UserWidget.h"
#include "Blueprint/WidgetTree.h"
#include "CommonActionWidget.h"
#include "CommonActivatableWidget.h"
#include "CommonButtonBase.h"
#include "CommonInputSubsystem.h"
#include "CommonInputTypeEnum.h"
#include "CommonUITypes.h"
#include "CommonUserWidget.h"
#include "Components/PanelWidget.h"
#include "Components/TextBlock.h"
#include "Engine/LocalPlayer.h"
#include "EnhancedInputSubsystems.h"
#include "Framework/Application/SlateApplication.h"
#include "HAL/PlatformTime.h"
#include "Input/CommonBoundActionButtonInterface.h"
#include "Input/CommonUIActionRouterBase.h"
#include "Input/UIActionBinding.h"
#include "InputAction.h"

#if WITH_EDITOR
#include "Editor/WidgetCompilerLog.h"
#endif

#include "ModularActivatableWidget.h"
#include "ModularUI.h"
#include "ModularUICompile.h"
#include "ModularUIFocus.h"
#include "ModularUIInput.h"

#define LOCTEXT_NAMESPACE "ModularBoundActionBar"

namespace
{
	/**
	 * Whether the player has a key bound to the Enhanced Input action for the device in use: a gamepad's own keys, or else the keyboard's and
	 * the mouse's. A touch screen always has, as Common UI doesn't ask it for keys.
	 */
	bool HasKeyFor(const ULocalPlayer* LocalPlayer, const UInputAction* InputAction, ECommonInputType InputType)
	{
		if (InputType == ECommonInputType::Touch)
		{
			return true;
		}

		UEnhancedInputLocalPlayerSubsystem* EnhancedInput = LocalPlayer ? LocalPlayer->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>() : nullptr;
		if (!EnhancedInput || !InputAction)
		{
			return false;
		}

		const bool bGamepad = InputType == ECommonInputType::Gamepad;
		for (const FKey& Key : EnhancedInput->QueryKeysMappedToAction(InputAction))
		{
			if (Key.IsValid() && !Key.IsTouch() && Key.IsGamepadKey() == bGamepad)
			{
				return true;
			}
		}
		return false;
	}

	/**
	 * The screen Widget is on: the outermost activatable widget it's drawn in, whose actions, and those of everything on it, Common UI
	 * routes together. Null for a widget outside any.
	 */
	UCommonActivatableWidget* FindScreenOf(const UWidget& Widget)
	{
		UCommonActivatableWidget* Screen = nullptr;
		for (UWidget* Current = ModularUI::GetEnclosingWidget(Widget); Current; Current = ModularUI::GetEnclosingWidget(*Current))
		{
			if (UCommonActivatableWidget* Activatable = Cast<UCommonActivatableWidget>(Current))
			{
				Screen = Activatable;
			}
		}
		return Screen;
	}

	/**
	 * Adds the actions bound by Widget and the widgets inside it, in its own designer and theirs when they're user widgets: what Common UI
	 * lists for a screen once it routes the screen's input. An activatable widget that isn't activated adds none, nor does anything inside
	 * it, as Common UI leaves those out. Widgets made while the game runs, such as a list's entries, aren't in a designer, so aren't found.
	 */
	void AppendBindingsUnder(const UWidget* Widget, TArray<FUIActionBindingHandle>& OutBindings)
	{
		if (!Widget)
		{
			return;
		}

		if (const UUserWidget* UserWidget = Cast<UUserWidget>(Widget))
		{
			const UCommonActivatableWidget* Activatable = Cast<UCommonActivatableWidget>(UserWidget);
			if (Activatable && !Activatable->IsActivated())
			{
				return;
			}
			if (const UCommonUserWidget* CommonWidget = Cast<UCommonUserWidget>(UserWidget))
			{
				for (const FUIActionBindingHandle& Handle : CommonWidget->GetActionBindings())
				{
					OutBindings.AddUnique(Handle);
				}
			}

			// Its own designer, where whatever was put in its named slots is inside its Named Slot widgets.
			AppendBindingsUnder(UserWidget->WidgetTree ? UserWidget->WidgetTree->RootWidget.Get() : nullptr, OutBindings);
		}
		else if (const UPanelWidget* Panel = Cast<UPanelWidget>(Widget))
		{
			for (int32 Index = 0; Index < Panel->GetChildrenCount(); ++Index)
			{
				AppendBindingsUnder(Panel->GetChildAt(Index), OutBindings);
			}
		}
	}

#if WITH_EDITOR
	/**
	 * A Common Action Widget's Design Time Key, the key whose icon it draws in the designer. The setting has no getter or setter, so it's
	 * found by its name. Null in an engine version that renamed it, where preview buttons keep the key their own designer has.
	 */
	const FStructProperty* FindDesignTimeKeySetting()
	{
		const FStructProperty* KeySetting = FindFProperty<FStructProperty>(UCommonActionWidget::StaticClass(), TEXT("DesignTimeKey"));
		return KeySetting && KeySetting->Struct == FKey::StaticStruct() ? KeySetting : nullptr;
	}
#endif
}

UModularBoundActionBar::UModularBoundActionBar(const FObjectInitializer& ObjectInitializer) : Super(ObjectInitializer)
{
#if WITH_EDITORONLY_DATA
	DesignerPreviewEntries.SetNum(3);
#endif
}

void UModularBoundActionBar::PostLoad()
{
	Super::PostLoad();

#if WITH_EDITORONLY_DATA
	// Num Designer Preview Entries came before Designer Preview Entries. A bar saved with a count of its own draws that many buttons still,
	// each as the button's own designer has it, and saves with the entries from then on.
	if (NumDesignerPreviewEntries_DEPRECATED != INDEX_NONE)
	{
		DesignerPreviewEntries.SetNum(FMath::Clamp(NumDesignerPreviewEntries_DEPRECATED, 0, 8));
		NumDesignerPreviewEntries_DEPRECATED = INDEX_NONE;
	}
#endif
}

#if WITH_EDITOR
const FText UModularBoundActionBar::GetPaletteCategory()
{
	return LOCTEXT("PaletteCategory", "Modular UI");
}

void UModularBoundActionBar::ValidateCompiledDefaults(IWidgetCompilerLog& CompileLog) const
{
	Super::ValidateCompiledDefaults(CompileLog);

	if (!ActionButtonClass)
	{
		CompileLog.Warning(FText::Format(LOCTEXT("NoActionButtonClass", "{0} has no Action Button Class, so it shows no actions. Set it to a button that shows a bound action, such as a widget whose parent class is Common Bound Action Button."),
			ModularUI::GetNameInMessage(*this)));
	}
}
#endif

void UModularBoundActionBar::OnWidgetRebuilt()
{
	Super::OnWidgetRebuilt();

	if (IsDesignTime())
	{
		return;
	}

	// Built afresh, so its buttons are too, at once, so it's never drawn empty before its first refresh.
	ResetButtons();
	Listen();
	AwaitScreen();
	RefreshActions();
}

void UModularBoundActionBar::SynchronizeProperties()
{
	Super::SynchronizeProperties();

#if WITH_EDITOR
	if (IsDesignTime())
	{
		RefreshDesignerPreview();
	}
#endif
}

void UModularBoundActionBar::ReleaseSlateResources(bool bReleaseChildren)
{
	CancelQueuedRefresh();
	StopListening();
	AwaitedScreen.Reset();
	Shown.Reset();
	ShownHandles.Reset();

	Super::ReleaseSlateResources(bReleaseChildren);
}

// Listening: the action router says when what's bound changes, Common Input when the device in use does, which changes which actions have a
// key, and Enhanced Input when the player's keys change, such as after rebinding one. Slate says when it's about to lay a frame out, which
// is when the bar shows what changed.
void UModularBoundActionBar::Listen()
{
	const ULocalPlayer* LocalPlayer = GetOwningLocalPlayer();
	UCommonUIActionRouterBase* Router = LocalPlayer ? LocalPlayer->GetSubsystem<UCommonUIActionRouterBase>() : nullptr;
	if (Router && Router == ListenedRouter.Get() && BoundActionsHandle.IsValid())
	{
		return;
	}

	StopListening();
	if (!Router)
	{
		UE_LOG(LogModularUI, Verbose, TEXT("[Modular UI] %s has no local player's action router yet, so it shows no actions."), *GetPathNameSafe(this));
		return;
	}

	ListenedRouter = Router;
	BoundActionsHandle = Router->OnBoundActionsUpdated().AddUObject(this, &ThisClass::HandleBoundActionsUpdated);
	if (UCommonInputSubsystem* Input = UCommonInputSubsystem::Get(LocalPlayer))
	{
		InputMethodHandle = Input->OnInputMethodChangedNative.AddUObject(this, &ThisClass::HandleInputMethodChanged);
	}
	if (UEnhancedInputLocalPlayerSubsystem* EnhancedInput = LocalPlayer->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>())
	{
		EnhancedInput->ControlMappingsRebuiltDelegate.AddUniqueDynamic(this, &ThisClass::HandleControlMappingsRebuilt);
	}
	if (FSlateApplication::IsInitialized())
	{
		PreTickHandle = FSlateApplication::Get().OnPreTick().AddUObject(this, &ThisClass::HandleSlatePreTick);
	}
}

void UModularBoundActionBar::StopListening()
{
	if (UCommonUIActionRouterBase* Router = ListenedRouter.Get())
	{
		Router->OnBoundActionsUpdated().Remove(BoundActionsHandle);
	}
	ListenedRouter.Reset();
	BoundActionsHandle.Reset();

	const ULocalPlayer* LocalPlayer = GetOwningLocalPlayer();
	if (UCommonInputSubsystem* Input = UCommonInputSubsystem::Get(LocalPlayer))
	{
		Input->OnInputMethodChangedNative.Remove(InputMethodHandle);
	}
	InputMethodHandle.Reset();
	if (UEnhancedInputLocalPlayerSubsystem* EnhancedInput = LocalPlayer ? LocalPlayer->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>() : nullptr)
	{
		EnhancedInput->ControlMappingsRebuiltDelegate.RemoveAll(this);
	}

	if (PreTickHandle.IsValid() && FSlateApplication::IsInitialized())
	{
		FSlateApplication::Get().OnPreTick().Remove(PreTickHandle);
	}
	PreTickHandle.Reset();
}

void UModularBoundActionBar::HandleBoundActionsUpdated()
{
	QueueRefresh();
}

void UModularBoundActionBar::HandleInputMethodChanged(ECommonInputType InputType)
{
	// At once, in the call that changes the key icons, so an action without a key on the new device goes with its icon. Screens bind their
	// actions anew for the device in this same frame, before or after this call: whatever that changes shows before the frame is drawn.
	DeviceChangeFrame = GFrameCounter;
	RefreshActionsFor(&InputType);
}

void UModularBoundActionBar::HandleControlMappingsRebuilt()
{
	QueueRefresh();
}

// Refreshing: before Slate lays a frame out, so the buttons that come and go do so with the frame they first show in, and it works while
// the game is paused behind a menu. While the bar waits for Common UI to route its screen's input, every frame: the widgets on the screen
// bind their actions as they're constructed, after the bar is built, and the screen binds more as it's activated. Otherwise only what's
// queued, once it has settled, or at once for what a change of device brought.
void UModularBoundActionBar::HandleSlatePreTick(float DeltaTime)
{
	const bool bQueuedReady = bRefreshQueued && (bRefreshBeforeDraw || ModularUI::HasActionBarSettled(FPlatformTime::Seconds(), FirstChangeTime, LastChangeTime, SettleTime));
	if (AwaitedScreen.IsValid() || bQueuedReady)
	{
		RefreshActionsFor(nullptr);
	}
}

void UModularBoundActionBar::QueueRefresh()
{
	const double Now = FPlatformTime::Seconds();
	if (!bRefreshQueued)
	{
		bRefreshQueued = true;
		FirstChangeTime = Now;
	}
	LastChangeTime = Now;

	// What a change of input device makes screens bind anew, in the frame it changes in, is part of that change.
	bRefreshBeforeDraw |= GFrameCounter == DeviceChangeFrame;
}

void UModularBoundActionBar::CancelQueuedRefresh()
{
	bRefreshQueued = false;
	bRefreshBeforeDraw = false;
}

void UModularBoundActionBar::RefreshActions()
{
	RefreshActionsFor(nullptr);
}

void UModularBoundActionBar::RefreshActionsFor(const ECommonInputType* InputType)
{
	if (IsDesignTime())
	{
		return;
	}

	// Asked for while the bar is changing its buttons, such as by Blueprint run from On Actions Changed: it runs before the next frame is
	// laid out instead.
	if (bShowingActions)
	{
		bRefreshQueued = true;
		bRefreshBeforeDraw = true;
		return;
	}

	// Cleared first, as showing the actions can run Blueprint that changes what's bound again, queuing a refresh of its own.
	CancelQueuedRefresh();

	// What still shows of a screen that closed keeps the actions it had: Common UI lists those of what's under it by then. Opened again, the
	// screen has Common UI list its own, which says so.
	const UModularActivatableWidget* Screen = Cast<UModularActivatableWidget>(FindScreenOf(*this));
	if (Screen && Screen->IsClosing())
	{
		return;
	}

	TGuardValue<bool> ShowingGuard(bShowingActions, true);
	ShowActions(GatherWantedActions(InputType));
}

// Waiting for the screen: Common UI only routes a screen's input once the screen is activated and has been drawn, so a bar built with its
// screen is built while Common UI still lists what was open before. Until Common UI lists the screen's actions, the bar reads them from the
// screen itself, so they're there in the first frame the screen is drawn in, and nothing around the bar moves as they'd otherwise arrive.
void UModularBoundActionBar::AwaitScreen()
{
	AwaitedScreen = FindScreenOf(*this);
	AwaitStartTime = FPlatformTime::Seconds();
	ScreenActivatedTime = 0.0;
}

bool UModularBoundActionBar::IsAwaitingScreen(const UCommonActivatableWidget& Screen, const TArray<FUIActionBindingHandle>& ScreenBindings,
	const TArray<FUIActionBindingHandle>& ActiveBindings)
{
	const double Now = FPlatformTime::Seconds();
	const bool bActivated = Screen.IsActivated();
	const bool bWasActivated = ScreenActivatedTime > 0.0;
	if (bActivated && !bWasActivated)
	{
		ScreenActivatedTime = Now;
	}

	// Common UI routes the screen's input once it lists any action the screen binds.
	const bool bRouted = ActiveBindings.ContainsByPredicate([&ScreenBindings](const FUIActionBindingHandle& Handle) { return ScreenBindings.Contains(Handle); });
	if (ModularUI::ShouldActionBarAwaitScreen(bRouted, bActivated, bWasActivated, Now - AwaitStartTime, bActivated ? Now - ScreenActivatedTime : 0.0))
	{
		return true;
	}
	AwaitedScreen.Reset();
	return false;
}

TArray<UModularBoundActionBar::FWantedAction> UModularBoundActionBar::GatherWantedActions(const ECommonInputType* InputType)
{
	const ULocalPlayer* LocalPlayer = GetOwningLocalPlayer();
	UCommonUIActionRouterBase* Router = LocalPlayer ? LocalPlayer->GetSubsystem<UCommonUIActionRouterBase>() : nullptr;
	const UCommonInputSubsystem* Input = UCommonInputSubsystem::Get(LocalPlayer);
	if (!Router || !Input)
	{
		return TArray<FWantedAction>();
	}

	const ECommonInputType InputTypeNow = InputType ? *InputType : Input->GetCurrentInputType();
	const TArray<FUIActionBindingHandle> ActiveBindings = Router->GatherActiveBindings();
	if (const UCommonActivatableWidget* Screen = AwaitedScreen.Get())
	{
		TArray<FUIActionBindingHandle> ScreenBindings;
		AppendBindingsUnder(Screen, ScreenBindings);
		if (IsAwaitingScreen(*Screen, ScreenBindings, ActiveBindings))
		{
			// The screen's own actions. A screen that shows none of its actions in action bars shows none here either, once it's activated,
			// rather than those of whatever was open before it. Before that, and for a screen that binds nothing at all, which Common UI
			// can't be seen to route, the bar shows what Common UI lists, as it does when it isn't waiting.
			TArray<FWantedAction> ScreenActions = MakeWantedActions(ScreenBindings, InputTypeNow);
			if (ScreenActions.Num() > 0 || (Screen->IsActivated() && ScreenBindings.Num() > 0))
			{
				return ScreenActions;
			}
		}
	}
	return MakeWantedActions(ActiveBindings, InputTypeNow);
}

TArray<UModularBoundActionBar::FWantedAction> UModularBoundActionBar::MakeWantedActions(const TArray<FUIActionBindingHandle>& Bindings, ECommonInputType InputType) const
{
	TArray<FWantedAction> Wanted;
	const ULocalPlayer* LocalPlayer = GetOwningLocalPlayer();
	const UCommonInputSubsystem* Input = UCommonInputSubsystem::Get(LocalPlayer);
	if (!Input)
	{
		return Wanted;
	}

	const FName GamepadName = Input->GetCurrentGamepadName();
	const bool bEnhancedInput = CommonUI::IsEnhancedInputSupportEnabled();

	TSet<FActionKey> Accepted;
	for (const FUIActionBindingHandle& Handle : Bindings)
	{
		const TSharedPtr<FUIActionBinding> Binding = FUIActionBinding::FindBinding(Handle);
		if (!Binding || !Binding->bDisplayInActionBar)
		{
			continue;
		}

		// As Common UI's own bar shows them: an Enhanced Input action the player has a key for on the device in use, or a row of an input
		// action table that shows for it. Actions bound only by a UI action tag never show in action bars.
		int32 Priority = 0;
		FActionKey ActionKey;
		const UInputAction* InputAction = Binding->InputAction.Get();
		if (bEnhancedInput && InputAction)
		{
			if (!HasKeyFor(LocalPlayer, InputAction, InputType))
			{
				continue;
			}
			// Its Nav Bar Priority is in its Common Input Metadata, as Common UI's own bar reads it.
			const UCommonInputMetadata* Metadata = CommonUI::GetEnhancedInputActionMetadata(InputAction);
			Priority = Metadata ? Metadata->NavBarPriority : 0;
			ActionKey.InputAction = FObjectKey(InputAction);
		}
		else if (const FCommonInputActionDataBase* Data = Binding->GetLegacyInputActionData())
		{
			if (!Data->CanDisplayInReflector(InputType, GamepadName))
			{
				continue;
			}
			Priority = Data->NavBarPriority;
			ActionKey.RowName = Binding->ActionName;
		}
		else
		{
			continue;
		}

		bool bAlreadyAccepted = false;
		Accepted.Add(ActionKey, &bAlreadyAccepted);
		if (bAlreadyAccepted && bIgnoreDuplicateActions)
		{
			continue;
		}

		FWantedAction& Action = Wanted.AddDefaulted_GetRef();
		Action.Handle = Handle;
		Action.Key = ActionKey;
		Action.Priority = Priority;
		Action.ShownIndex = Shown.IndexOfByPredicate([&ActionKey](const FShownAction& Other) { return Other.Key == ActionKey; });
	}

	// A lower Nav Bar Priority first, as Common UI sorts them. Then the actions shown already, in the order they're shown, so they keep their
	// places, and the rest after them, in the order they were bound.
	Algo::Sort(Wanted, [](const FWantedAction& A, const FWantedAction& B)
	{
		if (A.Priority != B.Priority)
		{
			return A.Priority < B.Priority;
		}
		const bool bAShown = A.ShownIndex != INDEX_NONE;
		const bool bBShown = B.ShownIndex != INDEX_NONE;
		if (bAShown != bBShown)
		{
			return bAShown;
		}
		return bAShown ? A.ShownIndex < B.ShownIndex : GetTypeHash(A.Handle) < GetTypeHash(B.Handle);
	});
	return Wanted;
}

void UModularBoundActionBar::ShowActions(const TArray<FWantedAction>& Wanted)
{
	bool bChanged = false;

	// Actions no longer wanted go, and the others keep their buttons.
	for (int32 Index = Shown.Num() - 1; Index >= 0; --Index)
	{
		const FActionKey ShownKey = Shown[Index].Key;
		if (!Wanted.ContainsByPredicate([&ShownKey](const FWantedAction& Action) { return Action.Key == ShownKey; }))
		{
			RemoveButton(Shown[Index]);
			Shown.RemoveAt(Index);
			bChanged = true;
		}
	}

	// From the first place the order differs, buttons are made again, in order. Buttons can only be added at the end, and as the actions
	// shown keep their order, that's usually past the last one shown, so only new actions are added.
	int32 FirstDifferent = 0;
	while (FirstDifferent < Shown.Num() && FirstDifferent < Wanted.Num() && Shown[FirstDifferent].Key == Wanted[FirstDifferent].Key)
	{
		++FirstDifferent;
	}
	for (int32 Index = Shown.Num() - 1; Index >= FirstDifferent; --Index)
	{
		RemoveButton(Shown[Index]);
		Shown.RemoveAt(Index);
		bChanged = true;
	}

	// Those kept show the binding wanted now, such as a menu's Back in place of the screen's under it, which looks the same.
	for (int32 Index = 0; Index < Shown.Num(); ++Index)
	{
		if (!(Shown[Index].Handle == Wanted[Index].Handle))
		{
			Shown[Index].Handle = Wanted[Index].Handle;
			UUserWidget* KeptButton = Shown[Index].Button.Get();
			if (ICommonBoundActionButtonInterface* BoundButton = Cast<ICommonBoundActionButtonInterface>(KeptButton))
			{
				BoundButton->SetRepresentedAction(Wanted[Index].Handle);
			}
			if (KeptButton)
			{
				ApplyButtonInput(*KeptButton, Wanted[Index].Handle);
			}
		}
	}

	for (int32 Index = Shown.Num(); Index < Wanted.Num(); ++Index)
	{
		FShownAction& Added = Shown.AddDefaulted_GetRef();
		Added.Handle = Wanted[Index].Handle;
		Added.Key = Wanted[Index].Key;
		Added.Button = MakeButton(Wanted[Index].Handle);
		bChanged = true;
	}

	ShownHandles.Reset(Shown.Num());
	for (const FShownAction& Action : Shown)
	{
		ShownHandles.Add(Action.Handle);
	}
	if (bChanged)
	{
		OnActionsChanged(Shown.Num());
	}
}

UUserWidget* UModularBoundActionBar::MakeButton(const FUIActionBindingHandle& Handle)
{
	if (!ActionButtonClass)
	{
		UE_LOG(LogModularUI, Warning, TEXT("[Modular UI] %s has no Action Button Class, so it shows no actions."), *GetPathNameSafe(this));
		return nullptr;
	}

	UUserWidget* Button = CreateEntryInternal(ActionButtonClass.Get());
	if (ICommonBoundActionButtonInterface* BoundButton = Cast<ICommonBoundActionButtonInterface>(Button))
	{
		BoundButton->SetRepresentedAction(Handle);
	}
	if (Button)
	{
		ApplyButtonInput(*Button, Handle);
	}
	return Button;
}

void UModularBoundActionBar::ApplyButtonInput(UUserWidget& Button, const FUIActionBindingHandle& Handle) const
{
	// Set again whenever a button shows an action, as the bar reuses its buttons for other actions.
	const TSharedPtr<FUIActionBinding> Binding = FUIActionBinding::FindBinding(Handle);
	const bool bHold = Binding && ModularUI::GetHoldTime(Binding->InputAction.Get()) > 0.0f;
	Button.SetVisibility(bClickableButtons && !bHold ? ESlateVisibility::Visible : ESlateVisibility::HitTestInvisible);
	if (UCommonButtonBase* CommonButton = Cast<UCommonButtonBase>(&Button))
	{
		CommonButton->SetIsFocusable(false);
	}
}

void UModularBoundActionBar::RemoveButton(const FShownAction& Action)
{
	if (UUserWidget* Button = Action.Button.Get())
	{
		RemoveEntryInternal(Button);
	}
}

void UModularBoundActionBar::ResetButtons()
{
	ResetInternal();
	Shown.Reset();
	ShownHandles.Reset();
}

#if WITH_EDITOR
void UModularBoundActionBar::RefreshDesignerPreview()
{
	// Built afresh each time, as the designer runs this again whenever the widget changes.
	ResetInternal();
	for (auto It = PreviewButtonDefaults.CreateIterator(); It; ++It)
	{
		if (!It.Key().IsValid())
		{
			It.RemoveCurrent();
		}
	}
	if (!ActionButtonClass)
	{
		return;
	}

	for (const FModularBoundActionPreviewEntry& PreviewEntry : DesignerPreviewEntries)
	{
		UUserWidget* Button = CreateEntryInternal(ActionButtonClass.Get());
		if (!Button)
		{
			continue;
		}

		// By the names a Common Bound Action Button gives its text and its key widget. A button without them, or with other kinds of
		// widget by those names, shows as its own designer has it.
		UTextBlock* NameText = Cast<UTextBlock>(ModularUI::FindWidgetByName(*Button, TEXT("Text_ActionName")));
		UCommonActionWidget* KeyWidget = Cast<UCommonActionWidget>(ModularUI::FindWidgetByName(*Button, TEXT("InputActionWidget")));
		const FStructProperty* KeySetting = KeyWidget ? FindDesignTimeKeySetting() : nullptr;

		// The bar reuses its buttons from one preview to the next, so what each showed as it was made is kept, and shown again for an entry
		// left empty.
		const TWeakObjectPtr<UUserWidget> ButtonKey(Button);
		if (!PreviewButtonDefaults.Contains(ButtonKey))
		{
			FPreviewButtonDefaults& NewDefaults = PreviewButtonDefaults.Add(ButtonKey);
			NewDefaults.Label = NameText ? NameText->GetText() : FText::GetEmpty();
			NewDefaults.Key = KeySetting ? *KeySetting->ContainerPtrToValuePtr<FKey>(KeyWidget) : FKey();
		}
		const FPreviewButtonDefaults Defaults = PreviewButtonDefaults.FindChecked(ButtonKey);

		if (NameText)
		{
			NameText->SetText(PreviewEntry.Label.IsEmpty() ? Defaults.Label : FText::FromString(PreviewEntry.Label));
		}
		if (KeySetting)
		{
			// Drawn as the key widget draws its own Design Time Key: its Synchronize Properties reads the setting again in the designer.
			*KeySetting->ContainerPtrToValuePtr<FKey>(KeyWidget) = PreviewEntry.Key.IsValid() ? PreviewEntry.Key : Defaults.Key;
			KeyWidget->SynchronizeProperties();
		}
	}
}
#endif

#undef LOCTEXT_NAMESPACE
