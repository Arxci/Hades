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
	 * On, as console menus do: an open menu always has one thing highlighted, with the mouse too, and keeps it while the pointer is over nothing.
	 * Off, as desktop menus do: with the mouse, only what's under the pointer is highlighted. On, every menu also keeps its focus, whatever its
	 * own Keep Focus says; more in Modular UI's README, The highlight.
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
	 * Keys that go Back in menus, besides Common UI's own, such as Right Mouse Button: players can't rebind them, and action bars never show
	 * them. What's under the cursor gets the press first, and a context menu or a prompt goes by its own Right Click. More in Modular UI's
	 * README, The highlight.
	 */
	UPROPERTY(config, EditAnywhere, Category = "Input")
	TArray<FKey> ExtraBackKeys;

	/**
	 * Keys shown as Back's icon in place of Back's own key, such as Right Mouse Button: the first one here that belongs to the device in use. It
	 * only changes the icon, so list keys that do go Back, such as those in Extra Back Keys. It needs a Modular Action Widget in the action bar's
	 * button, and an icon for the key in the controller data; more in Modular UI's README, Action bars.
	 */
	UPROPERTY(config, EditAnywhere, Category = "Input")
	TArray<FKey> BackIconKeys;

	/**
	 * Input actions the player does for as long as a key is held, such as walking, running and aiming: with the key held all through a menu, they
	 * go on in the game as the last menu closes. Every other key still down has to be let go and pressed again first, and so has the key that
	 * closed the menu, even one of these. More in Modular UI's README, Screens.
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
