#include "ModularUIFocus.h"

#include "Blueprint/UserWidget.h"
#include "Blueprint/WidgetTree.h"
#include "CommonActivatableWidget.h"
#include "CommonButtonBase.h"
#include "CommonInputSubsystem.h"
#include "CommonInputTypeEnum.h"
#include "CommonUITypes.h"
#include "Components/DynamicEntryBox.h"
#include "Components/EditableText.h"
#include "Components/EditableTextBox.h"
#include "Components/MultiLineEditableText.h"
#include "Components/MultiLineEditableTextBox.h"
#include "Components/PanelWidget.h"
#include "Components/SpinBox.h"
#include "Components/Widget.h"
#include "Components/WidgetSwitcher.h"
#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "Framework/Application/SlateApplication.h"
#include "Framework/Application/SlateUser.h"
#include "Framework/Views/TableViewMetadata.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformTime.h"
#include "Input/CommonUIActionRouterBase.h"
#include "Layout/WidgetPath.h"
#include "Slate/SObjectWidget.h"
#include "UObject/UObjectIterator.h"
#include "Widgets/SViewport.h"
#include "Widgets/SWindow.h"
#include "Widgets/Views/ITableRow.h"

#include "ModularActivatableWidget.h"
#include "ModularUI.h"
#include "ModularUICursorSubsystem.h"
#include "ModularUISettings.h"
#include "Widgets/ModularButton.h"

namespace ModularUI
{
	namespace
	{
		/** How many Scoped Navigation Probes are alive. */
		int32 NavigationProbeCount = 0;

		/** Slate's focus changes, while ModularUI.Focus.Watch logs them. */
		FDelegateHandle FocusWatchHandle;

		const TCHAR* YesNo(bool bValue)
		{
			return bValue ? TEXT("yes") : TEXT("no");
		}

		const TCHAR* DescribeFocusPlace(EFocusPlace Place)
		{
			switch (Place)
			{
			case EFocusPlace::Nothing:      return TEXT("nothing has focus");
			case EFocusPlace::GameViewport: return TEXT("the game viewport has focus");
			case EFocusPlace::WidgetItself: return TEXT("it has focus itself, not anything on it");
			case EFocusPlace::InsideWidget: return TEXT("focus is on it");
			case EFocusPlace::UnderModal:   return TEXT("focus is on a widget that takes no input now, such as one under a menu that has the input");
			case EFocusPlace::Elsewhere:    return TEXT("focus is elsewhere");
			}
			return TEXT("");
		}

		/** The user widgets on the way to the focused widget, outermost first, such as "W_Inventory > W_Grid > W_Cell". */
		FString DescribeFocusPath(const TSharedRef<SWidget>& Focused)
		{
			FWidgetPath Path;
			if (!FSlateApplication::Get().FindPathToWidget(Focused, Path))
			{
				return TEXT("not drawn");
			}

			static const FName ObjectWidgetType(TEXT("SObjectWidget"));
			TArray<FString> Names;
			for (int32 Index = 0; Index < Path.Widgets.Num(); ++Index)
			{
				const TSharedRef<SWidget>& SlateWidget = Path.Widgets[Index].Widget;
				if (SlateWidget->GetType() == ObjectWidgetType)
				{
					Names.Add(GetNameSafe(StaticCastSharedRef<SObjectWidget>(SlateWidget)->GetWidgetObject()));
				}
			}
			return Names.IsEmpty() ? FString(TEXT("no user widget")) : FString::Join(Names, TEXT(" > "));
		}

