#pragma once

#include "CoreMinimal.h"

#include "InputCoreTypes.h"


/**
 * Which of a player's presses count once a menu has closed, and where, from the presses it's told about.
 *
 * Keys still down as the game gets its input back: as a menu takes the input, Common UI has the game forget every key, and after that a key
 * still down counts again only as the system repeats it: on Windows only the key pressed last, on a gamepad every button, a quarter of a
 * second after its press. So the key that closed the menu, held a moment too long, would do something in the game, while the one held to walk
 * wouldn't. So the game gets a key pressed once the last menu had closed, even if it's let go again by then, and one held to go on, such as to
 * walk. Any other key still down is held back: it does nothing in the game until it's let go. So does the key whose press closed the menu,
 * whatever else it's for.
 *
 * The second click of a click that closed a menu: Slate sends the second of two quick clicks as a double-click, to whatever is under the
 * cursor by then, such as a button of the menu under the one that closed, which the player never aimed at. So after a click on a button that
 * closed its menu, that one is kept from menus. A press beside a menu closes it as the button goes down, and is meant for what's under it, so
 * the next one counts there. The game gets every one, as a press like any other.
 */
class FModularUIPresses
{
public:
	/** What a press of a key is. */
	enum class EPressKind : uint8
	{
		/** The player's own, of a key or a mouse button. */
		Key,

		/**
		 * The left mouse button, pressed by Common UI for a gamepad's Accept. It comes inside that key's own press, so both are being pressed
		 * then. The game gets the gamepad's key itself.
		 */
		GamepadClick,

		/** The left mouse button, pressed by Slate for a finger. The game gets the touch itself. */
		Touch,
	};

	/** A key that the game gets, and the device it was pressed on. */
	struct FKeyForGame
	{
		FKey Key;
		FInputDeviceId Device = INPUTDEVICEID_NONE;
	};

	/** A key went down on Device. */
	void Press(const FKey& Key, FInputDeviceId Device, EPressKind Kind = EPressKind::Key);

	/** A key came up. */
	void Release(const FKey& Key);

	/** Every key down came up, such as when the application lost focus, as keys let go meanwhile never say so. */
	void ReleaseAll();

	/** These keys, down already, act now, as the keys of a hold do once it completes. Empty for none, such as once this frame's input is over. */
	void SetActingKeys(TConstArrayView<FKey> Keys);

	/** A menu opened, so what's under the cursor may be that menu, which has a rule of its own for the second click of the click that opened it. */
	void OnMenuOpened() { bClickClosedMenu = false; }

	/** A menu closed, in Frame. The key being pressed now, or acting now, is what closed it, so the game never gets that press. */
	void OnMenuClosed(uint64 Frame);

	/** Menus have the input alone from now on. */
	void OnMenusTakeInput();

	/**
	 * The game gets input again, in Frame, alone or with menus: from now on every key still down is held back, unless it was pressed after the
	 * last menu closed, or it's one of Keys Going On, those of the actions that go on through menus.
	 */
	void OnGameTakesInput(uint64 Frame, TConstArrayView<FKey> KeysGoingOn);

	/**
	 * The game was made to forget every key, as Common UI does once menus have taken the input, and after a menu that paused the game only once
	 * that one has closed, and has looked at its keys since. So those of Keys Going On are news to it again, even one pressed since it has the
	 * input back.
	 */
	void OnGameForgotKeys(TConstArrayView<FKey> KeysGoingOn);

	bool IsDown(const FKey& Key) const;

	/** Whether the key, still down, is held back from the game. A gamepad trigger's axis is held back with its button. */
	bool IsHeldBack(const FKey& Key) const;

	/** Whether a key is held back that the game gets after all once it's one of Keys Going On. */
	bool MayMoreGoOn() const;

	/** Whether a double-click of Button is kept, as the second click of the click that closed a menu. Ask before telling it of that press. */
	bool IsSecondClickOfClose(const FKey& Button) const;

	/**
	 * The keys that the game should get now, each once: those pressed after the last menu closed, while the menus still had the input, even
	 * one that isn't down any more, and those of Keys Going On. A key held back becomes one of these as soon as it goes on, as a game may map
	 * its keys again only once it has its input back.
	 */
	TArray<FKeyForGame> TakeKeysForGame(TConstArrayView<FKey> KeysGoingOn);

private:
	struct FKeyDown
	{
		FInputDeviceId Device = INPUTDEVICEID_NONE;

		/** Pressed after a menu closed, with none closing since. */
		bool bAfterClose = false;

		/** Its press closed a menu. */
		bool bClosedMenu = false;

		/** Pressed for a gamepad's key or a finger, which the game gets itself. */
		bool bStandsIn = false;

		bool bHeldBack = false;
		bool bGameHasIt = false;

		/** Let go before the game got it. */
		bool bLetGo = false;

		/** Whether the game may get this press at all. */
		bool IsForGame() const { return !bClosedMenu && !bStandsIn; }
	};

	static bool GoesOn(const FKey& Key, TConstArrayView<FKey> KeysGoingOn);

	/** Drops the keys let go before the game got them, as it won't any more. */
	void DropKeysLetGo();

	/** Every key down now, and those let go that the game still gets. */
	TMap<FKey, FKeyDown> Down;

	/** The keys whose press is being handled now, or that act now. */
	TArray<FKey> Acting;

	bool bMenusHaveInput = false;

	/** The frame the last menu closed in, until the game gets the input, or a menu takes it from the game. */
	TOptional<uint64> ClosedFrame;

	/** A menu closed once the left mouse button's last press was over, such as by the click on one of its buttons, and none has opened since. */
	bool bClickClosedMenu = false;
};
