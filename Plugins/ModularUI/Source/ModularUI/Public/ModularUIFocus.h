#pragma once

#include "CoreMinimal.h"

#include "Components/Widget.h"
#include "Containers/Ticker.h"
#include "Input/NavigationReply.h"

#include "ModularUIFocus.generated.h"

class FWidgetPath;
class SWidget;
class ULocalPlayer;
class UModularActivatableWidget;
class UObject;
struct FPointerEvent;


/** What an arrow key or gamepad direction does at the edge of a widget, such as a menu or a grid. */
UENUM(BlueprintType)
enum class EModularNavigationEdge : uint8
{
	/** Focus can leave the widget, for whatever is beside it that way. */
	Leave,
	/** Focus stays: a press toward the edge does nothing. */
	Stop,
	/** Focus goes round to the far side, such as from the last entry of a menu to the first. */
	Wrap
};


/** Helpers for moving focus around widgets that come and go, such as pages of a tab switcher, and for finding the widgets around a widget. */
namespace ModularUI
{
	/** How long to wait for a page a switcher is bringing in to be drawn, however long the switcher's own transition is. */
	inline constexpr float PageDrawnTimeout = 5.0f;

	/** Whether the widget is drawn now, where it can take focus or be hovered: shown, and in the window's widget tree. */
	MODULARUI_API bool IsWidgetDrawn(const UWidget& Widget);

	/**
	 * Calls Callback with Target once it's drawn, checked each frame for up to Timeout seconds, such as to focus a cell on a page a tab
	 * switcher is still bringing in. It runs from the core ticker, so it works while the game is paused, and stops if Owner goes away.
	 * Handle keeps the wait: a new wait in it replaces the last.
	 */
	MODULARUI_API void CallWhenDrawn(FTSTicker::FDelegateHandle& Handle, UObject& Owner, UWidget* Target, TFunction<void(UWidget&)> Callback, float Timeout = 1.0f);

	/** Stops the wait in Handle, if any. */
	MODULARUI_API void CancelCallWhenDrawn(FTSTicker::FDelegateHandle& Handle);

	/**
	 * The user widget inside Root that has the local player's focus, the deepest one on the way to it, such as a button or a grid cell.
	 * Null when the focus isn't inside Root.
	 */
	MODULARUI_API UWidget* FindFocusedWidgetIn(const UWidget& Root, const ULocalPlayer* LocalPlayer);

	/**
	 * The deepest user widget on Path below Root, such as the button at the end of a path focus is taking, or Root itself when nothing below it
	 * on Path is a user widget. Null when Root isn't on Path.
	 */
	MODULARUI_API UWidget* FindUserWidgetOnPath(const FWidgetPath& Path, const UWidget& Root);

	/** A widget as the search for where focus starts meets it, in designer order. See Find Focus Start Index. */
	struct FFocusStartCandidate
	{
		/** How deep it is: 0 directly inside the widget searched, one more for each widget it's inside, counting into child user widgets' designers. */
		int32 Depth = 0;

		/** It's shown. Anything inside a hidden or collapsed widget is passed over with it. */
		bool bVisible = true;

		/** It's enabled. Anything inside a disabled widget is passed over with it. */
		bool bEnabled = true;

		/** It can take focus, such as a button. */
		bool bFocusable = false;
	};

	/**
	 * Where focus starts among Candidates, the widgets inside a widget in designer order, depth first: the first that can take focus, is shown
	 * and enabled, and isn't inside a hidden, collapsed or disabled widget. INDEX_NONE when there's none.
	 */
	MODULARUI_API int32 FindFocusStartIndex(TConstArrayView<FFocusStartCandidate> Candidates);

	/**
	 * The first control inside Root, in designer order, that can take focus now, for a menu with no Desired Focus Target, or a page, to start on:
	 * a button, or whatever else takes focus itself, such as a slider, a check box or a list. What's inside a widget comes before the widget, and
	 * Root itself last. It's shown and enabled, inside nothing hidden or disabled, and never a Modular Button that can't be the highlight, such as
	 * a tab, nor a field to type in, which would take the keys that change tabs as letters. It looks inside child user widgets' designers and
	 * Dynamic Entry Boxes too, and only at the page a widget switcher shows. Null when there's none.
	 */
	MODULARUI_API UWidget* FindFirstFocusableWidget(const UWidget& Root);

	/** The widget named Name: Root itself, or one inside it, in its own designer when it's a user widget. Null when there's none. */
	MODULARUI_API UWidget* FindWidgetByName(UWidget& Root, FName Name);

