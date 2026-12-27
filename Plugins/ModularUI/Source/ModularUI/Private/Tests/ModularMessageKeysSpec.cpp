#include "Messages/ModularMessageTypes.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "InputAction.h"
#include "InputActionValue.h"
#include "Misc/AutomationTest.h"

#include "ModularUIInput.h"

BEGIN_DEFINE_SPEC(FModularMessageKeysSpec, "ModularUI.MessageKeys", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
	/** A key mapped to an action, and which way it moves the action's value. */
	static ModularUI::FMappedKey Goes(const FKey& Key, double X, double Y = 0.0, double Z = 0.0)
	{
		return { Key, FVector(X, Y, Z) };
	}

	/** A key mapped to an action that Enhanced Input doesn't tell the way of. */
	static ModularUI::FMappedKey GoesSomewhere(const FKey& Key)
	{
		return { Key, TOptional<FVector>() };
	}

	/** The names of the keys that show, in their order, such as "W, A, S, D". */
	static FString GetShown(const TArray<ModularUI::FMappedKey>& Keys, EInputActionValueType ValueType)
	{
		return FString::JoinBy(ModularUI::PickKeysToShow(Keys, ValueType), TEXT(", "), [](const FKey& Key) { return Key.ToString(); });
	}

	/** A key of a message, what it does, and the keys that show for it on the device in use. */
	struct FTestKey
	{
		FString Words;
		TArray<FKey> Shown;
	};

	/** The icons a message has for its keys, in words: | stands for a gap, + for a plus sign. */
	static FString GetIcons(const TArray<FTestKey>& Keys)
	{
		TArray<FModularMessageKey> InputKeys;
		TArray<TArray<FKey>> KeysToShow;
		for (const FTestKey& Key : Keys)
		{
			InputKeys.AddDefaulted_GetRef().Words = FText::FromString(Key.Words);
			KeysToShow.Add(Key.Shown);
		}
		return FString::JoinBy(ModularUI::ArrangeMessageKeys(InputKeys, KeysToShow), TEXT(" "), [](const ModularUI::FMessageKeyIcon& Icon)
		{
			return FString::Printf(TEXT("%s%s%s%s"), Icon.bGap ? TEXT("| ") : TEXT(""), *Icon.Key.ToString(),
				Icon.Words.IsEmpty() ? TEXT("") : *FString::Printf(TEXT(" '%s'"), *Icon.Words.ToString()), Icon.bPlus ? TEXT(" +") : TEXT(""));
		});
	}
END_DEFINE_SPEC(FModularMessageKeysSpec)

void FModularMessageKeysSpec::Define()
{
	Describe("The keys that show for an action", [this]()
	{
		It("are one for each way it goes, in the order up, left, down and right", [this]()
		{
			TestEqual(TEXT("Mapped up, down, left, right"), GetShown({ Goes(EKeys::W, 0.0, 1.0), Goes(EKeys::S, 0.0, -1.0), Goes(EKeys::A, -1.0), Goes(EKeys::D, 1.0) }, EInputActionValueType::Axis2D), FString(TEXT("W, A, S, D")));
			TestEqual(TEXT("With forward and back along Z"), GetShown({ Goes(EKeys::PageDown, 0.0, 0.0, -1.0), Goes(EKeys::PageUp, 0.0, 0.0, 1.0), Goes(EKeys::D, 1.0), Goes(EKeys::W, 0.0, 1.0) }, EInputActionValueType::Axis3D), FString(TEXT("W, D, PageUp, PageDown")));
		});

		It("are only the first for each way", [this]()
		{
			TestEqual(TEXT("With the arrow keys after W, A, S and D"), GetShown({ Goes(EKeys::W, 0.0, 1.0), Goes(EKeys::S, 0.0, -1.0), Goes(EKeys::A, -1.0), Goes(EKeys::D, 1.0),
				Goes(EKeys::Up, 0.0, 1.0), Goes(EKeys::Down, 0.0, -1.0), Goes(EKeys::Left, -1.0), Goes(EKeys::Right, 1.0) }, EInputActionValueType::Axis2D), FString(TEXT("W, A, S, D")));
		});

		It("are a stick alone when it's mapped first, as it goes every way", [this]()
		{
			TestEqual(TEXT("A stick, then the D-pad"), GetShown({ Goes(EKeys::Gamepad_Left2D, 1.0), Goes(EKeys::Gamepad_DPad_Up, 0.0, 1.0), Goes(EKeys::Gamepad_DPad_Down, 0.0, -1.0) }, EInputActionValueType::Axis2D), FString(TEXT("Gamepad_Left2D")));
			TestEqual(TEXT("The mouse"), GetShown({ Goes(EKeys::Mouse2D, 1.0) }, EInputActionValueType::Axis2D), FString(TEXT("Mouse2D")));
		});

		It("leave out a stick mapped after keys", [this]()
		{
			TestEqual(TEXT("Up and down, then a stick"), GetShown({ Goes(EKeys::Gamepad_DPad_Down, 0.0, -1.0), Goes(EKeys::Gamepad_DPad_Up, 0.0, 1.0), Goes(EKeys::Gamepad_Left2D, 1.0) }, EInputActionValueType::Axis2D), FString(TEXT("Gamepad_DPad_Up, Gamepad_DPad_Down")));
		});

		It("keep the order they're mapped in for a single axis", [this]()
		{
			TestEqual(TEXT("E, then Q, then the arrow keys"), GetShown({ Goes(EKeys::E, 1.0), Goes(EKeys::Q, -1.0), Goes(EKeys::Left, -1.0), Goes(EKeys::Right, 1.0) }, EInputActionValueType::Axis1D), FString(TEXT("E, Q")));
		});

		It("are the mouse wheel alone when it's mapped first, as it goes both ways", [this]()
		{
			TestEqual(TEXT("The wheel, then two keys"), GetShown({ Goes(EKeys::MouseWheelAxis, 1.0), Goes(EKeys::PageUp, 1.0), Goes(EKeys::PageDown, -1.0) }, EInputActionValueType::Axis1D), FString(TEXT("MouseWheelAxis")));
		});

		It("are both triggers of a gamepad, as each goes only one way", [this]()
		{
			TestEqual(TEXT("Right, then left"), GetShown({ Goes(EKeys::Gamepad_RightTriggerAxis, 1.0), Goes(EKeys::Gamepad_LeftTriggerAxis, -1.0) }, EInputActionValueType::Axis1D), FString(TEXT("Gamepad_RightTriggerAxis, Gamepad_LeftTriggerAxis")));
		});

		It("are only the first for one that's pressed or not", [this]()
		{
			TestEqual(TEXT("R, then the middle mouse button"), GetShown({ Goes(EKeys::R, 1.0), Goes(EKeys::MiddleMouseButton, 1.0) }, EInputActionValueType::Boolean), FString(TEXT("R")));
		});

		It("are at most two for each axis, in the order they're mapped, when it isn't known which way they go", [this]()
		{
			const TArray<ModularUI::FMappedKey> Keys = { GoesSomewhere(EKeys::W), GoesSomewhere(EKeys::S), GoesSomewhere(EKeys::A), GoesSomewhere(EKeys::D), GoesSomewhere(EKeys::Up) };
			TestEqual(TEXT("Two axes"), GetShown(Keys, EInputActionValueType::Axis2D), FString(TEXT("W, S, A, D")));
			TestEqual(TEXT("One axis"), GetShown(Keys, EInputActionValueType::Axis1D), FString(TEXT("W, S")));
			TestEqual(TEXT("With one that's known"), GetShown({ Goes(EKeys::W, 0.0, 1.0), GoesSomewhere(EKeys::S) }, EInputActionValueType::Axis2D), FString(TEXT("W, S")));
		});

		It("are none without a key", [this]()
		{
			TestEqual(TEXT("Nothing mapped"), GetShown({}, EInputActionValueType::Axis2D), FString());
		});
	});

	Describe("The icons of a message's keys", [this]()
	{
		It("have each its words, and a gap between them", [this]()
		{
			TestEqual(TEXT("Two keys with two meanings"), GetIcons({ { TEXT("Aim"), { EKeys::RightMouseButton } }, { TEXT("Fire"), { EKeys::LeftMouseButton } } }),
				FString(TEXT("RightMouseButton 'Aim' | LeftMouseButton 'Fire'")));
		});

		It("have the words after the last for an action on several keys", [this]()
		{
			TestEqual(TEXT("Move, then jump"), GetIcons({ { TEXT("Move"), { EKeys::W, EKeys::A, EKeys::S, EKeys::D } }, { TEXT("Jump"), { EKeys::SpaceBar } } }),
				FString(TEXT("W A S D 'Move' | SpaceBar 'Jump'")));
		});

		It("have a plus sign between keys pressed together", [this]()
		{
			TestEqual(TEXT("Two together, after another"), GetIcons({ { TEXT("Crouch"), { EKeys::C } }, { FString(), { EKeys::LeftShift } }, { TEXT("Dodge"), { EKeys::SpaceBar } } }),
				FString(TEXT("C 'Crouch' | LeftShift + SpaceBar 'Dodge'")));
			TestEqual(TEXT("An action on several keys and another"), GetIcons({ { FString(), { EKeys::A, EKeys::D } }, { TEXT("Lean"), { EKeys::LeftAlt } } }),
				FString(TEXT("A D + LeftAlt 'Lean'")));
		});

		It("leave out keys pressed together when one of them can't show", [this]()
		{
			TestEqual(TEXT("The first can't"), GetIcons({ { FString(), {} }, { TEXT("Dodge"), { EKeys::SpaceBar } }, { TEXT("Fire"), { EKeys::LeftMouseButton } } }),
				FString(TEXT("LeftMouseButton 'Fire'")));
			TestEqual(TEXT("The second can't"), GetIcons({ { FString(), { EKeys::LeftShift } }, { TEXT("Dodge"), {} } }), FString());
		});

		It("show a last key without words by itself", [this]()
		{
			TestEqual(TEXT("One key"), GetIcons({ { FString(), { EKeys::Tab } } }), FString(TEXT("Tab")));
		});
	});

	Describe("Keys pressed together", [this]()
	{
		It("are each without words and the next, whichever of them is asked about", [this]()
		{
			TArray<FModularMessageKey> Keys;
			for (const TCHAR* Words : { TEXT("Crouch"), TEXT(""), TEXT(""), TEXT("Dodge"), TEXT("") })
			{
				Keys.AddDefaulted_GetRef().Words = FText::FromString(Words);
			}
			const auto GetTogether = [&Keys](int32 Index)
			{
				const TConstArrayView<FModularMessageKey> Together = ModularUI::GetKeysPressedTogether(Keys, Index);
				const int32 First = static_cast<int32>(Together.GetData() - Keys.GetData());
				return FString::Printf(TEXT("%d to %d"), First, First + Together.Num() - 1);
			};
			TestEqual(TEXT("One alone"), GetTogether(0), TEXT("0 to 0"));
			TestEqual(TEXT("The first of three"), GetTogether(1), TEXT("1 to 3"));
			TestEqual(TEXT("The second of three"), GetTogether(2), TEXT("1 to 3"));
			TestEqual(TEXT("The last of three"), GetTogether(3), TEXT("1 to 3"));
			TestEqual(TEXT("The last of all, without words"), GetTogether(4), TEXT("4 to 4"));
		});

		It("were used once each was, a second apart at most", [this]()
		{
			UInputAction* Sprint = NewObject<UInputAction>();
			TArray<FModularMessageKey> Keys;
			Keys.AddDefaulted_GetRef().InputAction = Sprint;
			Keys.AddDefaulted_GetRef().InputAction = NewObject<UInputAction>();
			const auto GetTime = [&Keys, Sprint](float SprintTime, float JumpTime)
			{
				return ModularUI::GetTimeUsedTogether(Keys, [Sprint, SprintTime, JumpTime](const UInputAction* InputAction) { return InputAction == Sprint ? SprintTime : JumpTime; });
			};
			TestEqual(TEXT("Half a second apart"), GetTime(10.0f, 10.5f), 10.0f);
			TestEqual(TEXT("Half a second apart, the other way round"), GetTime(10.5f, 10.0f), 10.0f);
			TestTrue(TEXT("A minute apart, they weren't"), GetTime(10.0f, 70.0f) < 0.0f);
			TestTrue(TEXT("With one of them never used, they weren't"), GetTime(-1.0f, 10.0f) < 0.0f);
			TestTrue(TEXT("With one of them never used as the game begins, they weren't"), GetTime(-1.0f, 0.0f) < 0.0f);
		});
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS
