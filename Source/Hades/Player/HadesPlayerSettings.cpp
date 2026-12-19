#include "HadesPlayerSettings.h"

#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"

#include "Hades/Hades.h"
#include "Hades/Player/HadesPlayerSettingsSubsystem.h"

// Console commands, to try the settings before a settings screen offers them.
#if !UE_BUILD_SHIPPING
namespace
{
	/** The first local player's settings, or null with a warning that names the setting the command was for. */
	UHadesPlayerSettings* FindSettingsForCommand(UWorld* World, const TCHAR* SettingName)
	{
		APlayerController* Player = World ? World->GetFirstPlayerController() : nullptr;
		UHadesPlayerSettings* Settings = UHadesPlayerSettings::Get(Player ? Player->GetLocalPlayer() : nullptr);
		if (!Settings)
		{
			UE_LOG(LogHadesUI, Warning, TEXT("[Settings] There is no local player whose %s setting could be changed."), SettingName);
		}
		return Settings;
	}

	/** Turns one of the local player's on-or-off settings on or off from the console: 1 turns it on, 0 turns it off, nothing toggles it. */
	void RunPlayerSettingCommand(const TArray<FString>& Args, UWorld* World, const TCHAR* SettingName, bool (UHadesPlayerSettings::*Getter)() const, void (UHadesPlayerSettings::*Setter)(bool))
	{
		UHadesPlayerSettings* Settings = FindSettingsForCommand(World, SettingName);
		if (!Settings)
		{
			return;
		}

		(Settings->*Setter)(Args.IsEmpty() ? !(Settings->*Getter)() : FCString::Atoi(*Args[0]) != 0);
		UE_LOG(LogHadesUI, Log, TEXT("[Settings] %s is %s."), SettingName, (Settings->*Getter)() ? TEXT("on") : TEXT("off"));
	}

	FAutoConsoleCommandWithWorldAndArgs AlwaysShowQuickSlotsCommand(
		TEXT("Hades.QuickSlots.AlwaysShow"),
		TEXT("Keeps the quick slots on the HUD all the time: the local player's Always Show Quick Slots setting. 1 turns it on, 0 turns it off, nothing toggles it."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			RunPlayerSettingCommand(Args, World, TEXT("Always Show Quick Slots"), &UHadesPlayerSettings::GetAlwaysShowQuickSlots, &UHadesPlayerSettings::SetAlwaysShowQuickSlots);
		}));

	FAutoConsoleCommandWithWorldAndArgs AlwaysShowAmmoCounterCommand(
		TEXT("Hades.AmmoCounter.AlwaysShow"),
		TEXT("Keeps the ammo counter on the HUD while a gun is in hand: the local player's Always Show Ammo Counter setting. 1 turns it on, 0 turns it off, nothing toggles it."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			RunPlayerSettingCommand(Args, World, TEXT("Always Show Ammo Counter"), &UHadesPlayerSettings::GetAlwaysShowAmmoCounter, &UHadesPlayerSettings::SetAlwaysShowAmmoCounter);
		}));

	FAutoConsoleCommandWithWorldAndArgs HintsCommand(
		TEXT("Hades.Hints"),
		TEXT("Shows or hides teaching prompts, such as the heal prompt: the local player's Hints setting. 1 turns them on, 0 turns them off, nothing toggles them."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			RunPlayerSettingCommand(Args, World, TEXT("Hints"), &UHadesPlayerSettings::GetShowHints, &UHadesPlayerSettings::SetShowHints);
		}));

	FAutoConsoleCommandWithWorldAndArgs ScreenEffectsCommand(
		TEXT("Hades.ScreenEffects"),
		TEXT("How strong full-screen effects are, such as the low-health look: the local player's Screen Effects setting. Give a number from 0 to 1; nothing logs the setting."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			UHadesPlayerSettings* Settings = FindSettingsForCommand(World, TEXT("Screen Effects"));
			if (!Settings)
			{
				return;
			}

			if (!Args.IsEmpty())
			{
				Settings->SetScreenEffects(FCString::Atof(*Args[0]));
			}
			UE_LOG(LogHadesUI, Log, TEXT("[Settings] Screen Effects is %.2f."), Settings->GetScreenEffects());
		}));
}
#endif // !UE_BUILD_SHIPPING

UHadesPlayerSettings* UHadesPlayerSettings::Get(const ULocalPlayer* LocalPlayer)
{
	const UHadesPlayerSettingsSubsystem* Subsystem = ULocalPlayer::GetSubsystem<UHadesPlayerSettingsSubsystem>(LocalPlayer);
	return Subsystem ? Subsystem->GetSettings() : nullptr;
}

void UHadesPlayerSettings::SetInputToggleEnabled(FGameplayTag InputTag, bool bEnabled)
{
	if (bEnabled)
	{
		ToggleInputTags.AddTag(InputTag);
	}
	else
	{
		ToggleInputTags.RemoveTag(InputTag);
	}
}

void UHadesPlayerSettings::SetAlwaysShowQuickSlots(bool bAlwaysShow)
{
	if (bAlwaysShowQuickSlots != bAlwaysShow)
	{
		bAlwaysShowQuickSlots = bAlwaysShow;
		OnAlwaysShowQuickSlotsChanged.Broadcast(bAlwaysShow);
	}
}

void UHadesPlayerSettings::SetAlwaysShowAmmoCounter(bool bAlwaysShow)
{
	if (bAlwaysShowAmmoCounter != bAlwaysShow)
	{
		bAlwaysShowAmmoCounter = bAlwaysShow;
		OnAlwaysShowAmmoCounterChanged.Broadcast(bAlwaysShow);
	}
}

void UHadesPlayerSettings::SetShowHints(bool bShow)
{
	if (bShowHints != bShow)
	{
		bShowHints = bShow;
		OnShowHintsChanged.Broadcast(bShow);
	}
}

void UHadesPlayerSettings::SetScreenEffects(float NewScreenEffects)
{
	NewScreenEffects = FMath::Clamp(NewScreenEffects, 0.0f, 1.0f);
	if (ScreenEffects != NewScreenEffects)
	{
		ScreenEffects = NewScreenEffects;
		OnScreenEffectsChanged.Broadcast(NewScreenEffects);
	}
}
