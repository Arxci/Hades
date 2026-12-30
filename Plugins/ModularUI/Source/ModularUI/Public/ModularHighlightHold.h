#pragma once

#include "CoreMinimal.h"

#include "Containers/Ticker.h"

class FWeakWidgetPath;
class FWidgetPath;
class SWidget;
class UModularActivatableWidget;
class UWidget;
struct FFocusEvent;


/**
 * Keeps a widget's highlight lit through a focus change its menu is about to undo, or that comes of its menu closing, for a widget that shows
 * the highlight from its own focus events, such as a Modular Button.
 *
 * A press on something that takes no focus, such as a tab or an entry of an action bar, moves focus off the highlighted widget, usually to
 * the game viewport, and nothing on the menu hears of the press. The menu takes focus back, as Keep Focus says, but only from the core
 * ticker, once that frame is drawn: without a hold, one frame is drawn with nothing lit, and whatever follows the highlight, such as an
 * animation or a description, starts again.
 *
 * So as focus leaves the widget, it asks its menu whether focus is about to come back (the menu's Takes Focus Back From), and if so goes on
 * counting itself focused. The hold ends, with nothing to show for it, as focus comes back to the widget. It's let go, and the widget told,
 * as soon as focus goes somewhere the menu doesn't take it back from, such as another button or a dialog, in that same focus change; or,
 * checked from the core ticker, once the widget is no longer drawn, or the menu has finished giving focus back without it reaching the
 * widget (Modular UI's Should Release Held Highlight). So it never outlasts the menu's own return of focus.
 *
 * As a menu closes, focus goes to what's under it at once, while its close still shows. What was lit on it stays lit there, wherever focus goes
 * meanwhile, until nothing of it shows any more; should it open again before that, focus decides it as always.
 *
 * Use, in a widget that keeps a flag for "focus is on me":
 *  - Native On Focus Changing: Prepare For Focus Change, then the base class, then Clear Prepared.
 *  - Native On Removed From Focus Path: Begin If Prepared. True means the flag stays set, and the callback clears it later.
 *  - Native On Added To Focus Path and Native Destruct: End.
 */
class MODULARUI_API FModularHighlightHold
{
public:
	/**
	 * Told as a hold is let go, focus not having come back to the widget. New Focus Path is the path focus is taking to somewhere else, while
	 * Slate is still changing it; null when the hold was let go from the core ticker, with focus wherever Slate has it.
	 */
	using FOnReleased = TFunction<void(const FWidgetPath* NewFocusPath)>;

	FModularHighlightHold() = default;
	~FModularHighlightHold();

	// It owns a delegate and a ticker that point back at it.
	FModularHighlightHold(const FModularHighlightHold&) = delete;
	FModularHighlightHold& operator=(const FModularHighlightHold&) = delete;

	/**
	 * Decides whether Widget keeps its highlight through the focus change it's being told of, before its base class tells it focus left:
	 * bFocused is whether Widget counts itself focused now, and New Focus Path and Focus Event are Native On Focus Changing's own. It
	 * keeps it when the change is its own player's, takes focus off it, and a Modular Activatable Widget it's on, the nearest first, takes
	 * focus back from where the change puts it, or has closed and still shows (Modular UI's Should Hold Highlight).
	 */
	void PrepareForFocusChange(const UWidget& Widget, bool bFocused, const FWidgetPath& NewFocusPath, const FFocusEvent& FocusEvent);

	/** Forgets what Prepare For Focus Change decided, once the base class has run, so it never answers for a later focus change. */
	void ClearPrepared();

	/**
	 * Starts the hold Prepare For Focus Change decided on, if it did: true, and Widget goes on counting itself focused until On Released
	 * runs or End is called. False, starting nothing, when it decided against one.
	 */
	bool BeginIfPrepared(UWidget& Widget, FOnReleased&& InOnReleased);

	/** Ends a hold without telling the widget, such as as focus comes back to it, having stayed lit throughout, or as it's taken off screen. */
	void End();

	/** Whether a hold is on. */
	bool IsHolding() const { return bHolding; }

private:
	void HandleSlateFocusChanging(const FFocusEvent& FocusEvent, const FWeakWidgetPath& OldFocusedWidgetPath, const TSharedPtr<SWidget>& OldFocusedWidget,
		const FWidgetPath& NewFocusedWidgetPath, const TSharedPtr<SWidget>& NewFocusedWidget);

	/** The check from the core ticker. True to check again. */
	bool Check();

	/** Ends the hold, then tells the widget. */
	void Release(const FWidgetPath* NewFocusPath);

	/** The menu Prepare For Focus Change found to take focus back, or to be closing, until Begin If Prepared or Clear Prepared. */
	TWeakObjectPtr<UModularActivatableWidget> PreparedMenu;

	// The hold: the widget kept lit, the menu giving focus back or closing, what to tell the widget, and Slate's focus changes and the core
	// ticker, watched while it's on.
	bool bHolding = false;
	TWeakObjectPtr<UWidget> HeldWidget;
	TWeakObjectPtr<UModularActivatableWidget> Menu;
	FOnReleased OnReleased;
	FDelegateHandle FocusChangingHandle;
	FTSTicker::FDelegateHandle CheckHandle;
};