		void LogFocusStatus(UWorld* World)
		{
			const UGameInstance* GameInstance = World ? World->GetGameInstance() : nullptr;
			if (!GameInstance || !FSlateApplication::IsInitialized())
			{
				UE_LOG(LogModularUI, Display, TEXT("[Modular UI] No game is running."));
				return;
			}

			for (ULocalPlayer* LocalPlayer : GameInstance->GetLocalPlayers())
			{
				const TSharedPtr<FSlateUser> SlateUser = LocalPlayer ? LocalPlayer->GetSlateUser() : TSharedPtr<FSlateUser>();
				if (!SlateUser)
				{
					continue;
				}

				const TSharedPtr<SWidget> Focused = SlateUser->GetFocusedWidget();
				const TSharedPtr<SViewport> Viewport = LocalPlayer->ViewportClient ? LocalPlayer->ViewportClient->GetGameViewportWidget() : TSharedPtr<SViewport>();
				const UCommonInputSubsystem* Input = UCommonInputSubsystem::Get(LocalPlayer);
				const UCommonUIActionRouterBase* Router = LocalPlayer->GetSubsystem<UCommonUIActionRouterBase>();
				UE_LOG(LogModularUI, Display, TEXT("[Modular UI] %s: focus on %s (%s); game viewport in the focus path: %s; game window active: %s; input method %s; input mode %s."),
					*GetNameSafe(LocalPlayer),
					Focused ? *Focused->ToString() : TEXT("nothing"),
					Focused ? *DescribeFocusPath(Focused.ToSharedRef()) : TEXT("-"),
					YesNo(Viewport && SlateUser->IsWidgetInFocusPath(Viewport)),
					YesNo(IsGameWindowActive(LocalPlayer)),
					Input ? *StaticEnum<ECommonInputType>()->GetNameStringByValue(static_cast<int64>(Input->GetCurrentInputType())) : TEXT("unknown"),
					Router ? *StaticEnum<ECommonInputMode>()->GetNameStringByValue(static_cast<int64>(Router->GetActiveInputMode())) : TEXT("unknown"));

				// How the player moves the highlight, and where the cursor is. A first press only waits within the frame it was pressed in.
				if (const UModularUICursorSubsystem* Cursor = UModularUICursorSubsystem::Get(LocalPlayer))
				{
					const TOptional<FVector2D> CursorPosition = Cursor->GetCursorPosition();
					UE_LOG(LogModularUI, Display, TEXT("    Navigation input %s; first press waiting: %s; cursor at %s, resting at %s%s; hidden on the highlight by Modular UI: %s."),
						*StaticEnum<EModularNavigationInput>()->GetNameStringByValue(static_cast<int64>(Cursor->GetNavigationInput())),
						YesNo(Cursor->IsFirstPressPending()),
						CursorPosition.IsSet() ? *CursorPosition.GetValue().ToString() : TEXT("unknown"),
						*Cursor->GetCursorRest().ToString(),
						Cursor->IsCursorAsPlaced() ? TEXT(", where the engine put it") : TEXT(""),
						YesNo(Cursor->IsCursorHiddenOnHighlight()));
				}

				// Open widgets, and those a widget pushed over them on their layer covers for now.
				for (TObjectIterator<UModularActivatableWidget> It; It; ++It)
				{
					UModularActivatableWidget* Widget = *It;
					if (!Widget || Widget->HasAnyFlags(RF_ClassDefaultObject | RF_ArchetypeObject) || Widget->GetWorld() != World
						|| (!Widget->IsActivated() && !Widget->IsCovered()) || Widget->GetOwningLocalPlayer() != LocalPlayer)
					{
						continue;
					}
					const UWidget* Target = Widget->GetDesiredFocusTarget();
					UE_LOG(LogModularUI, Display, TEXT("    %s is %s: %s; Desired Focus Target %s%s; takes input: %s; Keep Focus %s, acting now: %s; Navigation Edge %s."),
						*Widget->GetName(), Widget->IsCovered() ? TEXT("covered by a widget pushed over it on its layer") : TEXT("open"),
						DescribeFocusPlace(GetFocusPlace(*Widget, LocalPlayer)),
						Target ? *Target->GetName() : TEXT("none"), Target && !IsWidgetDrawn(*Target) ? TEXT(", not drawn") : TEXT(""),
						YesNo(Widget->IsTakingInput()),
						Widget->KeepsFocus() ? TEXT("on") : TEXT("off"),
						YesNo(Widget->ShouldKeepFocusNow()),
						*StaticEnum<EModularNavigationEdge>()->GetNameStringByValue(static_cast<int64>(Widget->GetNavigationEdge())));
				}
			}

			const UModularUISettings* Settings = GetDefault<UModularUISettings>();
			UE_LOG(LogModularUI, Display, TEXT("[Modular UI] Settings: Always Show Highlight %s; First Press Shows Highlight %s; Tab Navigation %s; Arrow Key Navigation %s; Space Bar Accepts %s."),
				Settings->bAlwaysShowHighlight ? TEXT("on") : TEXT("off"),
				Settings->bAlwaysShowHighlight ? TEXT("not used, as Always Show Highlight is on") : Settings->bFirstPressShowsFocus ? TEXT("on") : TEXT("off"),
				Settings->bTabNavigation ? TEXT("on") : TEXT("off"),
				Settings->bArrowKeyNavigation ? TEXT("on") : TEXT("off"),
				Settings->bSpaceBarAccepts ? TEXT("on") : TEXT("off"));
		}

		FAutoConsoleCommandWithWorld FocusStatusCommand(
			TEXT("ModularUI.Focus.Status"),
			TEXT("Logs where each local player's keyboard and gamepad focus is, whether the game viewport is in its path, the input method and mode, how the player moves the highlight (pointer, keys or gamepad), whether a first press waits, where the cursor is and rests and whether Modular UI hides it, each open Modular UI widget, and each one covered by a widget pushed over it on its layer (where focus is from it, its Desired Focus Target, whether it takes input, whether it keeps focus and does now, and its Navigation Edge), and the highlight and navigation settings."),
			FConsoleCommandWithWorldDelegate::CreateStatic(&LogFocusStatus));

