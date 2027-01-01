#include "HadesPlayerSettings.h"

#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "UObject/UnrealType.h"

#include "Hades/Hades.h"
#include "Hades/HadesGameplayTags.h"
#include "Hades/Player/HadesPlayerSettingsSubsystem.h"

namespace
{
	/** Seconds from a change to its save, so several in a row are one save, such as those of a slider that the player drags. */
	constexpr float SettingsSaveDelay = 1.0f;
}

// Console commands, to try the settings before a settings screen offers them.
#if !UE_BUILD_SHIPPING
namespace
{
	/** What a setting is now, in words. */
	using FSettingReader = TFunction<FString(const UHadesPlayerSettings&)>;

	/** Sets a setting to what was typed. False when it can't be that. */
	using FSettingWriter = TFunction<bool(UHadesPlayerSettings&, const FString&)>;

	/** The first local player's settings, or null with a warning. */
	UHadesPlayerSettings* FindSettingsForCommand(const UWorld* World)
	{
		const APlayerController* Player = World ? World->GetFirstPlayerController() : nullptr;
		UHadesPlayerSettings* Settings = UHadesPlayerSettings::Get(Player ? Player->GetLocalPlayer() : nullptr);
		if (!Settings)
		{
			UE_LOG(LogHadesUI, Warning, TEXT("[Settings] There is no local player whose settings could be changed."));
		}
		return Settings;
	}

	/** A command for one of the settings. It logs what the setting is, after it was set to what was typed, if anything was. */
	FAutoConsoleCommandWithWorldAndArgs MakeSettingCommand(const TCHAR* Command, const TCHAR* SettingName, const TCHAR* Help, FSettingReader Read, FSettingWriter Write)
	{
		return FAutoConsoleCommandWithWorldAndArgs(Command, Help, FConsoleCommandWithWorldAndArgsDelegate::CreateLambda(
			[SettingName, Help, Read = MoveTemp(Read), Write = MoveTemp(Write)](const TArray<FString>& Args, UWorld* World)
			{
				UHadesPlayerSettings* Settings = FindSettingsForCommand(World);
				if (Settings && !Args.IsEmpty() && !Write(*Settings, Args[0]))
				{
					UE_LOG(LogHadesUI, Warning, TEXT("[Settings] %s can't be %s. %s"), SettingName, *Args[0], Help);
				}
				else if (Settings)
				{
					UE_LOG(LogHadesUI, Log, TEXT("[Settings] %s is %s."), SettingName, *Read(*Settings));
				}
			}));
	}

	/** A command for a setting with a few choices, which are typed by name. */
	template<typename ChoiceType>
	FAutoConsoleCommandWithWorldAndArgs MakeChoiceCommand(const TCHAR* Command, const TCHAR* SettingName, const TCHAR* Help,
		ChoiceType (UHadesPlayerSettings::*Getter)() const, void (UHadesPlayerSettings::*Setter)(ChoiceType))
	{
		return MakeSettingCommand(Command, SettingName, Help,
			[Getter](const UHadesPlayerSettings& Settings)
			{
				return StaticEnum<ChoiceType>()->GetNameStringByValue(static_cast<int64>((Settings.*Getter)()));
			},
			[Setter](UHadesPlayerSettings& Settings, const FString& Typed)
			{
				const int64 Choice = StaticEnum<ChoiceType>()->GetValueByNameString(Typed);
				if (Choice == INDEX_NONE)
				{
					return false;
				}
				(Settings.*Setter)(static_cast<ChoiceType>(Choice));
				return true;
			});
	}

	/** A command for a setting that is a number. */
	FAutoConsoleCommandWithWorldAndArgs MakeNumberCommand(const TCHAR* Command, const TCHAR* SettingName, const TCHAR* Help,
		float (UHadesPlayerSettings::*Getter)() const, void (UHadesPlayerSettings::*Setter)(float))
	{
		return MakeSettingCommand(Command, SettingName, Help,
			[Getter](const UHadesPlayerSettings& Settings)
			{
				return FString::SanitizeFloat((Settings.*Getter)());
			},
			[Setter](UHadesPlayerSettings& Settings, const FString& Typed)
			{
				if (!Typed.IsNumeric())
				{
					return false;
				}
				(Settings.*Setter)(FCString::Atof(*Typed));
				return true;
			});
	}

