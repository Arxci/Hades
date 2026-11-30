#include "ModularUIFocus.h"

#include "Blueprint/UserWidget.h"
#include "Blueprint/WidgetTree.h"
#include "CommonInputSubsystem.h"
#include "CommonInputTypeEnum.h"
#include "CommonUITypes.h"
#include "Components/PanelWidget.h"
#include "Components/Widget.h"
#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "Framework/Application/SlateApplication.h"
#include "Framework/Application/SlateUser.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformTime.h"
#include "Input/CommonUIActionRouterBase.h"
#include "Layout/WidgetPath.h"
#include "Slate/SObjectWidget.h"
#include "UObject/UObjectIterator.h"
#include "Widgets/SViewport.h"
#include "Widgets/SWindow.h"

#include "ModularActivatableWidget.h"
#include "ModularUI.h"

namespace ModularUI
{
	namespace
	{
		const TCHAR* DescribeFocusPlace(EFocusPlace Place)
		{
			switch (Place)
			{
			case EFocusPlace::Nothing:      return TEXT("nothing has focus");
			case EFocusPlace::GameViewport: return TEXT("the game viewport has focus");
			case EFocusPlace::WidgetItself: return TEXT("it has focus itself, not anything on it");
			case EFocusPlace::InsideWidget: return TEXT("focus is on it");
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
					Viewport && SlateUser->IsWidgetInFocusPath(Viewport) ? TEXT("yes") : TEXT("no"),
					IsGameWindowActive(LocalPlayer) ? TEXT("yes") : TEXT("no"),
					Input ? *StaticEnum<ECommonInputType>()->GetNameStringByValue(static_cast<int64>(Input->GetCurrentInputType())) : TEXT("unknown"),
					Router ? *StaticEnum<ECommonInputMode>()->GetNameStringByValue(static_cast<int64>(Router->GetActiveInputMode())) : TEXT("unknown"));

				for (TObjectIterator<UModularActivatableWidget> It; It; ++It)
				{
					UModularActivatableWidget* Widget = *It;
					if (!Widget || Widget->HasAnyFlags(RF_ClassDefaultObject | RF_ArchetypeObject) || Widget->GetWorld() != World || !Widget->IsActivated()
						|| Widget->GetOwningLocalPlayer() != LocalPlayer)
					{
						continue;
					}
					const UWidget* Target = Widget->GetDesiredFocusTarget();
					UE_LOG(LogModularUI, Display, TEXT("    %s is open: %s; Desired Focus Target %s%s; Keep Focus %s."),
						*Widget->GetName(), DescribeFocusPlace(GetFocusPlace(*Widget, LocalPlayer)),
						Target ? *Target->GetName() : TEXT("none"), Target && !IsWidgetDrawn(*Target) ? TEXT(", not drawn") : TEXT(""),
						Widget->KeepsFocus() ? TEXT("on") : TEXT("off"));
				}
			}
		}

		FAutoConsoleCommandWithWorld FocusStatusCommand(
			TEXT("ModularUI.Focus.Status"),
			TEXT("Logs where each local player's keyboard and gamepad focus is, whether the game viewport is in its path, the input method and mode, and each open Modular UI widget: where focus is from it, its Desired Focus Target, and whether it keeps focus."),
			FConsoleCommandWithWorldDelegate::CreateStatic(&LogFocusStatus));
	}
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

	// Checked from the next frame, once whatever just changed has been laid out. The handle belongs to Owner, which the weak lambda outlives
	// only by never running again.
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

	// The deepest user widget on the way to the focused Slate widget, below Root: Common UI's buttons are user widgets, so this is the
	// button, or the cell, rather than the Slate button inside it.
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
	return SlateUser->IsWidgetInFocusPath(WidgetSlate) ? EFocusPlace::InsideWidget : EFocusPlace::Elsewhere;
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
		return true;
	case EFocusPlace::InsideWidget:
	case EFocusPlace::Elsewhere:
		break;
	}
	return false;
}

FNavigationReply ModularUI::MakeEdgeReply(EModularNavigationEdge Edge, EUINavigation Direction, const FNavigationReply& DefaultReply)
{
	// What the designer set on the widget, and Tab order, stand.
	const bool bDirectional = Direction == EUINavigation::Left || Direction == EUINavigation::Right || Direction == EUINavigation::Up || Direction == EUINavigation::Down;
	if (!bDirectional || DefaultReply.GetBoundaryRule() != EUINavigationRule::Escape)
	{
		return DefaultReply;
	}

	// Slate looks for the next widget only inside the widget answering Stop or Wrap, so focus can't leave it.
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