		const TCHAR* DescribeFocusCause(EFocusCause Cause)
		{
			switch (Cause)
			{
			case EFocusCause::Mouse:
				return TEXT("the mouse");
			case EFocusCause::Navigation:
				return TEXT("navigation");
			case EFocusCause::SetDirectly:
				return TEXT("code setting it");
			default:
				break;
			}
			return TEXT("Slate itself, such as a widget clearing it or a window activating");
		}

		void LogFocusChange(const FFocusEvent& FocusEvent, const FWeakWidgetPath& OldFocusedWidgetPath, const TSharedPtr<SWidget>& OldFocusedWidget,
			const FWidgetPath& NewFocusedWidgetPath, const TSharedPtr<SWidget>& NewFocusedWidget)
		{
			UE_LOG(LogModularUI, Display, TEXT("[Modular UI] Focus of Slate user %d, by %s: from %s (%s) to %s (%s)."),
				static_cast<int32>(FocusEvent.GetUser()), DescribeFocusCause(FocusEvent.GetCause()),
				OldFocusedWidget ? *OldFocusedWidget->ToString() : TEXT("nothing"),
				OldFocusedWidget ? *DescribeFocusPath(OldFocusedWidget.ToSharedRef()) : TEXT("-"),
				NewFocusedWidget ? *NewFocusedWidget->ToString() : TEXT("nothing"),
				NewFocusedWidget ? *DescribeFocusPath(NewFocusedWidget.ToSharedRef()) : TEXT("-"));
		}

		void SetFocusWatch(bool bWatch)
		{
			if (!FSlateApplication::IsInitialized())
			{
				UE_LOG(LogModularUI, Display, TEXT("[Modular UI] Slate isn't running, so there's no focus to watch."));
				return;
			}
			if (bWatch && !FocusWatchHandle.IsValid())
			{
				FocusWatchHandle = FSlateApplication::Get().OnFocusChanging().AddStatic(&LogFocusChange);
			}
			else if (!bWatch && FocusWatchHandle.IsValid())
			{
				FSlateApplication::Get().OnFocusChanging().Remove(FocusWatchHandle);
				FocusWatchHandle.Reset();
			}
			UE_LOG(LogModularUI, Display, TEXT("[Modular UI] Focus watch %s."), FocusWatchHandle.IsValid() ? TEXT("on") : TEXT("off"));
		}

		void HandleFocusWatchCommand(const TArray<FString>& Args)
		{
			// 1 or 0, or nothing to turn it the other way.
			SetFocusWatch(Args.Num() > 0 ? Args[0].ToBool() : !FocusWatchHandle.IsValid());
		}

		FAutoConsoleCommand FocusWatchCommand(
			TEXT("ModularUI.Focus.Watch"),
			TEXT("ModularUI.Focus.Watch 1 logs each change of keyboard and gamepad focus, with its cause (the mouse, navigation, code setting it, or Slate itself) and the widgets it went from and to, each change of how a player moves the highlight (pointer, keys or gamepad), and the game's window becoming the active one or not. 0 stops; nothing turns it the other way."),
			FConsoleCommandWithArgsDelegate::CreateStatic(&HandleFocusWatchCommand));

		/**
		 * Where focus at the end of Path is, for a widget that isn't on Path: on a widget whose nearest Modular Activatable Widget takes no input
		 * now, it's under a menu or dialog that has the input, such as a cell of a screen Tab reached past a menu's last entry. Anywhere else is
		 * simply elsewhere.
		 */
		EFocusPlace GetFocusPlaceOutside(const FWidgetPath& Path)
		{
			static const FName ObjectWidgetType(TEXT("SObjectWidget"));
			for (int32 Index = Path.Widgets.Num() - 1; Index >= 0; --Index)
			{
				const TSharedRef<SWidget>& SlateWidget = Path.Widgets[Index].Widget;
				const UModularActivatableWidget* Owner = SlateWidget->GetType() == ObjectWidgetType
					? Cast<UModularActivatableWidget>(StaticCastSharedRef<SObjectWidget>(SlateWidget)->GetWidgetObject()) : nullptr;
				if (Owner)
				{
					return !Owner->IsActivated() || !Owner->IsTakingInput() ? EFocusPlace::UnderModal : EFocusPlace::Elsewhere;
				}
			}
			return EFocusPlace::Elsewhere;
		}

		/**
		 * Whether a widget that isn't a button takes focus itself, for a menu or a page to start on, such as a slider or a list. Not a field to
		 * type in, which would take the keys that change tabs as letters, nor a screen or a page, which takes focus with nothing lit on it.
		 */
		bool IsControl(const UWidget& Widget)
		{
			const bool bTypedIn = Widget.IsA<UEditableText>() || Widget.IsA<UEditableTextBox>() || Widget.IsA<UMultiLineEditableText>()
				|| Widget.IsA<UMultiLineEditableTextBox>() || Widget.IsA<USpinBox>();
			const TSharedPtr<SWidget> SlateWidget = Widget.GetCachedWidget();
			return SlateWidget && SlateWidget->SupportsKeyboardFocus() && !bTypedIn && !Widget.IsA<UCommonActivatableWidget>();
		}
	}
}

bool ModularUI::ShouldShowHighlight(bool bFocused, bool bStepping, bool bPointerOn, bool bAlwaysShowHighlight)
{
	return bFocused && (bStepping || bPointerOn || bAlwaysShowHighlight);
}

bool ModularUI::DoesStillPointerTakeHighlight(bool bPointing, bool bReturning, bool bAsPlaced)
{
	// With either Always Show Highlight setting: with the mouse in use, what the player pointed at last is under the pointer, unless the engine
	// put the cursor there.
	return bPointing && bReturning && !bAsPlaced;
}

bool ModularUI::IsHighlightShown(const UWidget& Widget)
{
	// The player the widget is shown to, through the user widget it's on, or that it is.
	const UUserWidget* UserWidget = Cast<UUserWidget>(&Widget);
	if (!UserWidget)
	{
		UserWidget = Widget.GetTypedOuter<UUserWidget>();
	}
	ULocalPlayer* LocalPlayer = UserWidget ? UserWidget->GetOwningLocalPlayer() : nullptr;
	const UModularUICursorSubsystem* Cursor = UModularUICursorSubsystem::Get(LocalPlayer);
	const TSharedPtr<FSlateUser> SlateUser = LocalPlayer && FSlateApplication::IsInitialized() ? LocalPlayer->GetSlateUser() : TSharedPtr<FSlateUser>();
	const TSharedPtr<SWidget> SlateWidget = Widget.GetCachedWidget();
	if (!Cursor || !SlateUser || !SlateWidget)
	{
		return false;
	}

	// Focus counts only while the game's window is the active one: with the keyboard in another window, no menu shows the highlight.
	const bool bFocused = SlateUser->IsWidgetInFocusPath(SlateWidget) && IsGameWindowActive(LocalPlayer);
	return ShouldShowHighlight(bFocused, Cursor->IsStepping(), Widget.IsHovered(), GetDefault<UModularUISettings>()->bAlwaysShowHighlight);
}

ModularUI::FScopedNavigationProbe::FScopedNavigationProbe()
{
	++NavigationProbeCount;
}

ModularUI::FScopedNavigationProbe::~FScopedNavigationProbe()
{
	--NavigationProbeCount;
}

bool ModularUI::IsProbingNavigation()
{
	return NavigationProbeCount > 0;
}

bool ModularUI::IsWatchingFocus()
{
	return FocusWatchHandle.IsValid();
}

bool ModularUI::IsWidgetDrawn(const UWidget& Widget)
{
	const TSharedPtr<SWidget> SlateWidget = Widget.GetCachedWidget();
	if (!SlateWidget.IsValid() || !Widget.IsVisible() || !FSlateApplication::IsInitialized())
	{
		return false;
	}

	// Only widgets drawn now are found from the window down, with every widget on the way shown.
	FWidgetPath Path;
	return FSlateApplication::Get().FindPathToWidget(SlateWidget.ToSharedRef(), Path) && Path.IsValid();
}

void ModularUI::CallWhenDrawn(FTSTicker::FDelegateHandle& Handle, UObject& Owner, UWidget* Target, TFunction<void(UWidget&)> Callback, float Timeout)
{
	CancelCallWhenDrawn(Handle);
	if (!Target || !Callback)
	{
		return;
	}

	// First checked from the core ticker at the end of this engine frame, after it's drawn, so whatever just changed has been laid out; asked
	// from the core ticker itself, it's first checked later in that same pass, before anything new is drawn, and again each frame until Target
	// is drawn. The handle belongs to Owner, which the weak lambda outlives only by never running again.
	const TWeakObjectPtr<UWidget> WeakTarget = Target;
	const double GiveUpTime = FPlatformTime::Seconds() + FMath::Max(0.0f, Timeout);
	FTSTicker::FDelegateHandle* HandlePtr = &Handle;
	Handle = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateWeakLambda(&Owner, [HandlePtr, WeakTarget, Callback = MoveTemp(Callback), GiveUpTime](float)
	{
		UWidget* Drawn = WeakTarget.Get();
		const bool bTimedOut = FPlatformTime::Seconds() > GiveUpTime;
		if (Drawn && !bTimedOut && !IsWidgetDrawn(*Drawn))
		{
			return true;
		}

		*HandlePtr = FTSTicker::FDelegateHandle();
		if (Drawn && !bTimedOut)
		{
			Callback(*Drawn);
		}
		return false;
	}));
}