	/** A command for a setting that is one of two words, such as On and Off. */
	FAutoConsoleCommandWithWorldAndArgs MakeSwitchCommand(const TCHAR* Command, const TCHAR* SettingName, const TCHAR* Help, const TCHAR* OnWord, const TCHAR* OffWord,
		TFunction<bool(const UHadesPlayerSettings&)> IsOn, TFunction<void(UHadesPlayerSettings&, bool)> SetOn)
	{
		return MakeSettingCommand(Command, SettingName, Help,
			[OnWord, OffWord, IsOn = MoveTemp(IsOn)](const UHadesPlayerSettings& Settings)
			{
				return FString(IsOn(Settings) ? OnWord : OffWord);
			},
			[OnWord, OffWord, SetOn = MoveTemp(SetOn)](UHadesPlayerSettings& Settings, const FString& Typed)
			{
				const bool bOn = Typed.Equals(OnWord, ESearchCase::IgnoreCase);
				if (!bOn && !Typed.Equals(OffWord, ESearchCase::IgnoreCase))
				{
					return false;
				}
				SetOn(Settings, bOn);
				return true;
			});
	}

	/** A command for an input that is held or toggled. The tag is only read as the command runs, as it may not be there yet when the command is made. */
	FAutoConsoleCommandWithWorldAndArgs MakeInputCommand(const TCHAR* Command, const TCHAR* SettingName, const TCHAR* Help, const FNativeGameplayTag* InputTag)
	{
		return MakeSwitchCommand(Command, SettingName, Help, TEXT("Toggle"), TEXT("Hold"),
			[InputTag](const UHadesPlayerSettings& Settings) { return Settings.IsInputToggleEnabled(*InputTag); },
			[InputTag](UHadesPlayerSettings& Settings, bool bToggle) { Settings.SetInputToggleEnabled(*InputTag, bToggle); });
	}

	FAutoConsoleCommandWithWorldAndArgs AimCommand = MakeInputCommand(TEXT("Hades.Aim"), TEXT("Aim"),
		TEXT("The player's Aim setting: Hold or Toggle. Nothing logs it."), &HadesGameplayTags::Input_Aim);

	FAutoConsoleCommandWithWorldAndArgs RunCommand = MakeInputCommand(TEXT("Hades.Run"), TEXT("Run"),
		TEXT("The player's Run setting: Hold or Toggle. Nothing logs it."), &HadesGameplayTags::Input_Run);

	FAutoConsoleCommandWithWorldAndArgs CrouchCommand = MakeInputCommand(TEXT("Hades.Crouch"), TEXT("Crouch"),
		TEXT("The player's Crouch setting: Hold or Toggle. Nothing logs it."), &HadesGameplayTags::Input_Crouch);

	FAutoConsoleCommandWithWorldAndArgs TextSizeCommand = MakeNumberCommand(TEXT("Hades.TextSize"), TEXT("Text Size"),
		TEXT("The player's Text Size setting, how many times as large as usual every text is: a number from 1 to 2. Nothing logs it."),
		&UHadesPlayerSettings::GetTextSize, &UHadesPlayerSettings::SetTextSize);

	FAutoConsoleCommandWithWorldAndArgs AmmoCounterCommand = MakeChoiceCommand(TEXT("Hades.AmmoCounter"), TEXT("Ammo Counter"),
		TEXT("The player's Ammo Counter setting: Off, WhenUsed or Always. Nothing logs it."), &UHadesPlayerSettings::GetAmmoCounter, &UHadesPlayerSettings::SetAmmoCounter);

	FAutoConsoleCommandWithWorldAndArgs QuickSlotsCommand = MakeChoiceCommand(TEXT("Hades.QuickSlots"), TEXT("Quick Slots"),
		TEXT("The player's Quick Slots setting: Off, WhenUsed or Always. Nothing logs it."), &UHadesPlayerSettings::GetQuickSlots, &UHadesPlayerSettings::SetQuickSlots);

	FAutoConsoleCommandWithWorldAndArgs HintsCommand = MakeSwitchCommand(TEXT("Hades.Hints"), TEXT("Hints"),
		TEXT("The player's Hints setting, for hints such as the key that heals: On or Off. Nothing logs it."), TEXT("On"), TEXT("Off"),
		[](const UHadesPlayerSettings& Settings) { return Settings.GetShowHints(); },
		[](UHadesPlayerSettings& Settings, bool bShow) { Settings.SetShowHints(bShow); });

	FAutoConsoleCommandWithWorldAndArgs MessageTimeCommand = MakeNumberCommand(TEXT("Hades.MessageTime"), TEXT("Message Time"),
		TEXT("The player's Message Time setting, how many times as long as usual messages stay: a number from 1 to 10. Nothing logs it."),
		&UHadesPlayerSettings::GetMessageTime, &UHadesPlayerSettings::SetMessageTime);

	FAutoConsoleCommandWithWorldAndArgs BloodCommand = MakeSwitchCommand(TEXT("Hades.Blood"), TEXT("Blood"),
		TEXT("The player's Blood setting, for the blood at the edges of the screen: On, or Off for gray stains. Nothing logs it."), TEXT("On"), TEXT("Off"),
		[](const UHadesPlayerSettings& Settings) { return Settings.GetShowBlood(); },
		[](UHadesPlayerSettings& Settings, bool bShow) { Settings.SetShowBlood(bShow); });

	FAutoConsoleCommandWithWorldAndArgs ScreenEffectsCommand = MakeNumberCommand(TEXT("Hades.ScreenEffects"), TEXT("Screen Effects"),
		TEXT("The player's Screen Effects setting, for effects such as the low-health look: a number from 0 to 1. Nothing logs it."),
		&UHadesPlayerSettings::GetScreenEffects, &UHadesPlayerSettings::SetScreenEffects);

	FAutoConsoleCommandWithWorldAndArgs CameraShakeCommand = MakeNumberCommand(TEXT("Hades.CameraShake"), TEXT("Camera Shake"),
		TEXT("The player's Camera Shake setting: a number from 0 to 1. Nothing logs it."), &UHadesPlayerSettings::GetCameraShake, &UHadesPlayerSettings::SetCameraShake);

	FAutoConsoleCommandWithWorldAndArgs CrosshairCommand = MakeChoiceCommand(TEXT("Hades.Crosshair"), TEXT("Crosshair"),
		TEXT("The player's Crosshair setting: Off or WhileAiming. Nothing logs it."), &UHadesPlayerSettings::GetCrosshair, &UHadesPlayerSettings::SetCrosshair);

	FAutoConsoleCommandWithWorldAndArgs CenterDotCommand = MakeChoiceCommand(TEXT("Hades.CenterDot"), TEXT("Center Dot"),
		TEXT("The player's Center Dot setting: Off, WhileAiming or Always. Nothing logs it."), &UHadesPlayerSettings::GetCenterDot, &UHadesPlayerSettings::SetCenterDot);

	FAutoConsoleCommandWithWorldAndArgs CrosshairColorCommand = MakeChoiceCommand(TEXT("Hades.Crosshair.Color"), TEXT("Crosshair Color"),
		TEXT("The player's Crosshair Color setting: White, Yellow, Green, Cyan or Pink. Nothing logs it."),
		&UHadesPlayerSettings::GetCrosshairColor, &UHadesPlayerSettings::SetCrosshairColor);

	FAutoConsoleCommandWithWorldAndArgs CrosshairSizeCommand = MakeNumberCommand(TEXT("Hades.Crosshair.Size"), TEXT("Crosshair Size"),
		TEXT("The player's Crosshair Size setting: a number from 1 to 2. Nothing logs it."), &UHadesPlayerSettings::GetCrosshairSize, &UHadesPlayerSettings::SetCrosshairSize);

	FAutoConsoleCommandWithWorld ResetSettingsCommand(TEXT("Hades.ResetSettings"), TEXT("Sets all of the player's settings back to how the game starts."),
		FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* World)
		{
			if (UHadesPlayerSettings* Settings = FindSettingsForCommand(World))
			{
				Settings->ResetToDefault();
				UE_LOG(LogHadesUI, Log, TEXT("[Settings] All settings are back to how the game starts."));
			}
		}));
}
#endif // !UE_BUILD_SHIPPING

UHadesPlayerSettings::UHadesPlayerSettings()
{
	ToggleInputTags.AddTag(HadesGameplayTags::Input_Crouch);
}

UHadesPlayerSettings* UHadesPlayerSettings::Get(const ULocalPlayer* LocalPlayer)
{
	const UHadesPlayerSettingsSubsystem* Subsystem = ULocalPlayer::GetSubsystem<UHadesPlayerSettingsSubsystem>(LocalPlayer);
	return Subsystem ? Subsystem->GetSettings() : nullptr;
}

void UHadesPlayerSettings::ResetToDefault()
{
	Super::ResetToDefault();

	// Goes through all that this class has, so a setting that's new is never forgotten here.
	bool bChanged = false;
	const UObject* Defaults = GetClass()->GetDefaultObject();
	for (TFieldIterator<FProperty> Setting(StaticClass(), EFieldIterationFlags::None); Setting; ++Setting)
	{
		if (!Setting->Identical_InContainer(this, Defaults))
		{
			Setting->CopyCompleteValue_InContainer(this, Defaults);
			bChanged = true;
		}
	}

	if (bChanged)
	{
		HandleChanged();
	}
}

void UHadesPlayerSettings::HandlePostLoad()
{
	Super::HandlePostLoad();

	// A save of an earlier version can have a number that this one doesn't allow anymore.
	SetTextSize(TextSize);
	SetMessageTime(MessageTime);
	SetScreenEffects(ScreenEffects);
	SetCameraShake(CameraShake);
	SetCrosshairSize(CrosshairSize);
}

