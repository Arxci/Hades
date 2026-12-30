#pragma once

#include "CoreMinimal.h"

#include "Input/UIActionBindingHandle.h"
#include "Subsystems/LocalPlayerSubsystem.h"

#include "ModularUIHoldSubsystem.generated.h"

class FModularUIHoldProcessor;
class UInputAction;
class UModularActivatableWidget;
class UWidget;


/**
 * Sees one local player's presses before anything else does: it times the holds of Modular UI's input actions with a Hold trigger, decides
 * which presses count as menus open and close, and knows which gamepad the player uses.
 *
 * Holds: Common UI doesn't time them for Enhanced Input actions, so input actions bound with ModularUI::RegisterInputAction hold through this.
 * A hold starts as the action's key goes down and runs the action once the key has been held for the trigger's Hold Time Threshold. Letting
 * go first cancels it, and so does the action no longer taking input meanwhile, such as under a menu that opened over its widget; either way
 * the progress drops to 0 at once. Meanwhile the binding's hold progress, 0 to 1, goes to whatever shows it, such as an action bar button's
 * On Action Progress, as for Common UI's own holds, and a completed hold reports 1 before it drops to 0, so the button can show it finished.
 * Each press holds once. It's timed in real time, so holds work while a menu pauses the game. Only the player's own keys hold: in
 * split-screen, another player's press of the same key doesn't.
 *
 * As a menu opens, Common UI gives it the input a frame or two later, and until then a press would still reach what's under it, and could open
 * a second menu there. So no key or mouse press reaches anything until the menu takes the input.
 *
 * As the last menu closes and the game gets its input back, a key still down does nothing in the game until it's let go, except one of the
 * project's Actions Held Through Menus, which goes on, and one pressed after the menu closed (see Modular UI's settings). As a menu closes over
 * another, the second click of a double-click that closed it presses nothing on the one under it.
 */
UCLASS()
class MODULARUI_API UModularUIHoldSubsystem : public ULocalPlayerSubsystem
{
	GENERATED_BODY()

public:
	/** The subsystem of the widget's owning local player, or null. */
	static UModularUIHoldSubsystem* Get(const UWidget& Widget);

	//~ Begin USubsystem Interface
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;
	//~ End USubsystem Interface

	/**
	 * Holds the input action, whose binding just saw one of its keys go down: On Complete runs once a key the player has mapped to it has been
	 * held for Hold Seconds, unless every such key is let go first, or the binding stops taking input. A press holds once, and a hold of
	 * another press in progress is cancelled. Does nothing unless one of its keys is down, such as for a click on the action's button in an
	 * action bar.
	 */
	void StartHold(const UInputAction& InputAction, FUIActionBindingHandle ActionBinding, float HoldSeconds, const FSimpleDelegate& OnComplete);

	/**
	 * A menu of the player's opened over the game or another menu, as a Modular Activatable Widget says of itself: no press reaches anything
	 * until it takes the input, and for a few frames at most (ModularUI::ShouldMenuAwaitInput).
	 */
	void NoteMenuOpened(const UModularActivatableWidget& Menu);

	/** A menu of the player's closed, as a Modular Activatable Widget says of itself. */
	void NoteMenuClosed();

	/** Whether Menu, which opened, still waits for Common UI to give it the input. */
	bool IsMenuOpening(const UModularActivatableWidget& Menu) const;

	/**
	 * A device was disconnected. Whether it's the gamepad the player pressed something on last, pushing a stick included. It's forgotten with
	 * this, so it's true once, until the player uses it again.
	 */
	bool NoteDeviceDisconnected(FInputDeviceId Device);

private:
	TSharedPtr<FModularUIHoldProcessor> Processor;
};