void ModularUI::CancelCallWhenDrawn(FTSTicker::FDelegateHandle& Handle)
{
	if (Handle.IsValid())
	{
		FTSTicker::GetCoreTicker().RemoveTicker(Handle);
	}
	Handle = FTSTicker::FDelegateHandle();
}

UWidget* ModularUI::FindFocusedWidgetIn(const UWidget& Root, const ULocalPlayer* LocalPlayer)
{
	const TSharedPtr<SWidget> RootSlate = Root.GetCachedWidget();
	ULocalPlayer* MutablePlayer = const_cast<ULocalPlayer*>(LocalPlayer);
	const TSharedPtr<FSlateUser> SlateUser = MutablePlayer && FSlateApplication::IsInitialized() ? MutablePlayer->GetSlateUser() : TSharedPtr<FSlateUser>();
	const TSharedPtr<SWidget> Focused = SlateUser ? SlateUser->GetFocusedWidget() : TSharedPtr<SWidget>();
	if (!RootSlate.IsValid() || !Focused.IsValid())
	{
		return nullptr;
	}

	FWidgetPath Path;
	if (!FSlateApplication::Get().FindPathToWidget(Focused.ToSharedRef(), Path))
	{
		return nullptr;
	}
	return FindUserWidgetOnPath(Path, Root);
}

UWidget* ModularUI::FindUserWidgetOnPath(const FWidgetPath& Path, const UWidget& Root)
{
	const TSharedPtr<SWidget> RootSlate = Root.GetCachedWidget();
	if (!RootSlate.IsValid())
	{
		return nullptr;
	}

	// The deepest user widget on the path below Root: Common UI's buttons are user widgets, so this is the button, or the cell, rather than
	// the Slate button inside it.
	static const FName ObjectWidgetType(TEXT("SObjectWidget"));
	bool bInsideRoot = false;
	UWidget* Found = nullptr;
	for (int32 Index = 0; Index < Path.Widgets.Num(); ++Index)
	{
		const TSharedRef<SWidget>& SlateWidget = Path.Widgets[Index].Widget;
		if (&SlateWidget.Get() == RootSlate.Get())
		{
			bInsideRoot = true;
		}
		if (bInsideRoot && SlateWidget->GetType() == ObjectWidgetType)
		{
			Found = StaticCastSharedRef<SObjectWidget>(SlateWidget)->GetWidgetObject();
		}
	}
	return Found;
}

int32 ModularUI::FindFocusStartIndex(TConstArrayView<FFocusStartCandidate> Candidates)
{
	// Inside a hidden or disabled widget, everything deeper than it is passed over, until the walk comes back up to its depth.
	int32 SkipDeeperThan = MAX_int32;
	for (int32 Index = 0; Index < Candidates.Num(); ++Index)
	{
		const FFocusStartCandidate& Candidate = Candidates[Index];
		if (Candidate.Depth > SkipDeeperThan)
		{
			continue;
		}
		SkipDeeperThan = MAX_int32;
		if (!Candidate.bVisible || !Candidate.bEnabled)
		{
			SkipDeeperThan = Candidate.Depth;
			continue;
		}
		if (Candidate.bFocusable)
		{
			return Index;
		}
	}
	return INDEX_NONE;
}

UWidget* ModularUI::FindFirstFocusableWidget(const UWidget& Root)
{
	// The widgets inside Root in designer order, depth first. A button counts as one widget, whatever it's made of; a user widget's own
	// designer is looked into; a widget switcher shows one page, so only that page is. Anything else is asked whether it takes focus itself
	// once everything inside it was.
	TArray<UWidget*> Widgets;
	TArray<FFocusStartCandidate> Candidates;
	const auto Add = [&Widgets, &Candidates](UWidget& Widget, int32 Depth, bool bFocusable)
	{
		FFocusStartCandidate& Candidate = Candidates.AddDefaulted_GetRef();
		Candidate.Depth = Depth;
		Candidate.bVisible = Widget.IsVisible();
		Candidate.bEnabled = Widget.GetIsEnabled();
		Candidate.bFocusable = bFocusable;
		Widgets.Add(&Widget);
	};
	TFunction<void(UWidget*, int32)> Visit;
	const auto VisitInside = [&Visit](const UWidget& Widget, int32 Depth)
	{
		if (const UUserWidget* UserWidget = Cast<UUserWidget>(&Widget))
		{
			Visit(UserWidget->WidgetTree ? UserWidget->WidgetTree->RootWidget.Get() : nullptr, Depth);
		}
		else if (const UWidgetSwitcher* Switcher = Cast<UWidgetSwitcher>(&Widget))
		{
			Visit(Switcher->GetActiveWidget(), Depth);
		}
		else if (const UPanelWidget* Panel = Cast<UPanelWidget>(&Widget))
		{
			for (int32 ChildIndex = 0; ChildIndex < Panel->GetChildrenCount(); ++ChildIndex)
			{
				Visit(Panel->GetChildAt(ChildIndex), Depth);
			}
		}
		else if (const UDynamicEntryBox* EntryBox = Cast<UDynamicEntryBox>(&Widget))
		{
			for (UUserWidget* Entry : EntryBox->GetAllEntries())
			{
				Visit(Entry, Depth);
			}
		}
	};
	Visit = [&Add, &VisitInside](UWidget* Widget, int32 Depth)
	{
		if (!Widget)
		{
			return;
		}
		if (const UCommonButtonBase* Button = Cast<UCommonButtonBase>(Widget))
		{
			const UModularButton* ModularButton = Cast<UModularButton>(Button);
			Add(*Widget, Depth, Button->GetIsFocusable() && (!ModularButton || ModularButton->CanBeHighlighted()));
			return;
		}
		Add(*Widget, Depth, /*bFocusable*/ false);
		VisitInside(*Widget, Depth + 1);
		if (IsControl(*Widget))
		{
			Add(*Widget, Depth, /*bFocusable*/ true);
		}
	};
	VisitInside(Root, 0);
	if (IsControl(Root))
	{
		Add(const_cast<UWidget&>(Root), 0, /*bFocusable*/ true);
	}

	const int32 Found = FindFocusStartIndex(Candidates);
	return Widgets.IsValidIndex(Found) ? Widgets[Found] : nullptr;
}

UWidget* ModularUI::FindWidgetByName(UWidget& Root, FName Name)
{
	if (Name.IsNone())
	{
		return nullptr;
	}
	if (Root.GetFName() == Name)
	{
		return &Root;
	}
	if (const UUserWidget* UserWidget = Cast<UUserWidget>(&Root))
	{
		return UserWidget->WidgetTree ? UserWidget->WidgetTree->FindWidget(Name) : nullptr;
	}

	UWidget* Found = nullptr;
	UWidgetTree::ForWidgetAndChildren(&Root, [&Found, Name](UWidget* Widget)
	{
		if (!Found && Widget && Widget->GetFName() == Name)
		{
			Found = Widget;
		}
	});
	return Found;
}

UWidget* ModularUI::GetEnclosingWidget(const UWidget& Widget)
{
	if (UPanelWidget* Parent = Widget.GetParent())
	{
		return Parent;
	}

	// At the top of a user widget's designer, the widget tree's outer is that user widget.
	return Widget.GetTypedOuter<UUserWidget>();
}

ModularUI::EFocusPlace ModularUI::GetFocusPlace(const UWidget& Widget, const ULocalPlayer* LocalPlayer)
{
	ULocalPlayer* MutablePlayer = const_cast<ULocalPlayer*>(LocalPlayer);
	const TSharedPtr<FSlateUser> SlateUser = MutablePlayer && FSlateApplication::IsInitialized() ? MutablePlayer->GetSlateUser() : TSharedPtr<FSlateUser>();
	const TSharedPtr<SWidget> Focused = SlateUser ? SlateUser->GetFocusedWidget() : TSharedPtr<SWidget>();
	if (!Focused.IsValid())
	{
		return EFocusPlace::Nothing;
	}

	const UGameViewportClient* ViewportClient = LocalPlayer->ViewportClient;
	const TSharedPtr<SViewport> Viewport = ViewportClient ? ViewportClient->GetGameViewportWidget() : TSharedPtr<SViewport>();
	if (Viewport.IsValid() && Focused == Viewport)
	{
		return EFocusPlace::GameViewport;
	}

	const TSharedPtr<SWidget> WidgetSlate = Widget.GetCachedWidget();
	if (!WidgetSlate.IsValid())
	{
		return EFocusPlace::Elsewhere;
	}
	if (Focused == WidgetSlate)
	{
		return EFocusPlace::WidgetItself;
	}
	if (SlateUser->IsWidgetInFocusPath(WidgetSlate))
	{
		return EFocusPlace::InsideWidget;
	}

	FWidgetPath Path;
	if (!FSlateApplication::Get().FindPathToWidget(Focused.ToSharedRef(), Path))
	{
		return EFocusPlace::Elsewhere;
	}
	return GetFocusPlaceOutside(Path);
}

ModularUI::EFocusPlace ModularUI::GetFocusPlace(const UWidget& Widget, const ULocalPlayer* LocalPlayer, const FWidgetPath& FocusPath)
{
	// The same answers as from the focus Slate has recorded, read from the path instead: Slate tells widgets of a focus change before it
	// records the new focus, and the path it hands them ends at the widget taking focus.
	if (FocusPath.Widgets.Num() == 0)
	{
		return EFocusPlace::Nothing;
	}
	const SWidget* Focused = &FocusPath.Widgets.Last().Widget.Get();

	const UGameViewportClient* ViewportClient = LocalPlayer ? LocalPlayer->ViewportClient : nullptr;
	const TSharedPtr<SViewport> Viewport = ViewportClient ? ViewportClient->GetGameViewportWidget() : TSharedPtr<SViewport>();
	if (Viewport.IsValid() && Focused == Viewport.Get())
	{
		return EFocusPlace::GameViewport;
	}

	const TSharedPtr<SWidget> WidgetSlate = Widget.GetCachedWidget();
	if (!WidgetSlate.IsValid())
	{
		return EFocusPlace::Elsewhere;
	}
	if (Focused == WidgetSlate.Get())
	{
		return EFocusPlace::WidgetItself;
	}
	if (FocusPath.ContainsWidget(WidgetSlate.Get()))
	{
		return EFocusPlace::InsideWidget;
	}
	return GetFocusPlaceOutside(FocusPath);
}

bool ModularUI::FindCursorTarget(const ULocalPlayer* LocalPlayer, TSharedPtr<SWidget>& OutWidget, FVector2D& OutCenter)
{
	ULocalPlayer* MutablePlayer = const_cast<ULocalPlayer*>(LocalPlayer);
	const TSharedPtr<FSlateUser> SlateUser = MutablePlayer && FSlateApplication::IsInitialized() ? MutablePlayer->GetSlateUser() : TSharedPtr<FSlateUser>();
	TSharedPtr<SWidget> Target = SlateUser ? SlateUser->GetFocusedWidget() : TSharedPtr<SWidget>();
	const TSharedPtr<SViewport> Viewport = LocalPlayer && LocalPlayer->ViewportClient ? LocalPlayer->ViewportClient->GetGameViewportWidget() : TSharedPtr<SViewport>();
	if (!Target || Target == Viewport)
	{
		return false;
	}
	if (const TSharedPtr<ITableViewMetadata> List = Target->GetMetaData<ITableViewMetadata>())
	{
		const TArray<TSharedPtr<ITableRow>> SelectedRows = List->GatherSelectedRows();
		if (!SelectedRows.IsEmpty() && SelectedRows[0])
		{
			Target = SelectedRows[0]->AsWidget();
		}
	}

	FWidgetPath Path;
	if (!FSlateApplication::Get().FindPathToWidget(Target.ToSharedRef(), Path) || Path.Widgets.Num() == 0)
	{
		return false;
	}
	const FGeometry& Geometry = Path.Widgets.Last().Geometry;
	const FVector2D Size(Geometry.GetLocalSize());
	if (Size.X <= UE_SMALL_NUMBER || Size.Y <= UE_SMALL_NUMBER)
	{
		return false;
	}
	OutWidget = Target;
	OutCenter = FVector2D(Geometry.GetAbsolutePositionAtCoordinates(FVector2D(0.5, 0.5)));
	return true;
}

bool ModularUI::IsGameWindowActive(const ULocalPlayer* LocalPlayer)
{
	if (!LocalPlayer || !LocalPlayer->ViewportClient || !FSlateApplication::IsInitialized() || !FSlateApplication::Get().IsActive())
	{
		return false;
	}
	const TSharedPtr<SWindow> GameWindow = LocalPlayer->ViewportClient->GetWindow();
	return GameWindow.IsValid() && FSlateApplication::Get().GetActiveTopLevelWindow() == GameWindow;
}

bool ModularUI::ShouldFocusReturn(EFocusPlace Place, bool bGameWindowActive)
{
	switch (Place)
	{
	case EFocusPlace::Nothing:
		// Nothing has focus while another application is in front, too, and then it's not the menu's to take back.
		return bGameWindowActive;
	case EFocusPlace::GameViewport:
	case EFocusPlace::WidgetItself:
	case EFocusPlace::UnderModal:
		return true;
	case EFocusPlace::InsideWidget:
	case EFocusPlace::Elsewhere:
		break;
	}
	return false;
}

bool ModularUI::DoesFocusComeBackToRemembered(bool bRememberedUsable, EFocusPlace Place)
{
	// With focus on the menu already, whoever asks wants where the menu starts, such as its Blueprint refreshing focus after it changed
	// what it shows.
	return bRememberedUsable && Place != EFocusPlace::InsideWidget;
}

bool ModularUI::ShouldHoldHighlight(bool bFocused, bool bStaysInFocusPath, bool bMenuTakesFocusBack, bool bMenuClosing)
{
	return bFocused && !bStaysInFocusPath && (bMenuTakesFocusBack || bMenuClosing);
}

bool ModularUI::ShouldReleaseHeldHighlight(bool bWidgetDrawn, bool bMenuOpen, bool bMenuClosing, bool bMenuReturningFocus)
{
	if (!bWidgetDrawn)
	{
		return true;
	}
	if (bMenuClosing)
	{
		// A closing menu gives no focus back; what was lit stays lit as it goes, as it does when a key closes the menu.
		return false;
	}
	return !bMenuOpen || !bMenuReturningFocus;
}

FNavigationReply ModularUI::MakeEdgeReply(EModularNavigationEdge Edge, EUINavigation Direction, const FNavigationReply& DefaultReply)
{
	// What the designer set on the widget stands. Tab and Shift+Tab are bounded as the directions are, so they can't reach what's under a
	// menu either.
	const bool bDirectional = Direction == EUINavigation::Left || Direction == EUINavigation::Right || Direction == EUINavigation::Up || Direction == EUINavigation::Down;
	const bool bTabOrder = Direction == EUINavigation::Next || Direction == EUINavigation::Previous;
	if ((!bDirectional && !bTabOrder) || DefaultReply.GetBoundaryRule() != EUINavigationRule::Escape)
	{
		return DefaultReply;
	}

	// Slate looks for the next widget only inside the widget answering Stop or Wrap, in Tab order too, so focus can't leave it.
	switch (Edge)
	{
	case EModularNavigationEdge::Stop:
		return FNavigationReply::Stop();
	case EModularNavigationEdge::Wrap:
		return FNavigationReply::Wrap();
	case EModularNavigationEdge::Leave:
		break;
	}
	return DefaultReply;
}

UModularActivatableWidget* ModularUI::FindDescriptionOwner(const UWidget& Widget)
{
	UModularActivatableWidget* Nearest = nullptr;
	for (UWidget* Current = GetEnclosingWidget(Widget); Current; Current = GetEnclosingWidget(*Current))
	{
		UModularActivatableWidget* Activatable = Cast<UModularActivatableWidget>(Current);
		if (!Activatable)
		{
			continue;
		}
		if (Activatable->HasDescriptionLine())
		{
			return Activatable;
		}
		if (!Nearest)
		{
			Nearest = Activatable;
		}
	}
	return Nearest;
}

UModularActivatableWidget* ModularUI::FindClosingMenu(const UWidget& Widget)
{
	UModularActivatableWidget* Menu = FindEnclosing<UModularActivatableWidget>(Widget);
	while (Menu && !Menu->IsClosing())
	{
		Menu = FindEnclosing<UModularActivatableWidget>(*Menu);
	}
	return Menu;
}

TArray<UModularActivatableWidget*> ModularUI::FindMenusUnderPointer(const FPointerEvent& PointerEvent)
{
	TArray<UModularActivatableWidget*> Menus;
	if (!FSlateApplication::IsInitialized())
	{
		return Menus;
	}

	// The widgets under the pointer, found as Slate finds them, so nothing under a menu or dialog drawn over another counts; then, from the
	// deepest up, each Modular Activatable Widget among them that's open, not closing, and taking input.
	static const FName ObjectWidgetType(TEXT("SObjectWidget"));
	FSlateApplication& SlateApp = FSlateApplication::Get();
	const FWidgetPath Path = SlateApp.LocateWindowUnderMouse(FVector2D(PointerEvent.GetScreenSpacePosition()), SlateApp.GetInteractiveTopLevelWindows(),
		/*bIgnoreEnabledStatus*/ false, static_cast<int32>(PointerEvent.GetUserIndex()));
	for (int32 Index = Path.Widgets.Num() - 1; Index >= 0; --Index)
	{
		const TSharedRef<SWidget>& SlateWidget = Path.Widgets[Index].Widget;
		if (SlateWidget->GetType() != ObjectWidgetType)
		{
			continue;
		}
		UModularActivatableWidget* Menu = Cast<UModularActivatableWidget>(StaticCastSharedRef<SObjectWidget>(SlateWidget)->GetWidgetObject());
		if (Menu && Menu->IsActivated() && !Menu->IsClosing() && Menu->IsTakingInput())
		{
			Menus.Add(Menu);
		}
	}
	return Menus;
}
