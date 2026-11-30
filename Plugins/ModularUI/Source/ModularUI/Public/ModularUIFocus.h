#pragma once

#include "CoreMinimal.h"

#include "Components/Widget.h"
#include "Containers/Ticker.h"
#include "Input/NavigationReply.h"

#include "ModularUIFocus.generated.h"

class ULocalPlayer;
class UModularActivatableWidget;
class UObject;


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

	/** Where a local player's keyboard and gamepad focus is, seen from a widget, such as a menu. */
	enum class EFocusPlace : uint8
	{
		/** Nothing has focus. */
		Nothing,
		/** The game viewport itself has focus, as it does during play. */
		GameViewport,
		/** The widget itself has focus, rather than anything on it, such as a menu after a click on its empty space. */
		WidgetItself,
		/** Something on the widget has focus, such as one of its buttons. */
		InsideWidget,
		/** Something else has focus, such as a dialog over the widget, or another window. */
		Elsewhere
	};

	/** Where LocalPlayer's focus is, seen from Widget. */
	MODULARUI_API EFocusPlace GetFocusPlace(const UWidget& Widget, const ULocalPlayer* LocalPlayer);

	/** Whether the game's window is the active one, so the player is playing rather than using another window, such as the editor's. */
	MODULARUI_API bool IsGameWindowActive(const ULocalPlayer* LocalPlayer);

	/**
	 * Whether a menu has lost focus that should come back to it: focus in Place is on nothing, on the game viewport or on the menu itself,
	 * where no key or gamepad press can reach anything on it, while the game's window is active. Focus that something else took, such as a
	 * dialog over the menu or another window, stays where it is.
	 */
	MODULARUI_API bool ShouldFocusReturn(EFocusPlace Place, bool bGameWindowActive);

	/**
	 * The navigation a widget answers for a press of an arrow key or a gamepad direction that would take focus out of it, as Edge says, when
	 * nothing else set one: Default Reply, as Slate found it, unless that's Escape; then Escape for Leave, Stop for Stop, and Wrap for Wrap.
	 * Tab and Shift+Tab, and anything but a direction, keep Default Reply.
	 */
	MODULARUI_API FNavigationReply MakeEdgeReply(EModularNavigationEdge Edge, EUINavigation Direction, const FNavigationReply& DefaultReply);
}
