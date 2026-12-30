#include "ModularUIInput.h"

#include "CommonInputBaseTypes.h"
#include "CommonInputSettings.h"
#include "CommonInputSubsystem.h"
#include "CommonInputTypeEnum.h"
#include "CommonUITypes.h"
#include "Components/Widget.h"
#include "Engine/GameInstance.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "EnhancedActionKeyMapping.h"
#include "EnhancedInputSubsystems.h"
#include "EnhancedPlayerInput.h"
#include "HAL/IConsoleManager.h"
#include "ICommonInputModule.h"
#include "Input/CommonUIActionRouterBase.h"
#include "Input/UIActionBinding.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "InputModifiers.h"
#include "InputTriggers.h"
#include "PlayerMappableKeySettings.h"
#include "Styling/SlateBrush.h"
#include "UObject/ObjectKey.h"
#include "UserSettings/EnhancedInputUserSettings.h"

#include "ModularUI.h"
#include "ModularUIHoldSubsystem.h"
#include "ModularUISettings.h"

namespace ModularUI
{
	namespace
	{
		/** True the first time it's asked about the object for this set of warnings, so each warning is logged once per object. */
		bool IsFirstWarningFor(TSet<FObjectKey>& Warned, const UObject* Object)
		{
			bool bAlreadyWarned = false;
			Warned.Add(FObjectKey(Object), &bAlreadyWarned);
			return !bAlreadyWarned;
		}

		void WarnIfEnhancedInputSupportOff()
		{
			static bool bWarned = false;
			if (!bWarned && !IsEnhancedInputSupportEnabled())
			{
				bWarned = true;
				UE_LOG(LogModularUI, Warning, TEXT("[Modular UI] Modular UI binds keys as Enhanced Input actions, and none of them do anything while Enable Enhanced Input Support is off. Turn it on in Project Settings > Game > Common Input Settings."));
			}
		}

		void WarnIfNameless(const UInputAction& InputAction, bool bShouldDisplayInActionBar)
		{
			static TSet<FObjectKey> Warned;
			if (bShouldDisplayInActionBar && InputAction.ActionDescription.IsEmpty() && IsFirstWarningFor(Warned, &InputAction))
			{
				UE_LOG(LogModularUI, Warning, TEXT("[Modular UI] %s shows in action bars without a name. Give it a Description."), *GetPathNameSafe(&InputAction));
			}
		}

		/** Common UI timing a hold of its own for the binding means the key would have to be held for both holds, one after the other. */
		void WarnIfCommonUIHolds(const FUIActionBindingHandle& Handle, const UInputAction& InputAction)
		{
			static TSet<FObjectKey> Warned;
			const TSharedPtr<FUIActionBinding> Binding = FUIActionBinding::FindBinding(Handle);
			if (Binding && Binding->HoldMappings.Num() > 0 && IsFirstWarningFor(Warned, &InputAction))
			{
				UE_LOG(LogModularUI, Warning, TEXT("[Modular UI] Common UI times a hold of its own for %s, as well as Modular UI, so its key has to be held for both, one after the other. This engine version holds Enhanced Input actions itself: see Holds, under Input actions, in Modular UI's guide."),
					*GetPathNameSafe(&InputAction));
			}
		}

		/** The keys mapped for one input method, such as "R, Right Mouse Button", or "none". */
		FString DescribeKeys(const TArray<FKey>& Keys, ECommonInputType InputType)
		{
			TArray<FString> Names;
			for (const FKey& Key : Keys)
			{
				if (IsKeyForInputType(Key, InputType))
				{
					Names.Add(Key.GetDisplayName().ToString());
				}
			}
			return Names.IsEmpty() ? FString(TEXT("none")) : FString::Join(Names, TEXT(", "));
		}

