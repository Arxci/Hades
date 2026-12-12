#include "HadesPlayerSettings.h"

#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"

#include "Hades/Hades.h"
#include "Hades/Player/HadesPlayerSettingsSubsystem.h"

// A console command, to try the setting before a settings screen offers it.
#if !UE_BUILD_SHIPPING
namespace
{
	FAutoConsoleCommandWithWorldAndArgs AlwaysShowQuickSlotsCommand(
		TEXT("Hades.QuickSlots.AlwaysShow"),
		TEXT("Keeps the quick slots on the HUD all the time: the local player's Always Show Quick Slots setting. 1 turns it on, 0 turns it off, nothing toggles it."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
		{
			APlayerController* Player = World ? World->GetFirstPlayerController() : nullptr;
			UHadesPlayerSettings* Settings = UHadesPlayerSettings::Get(Player ? Player->GetLocalPlayer() : nullptr);
			if (!Settings)
			{
				UE_LOG(LogHadesUI, Warning, TEXT("[Settings] There is no local player whose Always Show Quick Slots setting could be changed."));
				return;
			}

			Settings->SetAlwaysShowQuickSlots(Args.IsEmpty() ? !Settings->GetAlwaysShowQuickSlots() : FCString::Atoi(*Args[0]) != 0);
			UE_LOG(LogHadesUI, Log, TEXT("[Settings] Always Show Quick Slots is %s."), Settings->GetAlwaysShowQuickSlots() ? TEXT("on") : TEXT("off"));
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
