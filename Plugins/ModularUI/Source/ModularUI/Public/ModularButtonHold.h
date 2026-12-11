#pragma once

#include "CoreMinimal.h"

#include "Containers/Ticker.h"
#include "Input/UIActionBindingHandle.h"
#include "Layout/Margin.h"

class UCommonButtonBase;
class UWidget;


/**
 * Hold to confirm, for a Common UI button with Requires Hold: a fill that shows the hold, and the button's own key held through the Modular UI
 * Hold Subsystem. Modular Button uses it, and so can any other Common UI button that takes a hold, in this plugin or another.
 *
 * Common UI times presses of the button itself: the mouse held on it, Accept held on it while it has focus, and a gamepad's Accept, which
 * Common UI turns into a press of the left mouse button at the focused button. It clicks the button once the hold completes, and refuses a
 * click before then, so only holding presses it. It resets a hold let go early without reporting 0, and a completed hold the same way, so the
 * fill resets itself: at once when the hold is let go early, and after Completed Fill Time when it completed.
 *
 * Common UI presses a button with Requires Hold as soon as its own Enhanced Input key goes down, then refuses the press, as no hold completed,
 * so the key would do nothing. The key holds through the Modular UI Hold Subsystem instead, for the button's hold time, with the rules of every
 * Modular UI hold, and its progress goes to the same fill.
 */
class MODULARUI_API FModularButtonHold
{
public:
	FModularButtonHold() = default;
	~FModularButtonHold();

	// It owns a ticker that points back at it.
	FModularButtonHold(const FModularButtonHold&) = delete;
	FModularButtonHold& operator=(const FModularButtonHold&) = delete;

	/**
	 * What shows the hold. Fill is an Image, whose material's Parameter follows the hold from 0 to 1, or a Progress Bar, whose Percent does,
	 * and is shown only while the button requires a hold. Completed Fill Time is how long a completed hold stays full, in seconds. On Progress
	 * is told what the fill shows, 0 to 1, each time it changes.
	 */
	void SetFill(UWidget* InFill, FName InParameter, float InCompletedFillTime, TFunction<void(float)>&& InOnProgress);

	/**
	 * Fits the fill to the button Style's Button Padding, which Common UI insets everything inside the button by while the Style's background
	 * covers the whole button. With Cover Padding, the fill's Overlay slot is moved out by Button Padding, so the fill covers the background to
	 * its edges while the content stays padded; the slot's own Padding, as laid out, still applies, counted from the button's edges. Without it,
	 * the slot keeps its Padding as laid out, inside Button Padding with the content. A fill that isn't in an Overlay is left as it is.
	 * Call it whenever the button's Style is applied: the slot's Padding as laid out is kept, so calling it again never moves the fill further.
	 */
	void SetButtonPadding(const FMargin& ButtonPadding, bool bCoverPadding);

	/** The Padding Set Button Padding gives the fill's slot: Laid Out, the slot's own Padding, less Button Padding with Cover Padding. */
	static FMargin GetFillPadding(const FMargin& LaidOut, const FMargin& ButtonPadding, bool bCoverPadding);

	/** The button's Requires Hold as it is now: the fill shows while it's on, empty, and is collapsed while it's off. */
	void SetRequiresHold(bool bInRequiresHold);

	/**
	 * A hold's progress, 0 to 1, Common UI's or the key's. At 1 the fill stays full for Completed Fill Time, whatever is reported meanwhile,
	 * unless another hold starts.
	 */
	void ShowProgress(float Progress);

	/** Common UI reset its hold without reporting it, as it does when the press is let go early: the fill empties, unless it shows a hold just completed. */
	void ShowReset();

	/** Empties the fill at once, even one showing a hold just completed, such as as the button goes. */
	void Clear();

	/** What the fill shows now, 0 to 1. */
	float GetProgress() const { return Shown; }

	/**
	 * Holds the button's own key, which just went down, through the Modular UI Hold Subsystem: On Complete runs once a key mapped to the
	 * button's Triggering Enhanced Input Action has been held for Hold Seconds, unless every such key is let go first or the binding stops taking
	 * input. Meanwhile the hold's progress goes to whatever listens to the binding's hold progress. False, holding nothing, without an input
	 * action, a binding, the subsystem or a hold time, so the key does nothing.
	 */
	static bool HoldKey(const UCommonButtonBase& Button, FUIActionBindingHandle Binding, float HoldSeconds, const FSimpleDelegate& OnComplete);

private:
	/** Shows Progress in the fill, and tells On Progress if it changed. */
	void Apply(float Progress);
	void StopCompletedTimer();

	TWeakObjectPtr<UWidget> Fill;
	FName Parameter;
	float CompletedFillTime = 0.0f;
	TFunction<void(float)> OnProgress;

	/**
	 * The fill's slot Padding as laid out, and the Padding last given to the slot. The slot's Padding is taken as laid out the first time, and
	 * again whenever something else changed it since, such as the designer.
	 */
	FMargin LaidOutPadding;
	TOptional<FMargin> GivenPadding;

	bool bRequiresHold = false;
	float Shown = 0.0f;

	/** A completed hold shows full until its timer ends. */
	bool bShowingCompleted = false;
	FTSTicker::FDelegateHandle CompletedHandle;
};