		/** Whether the player can rebind the action: it has Player Mappable Key Settings, and a context mapping it is registered with Enhanced Input's user settings. */
		FString DescribeRebinding(const UInputAction& InputAction, UEnhancedInputUserSettings* UserSettings)
		{
			const UPlayerMappableKeySettings* KeySettings = InputAction.GetPlayerMappableKeySettings();
			if (!KeySettings)
			{
				return TEXT("not rebindable: it has no Player Mappable Key Settings");
			}
			if (!UserSettings)
			{
				return TEXT("not rebindable: Enhanced Input has no user settings, so turn on Enable User Settings");
			}
			for (const auto& Profile : UserSettings->GetAllAvailableKeyProfiles())
			{
				if (Profile.Value && Profile.Value->FindKeyMappingRow(KeySettings->Name))
				{
					return FString::Printf(TEXT("rebindable as %s"), *KeySettings->Name.ToString());
				}
			}
			return FString::Printf(TEXT("not rebindable yet: no context mapping %s is registered with Enhanced Input's user settings"), *KeySettings->Name.ToString());
		}

		void LogInputStatus(UWorld* World)
		{
			const UGameInstance* GameInstance = World ? World->GetGameInstance() : nullptr;
			if (!GameInstance)
			{
				UE_LOG(LogModularUI, Display, TEXT("[Modular UI] No game is running."));
				return;
			}

			UE_LOG(LogModularUI, Display, TEXT("[Modular UI] Common UI's Enhanced Input support is %s."), IsEnhancedInputSupportEnabled() ? TEXT("on") : TEXT("off, so input actions do nothing"));
			for (ULocalPlayer* LocalPlayer : GameInstance->GetLocalPlayers())
			{
				UCommonUIActionRouterBase* Router = LocalPlayer ? LocalPlayer->GetSubsystem<UCommonUIActionRouterBase>() : nullptr;
				if (!Router)
				{
					continue;
				}
				UEnhancedInputLocalPlayerSubsystem* EnhancedInput = LocalPlayer->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>();
				UEnhancedInputUserSettings* UserSettings = EnhancedInput ? EnhancedInput->GetUserSettings() : nullptr;

				const TArray<FUIActionBindingHandle> Bindings = Router->GatherActiveBindings();
				UE_LOG(LogModularUI, Display, TEXT("[Modular UI] %s takes %d actions now:"), *GetNameSafe(LocalPlayer), Bindings.Num());
				for (const FUIActionBindingHandle& Handle : Bindings)
				{
					const TSharedPtr<FUIActionBinding> Binding = FUIActionBinding::FindBinding(Handle);
					if (!Binding)
					{
						continue;
					}

					const FString WidgetName = GetNameSafe(Handle.GetBoundWidget());
					const FString Shown = Binding->bDisplayInActionBar ? FString::Printf(TEXT("shown as \"%s\""), *Handle.GetDisplayName().ToString()) : FString(TEXT("not shown"));
					const UInputAction* InputAction = Binding->InputAction.Get();
					if (!InputAction || !EnhancedInput)
					{
						UE_LOG(LogModularUI, Display, TEXT("    %s on %s: keys from its Common UI data table row or UI action tag; %s"), *Binding->ActionName.ToString(), *WidgetName, *Shown);
						continue;
					}

					const TArray<FKey> Keys = EnhancedInput->QueryKeysMappedToAction(InputAction);
					const float HoldSeconds = GetHoldTime(InputAction);
					const FString Hold = HoldSeconds > 0.0f ? FString::Printf(TEXT("a hold of %.2f s"), HoldSeconds) : FString(TEXT("runs as its key goes down"));
					UE_LOG(LogModularUI, Display, TEXT("    %s on %s: keyboard and mouse %s; gamepad %s; %s; %s; %s"), *InputAction->GetName(), *WidgetName,
						*DescribeKeys(Keys, ECommonInputType::MouseAndKeyboard), *DescribeKeys(Keys, ECommonInputType::Gamepad), *Shown, *Hold,
						*DescribeRebinding(*InputAction, UserSettings));
				}
			}
		}

		UEnhancedInputLocalPlayerSubsystem* GetEnhancedInput(const ULocalPlayer* LocalPlayer)
		{
			return LocalPlayer ? LocalPlayer->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>() : nullptr;
		}

