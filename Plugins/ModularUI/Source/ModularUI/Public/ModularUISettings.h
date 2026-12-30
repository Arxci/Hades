#pragma once

#include "CoreMinimal.h"

#include "Engine/DeveloperSettings.h"
#include "Engine/Scene.h"
#include "InputCoreTypes.h"

#include "ModularUISettings.generated.h"

class UInputAction;
class UModularRootLayout;


/** Project-wide Modular UI settings, under Project Settings > Plugins > Modular UI. Saved to DefaultGame.ini. */
UCLASS(config = Game, defaultconfig, meta = (DisplayName = "Modular UI"))
class MODULARUI_API UModularUISettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	UModularUISettings();

	/** Whether Paused Look changes anything: at least one of its settings is ticked, or it has a blendable such as a post process material. */
	bool HasPausedLook() const;

	/** Whether any navigation setting differs from Unreal's own, so Modular UI sets the navigation up while the game runs. */
	bool ChangesNavigation() const { return !bTabNavigation || !bArrowKeyNavigation || !bSpaceBarAccepts; }

	// Layers
	/**
	 * The widget each local player's UI is laid out in, made and added to their screen once they have a player controller: a Widget
	 * Blueprint whose parent is Modular Root Layout, holding a Common Activatable Widget Stack for each layer, such as Game, Game Menu, Menu
	 * and Modal, each named in its Layers. None makes no root layout, such as when another plugin, like Common Game, makes one; register its
	 * layers with the Modular UI Subsystem's Register Layer, or bind its On Find Layer, so Modular UI can push onto them.
	 */
	UPROPERTY(config, EditAnywhere, Category = "Layers")
	TSoftClassPtr<UModularRootLayout> RootLayoutClass;

	/** The Z Order the root layout is added to the player's screen with. Above whatever else the game adds, so menus cover it. */
	UPROPERTY(config, EditAnywhere, Category = "Layers")
	int32 RootLayoutZOrder = 1000;

	/** The root layout is collapsed while the player's HUD is hidden, such as with the ShowHUD console command or for a cinematic. */
	UPROPERTY(config, EditAnywhere, Category = "Layers")
	bool bHideRootLayoutWithHUD = true;

	// Navigation. Unreal's defaults are all on; turning any off adjusts the navigation setup in place, the project's own, for the keys pressed
	// in the game while it runs, and puts it back after.
	/**
	 * Tab and Shift+Tab step the highlight from widget to widget, as the arrow keys do. Off, the Tab key is free for the game, such as to open
	 * an inventory. With Arrow Key Navigation off too, the keyboard can't move the highlight at all: only the mouse and a gamepad can.
	 */
	UPROPERTY(config, EditAnywhere, Category = "Navigation")
	bool bTabNavigation = true;

	/**
	 * The arrow keys step the highlight from widget to widget. Off, the arrow keys are free for the game, and only Tab, a gamepad and the mouse
	 * move it. With Tab Navigation off too, the keyboard can't move the highlight at all.
	 */
	UPROPERTY(config, EditAnywhere, Category = "Navigation")
	bool bArrowKeyNavigation = true;

	/** The space bar presses the highlighted button, as Enter does. Off, the space bar is free for UI actions bound to it. */
	UPROPERTY(config, EditAnywhere, Category = "Navigation")
	bool bSpaceBarAccepts = true;

	// Highlight
	/**
	 * A menu that takes input always has one highlight, the one thing lit, as console menus keep one: its start as it opens, with the mouse
	 * too; the last thing the player pointed at or stepped to while the pointer is over nothing, such as a gap between buttons; and its
	 * highlight again once a menu or dialog over it closes. Description lines keep describing it, and Accept acts on it. So every menu, with
	 * Input Config Menu or Default, takes back focus it loses to nothing, the game viewport or itself, as its Keep Focus would, whatever Keep
	 * Focus says, and a press on it that nothing uses, such as on its empty space or a gap, leaves focus where it is. Off, as desktop menus
	 * do: while the player points with the mouse, only what's under the pointer is highlighted, so nothing is as a menu opens with the mouse,
	 * or while the pointer is over nothing; then the highlight's look and the description line clear together, and Accept does nothing until
	 * the pointer is on something. Either way, once a menu or dialog over a menu closes while the player points, focus comes back where it
	 * was, then whatever on that menu the still pointer is on takes it, without a sound, as the player pointed there last; over nothing, focus
	 * stays where it came back, lit with this on and unlit with it off. The keys and a gamepad always show it. Modular Buttons show it with
	 * their Highlight Style. First Press Shows Highlight only applies while this is off.
	 */
	UPROPERTY(config, EditAnywhere, Category = "Highlight", meta = (DisplayName = "Always Show Highlight"))
	bool bAlwaysShowHighlight = true;

	/**
	 * The first arrow key, Tab or gamepad direction after the mouse shows the highlight where it is, rather than moving it, when the player
	 * couldn't see it, as the pointer was over nothing. A first press where the highlight already shows, such as on the button under the
	 * pointer, moves at once, as every press after it does. Off, the first press moves at once from where the highlight is. Only while Always
	 * Show Highlight is off: with it on, the highlight always shows, so a first press always moves.
	 */
	UPROPERTY(config, EditAnywhere, Category = "Highlight", meta = (DisplayName = "First Press Shows Highlight", EditCondition = "!bAlwaysShowHighlight", EditConditionHides))
	bool bFirstPressShowsFocus = true;

	// Input
	/**
	 * Keys that go Back on a Modular Activatable Widget that handles Back, besides Common UI's own Back keys, such as Right Mouse Button for a
	 * game where the right mouse button means Back. They go Back where Common UI's Back would: on the widget taking input, never on one under
	 * a menu or dialog. Whatever is under the cursor, or has focus, gets the press first: a widget that uses it, such as a quick slot that
	 * clears on a right-click, still does, and only a press nothing used goes Back. A quick second press goes Back too, and Consume Pointer
	 * Input doesn't stop them. During a drag with the mouse, pressing one goes Back on the menu under the pointer, and letting it go doesn't
	 * end the drag. For a press on a screen's empty space to reach the screen, something there has to take clicks, such as a background
	 * image. Context menus and prompts have a Right Click setting of their own, whose Project Default follows this list. Where no widget
	 * handles Back, such as in gameplay, the keys keep their own use. Back's own keys are Common UI's: its Default Back Action's, fixed in
	 * that data table row, or, while Enhanced Input support is on and an Enhanced Input Back Action is set, the keys Input Mapping Contexts
	 * map to that action. Extra Back Keys are fixed whichever Back is used: they aren't Enhanced Input actions, and they never show in action
	 * bars. Back Icon Keys shows one in Back's place.
	 */
	UPROPERTY(config, EditAnywhere, Category = "Input")
	TArray<FKey> ExtraBackKeys;

	/**
	 * Keys shown as Back's icon instead of Back's own key, in every Modular Action Widget and Modular Input Key Widget that shows Back: the
	 * first key here that belongs to the input method in use. A gamepad key belongs to a gamepad, and any other key but a touch to the mouse
	 * and keyboard. For example, with Right Mouse Button here, Back shows it while the mouse and keyboard are in use, and a gamepad still
	 * shows Back's own key. List only keys that go Back, such as those in Extra Back Keys: this changes Back's icon, not its keys. A key shows
	 * only where the platform's controller data, in Project Settings > Game > Common Input Settings, has an icon for it in its Input Brush
	 * Data Map; without one, Back's own key shows. A Common Action Widget that isn't a Modular Action Widget, such as the one an action bar's
	 * button has by default, keeps showing Back's own key. Empty: Back's own key shows everywhere.
	 */
	UPROPERTY(config, EditAnywhere, Category = "Input")
	TArray<FKey> BackIconKeys;

	/**
	 * What goes on in the game when its key was held all through a menu: the Input Actions of whatever the player does for as long as they
	 * hold a key, such as walking, running and aiming. As the last menu closes, their keys count as pressed again. Every other key still down
	 * then does nothing in the game until it's let go and pressed again, so the key that closed a menu, held a moment too long, never makes the
	 * player duck or fire. That goes for these actions' keys too, when they closed the menu. A key pressed once the menu has closed always
	 * counts, and sticks go on by themselves. Empty: every key waits.
	 */
	UPROPERTY(config, EditAnywhere, Category = "Input")
	TArray<TSoftObjectPtr<UInputAction>> ActionsHeldThroughMenus;

	// Pause
	/**
	 * The look the world fades to while a menu pauses it, such as Color Grading > Global > Saturation at 0 to grey it out. Tick only the
	 * settings it should change. The Pause Subsystem shows it with a post process volume of its own, so nothing needs adding to an actor.
	 * It wins over the levels' post process volumes with a lower Priority, but a camera's own post process settings still win for any
	 * setting they tick.
	 */
	UPROPERTY(config, EditAnywhere, Category = "Pause", meta = (ShowPostProcessCategories))
	FPostProcessSettings PausedLook;

	/** How strongly Paused Look applies once it has faded in. 1 is fully. */
	UPROPERTY(config, EditAnywhere, Category = "Pause", meta = (ClampMin = "0", ClampMax = "1"))
	float PausedLookWeight = 1.0f;

	/** The Priority of the volume showing Paused Look. Keep it above your levels' post process volumes', so the paused look wins over theirs. */
	UPROPERTY(config, EditAnywhere, Category = "Pause")
	float PausedLookPriority = 1000.0f;

	/** How long Paused Look takes to fade in as the world pauses. It runs in real time, as the world is paused meanwhile. */
	UPROPERTY(config, EditAnywhere, Category = "Pause", meta = (ClampMin = "0", Units = "s"))
	float PausedLookFadeInTime = 0.15f;

	/** How long Paused Look takes to fade out as the world starts again. */
	UPROPERTY(config, EditAnywhere, Category = "Pause", meta = (ClampMin = "0", Units = "s"))
	float PausedLookFadeOutTime = 0.2f;
};