void UHadesPlayerSettings::HandlePostSave(bool bSuccess)
{
	Super::HandlePostSave(bSuccess);

	if (!bSuccess)
	{
		UE_LOG(LogHadesUI, Warning, TEXT("[Settings] The player's settings can't be saved to %s, so what changed is gone the next time the game starts."), *GetSaveSlotName());
	}
}

void UHadesPlayerSettings::SaveChanges()
{
	if (SaveTickHandle.IsValid())
	{
		FTSTicker::GetCoreTicker().RemoveTicker(SaveTickHandle);
		SaveTickHandle.Reset();
		SaveGameToSlotForLocalPlayer();
	}
}

template<typename ValueType>
void UHadesPlayerSettings::Change(ValueType& Setting, const ValueType& NewValue)
{
	if (Setting != NewValue)
	{
		Setting = NewValue;
		HandleChanged();
	}
}

void UHadesPlayerSettings::HandleChanged()
{
	// Only a local player has somewhere to save to. The core ticker also runs while the game is paused, as in a settings menu.
	if (GetLocalPlayer())
	{
		FTSTicker::GetCoreTicker().RemoveTicker(SaveTickHandle);
		SaveTickHandle = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateWeakLambda(this, [this](float DeltaTime)
		{
			SaveChanges();
			return false;
		}), SettingsSaveDelay);
	}

	OnChanged.Broadcast();
}

void UHadesPlayerSettings::SetInputToggleEnabled(FGameplayTag InputTag, bool bEnabled)
{
	FGameplayTagContainer NewToggleInputTags = ToggleInputTags;
	if (bEnabled)
	{
		NewToggleInputTags.AddTag(InputTag);
	}
	else
	{
		NewToggleInputTags.RemoveTag(InputTag);
	}
	Change(ToggleInputTags, NewToggleInputTags);
}

void UHadesPlayerSettings::SetTextSize(float NewTextSize)
{
	Change(TextSize, FMath::Clamp(NewTextSize, 1.0f, 2.0f));
}

void UHadesPlayerSettings::SetAmmoCounter(EHadesHUDVisibility NewAmmoCounter)
{
	Change(AmmoCounter, NewAmmoCounter);
}

void UHadesPlayerSettings::SetQuickSlots(EHadesHUDVisibility NewQuickSlots)
{
	Change(QuickSlots, NewQuickSlots);
}

void UHadesPlayerSettings::SetShowHints(bool bShow)
{
	Change(bShowHints, bShow);
}

void UHadesPlayerSettings::SetMessageTime(float NewMessageTime)
{
	Change(MessageTime, FMath::Clamp(NewMessageTime, 1.0f, 10.0f));
}

void UHadesPlayerSettings::SetShowBlood(bool bShow)
{
	Change(bShowBlood, bShow);
}

void UHadesPlayerSettings::SetScreenEffects(float NewScreenEffects)
{
	Change(ScreenEffects, FMath::Clamp(NewScreenEffects, 0.0f, 1.0f));
}

void UHadesPlayerSettings::SetCameraShake(float NewCameraShake)
{
	Change(CameraShake, FMath::Clamp(NewCameraShake, 0.0f, 1.0f));
}

void UHadesPlayerSettings::SetCrosshair(EHadesCrosshair NewCrosshair)
{
	Change(Crosshair, NewCrosshair);
}

void UHadesPlayerSettings::SetCenterDot(EHadesCenterDot NewCenterDot)
{
	Change(CenterDot, NewCenterDot);
}

void UHadesPlayerSettings::SetCrosshairColor(EHadesCrosshairColor NewColor)
{
	Change(CrosshairColor, NewColor);
}

FLinearColor UHadesPlayerSettings::FindCrosshairColor(EHadesCrosshairColor Color)
{
	switch (Color)
	{
	case EHadesCrosshairColor::Yellow:
		return FLinearColor(FColor(0xFF, 0xE0, 0x4A));
	case EHadesCrosshairColor::Green:
		return FLinearColor(FColor(0x5C, 0xFF, 0x70));
	case EHadesCrosshairColor::Cyan:
		return FLinearColor(FColor(0x6E, 0xE4, 0xFF));
	case EHadesCrosshairColor::Pink:
		return FLinearColor(FColor(0xFF, 0xAD, 0xE6));
	default:
		return FLinearColor(FColor(0xE4, 0xE4, 0xE4));
	}
}

void UHadesPlayerSettings::SetCrosshairSize(float NewSize)
{
	Change(CrosshairSize, FMath::Clamp(NewSize, 1.0f, 2.0f));
}