	/**
	 * The widget Widget is drawn in: the panel holding it, or at the top of a user widget's designer, that user widget. Null at the top of
	 * everything.
	 */
	MODULARUI_API UWidget* GetEnclosingWidget(const UWidget& Widget);

	/** The nearest widget of type T that Widget is drawn in, such as the screen a button is on. Widget itself doesn't count. */
	template <typename T>
	T* FindEnclosing(const UWidget& Widget)
	{
		for (UWidget* Current = GetEnclosingWidget(Widget); Current; Current = GetEnclosingWidget(*Current))
		{
			if (T* Found = Cast<T>(Current))
			{
				return Found;
			}
		}
		return nullptr;
	}

	/**
	 * The Modular Activatable Widget whose Description Text describes Widget: the nearest one Widget is drawn in with a description line,
	 * or else the nearest one.
	 */
	MODULARUI_API UModularActivatableWidget* FindDescriptionOwner(const UWidget& Widget);

	/**
	 * The Modular Activatable Widget that Widget is on, at any depth, that has closed and still shows, such as while it fades, or null for none.
	 * The focus and the pointer are on what's under that already, and what's left to see of it stays as it was: a widget that shows the
	 * highlight neither lights up nor goes out then.
	 */
	MODULARUI_API UModularActivatableWidget* FindClosingMenu(const UWidget& Widget);

	/**
	 * The Modular Activatable Widgets under Pointer Event's position, found as Slate finds what's under the pointer, that are open, not
	 * closing, and taking input, the innermost first, such as a page inside a screen, then the screen. Nothing under a menu or dialog drawn
	 * over them counts. Empty when there's none.
	 */
	MODULARUI_API TArray<UModularActivatableWidget*> FindMenusUnderPointer(const FPointerEvent& PointerEvent);

	/** Where a local player's keyboard and gamepad focus is, seen from a widget, such as a menu. */
	enum class EFocusPlace : uint8
	{
		/** Nothing has focus. */
		Nothing,
		/** The game viewport itself has focus, as it does during play. */
		GameViewport,
		/** The widget itself has focus, rather than anything on it, such as a menu that doesn't keep its focus, after a click on its empty space. */
		WidgetItself,
		/** Something on the widget has focus, such as one of its buttons. */
		InsideWidget,
		/**
		 * Something on another Modular Activatable Widget that takes no input now has focus, such as a cell of a screen under a menu open over
		 * it, which Tab could reach. No key or gamepad press should act there.
		 */
		UnderModal,
		/** Something else has focus, such as a dialog over the widget, or another window. */
		Elsewhere
	};

	/** Where LocalPlayer's focus is, seen from Widget. */
	MODULARUI_API EFocusPlace GetFocusPlace(const UWidget& Widget, const ULocalPlayer* LocalPlayer);

	/**
	 * Where LocalPlayer's focus will be once it has moved along Focus Path, the path a focus change is taking, seen from Widget. For a widget
	 * asking from its own focus events, as Slate tells widgets of a focus change before it records the new focus. An empty path is focus going
	 * to nothing.
	 */
	MODULARUI_API EFocusPlace GetFocusPlace(const UWidget& Widget, const ULocalPlayer* LocalPlayer, const FWidgetPath& FocusPath);

	/**
	 * Where the cursor belongs while LocalPlayer steps with the keys or a gamepad: the middle, as it's drawn now, of the widget with focus, or
	 * in a list that has the focus itself, of its first selected row, as for Common UI's analog cursor. Out Widget is that widget. False while
	 * nothing but the game viewport has focus.
	 */
	MODULARUI_API bool FindCursorTarget(const ULocalPlayer* LocalPlayer, TSharedPtr<SWidget>& OutWidget, FVector2D& OutCenter);

	/** Whether the game's window is the active one, so the player is playing rather than using another window, such as the editor's. */
	MODULARUI_API bool IsGameWindowActive(const ULocalPlayer* LocalPlayer);

	/**
	 * Whether a menu has lost focus that should come back to it: focus in Place is on the game viewport, on the menu itself, or on a widget
	 * under a menu that takes the input, where no key or gamepad press should act, or on nothing while the game's window is active. Focus that
	 * something else took, such as a dialog over the menu or another window, stays where it is.
	 */
	MODULARUI_API bool ShouldFocusReturn(EFocusPlace Place, bool bGameWindowActive);

	/**
	 * Whether a menu asked where focus should go, as Common UI asks through Get Desired Focus Target, answers with the widget on it that had
	 * focus last rather than where its designer starts it: while that widget can still take focus, bRememberedUsable, and focus isn't on
	 * something on the menu already, as Place says. So focus coming to the menu from outside, such as as a dialog over it closes, goes back
	 * where it was, and a menu asked while focus is on it already still answers with its designer's start.
	 */
	MODULARUI_API bool DoesFocusComeBackToRemembered(bool bRememberedUsable, EFocusPlace Place);

	/**
	 * Whether a widget keeps its highlight through a focus change, rather than putting it out and lighting it again: it has focus, bFocused,
	 * the change takes focus off it, so not bStaysInFocusPath, and its menu takes focus back from where the change puts it,
	 * bMenuTakesFocusBack, such as from the game viewport after a press on a tab, which takes no focus. Or its menu has closed, bMenuClosing:
	 * focus goes to what's under it then, and what was lit stays lit on what still shows of it. See FModularHighlightHold.
	 */
	MODULARUI_API bool ShouldHoldHighlight(bool bFocused, bool bStaysInFocusPath, bool bMenuTakesFocusBack, bool bMenuClosing);

	/**
	 * Whether a widget keeping its highlight through a focus change lets it go, as focus hasn't come back: it's no longer drawn; or its menu
	 * is neither open nor closing; or its menu is open and has finished giving focus back, to somewhere else or to nothing. A menu that's
	 * closing gives no focus back, and the highlight stays lit as the menu goes.
	 */
	MODULARUI_API bool ShouldReleaseHeldHighlight(bool bWidgetDrawn, bool bMenuOpen, bool bMenuClosing, bool bMenuReturningFocus);

	/**
	 * The navigation a widget answers for a press of an arrow key, Tab, Shift+Tab or a gamepad direction that would take focus out of it, as
	 * Edge says, when nothing else set one: Default Reply, as Slate found it, unless that's Escape; then Escape for Leave, Stop for Stop, and
	 * Wrap for Wrap. Anything else, such as Accept, keeps Default Reply.
	 */
	MODULARUI_API FNavigationReply MakeEdgeReply(EModularNavigationEdge Edge, EUINavigation Direction, const FNavigationReply& DefaultReply);

	/**
	 * The highlight rule: a widget shows the highlight, the one thing lit in a menu, while it has focus and the player steps with the keys or
	 * a gamepad, or the pointer is on it, or Always Show Highlight is on (Project Settings > Plugins > Modular UI > Highlight). Focus counts
	 * only while the game's window is the active one, so pass bFocused false while another window has the keyboard.
	 */
	MODULARUI_API bool ShouldShowHighlight(bool bFocused, bool bStepping, bool bPointerOn, bool bAlwaysShowHighlight);

	/**
	 * Whether the pointer resting on something gives it the highlight without moving: only as a menu takes input back once a menu or dialog
	 * over it closed (Returning), while the player points, with either Always Show Highlight setting. Focus comes back where it was, then goes
	 * to what's under the still pointer, without a sound, as the player pointed there last; over nothing, it stays where it came back. Never
	 * while the cursor is still where the engine put it (As Placed), as the player hasn't pointed there. A menu opening, or what's on a menu
	 * changing, under a still pointer never moves the highlight.
	 */
	MODULARUI_API bool DoesStillPointerTakeHighlight(bool bPointing, bool bReturning, bool bAsPlaced);

	/**
	 * Whether Widget shows the highlight now, as Should Show Highlight says, for the player that owns it: focus is on it or on something inside
	 * it while the game's window is the active one, and the pointer is on it while it's hovered. Ask it outside focus changes: Slate tells
	 * widgets of a focus change before it records the new focus, so a widget asking from its own focus events, such as Added To Focus Path,
	 * goes by those instead. Ask it again as the Modular UI Cursor Subsystem's On Navigation Input Changed or On Game Window Active Changed
	 * fires.
	 */
	MODULARUI_API bool IsHighlightShown(const UWidget& Widget);

	/**
	 * While one is alive, navigation is only asked about, not done: a Modular Activatable Widget answers with its Navigation Edge alone, and
	 * leaves a waiting first press, and focus on itself, as they are. For code that asks the widgets around a widget how navigation is bounded
	 * before moving focus itself, such as a grid stepping off an item that covers several cells.
	 */
	struct MODULARUI_API FScopedNavigationProbe
	{
		FScopedNavigationProbe();
		~FScopedNavigationProbe();

		FScopedNavigationProbe(const FScopedNavigationProbe&) = delete;
		FScopedNavigationProbe& operator=(const FScopedNavigationProbe&) = delete;
	};

	/** Whether navigation is only being asked about now, inside a Scoped Navigation Probe. */
	MODULARUI_API bool IsProbingNavigation();

	/** Whether ModularUI.Focus.Watch is on, so each focus change and navigation input change is logged. */
	MODULARUI_API bool IsWatchingFocus();
}
