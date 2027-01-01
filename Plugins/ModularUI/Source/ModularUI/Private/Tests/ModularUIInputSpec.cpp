#include "ModularUIDragPresses.h"
#include "ModularUIHoldTimer.h"
#include "ModularUIInput.h"
#include "Widgets/ModularKeyCapture.h"
#include "Widgets/ModularPromptTypes.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "CommonInputSettings.h"
#include "CommonInputTypeEnum.h"
#include "Components/Border.h"
#include "ICommonInputModule.h"
#include "InputAction.h"
#include "InputTriggers.h"
#include "Misc/AutomationTest.h"
#include "UObject/Package.h"
#include "UObject/StrongObjectPtr.h"
#include "UObject/UnrealType.h"

BEGIN_DEFINE_SPEC(FModularUIInputSpec, "ModularUI.Input", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
	TStrongObjectPtr<UInputAction> Action;
	FModularUIHoldTimer Timer;

	/** Gives the action a trigger of the class, and returns it. */
	template <typename TriggerType>
	TriggerType* AddTrigger()
	{
		TriggerType* Trigger = NewObject<TriggerType>(Action.Get());
		Action->Triggers.Add(Trigger);
		return Trigger;
	}

	static FString StepName(FModularUIHoldTimer::EStep Step)
	{
		switch (Step)
		{
		case FModularUIHoldTimer::EStep::Holding:
			return TEXT("Holding");
		case FModularUIHoldTimer::EStep::Completed:
			return TEXT("Completed");
		case FModularUIHoldTimer::EStep::Cancelled:
			return TEXT("Cancelled");
		default:
			return TEXT("None");
		}
	}

	static FString ConfirmStyleName(EModularConfirmStyle Style)
	{
		return Style == EModularConfirmStyle::Hold ? TEXT("Hold") : TEXT("Prompt");
	}

	static FString ResultName(EModularKeyCaptureResult Result)
	{
		switch (Result)
		{
		case EModularKeyCaptureResult::Bind:
			return TEXT("Bind");
		case EModularKeyCaptureResult::Cancel:
			return TEXT("Cancel");
		default:
			return TEXT("Ignore");
		}
	}

	/** Moves the hold on to Time, in seconds, and names what came of it, with its progress in Out Progress. */
	FString AdvanceTo(double Time, float& OutProgress)
	{
		return StepName(Timer.Advance(Time, OutProgress));
	}

	/** The mouse buttons down, as Slate holds them. */
	static TSet<FKey> Held(std::initializer_list<FKey> Buttons)
	{
		TSet<FKey> Down;
		for (const FKey& Button : Buttons)
		{
			Down.Add(Button);
		}
		return Down;
	}
END_DEFINE_SPEC(FModularUIInputSpec)

void FModularUIInputSpec::Define()
{
	BeforeEach([this]()
	{
		Action.Reset(NewObject<UInputAction>(GetTransientPackage()));
		Timer = FModularUIHoldTimer();
	});

	AfterEach([this]()
	{
		Action.Reset();
	});

	Describe("Hold time", [this]()
	{
		It("is the Hold Time Threshold of a Hold trigger on the input action", [this]()
		{
			AddTrigger<UInputTriggerPressed>();
			AddTrigger<UInputTriggerHold>()->HoldTimeThreshold = 0.8f;
			TestEqual(TEXT("The Hold trigger's threshold"), ModularUI::GetHoldTime(Action.Get()), 0.8f, 0.001f);
		});

		It("is 0 without a Hold trigger, for Hold And Release, and for no input action", [this]()
		{
			TestEqual(TEXT("No triggers"), ModularUI::GetHoldTime(Action.Get()), 0.0f, 0.001f);
			AddTrigger<UInputTriggerPressed>();
			TestEqual(TEXT("A Pressed trigger"), ModularUI::GetHoldTime(Action.Get()), 0.0f, 0.001f);
			AddTrigger<UInputTriggerHoldAndRelease>()->HoldTimeThreshold = 0.8f;
			TestEqual(TEXT("A Hold And Release trigger"), ModularUI::GetHoldTime(Action.Get()), 0.0f, 0.001f);
			TestEqual(TEXT("No input action"), ModularUI::GetHoldTime(nullptr), 0.0f, 0.001f);
		});
	});

	Describe("Binding arguments", [this]()
	{
		It("name the action by its Description, show it as asked, and run what they're given", [this]()
		{
			Action->ActionDescription = NSLOCTEXT("ModularUIInputSpec", "Organize", "Organize");
			bool bRan = false;
			const FBindUIActionArgs Args = ModularUI::MakeBindArgs(Action.Get(), false, FSimpleDelegate::CreateLambda([&bRan]() { bRan = true; }));
			TestTrue(TEXT("Binds the input action"), Args.InputAction.Get() == Action.Get());
			TestEqual(TEXT("Named by its Description"), Args.OverrideDisplayName.ToString(), FString(TEXT("Organize")));
			TestFalse(TEXT("Not shown in action bars"), Args.bDisplayInActionBar);

			Args.OnExecuteAction.ExecuteIfBound();
			TestTrue(TEXT("Runs what it was given"), bRan);
		});

		It("leave the name to Common UI without a Description", [this]()
		{
			const FBindUIActionArgs Args = ModularUI::MakeBindArgs(Action.Get(), true, FSimpleDelegate());
			TestTrue(TEXT("No name of its own"), Args.OverrideDisplayName.IsEmpty());
			TestTrue(TEXT("Shown in action bars"), Args.bDisplayInActionBar);
		});

		It("bind nothing for no input action", [this]()
		{
			TStrongObjectPtr<UBorder> Owner(NewObject<UBorder>(GetTransientPackage()));
			bool bRegistered = false;
			const FUIActionBindingHandle Handle = ModularUI::RegisterInputAction([&bRegistered](const FBindUIActionArgs&)
			{
				bRegistered = true;
				return FUIActionBindingHandle();
			}, *Owner, nullptr, true, FSimpleDelegate());
			TestFalse(TEXT("Nothing is registered"), bRegistered);
			TestFalse(TEXT("The handle binds nothing"), Handle.IsValid());
		});

		It("bind an input action only while Common UI takes them, as it crashes on one otherwise", [this]()
		{
			// The project's settings say so, and Common UI keeps the first answer it gets, so a run of the tests sees one or the other.
			const bool bTaken = ModularUI::IsEnhancedInputSupportEnabled();
			if (bTaken)
			{
				AddExpectedMessagePlain(TEXT("Common UI didn't bind"), ELogVerbosity::Warning, EAutomationExpectedMessageFlags::Contains, 1);
			}
			TStrongObjectPtr<UBorder> Owner(NewObject<UBorder>(GetTransientPackage()));
			bool bRegistered = false;
			ModularUI::RegisterInputAction([&bRegistered](const FBindUIActionArgs&)
			{
				bRegistered = true;
				return FUIActionBindingHandle();
			}, *Owner, Action.Get(), false, FSimpleDelegate());
			TestEqual(TEXT("Whether it's registered"), bRegistered, bTaken);
		});
	});

	Describe("Common Input's data", [this]()
	{
		It("is there in the editor before a game is played, as compiling a menu asks it for the project's Accept action", [this]()
		{
			// Making a player loads it, too, so this one can only tell on its own, or before any test that makes one.
			const UCommonInputSettings& Settings = ICommonInputModule::GetSettings();
			const FSoftClassProperty* Wanted = FindFProperty<FSoftClassProperty>(UCommonInputSettings::StaticClass(), TEXT("InputData"));
			const FClassProperty* Loaded = FindFProperty<FClassProperty>(UCommonInputSettings::StaticClass(), TEXT("InputDataClass"));
			if (TestNotNull(TEXT("The setting"), Wanted) && TestNotNull(TEXT("What's loaded of it"), Loaded))
			{
				TestEqual(TEXT("Whether it's loaded"), Loaded->GetObjectPropertyValue_InContainer(&Settings) != nullptr, !Wanted->GetPropertyValue_InContainer(&Settings).IsNull());
			}
		});
	});

	Describe("Input methods", [this]()
	{
		It("give the keyboard's and mouse's keys to Mouse And Keyboard, a gamepad's to Gamepad, and none to Touch", [this]()
		{
			TestTrue(TEXT("A key on Mouse And Keyboard"), ModularUI::IsKeyForInputType(EKeys::R, ECommonInputType::MouseAndKeyboard));
			TestTrue(TEXT("A mouse button on Mouse And Keyboard"), ModularUI::IsKeyForInputType(EKeys::RightMouseButton, ECommonInputType::MouseAndKeyboard));
			TestFalse(TEXT("A key on Gamepad"), ModularUI::IsKeyForInputType(EKeys::R, ECommonInputType::Gamepad));
			TestTrue(TEXT("A face button on Gamepad"), ModularUI::IsKeyForInputType(EKeys::Gamepad_FaceButton_Bottom, ECommonInputType::Gamepad));
			TestFalse(TEXT("A face button on Mouse And Keyboard"), ModularUI::IsKeyForInputType(EKeys::Gamepad_FaceButton_Bottom, ECommonInputType::MouseAndKeyboard));
			TestFalse(TEXT("A key on Touch"), ModularUI::IsKeyForInputType(EKeys::R, ECommonInputType::Touch));
			TestFalse(TEXT("A touch on Mouse And Keyboard"), ModularUI::IsKeyForInputType(EKeys::TouchKeys[ETouchIndex::Touch1], ECommonInputType::MouseAndKeyboard));
			TestFalse(TEXT("No key"), ModularUI::IsKeyForInputType(FKey(), ECommonInputType::MouseAndKeyboard));
		});

		It("find the first of the keys that belongs to the input method, and none for Touch or when none does", [this]()
		{
			const TArray<FKey> Keys = { EKeys::TouchKeys[ETouchIndex::Touch1], EKeys::Gamepad_FaceButton_Right, EKeys::RightMouseButton, EKeys::Escape, EKeys::Gamepad_Special_Left };
			const TArray<FKey> GamepadKeys = { EKeys::Gamepad_FaceButton_Right };
			const TArray<FKey> NoKeys;
			TestEqual(TEXT("The first keyboard or mouse key, for Mouse And Keyboard"), ModularUI::FindKeyForInputType(Keys, ECommonInputType::MouseAndKeyboard).ToString(), EKeys::RightMouseButton.ToString());
			TestEqual(TEXT("The first gamepad key, for Gamepad"), ModularUI::FindKeyForInputType(Keys, ECommonInputType::Gamepad).ToString(), EKeys::Gamepad_FaceButton_Right.ToString());
			TestFalse(TEXT("None for Touch"), ModularUI::FindKeyForInputType(Keys, ECommonInputType::Touch).IsValid());
			TestFalse(TEXT("None for Mouse And Keyboard among gamepad keys"), ModularUI::FindKeyForInputType(GamepadKeys, ECommonInputType::MouseAndKeyboard).IsValid());
			TestFalse(TEXT("None from no keys"), ModularUI::FindKeyForInputType(NoKeys, ECommonInputType::Gamepad).IsValid());
		});
	});

	Describe("Holds", [this]()
	{
		It("complete once the key has been held for the hold time, timed from its press", [this]()
		{
			Timer.Press(EKeys::E, 10.0);
			TestTrue(TEXT("Starts"), Timer.Start({ EKeys::E }, 1.0f));

			float Progress = 0.0f;
			TestEqual(TEXT("Holding a quarter second after the press"), AdvanceTo(10.25, Progress), FString(TEXT("Holding")));
			TestEqual(TEXT("A quarter of the way"), Progress, 0.25f, 0.001f);
			TestEqual(TEXT("Held long enough"), AdvanceTo(11.0, Progress), FString(TEXT("Completed")));
			TestEqual(TEXT("All the way"), Progress, 1.0f, 0.001f);
			TestFalse(TEXT("Over"), Timer.IsHolding());
			TestEqual(TEXT("Nothing more to move on"), AdvanceTo(11.5, Progress), FString(TEXT("None")));
		});

		It("cancel at 0 when the key is let go first", [this]()
		{
			float Progress = 0.0f;
			Timer.Press(EKeys::E, 0.0);
			Timer.Start({ EKeys::E }, 1.0f);
			AdvanceTo(0.5, Progress);
			Timer.Release(EKeys::E, 0.6);
			TestEqual(TEXT("Let go"), AdvanceTo(0.7, Progress), FString(TEXT("Cancelled")));
			TestEqual(TEXT("Empty at once"), Progress, 0.0f, 0.001f);
			TestFalse(TEXT("Over"), Timer.IsHolding());
		});

		It("count only the time the key was down when it was let go between two updates", [this]()
		{
			float Progress = 0.0f;
			Timer.Press(EKeys::E, 0.0);
			Timer.Start({ EKeys::E }, 1.0f);
			AdvanceTo(0.9, Progress);
			Timer.Release(EKeys::E, 1.05);
			TestEqual(TEXT("Let go after the hold time"), AdvanceTo(1.2, Progress), FString(TEXT("Completed")));

			Timer.Press(EKeys::E, 2.0);
			Timer.Start({ EKeys::E }, 1.0f);
			AdvanceTo(2.9, Progress);
			Timer.Release(EKeys::E, 2.95);
			TestEqual(TEXT("Let go just short of the hold time"), AdvanceTo(3.2, Progress), FString(TEXT("Cancelled")));
		});

		It("don't start without one of their keys down", [this]()
		{
			TestFalse(TEXT("Nothing down, such as for a click on an action bar button"), Timer.Start({ EKeys::E }, 1.0f));
			Timer.Press(EKeys::F, 0.0);
			TestFalse(TEXT("Another key down"), Timer.Start({ EKeys::E }, 1.0f));
			TestFalse(TEXT("Not holding"), Timer.IsHolding());
		});

		It("hold once per press, and again on the next press", [this]()
		{
			float Progress = 0.0f;
			Timer.Press(EKeys::E, 0.0);
			TestTrue(TEXT("The press starts a hold"), Timer.Start({ EKeys::E }, 1.0f));
			TestFalse(TEXT("Starting again while it holds does nothing"), Timer.Start({ EKeys::E }, 1.0f));
			AdvanceTo(0.5, Progress);
			TestEqual(TEXT("Still timed from the press"), Progress, 0.5f, 0.001f);
			AdvanceTo(1.0, Progress);
			TestFalse(TEXT("The same press, still down, doesn't hold again"), Timer.Start({ EKeys::E }, 1.0f));

			Timer.Release(EKeys::E, 1.5);
			Timer.Press(EKeys::E, 2.0);
			TestTrue(TEXT("The next press holds"), Timer.Start({ EKeys::E }, 1.0f));
			AdvanceTo(2.5, Progress);
			TestEqual(TEXT("Timed from the next press"), Progress, 0.5f, 0.001f);
		});

		It("don't hold again for a press whose hold was cancelled", [this]()
		{
			Timer.Press(EKeys::E, 0.0);
			Timer.Start({ EKeys::E }, 1.0f);
			Timer.Cancel();
			TestFalse(TEXT("Cancelled"), Timer.IsHolding());
			TestFalse(TEXT("The same press doesn't start it again"), Timer.Start({ EKeys::E }, 1.0f));
		});

		It("keep holding while another of their keys is down", [this]()
		{
			float Progress = 0.0f;
			Timer.Press(EKeys::E, 0.0);
			Timer.Press(EKeys::Gamepad_FaceButton_Left, 0.2);
			Timer.Start({ EKeys::E, EKeys::Gamepad_FaceButton_Left }, 1.0f);
			Timer.Release(EKeys::E, 0.5);
			TestEqual(TEXT("Still holding"), AdvanceTo(0.6, Progress), FString(TEXT("Holding")));
			TestEqual(TEXT("Timed from the earliest press"), Progress, 0.6f, 0.001f);
			TestEqual(TEXT("Held long enough"), AdvanceTo(1.0, Progress), FString(TEXT("Completed")));
		});

		It("cancel when only keys that aren't theirs are still down", [this]()
		{
			float Progress = 0.0f;
			Timer.Press(EKeys::E, 0.0);
			Timer.Press(EKeys::F, 0.1);
			Timer.Start({ EKeys::E }, 1.0f);
			Timer.Release(EKeys::E, 0.3);
			TestEqual(TEXT("Let go"), AdvanceTo(0.4, Progress), FString(TEXT("Cancelled")));
			TestTrue(TEXT("The other key is still down"), Timer.HasKeysDown());
		});

		It("cancel when every key is let go at once, such as when the game loses focus", [this]()
		{
			float Progress = 0.0f;
			Timer.Press(EKeys::E, 0.0);
			Timer.Start({ EKeys::E }, 1.0f);
			Timer.ReleaseAll(0.5);
			TestFalse(TEXT("Nothing down"), Timer.HasKeysDown());
			TestEqual(TEXT("Let go"), AdvanceTo(0.6, Progress), FString(TEXT("Cancelled")));
		});

		It("cancel the hold in progress when another press starts one", [this]()
		{
			float Progress = 0.0f;
			Timer.Press(EKeys::E, 0.0);
			Timer.Start({ EKeys::E }, 1.0f);
			Timer.Press(EKeys::F, 0.3);
			TestTrue(TEXT("The new press starts its hold"), Timer.Start({ EKeys::F }, 1.0f));
			AdvanceTo(0.5, Progress);
			TestEqual(TEXT("Timed from the new press"), Progress, 0.2f, 0.001f);
		});

		It("complete on the first update when they take no time", [this]()
		{
			float Progress = 0.0f;
			Timer.Press(EKeys::E, 0.0);
			Timer.Start({ EKeys::E }, 0.0f);
			TestEqual(TEXT("Done at once"), AdvanceTo(0.0, Progress), FString(TEXT("Completed")));
			TestEqual(TEXT("All the way"), Progress, 1.0f, 0.001f);
		});

		It("time a key pressed again while down from its first press", [this]()
		{
			float Progress = 0.0f;
			Timer.Press(EKeys::E, 0.0);
			Timer.Press(EKeys::E, 0.5);
			Timer.Start({ EKeys::E }, 1.0f);
			AdvanceTo(0.5, Progress);
			TestEqual(TEXT("From the first press"), Progress, 0.5f, 0.001f);
		});
	});

	Describe("Waiting for a key to bind", [this]()
	{
		It("stops on a Cancel Key, whichever device the list is for", [this]()
		{
			const TArray<FKey> CancelKeys = { EKeys::Escape, EKeys::Gamepad_Special_Right };
			const TArray<FKey> NoKeys;
			TestEqual(TEXT("Escape, for keyboard and mouse"), ResultName(ModularUI::ClassifyCapturedKey(EKeys::Escape, false, CancelKeys, NoKeys, false)), FString(TEXT("Cancel")));
			TestEqual(TEXT("Escape, for gamepad"), ResultName(ModularUI::ClassifyCapturedKey(EKeys::Escape, true, CancelKeys, NoKeys, false)), FString(TEXT("Cancel")));
			TestEqual(TEXT("Start, for keyboard and mouse"), ResultName(ModularUI::ClassifyCapturedKey(EKeys::Gamepad_Special_Right, false, CancelKeys, NoKeys, false)), FString(TEXT("Cancel")));
		});

		It("binds a key of the list's device, and ignores the other device's", [this]()
		{
			const TArray<FKey> NoKeys;
			TestEqual(TEXT("A key, for keyboard and mouse"), ResultName(ModularUI::ClassifyCapturedKey(EKeys::R, false, NoKeys, NoKeys, false)), FString(TEXT("Bind")));
			TestEqual(TEXT("A key, for gamepad"), ResultName(ModularUI::ClassifyCapturedKey(EKeys::R, true, NoKeys, NoKeys, false)), FString(TEXT("Ignore")));
			TestEqual(TEXT("A face button, for gamepad"), ResultName(ModularUI::ClassifyCapturedKey(EKeys::Gamepad_FaceButton_Bottom, true, NoKeys, NoKeys, false)), FString(TEXT("Bind")));
			TestEqual(TEXT("A face button, for keyboard and mouse"), ResultName(ModularUI::ClassifyCapturedKey(EKeys::Gamepad_FaceButton_Bottom, false, NoKeys, NoKeys, false)), FString(TEXT("Ignore")));
		});

		It("ignores Reserved Keys, touches, no key, and mouse buttons unless they're allowed", [this]()
		{
			const TArray<FKey> NoKeys;
			const TArray<FKey> ReservedKeys = { EKeys::F1 };
			TestEqual(TEXT("A reserved key"), ResultName(ModularUI::ClassifyCapturedKey(EKeys::F1, false, NoKeys, ReservedKeys, false)), FString(TEXT("Ignore")));
			TestEqual(TEXT("A touch"), ResultName(ModularUI::ClassifyCapturedKey(EKeys::TouchKeys[ETouchIndex::Touch1], false, NoKeys, NoKeys, true)), FString(TEXT("Ignore")));
			TestEqual(TEXT("No key"), ResultName(ModularUI::ClassifyCapturedKey(FKey(), false, NoKeys, NoKeys, true)), FString(TEXT("Ignore")));
			TestEqual(TEXT("A mouse button, not allowed"), ResultName(ModularUI::ClassifyCapturedKey(EKeys::LeftMouseButton, false, NoKeys, NoKeys, false)), FString(TEXT("Ignore")));
			TestEqual(TEXT("A mouse button, allowed"), ResultName(ModularUI::ClassifyCapturedKey(EKeys::LeftMouseButton, false, NoKeys, NoKeys, true)), FString(TEXT("Bind")));
		});
	});

	Describe("A double-click on a widget that just opened", [this]()
	{
		It("is kept from what's on it while it's the second click of the click that opened it", [this]()
		{
			TestTrue(TEXT("At once"), ModularUI::ShouldKeepDoubleClick(0.0, /*bLeftButton*/ true));
			TestTrue(TEXT("Just before half a second"), ModularUI::ShouldKeepDoubleClick(0.49, true));
		});

		It("reaches what's on it from half a second after it opened", [this]()
		{
			TestFalse(TEXT("Half a second"), ModularUI::ShouldKeepDoubleClick(ModularUI::OpeningDoubleClickTime, true));
			TestFalse(TEXT("A second"), ModularUI::ShouldKeepDoubleClick(1.0, true));
		});

		It("lets a quick second press of another mouse button through, such as an Extra Back Key going Back again", [this]()
		{
			TestFalse(TEXT("Not the left button"), ModularUI::ShouldKeepDoubleClick(0.1, /*bLeftButton*/ false));
		});
	});

	Describe("A menu that has just opened", [this]()
	{
		It("waits for the input for a few frames at most, so a press meanwhile never reaches what's under it", [this]()
		{
			TestTrue(TEXT("In the frame it opened in"), ModularUI::ShouldMenuAwaitInput(/*bTakingInput*/ false, /*FramesOpen*/ 0));
			TestTrue(TEXT("Five frames later"), ModularUI::ShouldMenuAwaitInput(false, 5));
			TestFalse(TEXT("Six frames later, such as when it opened under another menu"), ModularUI::ShouldMenuAwaitInput(false, 6));
			TestFalse(TEXT("As soon as it has the input"), ModularUI::ShouldMenuAwaitInput(true, 1));
		});
	});

	Describe("A prompt's answers waiting for the pointer", [this]()
	{
		It("wait until the pointer has moved 2 pixels from where it was as the prompt opened", [this]()
		{
			FModularPromptPressWait Wait;
			TestFalse(TEXT("Not waiting before the prompt opens"), Wait.IsWaiting());
			Wait.Start(FVector2D(100.0, 100.0));
			TestTrue(TEXT("Waiting as it opens"), Wait.IsWaiting());
			Wait.OnPointerAt(FVector2D(100.0, 100.0));
			TestTrue(TEXT("Still, such as content changing under it"), Wait.IsWaiting());
			Wait.OnPointerAt(FVector2D(101.0, 101.0));
			TestTrue(TEXT("One pixel each way"), Wait.IsWaiting());
			Wait.OnPointerAt(FVector2D(102.0, 100.0));
			TestFalse(TEXT("Two pixels"), Wait.IsWaiting());
		});

		It("wait on while the pointer is where the engine put it, such as in the middle of the screen as the prompt opened from play", [this]()
		{
			FModularPromptPressWait Wait;
			Wait.Start(FVector2D(100.0, 100.0));
			Wait.OnPointerAt(FVector2D(640.0, 360.0), /*bAsPlaced*/ true);
			TestTrue(TEXT("Where the engine put it"), Wait.IsWaiting());
			Wait.OnPointerAt(FVector2D(642.0, 360.0), /*bAsPlaced*/ false);
			TestFalse(TEXT("Once the player has moved it"), Wait.IsWaiting());
		});

		It("stay ready once the pointer has moved, even back to where it was", [this]()
		{
			FModularPromptPressWait Wait;
			Wait.Start(FVector2D(100.0, 100.0));
			Wait.OnPointerAt(FVector2D(100.0, 103.0));
			Wait.OnPointerAt(FVector2D(100.0, 100.0));
			TestFalse(TEXT("Back where it was"), Wait.IsWaiting());
		});

		It("wait again from where the pointer is as the next prompt opens, and not once the prompt closes", [this]()
		{
			FModularPromptPressWait Wait;
			Wait.Start(FVector2D(100.0, 100.0));
			Wait.OnPointerAt(FVector2D(110.0, 100.0));
			Wait.Start(FVector2D(110.0, 100.0));
			TestTrue(TEXT("The next prompt"), Wait.IsWaiting());
			Wait.Stop();
			TestFalse(TEXT("Closed"), Wait.IsWaiting());
		});
	});

	Describe("Confirm style", [this]()
	{
		It("is the entry's own, or the menu's for Menu Default", [this]()
		{
			TestEqual(TEXT("Menu Default, in a Prompt menu"), ConfirmStyleName(ModularUI::ResolveConfirmStyle(EModularEntryConfirmStyle::MenuDefault, EModularConfirmStyle::Prompt)), FString(TEXT("Prompt")));
			TestEqual(TEXT("Menu Default, in a Hold menu"), ConfirmStyleName(ModularUI::ResolveConfirmStyle(EModularEntryConfirmStyle::MenuDefault, EModularConfirmStyle::Hold)), FString(TEXT("Hold")));
			TestEqual(TEXT("Hold, in a Prompt menu"), ConfirmStyleName(ModularUI::ResolveConfirmStyle(EModularEntryConfirmStyle::Hold, EModularConfirmStyle::Prompt)), FString(TEXT("Hold")));
			TestEqual(TEXT("Prompt, in a Hold menu"), ConfirmStyleName(ModularUI::ResolveConfirmStyle(EModularEntryConfirmStyle::Prompt, EModularConfirmStyle::Hold)), FString(TEXT("Prompt")));
		});

		It("holds only for a yes or no, never for a count to choose", [this]()
		{
			TestTrue(TEXT("A yes or no, held"), ModularUI::ConfirmsByHold(EModularPromptKind::Confirm, EModularEntryConfirmStyle::Hold, EModularConfirmStyle::Prompt));
			TestTrue(TEXT("A yes or no, in a Hold menu"), ModularUI::ConfirmsByHold(EModularPromptKind::Confirm, EModularEntryConfirmStyle::MenuDefault, EModularConfirmStyle::Hold));
			TestFalse(TEXT("A yes or no, prompted"), ModularUI::ConfirmsByHold(EModularPromptKind::Confirm, EModularEntryConfirmStyle::Prompt, EModularConfirmStyle::Hold));
			TestFalse(TEXT("A count, held"), ModularUI::ConfirmsByHold(EModularPromptKind::Quantity, EModularEntryConfirmStyle::Hold, EModularConfirmStyle::Hold));
		});
	});

	Describe("Mouse presses during a drag and drop", [this]()
	{
		const FKey Left = EKeys::LeftMouseButton;
		const FKey Right = EKeys::RightMouseButton;
		const FKey Thumb = EKeys::ThumbMouseButton;

		It("take a press of another button, and its release, while the drag held with a button goes on", [this, Left, Right]()
		{
			FModularUIDragPresses Presses;
			TestFalse(TEXT("The left press that starts the drag"), Presses.OnPress(Left, /*bDragging*/ false, Held({ Left }), /*bMayTake*/ true));
			Presses.OnTick(/*bDragging*/ true, Held({ Left }));
			TestTrue(TEXT("A right press during the drag"), Presses.OnPress(Right, true, Held({ Left, Right }), true));
			TestTrue(TEXT("Its release"), Presses.OnRelease(Right, true, Held({ Left }), true));
			TestFalse(TEXT("The left release, which drops"), Presses.OnRelease(Left, true, Held({}), true));
		});

		It("take a quick second press, which comes as a double-click, as the first", [this, Left, Right]()
		{
			FModularUIDragPresses Presses;
			Presses.OnTick(true, Held({ Left }));
			TestTrue(TEXT("The first press"), Presses.OnPress(Right, true, Held({ Left, Right }), true));
			TestTrue(TEXT("The first release"), Presses.OnRelease(Right, true, Held({ Left }), true));
			TestTrue(TEXT("The second press"), Presses.OnPress(Right, true, Held({ Left, Right }), true));
			TestTrue(TEXT("The second release"), Presses.OnRelease(Right, true, Held({ Left }), true));
		});

		It("leave the drag's own buttons to Slate, even pressed again after Slate forgot them", [this, Left, Right]()
		{
			FModularUIDragPresses Presses;
			Presses.OnTick(true, Held({ Left }));
			Presses.OnTick(true, Held({}));
			TestFalse(TEXT("The left button pressed again"), Presses.OnPress(Left, true, Held({ Left }), true));
			TestFalse(TEXT("Its release, which drops"), Presses.OnRelease(Left, true, Held({}), true));

			FModularUIDragPresses FirstSeenAtPress;
			TestTrue(TEXT("A right press as the drag is first seen"), FirstSeenAtPress.OnPress(Right, true, Held({ Left, Right }), true));
			TestFalse(TEXT("The left release, the drag's own, which drops"), FirstSeenAtPress.OnRelease(Left, true, Held({ Right }), true));
		});

		It("take nothing without a drag, where a press may not be taken, or during a drag with no button held", [this, Left, Right]()
		{
			FModularUIDragPresses NoDrag;
			TestFalse(TEXT("A press with no drag"), NoDrag.OnPress(Right, false, Held({ Right }), true));
			TestFalse(TEXT("Its release"), NoDrag.OnRelease(Right, false, Held({}), true));

			FModularUIDragPresses NotTaken;
			NotTaken.OnTick(true, Held({ Left }));
			TestFalse(TEXT("A press that may not be taken, such as outside menus"), NotTaken.OnPress(Right, true, Held({ Left, Right }), false));
			TestFalse(TEXT("Its release"), NotTaken.OnRelease(Right, true, Held({ Left }), true));

			FModularUIDragPresses NothingHeld;
			NothingHeld.OnTick(true, Held({}));
			TestFalse(TEXT("A press during a drag dropped with a click"), NothingHeld.OnPress(Right, true, Held({ Right }), true));
			TestFalse(TEXT("Its release"), NothingHeld.OnRelease(Right, true, Held({}), true));
		});

		It("let a release through once the drag is over, and leave a button still held to the next drag", [this, Left, Right]()
		{
			FModularUIDragPresses Presses;
			Presses.OnTick(true, Held({ Left }));
			TestTrue(TEXT("A right press during the drag"), Presses.OnPress(Right, true, Held({ Left, Right }), true));
			TestFalse(TEXT("The left release, which drops"), Presses.OnRelease(Left, true, Held({ Right }), true));
			Presses.OnTick(false, Held({ Right }));
			TestFalse(TEXT("The next left press, before its drag starts"), Presses.OnPress(Left, false, Held({ Left, Right }), true));
			Presses.OnTick(true, Held({ Left, Right }));
			TestFalse(TEXT("The right release, one of the next drag's own buttons, which drops"), Presses.OnRelease(Right, true, Held({ Left }), true));
		});

		It("take the release of a thumb button whose press Common UI took as a key, unless it's one of the drag's own", [this, Left, Right, Thumb]()
		{
			FModularUIDragPresses Presses;
			Presses.OnTick(true, Held({ Left }));
			TestTrue(TEXT("A thumb release whose press wasn't seen"), Presses.OnRelease(Thumb, true, Held({ Left }), true));
			TestFalse(TEXT("One that may not be taken, such as outside menus"), Presses.OnRelease(EKeys::ThumbMouseButton2, true, Held({ Left }), false));
			TestFalse(TEXT("A right release whose press wasn't seen"), Presses.OnRelease(Right, true, Held({ Left }), true));

			FModularUIDragPresses HeldAsDragStarted;
			HeldAsDragStarted.OnTick(true, Held({ Left, Thumb }));
			TestFalse(TEXT("A thumb button held as the drag started"), HeldAsDragStarted.OnRelease(Thumb, true, Held({ Left }), true));

			FModularUIDragPresses FirstSeenAtRelease;
			TestFalse(TEXT("A thumb button held as the drag is first seen, at its release"), FirstSeenAtRelease.OnRelease(Thumb, true, Held({ Left }), true));
		});

		It("count the mouse's buttons other than the left, right and middle ones as thumb buttons", [this, Left, Right, Thumb]()
		{
			TestTrue(TEXT("Thumb Mouse Button"), FModularUIDragPresses::IsThumbButton(Thumb));
			TestTrue(TEXT("Thumb Mouse Button 2"), FModularUIDragPresses::IsThumbButton(EKeys::ThumbMouseButton2));
			TestFalse(TEXT("Left"), FModularUIDragPresses::IsThumbButton(Left));
			TestFalse(TEXT("Right"), FModularUIDragPresses::IsThumbButton(Right));
			TestFalse(TEXT("Middle"), FModularUIDragPresses::IsThumbButton(EKeys::MiddleMouseButton));
			TestFalse(TEXT("A keyboard key"), FModularUIDragPresses::IsThumbButton(EKeys::E));
			TestFalse(TEXT("No key"), FModularUIDragPresses::IsThumbButton(FKey()));
		});
	});

	Describe("An action bar waiting on changes to what's bound", [this]()
	{
		It("shows them once nothing has changed for Settle Time", [this]()
		{
			TestFalse(TEXT("Just changed"), ModularUI::HasActionBarSettled(10.0, 10.0, 10.0, 0.05f));
			TestFalse(TEXT("Changed 0.03 seconds ago"), ModularUI::HasActionBarSettled(10.03, 10.0, 10.0, 0.05f));
			TestTrue(TEXT("Changed 0.06 seconds ago"), ModularUI::HasActionBarSettled(10.06, 10.0, 10.0, 0.05f));
		});

		It("shows them twice Settle Time after the first, while they keep coming, each soon after the last", [this]()
		{
			TestFalse(TEXT("Changing for 0.08 seconds, the last 0.01 seconds ago"), ModularUI::HasActionBarSettled(10.08, 10.0, 10.07, 0.05f));
			TestTrue(TEXT("Changing for 0.11 seconds, the last 0.01 seconds ago"), ModularUI::HasActionBarSettled(10.11, 10.0, 10.10, 0.05f));
		});

		It("shows each change on the next frame with a Settle Time of 0", [this]()
		{
			TestTrue(TEXT("Just changed"), ModularUI::HasActionBarSettled(10.0, 10.0, 10.0, 0.0f));
		});
	});

	Describe("An action bar built with its screen", [this]()
	{
		It("shows the screen's own actions until Common UI routes the screen's input", [this]()
		{
			TestTrue(TEXT("Just built, the screen not activated yet"), ModularUI::ShouldActionBarAwaitScreen(false, false, false, 0.0, 0.0));
			TestTrue(TEXT("Not activated yet, as its layer's own transition runs"), ModularUI::ShouldActionBarAwaitScreen(false, false, false, 0.3, 0.0));
			TestTrue(TEXT("Just activated, not routed yet"), ModularUI::ShouldActionBarAwaitScreen(false, true, false, 0.02, 0.0));
			TestTrue(TEXT("Activated a few frames ago, not routed yet"), ModularUI::ShouldActionBarAwaitScreen(false, true, true, 0.1, 0.05));
			TestFalse(TEXT("Routed"), ModularUI::ShouldActionBarAwaitScreen(true, true, true, 0.1, 0.05));
		});

		It("stops waiting for a screen that closed first, that Common UI doesn't route, or that's never activated", [this]()
		{
			TestFalse(TEXT("Activated, then closed"), ModularUI::ShouldActionBarAwaitScreen(false, false, true, 0.5, 0.0));
			TestFalse(TEXT("Activated for longer than the routing wait, such as under a dialog"),
				ModularUI::ShouldActionBarAwaitScreen(false, true, true, 2.0, ModularUI::ActionBarRoutingWaitTime + 0.1));
			TestFalse(TEXT("Not activated for longer than the activation wait"),
				ModularUI::ShouldActionBarAwaitScreen(false, false, false, ModularUI::ActionBarActivationWaitTime + 0.1, 0.0));
		});
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS
