#pragma once

#include "CoreMinimal.h"

#include "Containers/ArrayView.h"
#include "Input/CommonUIInputTypes.h"
#include "Input/UIActionBindingHandle.h"
#include "InputCoreTypes.h"

class UCommonInputSubsystem;
class UInputAction;
class ULocalPlayer;
class UWidget;
enum class ECommonInputType : uint8;
enum class EInputActionValueType : uint8;
struct FSlateBrush;


/**
 * Modular UI binds every key a widget takes as an Enhanced Input action, so players can rebind all of them. Each field that takes a key is
 * one Input Action, and the keys themselves are set only in an Input Mapping Context, never on the widgets.
 *
 * Setup, once per project:
 * - Set Game Viewport Client Class to CommonGameViewportClient, or a class based on it, in Project Settings > Engine > General Settings >
 *   Default Classes. Common UI only routes keys to the widgets that bound them through it.
 * - Turn on Enable Enhanced Input Support in Project Settings > Game > Common Input Settings. While it's off, none of the actions do anything.
 * - Map the input actions in an Input Mapping Context that's added for the player the whole time, above the gameplay contexts. Common UI only
 *   sees keys mapped in an added context, and only routes them to the widget that bound them.
 * - Untick Consume Lower Priority Enhanced Input Mappings on each, so a key gameplay also uses still reaches gameplay.
 * - Give each that players can rebind Player Mappable Key Settings, and register the context with Enhanced Input's user settings.
 * - Give each that shows in action bars a Description: action bars show it as the action's name.
 * - Leave Is Generic Input Action ticked in any Common Input Metadata given to one: unticked, Common UI sends its key to Enhanced Input
 *   instead, and the widget's action never runs.
 * - A widget's actions only run while the input mode is Menu or Game And Menu: Common UI ignores them while it's Game.
 * - A Hold trigger on one makes it a hold: its key has to be held for the trigger's Hold Time Threshold before it runs. Put it on the input
 *   action itself: a trigger on a mapping in the context isn't read. Hold And Release is a trigger of its own, and isn't a hold here.
 * ModularUI.Input.Status, in the console, lists each local player's actions that take input now, with their keys.
 */
namespace ModularUI
{
	/** Whether Common UI binds Enhanced Input actions: Enable Enhanced Input Support, in Project Settings > Game > Common Input Settings. */
	MODULARUI_API bool IsEnhancedInputSupportEnabled();

	/** How long the input action's key has to be held before it runs: the Hold Time Threshold of a Hold trigger on it, or 0 without one. */
	MODULARUI_API float GetHoldTime(const UInputAction* InputAction);

	/**
	 * Whether a key belongs to the input method: a gamepad's own keys for Gamepad, the keyboard's and the mouse's for Mouse And Keyboard, and
	 * none for Touch, which Common UI asks for no keys.
	 */
	MODULARUI_API bool IsKeyForInputType(const FKey& Key, ECommonInputType InputType);

	/** The first of the keys that belongs to the input method, as Is Key For Input Type decides. An invalid key when none does, as for Touch. */
	MODULARUI_API FKey FindKeyForInputType(TConstArrayView<FKey> Keys, ECommonInputType InputType);

	/**
	 * The key Back shows as its icon for the input method instead of Back's own key: the first key in Back Icon Keys, in Project Settings >
	 * Plugins > Modular UI, that belongs to the input method. An invalid key when none does, so Back's own key shows.
	 */
	MODULARUI_API FKey GetBackIconKey(ECommonInputType InputType);

	/** Whether the input action is Common UI's Back: its Enhanced Input Back Action, while Enhanced Input support is on. */
	MODULARUI_API bool IsBackAction(const UInputAction* InputAction);

	/** The icon the platform's Common Input controller data has for the key, for the device in use. False when it has none for it. */
	MODULARUI_API bool GetKeyIcon(const UCommonInputSubsystem& CommonInput, const FKey& Key, FSlateBrush& OutIcon);

	/**
	 * The key that shows for the input action, on the device the player is using: the first one they have for it, or for Common UI's Back,
	 * the key Get Back Icon Key finds, where the controller data has an icon for it. An invalid key when there's no icon to show: with no key
	 * for the device, on a touch screen, and for a key the controller data has no icon for.
	 */
	MODULARUI_API FKey FindKeyToShow(const ULocalPlayer* LocalPlayer, const UInputAction* InputAction);

	/** A key mapped to an input action, and what the action gets from it while it's fully pressed, such as (0, 1, 0) for forward, where that's known. */
	struct FMappedKey
	{
		FKey Key;
		TOptional<FVector> Value;
	};

	/**
	 * Which of the keys an input action has on one device show, and in what order. An action that's only pressed or not shows its first key.
	 * One with a value shows a key for each way the value goes, the first mapped for it: up, left, down, right, then forward and back along Z,
	 * such as W, A, S and D, or for a single axis, both its ways in the order they're mapped. A stick, or the mouse, mapped first shows alone,
	 * as it goes every way. Without the keys' Values, they show in the order they're mapped, at most two for each axis.
	 */
	MODULARUI_API TArray<FKey> PickKeysToShow(TConstArrayView<FMappedKey> Keys, EInputActionValueType ValueType);

	/**
	 * Every key that shows for the input action, on the device the player is using: those Pick Keys To Show picks which have an icon. Which
	 * way each goes comes from its mapping's modifiers, known for mappings players can rebind, and for any in a context registered with
	 * Enhanced Input's user settings.
	 */
	MODULARUI_API TArray<FKey> FindKeysToShow(const ULocalPlayer* LocalPlayer, const UInputAction* InputAction);

	/**
	 * When the player last used the input action, in their world's Real Time Seconds: the last frame its triggers were met, so one with a
	 * Hold trigger counts once its key has been held. Below 0 when they haven't.
	 */
	MODULARUI_API float GetLastUsedTime(const ULocalPlayer* LocalPlayer, const UInputAction* InputAction);

	/**
	 * Binding arguments for the input action, named in action bars by its Description. They run On Execute Action as soon as the key is
	 * pressed, even for an action with a Hold trigger: bind with Register Input Action for that to hold. Only bind them while Is Enhanced
	 * Input Support Enabled, which Register Input Action sees to by itself: Common UI crashes on an input action otherwise.
	 */
	MODULARUI_API FBindUIActionArgs MakeBindArgs(const UInputAction* InputAction, bool bShouldDisplayInActionBar, const FSimpleDelegate& OnExecuteAction);

	/**
	 * Binds the input action through Register, a widget's own Register UI Action Binding, such as
	 * [this](const FBindUIActionArgs& Args) { return RegisterUIActionBinding(Args); }. With a Hold trigger on the action, On Execute Action
	 * runs once its key has been held for the trigger's Hold Time Threshold: letting go first cancels, and meanwhile the binding's hold
	 * progress goes to whatever shows it, such as an action bar button's On Action Progress. Owner is the widget binding it. Nothing is bound
	 * for a null action, or while Common UI's Enhanced Input support is off. Logs a warning when that is off, when Common UI doesn't bind the
	 * action, such as one bound twice on one widget, and when an action shown in action bars has no Description.
	 */
	MODULARUI_API FUIActionBindingHandle RegisterInputAction(TFunctionRef<FUIActionBindingHandle(const FBindUIActionArgs&)> Register, const UWidget& Owner,
		const UInputAction* InputAction, bool bShouldDisplayInActionBar, const FSimpleDelegate& OnExecuteAction);

	/**
	 * Common UI's Accept as an Enhanced Input action: the Enhanced Input Click Action of the project's Common UI Input Data, while Enhanced
	 * Input support is on. Null when Accept is the Default Click Action row instead.
	 */
	MODULARUI_API const UInputAction* GetAcceptInputAction();

	/** Whether the project has an Accept to bind: an Enhanced Input Click Action, or a Default Click Action row, in its Common UI Input Data. */
	MODULARUI_API bool HasAcceptAction();

	/**
	 * Binding arguments for Common UI's Accept: its Enhanced Input Click Action, or else its Default Click Action row, as the project's Common
	 * UI Input Data gives it. Accept stays Common UI's, so its keys are set there, once.
	 */
	MODULARUI_API FBindUIActionArgs MakeAcceptBindArgs(bool bShouldDisplayInActionBar, const FSimpleDelegate& OnExecuteAction);

	/**
	 * How long after a widget opens a left double-click on it is taken for the second click of the click that opened it, in seconds: Windows'
	 * default double-click time.
	 */
	inline constexpr double OpeningDoubleClickTime = 0.5;

	/**
	 * Whether a Modular Activatable Widget keeps a double-click on it from everything on it: a left double-click less than Opening Double Click
	 * Time after it opened, the second click of the click that opened it, which would otherwise press whatever opened under the cursor. Seconds
	 * Since Opened is how long ago it opened.
	 */
	MODULARUI_API bool ShouldKeepDoubleClick(double SecondsSinceOpened, bool bLeftButton);

	/**
	 * Whether a menu that opened Frames Open frames ago still waits for Common UI to give it the input, so presses are kept from what's under it:
	 * until it takes input, and for a few frames at most, as a menu opened under another gets none while that one is open.
	 */
	MODULARUI_API bool ShouldMenuAwaitInput(bool bTakingInput, uint64 FramesOpen);

	/**
	 * Whether an action bar shows what's bound now, having waited on changes to it: once nothing has changed for Settle Time, and at the
	 * latest twice Settle Time after the first change it waited on, so changes that keep coming, each soon after the last, never keep it
	 * waiting. Times are in seconds.
	 */
	MODULARUI_API bool HasActionBarSettled(double Now, double FirstChangeTime, double LastChangeTime, float SettleTime);

	/**
	 * How long an action bar goes on showing its screen's own actions once the screen is activated, should Common UI not route the screen's
	 * input, such as for a screen opened under a dialog, in seconds.
	 */
	inline constexpr double ActionBarRoutingWaitTime = 1.0;

	/** How long an action bar waits for the screen it's on to be activated, such as while its layer's own transition runs, in seconds. */
	inline constexpr double ActionBarActivationWaitTime = 5.0;

	/**
	 * Whether an action bar built on a screen goes on showing that screen's own actions, rather than those Common UI lists. Common UI only
	 * routes a screen's input once the screen is activated and has been drawn, so until then it still lists what was open before. The bar
	 * waits until Common UI lists the screen's actions, bRouted, and no longer than Action Bar Routing Wait Time once the screen is activated,
	 * nor once a screen that was activated no longer is, as it closed first, nor longer than Action Bar Activation Wait Time for a screen
	 * that isn't activated. Times are in seconds.
	 */
	MODULARUI_API bool ShouldActionBarAwaitScreen(bool bRouted, bool bActivated, bool bWasActivated, double SecondsSinceBuilt, double SecondsSinceActivated);
}
