#include "ModularUIPresses.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"

BEGIN_DEFINE_SPEC(FModularUIPressesSpec, "ModularUI.Presses", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
	using EPressKind = FModularUIPresses::EPressKind;

	FModularUIPresses Presses;

	/** Presses a key of the player's only device. */
	void Press(const FKey& Key, EPressKind Kind = EPressKind::Key);

	/** Presses a key, and lets go of it. */
	void Tap(const FKey& Key);

	/** A menu opens, and has the input alone. */
	void OpenMenu();

	/** The open menu closes in frame 100. */
	void CloseMenu();

	/** The game gets its input back in frame 101, as Common UI gives it back, with these keys going on. */
	void GiveGameInput(std::initializer_list<FKey> KeysGoingOn = {});

	/** The keys the game gets now, such as "W, SpaceBar". */
	FString TakeKeysForGame(std::initializer_list<FKey> KeysGoingOn = {});
END_DEFINE_SPEC(FModularUIPressesSpec)

void FModularUIPressesSpec::Press(const FKey& Key, EPressKind Kind)
{
	Presses.Press(Key, FInputDeviceId::CreateFromInternalId(0), Kind);
}

void FModularUIPressesSpec::Tap(const FKey& Key)
{
	Press(Key);
	Presses.Release(Key);
}

void FModularUIPressesSpec::OpenMenu()
{
	Presses.OnMenuOpened();
	Presses.OnMenusTakeInput();
}

void FModularUIPressesSpec::CloseMenu()
{
	Presses.OnMenuClosed(100);
}

void FModularUIPressesSpec::GiveGameInput(std::initializer_list<FKey> KeysGoingOn)
{
	Presses.OnGameTakesInput(101, KeysGoingOn);
}

FString FModularUIPressesSpec::TakeKeysForGame(std::initializer_list<FKey> KeysGoingOn)
{
	return FString::JoinBy(Presses.TakeKeysForGame(KeysGoingOn), TEXT(", "), [](const FModularUIPresses::FKeyForGame& Taken) { return Taken.Key.ToString(); });
}

void FModularUIPressesSpec::Define()
{
	BeforeEach([this]()
	{
		Presses = FModularUIPresses();
	});

	Describe("A key still down once the menu has closed", [this]()
	{
		It("does nothing in the game until it's let go, whether it closed the menu or was held before it", [this]()
		{
			Press(EKeys::R);
			OpenMenu();
			Press(EKeys::Escape);
			CloseMenu();
			GiveGameInput();
			TestTrue(TEXT("The key that closed the menu is held back"), Presses.IsHeldBack(EKeys::Escape));
			TestTrue(TEXT("So is one from before the menu"), Presses.IsHeldBack(EKeys::R));
			TestEqual(TEXT("The game gets"), TakeKeysForGame(), TEXT(""));

			Presses.Release(EKeys::Escape);
			TestFalse(TEXT("Let go, it isn't any more"), Presses.IsHeldBack(EKeys::Escape));
			Press(EKeys::Escape);
			TestFalse(TEXT("Nor as it's pressed again"), Presses.IsHeldBack(EKeys::Escape));
			TestTrue(TEXT("The other still is"), Presses.IsHeldBack(EKeys::R));
		});

		It("goes on when it's for something held through menus, such as to walk", [this]()
		{
			Press(EKeys::W);
			OpenMenu();
			Press(EKeys::Escape);
			CloseMenu();
			GiveGameInput({ EKeys::W });
			TestFalse(TEXT("It's held back"), Presses.IsHeldBack(EKeys::W));
			TestEqual(TEXT("The game gets"), TakeKeysForGame({ EKeys::W }), TEXT("W"));
		});

		It("goes on when it was pressed in the menu, such as to walk off as it closes", [this]()
		{
			OpenMenu();
			Press(EKeys::W);
			Press(EKeys::Escape);
			CloseMenu();
			GiveGameInput({ EKeys::W });
			TestEqual(TEXT("The game gets"), TakeKeysForGame({ EKeys::W }), TEXT("W"));
		});

		It("goes on once it's for something held through menus, as a game can map its keys again only later", [this]()
		{
			Press(EKeys::W);
			OpenMenu();
			Press(EKeys::RightMouseButton);
			CloseMenu();
			GiveGameInput();
			TestTrue(TEXT("It's held back at first"), Presses.IsHeldBack(EKeys::W));
			TestTrue(TEXT("It may still go on"), Presses.MayMoreGoOn());
			TestEqual(TEXT("With neither of the two mapped, the game gets"), TakeKeysForGame(), TEXT(""));
			TestEqual(TEXT("With both mapped, it gets"), TakeKeysForGame({ EKeys::W, EKeys::RightMouseButton }), TEXT("W"));
			TestFalse(TEXT("It's still held back"), Presses.IsHeldBack(EKeys::W));
			TestFalse(TEXT("The one that closed the menu may still go on"), Presses.MayMoreGoOn());
			TestEqual(TEXT("After that, the game gets"), TakeKeysForGame({ EKeys::W, EKeys::RightMouseButton }), TEXT(""));
		});

		It("does nothing when it closed the menu, even if it's for something held through menus", [this]()
		{
			OpenMenu();
			Press(EKeys::RightMouseButton);
			CloseMenu();
			GiveGameInput({ EKeys::RightMouseButton });
			TestTrue(TEXT("It's held back"), Presses.IsHeldBack(EKeys::RightMouseButton));
			TestEqual(TEXT("The game gets"), TakeKeysForGame({ EKeys::RightMouseButton }), TEXT(""));
		});

		It("is a gamepad's Accept, and the click Common UI makes of it, when that closed the menu", [this]()
		{
			OpenMenu();
			Press(EKeys::Gamepad_FaceButton_Bottom);
			Press(EKeys::LeftMouseButton, EPressKind::GamepadClick);
			CloseMenu();
			GiveGameInput({ EKeys::Gamepad_FaceButton_Bottom, EKeys::LeftMouseButton });
			TestTrue(TEXT("Accept is held back"), Presses.IsHeldBack(EKeys::Gamepad_FaceButton_Bottom));
			TestTrue(TEXT("So is its click"), Presses.IsHeldBack(EKeys::LeftMouseButton));
		});

		It("is the key of a hold that closed the menu, though it went down long before", [this]()
		{
			OpenMenu();
			Press(EKeys::R);
			Press(EKeys::W);
			Presses.SetActingKeys({ EKeys::R });
			CloseMenu();
			Presses.SetActingKeys({});
			GiveGameInput({ EKeys::R, EKeys::W });
			TestTrue(TEXT("The hold's key is held back"), Presses.IsHeldBack(EKeys::R));
			TestFalse(TEXT("The one pressed last isn't, as it closed nothing"), Presses.IsHeldBack(EKeys::W));
		});

		It("is a gamepad's trigger, both as a button and as an axis", [this]()
		{
			OpenMenu();
			Press(EKeys::Gamepad_RightTrigger);
			Press(EKeys::Gamepad_LeftTrigger);
			Press(EKeys::Gamepad_FaceButton_Right);
			CloseMenu();
			GiveGameInput({ EKeys::Gamepad_LeftTriggerAxis });
			TestTrue(TEXT("The button is held back"), Presses.IsHeldBack(EKeys::Gamepad_RightTrigger));
			TestTrue(TEXT("So is its axis"), Presses.IsHeldBack(EKeys::Gamepad_RightTriggerAxis));
			TestFalse(TEXT("One whose axis goes on isn't"), Presses.IsHeldBack(EKeys::Gamepad_LeftTrigger));
			TestFalse(TEXT("Nor is that axis"), Presses.IsHeldBack(EKeys::Gamepad_LeftTriggerAxis));
		});

		It("counts for nothing once the application has lost the keyboard, as it may have been let go since", [this]()
		{
			Press(EKeys::W);
			OpenMenu();
			Press(EKeys::Escape);
			CloseMenu();
			Presses.ReleaseAll();
			GiveGameInput({ EKeys::W });
			TestFalse(TEXT("Nothing is held back"), Presses.IsHeldBack(EKeys::Escape));
			TestEqual(TEXT("The game gets"), TakeKeysForGame({ EKeys::W }), TEXT(""));
		});
	});

	Describe("A key pressed once the menu has closed", [this]()
	{
		It("reaches the game, even before the game has its input back, and only once", [this]()
		{
			OpenMenu();
			Press(EKeys::Escape);
			CloseMenu();
			Press(EKeys::SpaceBar);
			GiveGameInput();
			TestFalse(TEXT("It's held back"), Presses.IsHeldBack(EKeys::SpaceBar));
			TestEqual(TEXT("The game gets"), TakeKeysForGame(), TEXT("SpaceBar"));
			TestEqual(TEXT("After that, it gets"), TakeKeysForGame(), TEXT(""));
		});

		It("reaches the game when it's let go again by then, too", [this]()
		{
			OpenMenu();
			Tap(EKeys::Escape);
			CloseMenu();
			Tap(EKeys::SpaceBar);
			TestFalse(TEXT("It's still down"), Presses.IsDown(EKeys::SpaceBar));
			GiveGameInput();
			TestEqual(TEXT("The game gets"), TakeKeysForGame(), TEXT("SpaceBar"));
			TestEqual(TEXT("After that, it gets"), TakeKeysForGame(), TEXT(""));
		});

		It("reaches the game as itself when it's a gamepad's Accept, and not as the click Common UI makes of it", [this]()
		{
			OpenMenu();
			Press(EKeys::Gamepad_FaceButton_Right);
			CloseMenu();
			Press(EKeys::Gamepad_FaceButton_Bottom);
			Press(EKeys::LeftMouseButton, EPressKind::GamepadClick);
			GiveGameInput({ EKeys::LeftMouseButton });
			TestEqual(TEXT("The game gets"), TakeKeysForGame({ EKeys::LeftMouseButton }), TEXT("Gamepad_FaceButton_Bottom"));
		});

		It("isn't the click that Slate makes of a finger's touch, which the game gets as a touch", [this]()
		{
			OpenMenu();
			Press(EKeys::Escape);
			CloseMenu();
			Press(EKeys::LeftMouseButton, EPressKind::Touch);
			GiveGameInput({ EKeys::LeftMouseButton });
			TestEqual(TEXT("The game gets"), TakeKeysForGame({ EKeys::LeftMouseButton }), TEXT(""));
		});

		It("is news to the game again once the game was made to forget it, when it's for something held through menus", [this]()
		{
			// Common UI has the game forget its keys at the world's next tick, which only comes once a menu that paused the game has closed.
			OpenMenu();
			Press(EKeys::Escape);
			CloseMenu();
			GiveGameInput({ EKeys::W });
			Press(EKeys::W);
			Press(EKeys::SpaceBar);
			TestEqual(TEXT("The game has them by itself, so it gets"), TakeKeysForGame({ EKeys::W }), TEXT(""));
			Presses.OnGameForgotKeys({ EKeys::W });
			TestEqual(TEXT("Once it forgot them, it gets"), TakeKeysForGame({ EKeys::W }), TEXT("W"));
			TestEqual(TEXT("After that, it gets"), TakeKeysForGame({ EKeys::W }), TEXT(""));
		});

		It("is no news to the game once the game has its input back", [this]()
		{
			OpenMenu();
			Press(EKeys::Escape);
			CloseMenu();
			GiveGameInput();
			Press(EKeys::SpaceBar);
			TestFalse(TEXT("It's held back"), Presses.IsHeldBack(EKeys::SpaceBar));
			TestEqual(TEXT("The game gets"), TakeKeysForGame(), TEXT(""));
		});

		It("does nothing in the game when it was for the menu under the one that closed", [this]()
		{
			OpenMenu();
			Press(EKeys::Escape);
			CloseMenu();
			Press(EKeys::Enter);
			CloseMenu();
			GiveGameInput();
			TestTrue(TEXT("When it closed that one too"), Presses.IsHeldBack(EKeys::Enter));

			OpenMenu();
			Press(EKeys::Escape);
			CloseMenu();
			Press(EKeys::Down);
			Presses.OnGameTakesInput(110, {});
			TestTrue(TEXT("When that one had the input for a while"), Presses.IsHeldBack(EKeys::Down));
		});

		It("does nothing in the game either when it was for that menu and is let go again", [this]()
		{
			OpenMenu();
			Tap(EKeys::Escape);
			CloseMenu();
			Tap(EKeys::Enter);
			CloseMenu();
			GiveGameInput();
			TestEqual(TEXT("When that one closed too, the game gets"), TakeKeysForGame(), TEXT(""));

			OpenMenu();
			Tap(EKeys::Escape);
			CloseMenu();
			Tap(EKeys::Down);
			Presses.OnGameTakesInput(110, {});
			TestEqual(TEXT("When that one had the input for a while, the game gets"), TakeKeysForGame(), TEXT(""));

			OpenMenu();
			Tap(EKeys::Escape);
			CloseMenu();
			Tap(EKeys::I);
			OpenMenu();
			Tap(EKeys::I);
			CloseMenu();
			GiveGameInput();
			TestEqual(TEXT("When it opened another menu, which has closed since, the game gets"), TakeKeysForGame(), TEXT(""));
		});
	});

	Describe("The second click of a click", [this]()
	{
		It("never reaches a menu when the first closed the menu over it", [this]()
		{
			OpenMenu();
			Press(EKeys::LeftMouseButton);
			Presses.Release(EKeys::LeftMouseButton);
			TestFalse(TEXT("Before anything closed, it's a click like any other"), Presses.IsSecondClickOfClose(EKeys::LeftMouseButton));

			// Buttons act as the mouse button comes up.
			CloseMenu();
			TestTrue(TEXT("The button closed its menu, so it's kept from the menu there now"), Presses.IsSecondClickOfClose(EKeys::LeftMouseButton));
			TestFalse(TEXT("Another mouse button's isn't, as only the left one presses buttons"), Presses.IsSecondClickOfClose(EKeys::RightMouseButton));

			Press(EKeys::LeftMouseButton);
			TestFalse(TEXT("The one after it counts again"), Presses.IsSecondClickOfClose(EKeys::LeftMouseButton));
		});

		It("counts in the game, which takes it for a press like any other", [this]()
		{
			OpenMenu();
			Tap(EKeys::LeftMouseButton);
			CloseMenu();
			GiveGameInput();
			TestFalse(TEXT("It's kept"), Presses.IsSecondClickOfClose(EKeys::LeftMouseButton));
		});

		It("counts when the first was beside the menu, meant for what's under it", [this]()
		{
			// Such a press closes the menu as the mouse button goes down.
			OpenMenu();
			Press(EKeys::LeftMouseButton);
			CloseMenu();
			Presses.Release(EKeys::LeftMouseButton);
			TestFalse(TEXT("It's kept"), Presses.IsSecondClickOfClose(EKeys::LeftMouseButton));
		});

		It("is left to the menu that opens in place of the one that closed", [this]()
		{
			OpenMenu();
			Tap(EKeys::LeftMouseButton);
			CloseMenu();
			Presses.OnMenuOpened();
			TestFalse(TEXT("It's kept"), Presses.IsSecondClickOfClose(EKeys::LeftMouseButton));
		});
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS
