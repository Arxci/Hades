#include "ModularUINavigationState.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"

BEGIN_DEFINE_SPEC(FModularUINavigationSpec, "ModularUI.Navigation", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
	FModularNavigationState State;

	static FString InputName(EModularNavigationInput Input)
	{
		switch (Input)
		{
		case EModularNavigationInput::Keys:
			return TEXT("Keys");
		case EModularNavigationInput::Gamepad:
			return TEXT("Gamepad");
		default:
			return TEXT("Pointer");
		}
	}

	/** An arrow key in a menu, with the cursor resting at Rest, its first press answered. */
	void StepWithKeys(const FVector2D& Rest)
	{
		State.RestCursorAt(Rest);
		State.OnKeyboardKey(/*bNavigationKey*/ true, /*bMenuInput*/ true, /*bRepeat*/ false, /*bDragDropping*/ false);
		State.ConsumeFirstPress();
	}
END_DEFINE_SPEC(FModularUINavigationSpec)

void FModularUINavigationSpec::Define()
{
	BeforeEach([this]()
	{
		State = FModularNavigationState();
	});

	It("starts pointing", [this]()
	{
		TestEqual(TEXT("Input"), InputName(State.GetInput()), FString(TEXT("Pointer")));
		TestTrue(TEXT("Pointing"), State.IsPointing());
		TestFalse(TEXT("Stepping"), State.IsStepping());
	});

	Describe("The mouse", [this]()
	{
		It("points once it moves two pixels from where the cursor rests, while the mouse and keyboard are in use", [this]()
		{
			StepWithKeys(FVector2D(100.0, 100.0));
			TestFalse(TEXT("One pixel each way, as a cursor moved onto a widget can land"), State.OnPointerMoved(FVector2D(101.0, 101.0), true));
			TestEqual(TEXT("Still stepping"), InputName(State.GetInput()), FString(TEXT("Keys")));
			TestTrue(TEXT("Two pixels"), State.OnPointerMoved(FVector2D(102.0, 100.0), true));
			TestEqual(TEXT("Pointing"), InputName(State.GetInput()), FString(TEXT("Pointer")));
		});

		It("never points as Common UI moves its gamepad cursor, which only moves where the cursor rests", [this]()
		{
			State.OnGamepadInputMethod();
			TestFalse(TEXT("Common UI moving its cursor onto focus"), State.OnPointerMoved(FVector2D(400.0, 300.0), false));
			TestEqual(TEXT("Still on the gamepad"), InputName(State.GetInput()), FString(TEXT("Gamepad")));
			TestTrue(TEXT("Resting where Common UI put it"), State.GetCursorRest().Equals(FVector2D(400.0, 300.0)));
			TestFalse(TEXT("The player's mouse, one pixel from there"), State.OnPointerMoved(FVector2D(401.0, 300.0), true));
			TestTrue(TEXT("Two pixels from there"), State.OnPointerMoved(FVector2D(402.0, 300.0), true));
			TestEqual(TEXT("Pointing"), InputName(State.GetInput()), FString(TEXT("Pointer")));
		});

		It("never points as the engine places the cursor, as a menu opens from play, once the rest is re-based there", [this]()
		{
			// The cursor subsystem re-bases the rest where the engine put the cursor, on the tick menu input starts and the next.
			StepWithKeys(FVector2D(100.0, 100.0));
			State.RestCursorAt(FVector2D(640.0, 360.0));
			TestFalse(TEXT("The engine's placement reaching Slate"), State.OnPointerMoved(FVector2D(640.0, 360.0), true));
			TestEqual(TEXT("Still stepping"), InputName(State.GetInput()), FString(TEXT("Keys")));
			TestTrue(TEXT("The player moving it two pixels from there"), State.OnPointerMoved(FVector2D(642.0, 360.0), true));
			TestEqual(TEXT("Pointing"), InputName(State.GetInput()), FString(TEXT("Pointer")));
		});

		It("points at nothing where the engine put the cursor, until it has moved two pixels from there", [this]()
		{
			State.OnPointerMoved(FVector2D(100.0, 100.0), true);
			TestFalse(TEXT("Where the player moved it"), State.IsCursorAsPlaced());
			State.OnCursorPlaced(FVector2D(640.0, 360.0));
			TestTrue(TEXT("Where the engine put it"), State.IsCursorAsPlaced());
			State.OnPointerMoved(FVector2D(640.0, 360.0), true);
			TestTrue(TEXT("As Slate hears of that as a move"), State.IsCursorAsPlaced());
			State.OnPointerPressed(FVector2D(640.0, 360.0), false);
			TestTrue(TEXT("As the player clicks there"), State.IsCursorAsPlaced());
			State.OnPointerMoved(FVector2D(641.0, 361.0), true);
			TestTrue(TEXT("One pixel each way"), State.IsCursorAsPlaced());
			State.OnPointerMoved(FVector2D(642.0, 360.0), true);
			TestFalse(TEXT("Two pixels"), State.IsCursorAsPlaced());
			State.OnPointerMoved(FVector2D(640.0, 360.0), true);
			TestFalse(TEXT("Back where the engine put it"), State.IsCursorAsPlaced());
		});

		It("isn't where the engine put it any more once the cursor goes onto the highlight, as the keys or a gamepad step", [this]()
		{
			State.OnCursorPlaced(FVector2D(640.0, 360.0));
			State.RestCursorAt(FVector2D(100.0, 100.0));
			TestFalse(TEXT("The keys"), State.IsCursorAsPlaced());
			State.OnCursorPlaced(FVector2D(640.0, 360.0));
			State.OnPointerMoved(FVector2D(100.0, 100.0), /*bMouseAndKeyboard*/ false);
			TestFalse(TEXT("A gamepad"), State.IsCursorAsPlaced());
		});

		It("points with a press, but not with a gamepad's simulated click", [this]()
		{
			StepWithKeys(FVector2D(100.0, 100.0));
			TestFalse(TEXT("Common UI's click for a gamepad's Accept"), State.OnPointerPressed(FVector2D(100.0, 100.0), true));
			TestEqual(TEXT("Still stepping"), InputName(State.GetInput()), FString(TEXT("Keys")));
			TestTrue(TEXT("A click"), State.OnPointerPressed(FVector2D(100.0, 100.0), false));
			TestEqual(TEXT("Pointing"), InputName(State.GetInput()), FString(TEXT("Pointer")));
		});

		It("points with the wheel while the mouse and keyboard are in use", [this]()
		{
			StepWithKeys(FVector2D(100.0, 100.0));
			TestFalse(TEXT("Without the mouse and keyboard in use"), State.OnWheel(FVector2D(100.0, 100.0), false));
			TestTrue(TEXT("The wheel"), State.OnWheel(FVector2D(100.0, 100.0), true));
			TestEqual(TEXT("Pointing"), InputName(State.GetInput()), FString(TEXT("Pointer")));
		});
	});

	Describe("The keys", [this]()
	{
		It("step with an arrow key or Tab while a menu takes input, and not without one", [this]()
		{
			TestFalse(TEXT("In play"), State.OnKeyboardKey(true, false, false, false));
			TestEqual(TEXT("Still pointing"), InputName(State.GetInput()), FString(TEXT("Pointer")));
			TestFalse(TEXT("No first press in play"), State.IsFirstPressPending());
			TestTrue(TEXT("In a menu"), State.OnKeyboardKey(true, true, false, false));
			TestEqual(TEXT("Stepping with the keys"), InputName(State.GetInput()), FString(TEXT("Keys")));
		});

		It("never step with a shortcut key, such as I or Escape", [this]()
		{
			TestFalse(TEXT("A shortcut key in a menu"), State.OnKeyboardKey(false, true, false, false));
			TestEqual(TEXT("Still pointing"), InputName(State.GetInput()), FString(TEXT("Pointer")));
		});

		It("keep the player stepping after a gamepad, whatever the key", [this]()
		{
			State.OnGamepadDirection(false);
			State.EndFrame();
			TestTrue(TEXT("A shortcut key after the gamepad, in play"), State.OnKeyboardKey(false, false, false, false));
			TestEqual(TEXT("Stepping with the keys"), InputName(State.GetInput()), FString(TEXT("Keys")));
			TestFalse(TEXT("No first press, as the player was stepping already"), State.IsFirstPressPending());
		});
	});

	Describe("A gamepad", [this]()
	{
		It("steps with a direction", [this]()
		{
			TestTrue(TEXT("A D-pad press, or the stick past the threshold"), State.OnGamepadDirection(false));
			TestEqual(TEXT("Stepping with the gamepad"), InputName(State.GetInput()), FString(TEXT("Gamepad")));
			TestTrue(TEXT("Stepping"), State.IsStepping());
		});

		It("steps as Common Input switches to it, such as for a face button", [this]()
		{
			TestTrue(TEXT("Common Input switching"), State.OnGamepadInputMethod());
			TestEqual(TEXT("Stepping with the gamepad"), InputName(State.GetInput()), FString(TEXT("Gamepad")));
			TestFalse(TEXT("No first press without a direction"), State.IsFirstPressPending());
		});

		It("takes over from the keys without a first press", [this]()
		{
			StepWithKeys(FVector2D(100.0, 100.0));
			TestTrue(TEXT("A direction after the keys"), State.OnGamepadDirection(false));
			TestEqual(TEXT("Stepping with the gamepad"), InputName(State.GetInput()), FString(TEXT("Gamepad")));
			TestFalse(TEXT("No first press, as the player was stepping already"), State.IsFirstPressPending());
		});
	});

	Describe("Leaving menus", [this]()
	{
		It("turns the keys back into pointing as gameplay takes the cursor back", [this]()
		{
			StepWithKeys(FVector2D(100.0, 100.0));
			TestTrue(TEXT("The game viewport captured the mouse"), State.OnViewportCapturedCursor());
			TestEqual(TEXT("Pointing"), InputName(State.GetInput()), FString(TEXT("Pointer")));
		});

		It("leaves a gamepad stepping, as Common Input decides it", [this]()
		{
			State.OnGamepadDirection(false);
			TestFalse(TEXT("The game viewport captured the mouse"), State.OnViewportCapturedCursor());
			TestEqual(TEXT("Still on the gamepad"), InputName(State.GetInput()), FString(TEXT("Gamepad")));
		});

		It("changes nothing while pointing", [this]()
		{
			TestFalse(TEXT("The game viewport captured the mouse"), State.OnViewportCapturedCursor());
			TestEqual(TEXT("Still pointing"), InputName(State.GetInput()), FString(TEXT("Pointer")));
		});
	});

	Describe("The first press", [this]()
	{
		It("is the navigation press that leaves pointing, answered once", [this]()
		{
			State.OnKeyboardKey(true, true, false, false);
			TestTrue(TEXT("Waiting"), State.IsFirstPressPending());
			TestTrue(TEXT("Answered"), State.ConsumeFirstPress());
			TestFalse(TEXT("Answered once only"), State.ConsumeFirstPress());
		});

		It("isn't a held key repeating, nor a press once stepping", [this]()
		{
			TestTrue(TEXT("A held key repeating, from pointing"), State.OnKeyboardKey(true, true, true, false));
			TestEqual(TEXT("Stepping with the keys"), InputName(State.GetInput()), FString(TEXT("Keys")));
			TestFalse(TEXT("No first press for a repeat"), State.IsFirstPressPending());
			State.OnKeyboardKey(true, true, false, false);
			TestFalse(TEXT("No first press once stepping"), State.IsFirstPressPending());
		});

		It("is a gamepad direction that leaves pointing, also when Common Input switched to the gamepad first", [this]()
		{
			// Common Input sees the D-pad press before Modular UI does, and switches as it goes down.
			State.OnGamepadInputMethod();
			TestFalse(TEXT("Nothing yet"), State.IsFirstPressPending());
			State.OnGamepadDirection(false);
			TestTrue(TEXT("The direction that switched it"), State.IsFirstPressPending());
			State.ConsumeFirstPress();
			State.OnGamepadDirection(false);
			TestFalse(TEXT("The stick's other axis in the same frame"), State.IsFirstPressPending());
		});

		It("isn't a direction after Common Input switched to the gamepad in an earlier frame", [this]()
		{
			State.OnGamepadInputMethod();
			State.EndFrame();
			State.OnGamepadDirection(false);
			TestFalse(TEXT("A later direction"), State.IsFirstPressPending());
		});

		It("is over at the end of its frame, and as the player points again", [this]()
		{
			State.OnKeyboardKey(true, true, false, false);
			State.EndFrame();
			TestFalse(TEXT("After its frame"), State.IsFirstPressPending());

			State.SetInput(EModularNavigationInput::Pointer);
			State.OnKeyboardKey(true, true, false, false);
			State.OnPointerPressed(FVector2D(0.0, 0.0), false);
			TestFalse(TEXT("After a click"), State.IsFirstPressPending());
		});
	});

	Describe("A drag and drop with the mouse", [this]()
	{
		It("changes nothing for the navigation keys and the stick, so they never move it", [this]()
		{
			TestFalse(TEXT("An arrow key"), State.OnKeyboardKey(true, true, false, true));
			TestFalse(TEXT("A gamepad direction"), State.OnGamepadDirection(true));
			TestEqual(TEXT("Still pointing"), InputName(State.GetInput()), FString(TEXT("Pointer")));
			TestFalse(TEXT("No first press"), State.IsFirstPressPending());
		});
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS
