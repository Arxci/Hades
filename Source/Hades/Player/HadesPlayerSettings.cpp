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

	FAutoConsoleCommandWithWorldAndArgs CameraShakeCommand(
		TEXT("Hades.CameraShake"),
		TEXT("How strong camera shakes are: the local player's Camera Shake setting. Give a number from 0 to 1; nothing logs the setting."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			UHadesPlayerSettings* Settings = FindSettingsForCommand(World, TEXT("Camera Shake"));
			if (!Settings)
			{
				return;
			}

			if (!Args.IsEmpty())
			{
				Settings->SetCameraShake(FCString::Atof(*Args[0]));
			}
			UE_LOG(LogHadesUI, Log, TEXT("[Settings] Camera Shake is %.2f."), Settings->GetCameraShake());
		}));

	FAutoConsoleCommandWithWorldAndArgs CrosshairCommand(
		TEXT("Hades.Crosshair"),
		TEXT("When the crosshair shows: the local player's Crosshair setting. Give WhileAiming, Always or Off; nothing logs the setting."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			UHadesPlayerSettings* Settings = FindSettingsForCommand(World, TEXT("Crosshair"));
			if (!Settings)
			{
				return;
			}

			const UEnum* Choices = StaticEnum<EHadesCrosshair>();
			if (!Args.IsEmpty())
			{
				const int64 Choice = Choices->GetValueByNameString(Args[0]);
				if (Choice == INDEX_NONE)
				{
					UE_LOG(LogHadesUI, Warning, TEXT("[Settings] Crosshair can't be %s. Give WhileAiming, Always or Off."), *Args[0]);
					return;
				}
				Settings->SetCrosshair(static_cast<EHadesCrosshair>(Choice));
			}
			UE_LOG(LogHadesUI, Log, TEXT("[Settings] Crosshair is %s."), *Choices->GetNameStringByValue(static_cast<int64>(Settings->GetCrosshair())));
		}));

	FAutoConsoleCommandWithWorldAndArgs CrosshairColorCommand(
		TEXT("Hades.Crosshair.Color"),
		TEXT("The crosshair's color: the local player's Crosshair Color setting. Give red, green and blue from 0 to 1, such as 0 1 0; nothing logs the setting."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			UHadesPlayerSettings* Settings = FindSettingsForCommand(World, TEXT("Crosshair Color"));
			if (!Settings)
			{
				return;
			}

			if (Args.Num() >= 3)
			{
				Settings->SetCrosshairColor(FLinearColor(FCString::Atof(*Args[0]), FCString::Atof(*Args[1]), FCString::Atof(*Args[2])));
			}
			else if (!Args.IsEmpty())
			{
				UE_LOG(LogHadesUI, Warning, TEXT("[Settings] Crosshair Color needs red, green and blue from 0 to 1, such as 0 1 0."));
				return;
			}
			UE_LOG(LogHadesUI, Log, TEXT("[Settings] Crosshair Color is %s."), *Settings->GetCrosshairColor().ToString());
		}));

	FAutoConsoleCommandWithWorldAndArgs CrosshairSizeCommand(
		TEXT("Hades.Crosshair.Size"),
		TEXT("How large the crosshair is: the local player's Crosshair Size setting. Give a number from 0.5 to 2; nothing logs the setting."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			UHadesPlayerSettings* Settings = FindSettingsForCommand(World, TEXT("Crosshair Size"));
			if (!Settings)
			{
				return;
			}

			if (!Args.IsEmpty())
			{
				Settings->SetCrosshairSize(FCString::Atof(*Args[0]));
			}
			UE_LOG(LogHadesUI, Log, TEXT("[Settings] Crosshair Size is %.2f."), Settings->GetCrosshairSize());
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

void UHadesPlayerSettings::SetCameraShake(float NewCameraShake)
{
	CameraShake = FMath::Clamp(NewCameraShake, 0.0f, 1.0f);
}

void UHadesPlayerSettings::SetCrosshair(EHadesCrosshair NewCrosshair)
{
	if (Crosshair != NewCrosshair)
	{
		Crosshair = NewCrosshair;
		OnCrosshairChanged.Broadcast();
	}
}

void UHadesPlayerSettings::SetCrosshairColor(FLinearColor NewColor)
{
	if (CrosshairColor != NewColor)
	{
		CrosshairColor = NewColor;
		OnCrosshairChanged.Broadcast();
	}
}

void UHadesPlayerSettings::SetCrosshairSize(float NewSize)
{
	NewSize = FMath::Clamp(NewSize, 0.5f, 2.0f);
	if (CrosshairSize != NewSize)
	{
		CrosshairSize = NewSize;
		OnCrosshairChanged.Broadcast();
	}
}
