#include "ModularHighlightHold.h"

#include "Blueprint/UserWidget.h"
#include "Components/Widget.h"
#include "Engine/LocalPlayer.h"
#include "Framework/Application/SlateApplication.h"
#include "Framework/Application/SlateUser.h"
#include "Input/Events.h"
#include "Layout/WidgetPath.h"
#include "Widgets/SWidget.h"

#include "ModularActivatableWidget.h"
#include "ModularUIFocus.h"

namespace
{
	/** The Slate user of the player Widget is shown to, through the user widget it's on, or that it is. */
	TSharedPtr<FSlateUser> FindSlateUserOf(const UWidget& Widget)
	{
		const UUserWidget* UserWidget = Cast<UUserWidget>(&Widget);
		if (!UserWidget)
		{
			UserWidget = Widget.GetTypedOuter<UUserWidget>();
		}
		ULocalPlayer* LocalPlayer = UserWidget ? UserWidget->GetOwningLocalPlayer() : nullptr;
		return LocalPlayer && FSlateApplication::IsInitialized() ? LocalPlayer->GetSlateUser() : TSharedPtr<FSlateUser>();
	}
}

FModularHighlightHold::~FModularHighlightHold()
{
	End();
}

void FModularHighlightHold::PrepareForFocusChange(const UWidget& Widget, bool bFocused, const FWidgetPath& NewFocusPath, const FFocusEvent& FocusEvent)
{
	PreparedMenu.Reset();

	// Only its own player's focus: another player's says nothing of this one's highlight.
	const TSharedPtr<FSlateUser> SlateUser = bFocused ? FindSlateUserOf(Widget) : TSharedPtr<FSlateUser>();
	const TSharedPtr<SWidget> SlateWidget = Widget.GetCachedWidget();
	if (!SlateUser || !SlateWidget || FocusEvent.GetUser() != SlateUser->GetUserIndex())
	{
		return;
	}

	// A change that leaves focus on it, or on something inside it, takes nothing from it.
	const bool bStaysInFocusPath = NewFocusPath.ContainsWidget(SlateWidget.Get());
	if (bStaysInFocusPath)
	{
		return;
	}

	// The menus it's on, the nearest first: of a page inside a screen, the screen keeps focus for both, and answers.
	for (UModularActivatableWidget* Enclosing = ModularUI::FindEnclosing<UModularActivatableWidget>(Widget); Enclosing;
		Enclosing = ModularUI::FindEnclosing<UModularActivatableWidget>(*Enclosing))
	{
		if (ModularUI::ShouldHoldHighlight(bFocused, bStaysInFocusPath, Enclosing->TakesFocusBackFrom(NewFocusPath), Enclosing->IsClosing()))
		{
			PreparedMenu = Enclosing;
			return;
		}
	}
}

void FModularHighlightHold::ClearPrepared()
{
	PreparedMenu.Reset();
}

bool FModularHighlightHold::BeginIfPrepared(UWidget& Widget, FOnReleased&& InOnReleased)
{
	UModularActivatableWidget* Prepared = PreparedMenu.Get();
	PreparedMenu.Reset();
	if (!Prepared || !FSlateApplication::IsInitialized())
	{
		return false;
	}

	End();
	bHolding = true;
	HeldWidget = &Widget;
	Menu = Prepared;
	OnReleased = MoveTemp(InOnReleased);

	// Each focus change from here says whether focus came back, is still on its way, or went somewhere else. Slate tells its listeners of a
	// change before any widget, so a hold let go here is let go before the widget taking focus lights up.
	FocusChangingHandle = FSlateApplication::Get().OnFocusChanging().AddRaw(this, &FModularHighlightHold::HandleSlateFocusChanging);

	// And should focus not change again, the menu's own return of focus ending says so. The menu gives focus back from the core ticker too.
	CheckHandle = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([this](float)
	{
		return Check();
	}));
	return true;
}

void FModularHighlightHold::End()
{
	if (FocusChangingHandle.IsValid() && FSlateApplication::IsInitialized())
	{
		FSlateApplication::Get().OnFocusChanging().Remove(FocusChangingHandle);
	}
	FocusChangingHandle.Reset();
	if (CheckHandle.IsValid())
	{
		FTSTicker::GetCoreTicker().RemoveTicker(CheckHandle);
	}
	CheckHandle = FTSTicker::FDelegateHandle();

	bHolding = false;
	HeldWidget.Reset();
	Menu.Reset();
	OnReleased = FOnReleased();
}

void FModularHighlightHold::HandleSlateFocusChanging(const FFocusEvent& FocusEvent, const FWeakWidgetPath& OldFocusedWidgetPath, const TSharedPtr<SWidget>& OldFocusedWidget,
	const FWidgetPath& NewFocusedWidgetPath, const TSharedPtr<SWidget>& NewFocusedWidget)
{
	const UWidget* Widget = HeldWidget.Get();
	const UModularActivatableWidget* HeldMenu = Menu.Get();
	if (!Widget || !HeldMenu)
	{
		Release(nullptr);
		return;
	}

	// Another player's focus says nothing of this one's.
	const TSharedPtr<FSlateUser> SlateUser = FindSlateUserOf(*Widget);
	if (!SlateUser || FocusEvent.GetUser() != SlateUser->GetUserIndex())
	{
		return;
	}

	// Back on the widget: it hears so from its own focus events next, and ends the hold there, having stayed lit throughout.
	const TSharedPtr<SWidget> SlateWidget = Widget->GetCachedWidget();
	if (SlateWidget && NewFocusedWidgetPath.ContainsWidget(SlateWidget.Get()))
	{
		return;
	}

	// Somewhere the menu takes focus back from again, such as the game viewport after a second press on a tab: still on its way back. And while
	// the menu's close shows, focus is on what's under it, and says nothing of what was lit on the menu.
	if (HeldMenu->IsClosing() || HeldMenu->TakesFocusBackFrom(NewFocusedWidgetPath))
	{
		return;
	}
	Release(&NewFocusedWidgetPath);
}

bool FModularHighlightHold::Check()
{
	const UWidget* Widget = HeldWidget.Get();
	const UModularActivatableWidget* HeldMenu = Menu.Get();
	const bool bWidgetDrawn = Widget && ModularUI::IsWidgetDrawn(*Widget);
	if (HeldMenu && !ModularUI::ShouldReleaseHeldHighlight(bWidgetDrawn, HeldMenu->IsActivated(), HeldMenu->IsClosing(), HeldMenu->IsReturningFocus()))
	{
		return true;
	}

	// This ticker ends by returning false, so it isn't removed from inside itself.
	CheckHandle = FTSTicker::FDelegateHandle();
	Release(nullptr);
	return false;
}

void FModularHighlightHold::Release(const FWidgetPath* NewFocusPath)
{
	// Ended first, with what to tell the widget taken out of it, as what the widget does then may start another hold.
	FOnReleased Released = MoveTemp(OnReleased);
	End();
	if (Released)
	{
		Released(NewFocusPath);
	}
}