		/** What the action gets from a mapping's key while it's fully pressed, as far as which way it goes: (1, 0, 0), turned and flipped as its modifiers say. */
		FVector GetPressedValue(const FEnhancedActionKeyMapping& Mapping, const UInputAction& InputAction)
		{
			// Only the modifiers that turn or flip a value. The rest don't change which way a key goes, and some keep what they were last given.
			FInputActionValue Value(FVector::ForwardVector);
			const auto Apply = [&Value](const TArray<TObjectPtr<UInputModifier>>& Modifiers)
			{
				for (const UInputModifier* Modifier : Modifiers)
				{
					if (Modifier && (Modifier->IsA<UInputModifierSwizzleAxis>() || Modifier->IsA<UInputModifierNegate>() || Modifier->IsA<UInputModifierScalar>()))
					{
						Value = Modifier->ModifyRaw(nullptr, Value, 0.0f);
					}
				}
			};
			Apply(Mapping.Modifiers);
			Apply(InputAction.Modifiers);
			return Value.Get<FVector>();
		}

		/** Get Pressed Value for each key mapped to the action, as far as Enhanced Input tells: it keeps the mappings in use to itself. */
		TMap<FKey, FVector> GetPressedValues(const UEnhancedInputLocalPlayerSubsystem& EnhancedInput, const UInputAction& InputAction)
		{
			TMap<FKey, FVector> Values;
			const auto Add = [&Values, &InputAction](const FEnhancedActionKeyMapping& Mapping)
			{
				if (Mapping.Action == &InputAction && !Values.Contains(Mapping.Key))
				{
					Values.Add(Mapping.Key, GetPressedValue(Mapping, InputAction));
				}
			};

			// Those players can rebind, with the keys they have now.
			for (const FEnhancedActionKeyMapping& Mapping : EnhancedInput.GetAllPlayerMappableActionKeyMappings())
			{
				Add(Mapping);
			}

			// The rest from the contexts in use, whose keys nothing changes.
			if (const UEnhancedInputUserSettings* UserSettings = EnhancedInput.GetUserSettings())
			{
				const UEnhancedPlayerMappableKeyProfile* Profile = UserSettings->GetActiveKeyProfile();
				const FString ProfileId = Profile ? Profile->GetProfileIdString() : FString();
				for (const UInputMappingContext* Context : UserSettings->GetRegisteredInputMappingContexts())
				{
					if (Context && EnhancedInput.HasMappingContext(Context))
					{
						for (const FEnhancedActionKeyMapping& Mapping : Context->GetMappingsForProfile(ProfileId))
						{
							Add(Mapping);
						}
					}
				}
			}
			return Values;
		}

		/** The ways a value goes, in the order their keys show: up, left, down, right, forward along Z, and back. */
		constexpr int32 NumWays = 6;

		int32 GetWay(const FVector& Value)
		{
			const FVector Size = Value.GetAbs();
			if (Size.Z > Size.X && Size.Z > Size.Y)
			{
				return Value.Z > 0.0 ? 4 : 5;
			}
			if (Size.Y > Size.X)
			{
				return Value.Y > 0.0 ? 0 : 2;
			}
			return Value.X < 0.0 ? 1 : 3;
		}

		int32 GetOppositeWay(int32 Way)
		{
			return Way >= 4 ? 9 - Way : (Way + 2) % 4;
		}

		/** Whether one key goes both ways along its axis, such as the mouse wheel. A trigger is an axis too, and only goes one way. */
		bool GoesBothWays(const FKey& Key)
		{
			return Key.IsAxis1D() && Key != EKeys::Gamepad_LeftTriggerAxis && Key != EKeys::Gamepad_RightTriggerAxis;
		}

		FAutoConsoleCommandWithWorld InputStatusCommand(
			TEXT("ModularUI.Input.Status"),
			TEXT("Logs each local player's UI actions that take input now: the widget that bound each, its keys on keyboard and mouse and on gamepad, its name in action bars, whether it's a hold, and whether players can rebind it."),
			FConsoleCommandWithWorldDelegate::CreateStatic(&LogInputStatus));
	}

	bool IsEnhancedInputSupportEnabled()
	{
		return CommonUI::IsEnhancedInputSupportEnabled();
	}

	float GetHoldTime(const UInputAction* InputAction)
	{
		if (InputAction)
		{
			for (const UInputTrigger* Trigger : InputAction->Triggers)
			{
				if (const UInputTriggerHold* Hold = Cast<UInputTriggerHold>(Trigger))
				{
					return FMath::Max(Hold->HoldTimeThreshold, 0.0f);
				}
			}
		}
		return 0.0f;
	}

	bool IsKeyForInputType(const FKey& Key, ECommonInputType InputType)
	{
		if (!Key.IsValid() || Key.IsTouch() || InputType == ECommonInputType::Touch)
		{
			return false;
		}
		return Key.IsGamepadKey() == (InputType == ECommonInputType::Gamepad);
	}

	FKey FindKeyForInputType(TConstArrayView<FKey> Keys, ECommonInputType InputType)
	{
		for (const FKey& Key : Keys)
		{
			if (IsKeyForInputType(Key, InputType))
			{
				return Key;
			}
		}
		return FKey();
	}

	FKey GetBackIconKey(ECommonInputType InputType)
	{
		return FindKeyForInputType(GetDefault<UModularUISettings>()->BackIconKeys, InputType);
	}

	bool IsBackAction(const UInputAction* InputAction)
	{
		return InputAction && IsEnhancedInputSupportEnabled() && InputAction == ICommonInputModule::GetSettings().GetEnhancedInputBackAction();
	}

	bool GetKeyIcon(const UCommonInputSubsystem& CommonInput, const FKey& Key, FSlateBrush& OutIcon)
	{
		return Key.IsValid() && UCommonInputPlatformSettings::Get()->TryGetInputBrush(OutIcon, Key, CommonInput.GetCurrentInputType(), CommonInput.GetCurrentGamepadName());
	}

	FKey FindKeyToShow(const ULocalPlayer* LocalPlayer, const UInputAction* InputAction)
	{
		const UCommonInputSubsystem* CommonInput = UCommonInputSubsystem::Get(LocalPlayer);
		if (!InputAction || !CommonInput)
		{
			return FKey();
		}
		const ECommonInputType InputType = CommonInput->GetCurrentInputType();
		FSlateBrush Icon;

		// Common UI's Back shows the key Back Icon Keys has for the device in use, such as the right mouse button, where the controller data
		// has an icon for it.
		const FKey BackIconKey = IsBackAction(InputAction) ? GetBackIconKey(InputType) : FKey();
		if (GetKeyIcon(*CommonInput, BackIconKey, Icon))
		{
			return BackIconKey;
		}

		// Otherwise the first key bound for the device in use: a gamepad's own keys, or else the keyboard's and the mouse's. A touch screen
		// has none.
		const UEnhancedInputLocalPlayerSubsystem* EnhancedInput = GetEnhancedInput(LocalPlayer);
		const FKey Key = EnhancedInput ? FindKeyForInputType(EnhancedInput->QueryKeysMappedToAction(InputAction), InputType) : FKey();
		return GetKeyIcon(*CommonInput, Key, Icon) ? Key : FKey();
	}

	TArray<FKey> PickKeysToShow(TConstArrayView<FMappedKey> Keys, EInputActionValueType ValueType)
	{
		TArray<FKey> Picked;
		if (Keys.IsEmpty())
		{
			return Picked;
		}
		if (ValueType == EInputActionValueType::Boolean || Keys[0].Key.IsAxis2D())
		{
			Picked.Add(Keys[0].Key);
			return Picked;
		}

		// Up, left, down and right are only an order for a value with more than one axis: a single axis goes left and right.
		const int32 NumAxes = static_cast<int32>(ValueType);
		const bool bKnown = !Keys.ContainsByPredicate([](const FMappedKey& Mapped) { return !Mapped.Value.IsSet(); });
		FKey ByWay[NumWays];
		uint32 Taken = 0;
		for (const FMappedKey& Mapped : Keys)
		{
			if (Mapped.Key.IsAxis2D())
			{
				continue;
			}
			if (!bKnown)
			{
				if (Picked.Num() < NumAxes * 2)
				{
					Picked.Add(Mapped.Key);
				}
				continue;
			}

			const int32 Way = GetWay(Mapped.Value.GetValue());
			if (Taken & (1u << Way))
			{
				continue;
			}
			Taken |= 1u << Way;
			if (GoesBothWays(Mapped.Key))
			{
				Taken |= 1u << GetOppositeWay(Way);
			}
			ByWay[Way] = Mapped.Key;
			if (NumAxes == 1)
			{
				Picked.Add(Mapped.Key);
			}
		}
		if (bKnown && NumAxes > 1)
		{
			for (const FKey& Key : ByWay)
			{
				if (Key.IsValid())
				{
					Picked.Add(Key);
				}
			}
		}
		return Picked;
	}

	TArray<FKey> FindKeysToShow(const ULocalPlayer* LocalPlayer, const UInputAction* InputAction)
	{
		TArray<FKey> Keys;
		if (!InputAction)
		{
			return Keys;
		}

		// One key for an action that's only pressed or not, and for Back.
		if (InputAction->ValueType == EInputActionValueType::Boolean || IsBackAction(InputAction))
		{
			const FKey Key = FindKeyToShow(LocalPlayer, InputAction);
			if (Key.IsValid())
			{
				Keys.Add(Key);
			}
			return Keys;
		}

		const UCommonInputSubsystem* CommonInput = UCommonInputSubsystem::Get(LocalPlayer);
		const UEnhancedInputLocalPlayerSubsystem* EnhancedInput = GetEnhancedInput(LocalPlayer);
		if (!CommonInput || !EnhancedInput)
		{
			return Keys;
		}
		const TMap<FKey, FVector> Values = GetPressedValues(*EnhancedInput, *InputAction);
		TArray<FMappedKey> Mapped;
		for (const FKey& Key : EnhancedInput->QueryKeysMappedToAction(InputAction))
		{
			if (IsKeyForInputType(Key, CommonInput->GetCurrentInputType()))
			{
				const FVector* Value = Values.Find(Key);
				Mapped.Add({ Key, Value ? TOptional<FVector>(*Value) : TOptional<FVector>() });
			}
		}
		Keys = PickKeysToShow(Mapped, InputAction->ValueType);
		Keys.RemoveAll([CommonInput](const FKey& Key)
		{
			FSlateBrush Icon;
			return !GetKeyIcon(*CommonInput, Key, Icon);
		});
		return Keys;
	}

	float GetLastUsedTime(const ULocalPlayer* LocalPlayer, const UInputAction* InputAction)
	{
		const UEnhancedInputLocalPlayerSubsystem* EnhancedInput = GetEnhancedInput(LocalPlayer);
		const UEnhancedPlayerInput* PlayerInput = EnhancedInput ? EnhancedInput->GetPlayerInput() : nullptr;
		const FInputActionInstance* Instance = PlayerInput && InputAction ? PlayerInput->FindActionInstanceData(InputAction) : nullptr;

		// Enhanced Input starts it at 0.
		return Instance && Instance->GetLastTriggeredWorldTime() > 0.0f ? Instance->GetLastTriggeredWorldTime() : -1.0f;
	}

	FBindUIActionArgs MakeBindArgs(const UInputAction* InputAction, bool bShouldDisplayInActionBar, const FSimpleDelegate& OnExecuteAction)
	{
		FBindUIActionArgs Args(InputAction, bShouldDisplayInActionBar, OnExecuteAction);
		if (InputAction && !InputAction->ActionDescription.IsEmpty())
		{
			Args.OverrideDisplayName = InputAction->ActionDescription;
		}
		return Args;
	}

	FUIActionBindingHandle RegisterInputAction(TFunctionRef<FUIActionBindingHandle(const FBindUIActionArgs&)> Register, const UWidget& Owner,
		const UInputAction* InputAction, bool bShouldDisplayInActionBar, const FSimpleDelegate& OnExecuteAction)
	{
		if (!InputAction)
		{
			return FUIActionBindingHandle();
		}

		// While it's off, Common UI looks for a data table row in place of the input action, finds none, and crashes.
		WarnIfEnhancedInputSupportOff();
		if (!IsEnhancedInputSupportEnabled())
		{
			return FUIActionBindingHandle();
		}
		WarnIfNameless(*InputAction, bShouldDisplayInActionBar);

		FUIActionBindingHandle Handle;
		const float HoldSeconds = GetHoldTime(InputAction);
		if (HoldSeconds <= 0.0f)
		{
			Handle = Register(MakeBindArgs(InputAction, bShouldDisplayInActionBar, OnExecuteAction));
		}
		else
		{
			// Common UI runs an Enhanced Input action as its key goes down, whatever its triggers, so the press starts a hold of Modular UI's
			// own. The handle is only known once the binding is made, so the press finds it through this.
			const TSharedRef<FUIActionBindingHandle> SharedHandle = MakeShared<FUIActionBindingHandle>();
			const TWeakObjectPtr<const UWidget> WeakOwner(&Owner);
			const TWeakObjectPtr<const UInputAction> WeakAction(InputAction);
			*SharedHandle = Register(MakeBindArgs(InputAction, bShouldDisplayInActionBar, FSimpleDelegate::CreateLambda([SharedHandle, WeakOwner, WeakAction, HoldSeconds, OnExecuteAction]()
			{
				const UWidget* Widget = WeakOwner.Get();
				const UInputAction* Action = WeakAction.Get();
				if (UModularUIHoldSubsystem* Holds = Widget && Action ? UModularUIHoldSubsystem::Get(*Widget) : nullptr)
				{
					Holds->StartHold(*Action, *SharedHandle, HoldSeconds, OnExecuteAction);
				}
			})));
			Handle = *SharedHandle;
			WarnIfCommonUIHolds(Handle, *InputAction);
		}

		// Once per action: widgets that bind an action as the player's mode changes would otherwise repeat it each time.
		static TSet<FObjectKey> WarnedUnbound;
		if (!Handle.IsValid() && IsFirstWarningFor(WarnedUnbound, InputAction))
		{
			UE_LOG(LogModularUI, Warning, TEXT("[Modular UI] Common UI didn't bind %s on %s, so its key does nothing there. A widget binds each input action once, and only while it has an owning local player."),
				*GetPathNameSafe(InputAction), *GetPathNameSafe(&Owner));
		}
		return Handle;
	}

	const UInputAction* GetAcceptInputAction()
	{
		return IsEnhancedInputSupportEnabled() ? ICommonInputModule::GetSettings().GetEnhancedInputClickAction() : nullptr;
	}

	bool HasAcceptAction()
	{
		return GetAcceptInputAction() != nullptr || !ICommonInputModule::GetSettings().GetDefaultClickAction().IsNull();
	}

	FBindUIActionArgs MakeAcceptBindArgs(bool bShouldDisplayInActionBar, const FSimpleDelegate& OnExecuteAction)
	{
		if (const UInputAction* Accept = GetAcceptInputAction())
		{
			return FBindUIActionArgs(Accept, bShouldDisplayInActionBar, OnExecuteAction);
		}
		return FBindUIActionArgs(ICommonInputModule::GetSettings().GetDefaultClickAction(), bShouldDisplayInActionBar, OnExecuteAction);
	}

	bool ShouldKeepDoubleClick(double SecondsSinceOpened, bool bLeftButton)
	{
		// Only the left button presses buttons, so a quick second press of another, such as an Extra Back Key going Back again, still counts.
		return bLeftButton && SecondsSinceOpened >= 0.0 && SecondsSinceOpened < OpeningDoubleClickTime;
	}

	bool ShouldMenuAwaitInput(bool bTakingInput, uint64 FramesOpen)
	{
		// Common UI gives it the input at the end of the frame it's first drawn in, which is the one it opened in or the next.
		constexpr uint64 MostFrames = 5;
		return !bTakingInput && FramesOpen <= MostFrames;
	}

	bool HasActionBarSettled(double Now, double FirstChangeTime, double LastChangeTime, float SettleTime)
	{
		return Now - LastChangeTime >= SettleTime || Now - FirstChangeTime >= 2.0 * SettleTime;
	}

	bool ShouldActionBarAwaitScreen(bool bRouted, bool bActivated, bool bWasActivated, double SecondsSinceBuilt, double SecondsSinceActivated)
	{
		if (bRouted || (bWasActivated && !bActivated))
		{
			return false;
		}
		return bActivated ? SecondsSinceActivated < ActionBarRoutingWaitTime : SecondsSinceBuilt < ActionBarActivationWaitTime;
	}
}
