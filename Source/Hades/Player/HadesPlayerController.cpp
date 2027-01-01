#include "HadesPlayerController.h"

#include "Hades/Hades.h"
#include "Hades/HadesGameplayTags.h"
#include "Hades/Camera/HadesPlayerCameraManager.h"
#include "Hades/Player/HadesHintComponent.h"
#include "Hades/Player/HadesObjectiveComponent.h"
#include "Hades/Player/HadesPlayerSettings.h"

#include "CommonActivatableWidget.h"

#include "EnhancedInputSubsystems.h"

#include "Engine/LocalPlayer.h"
#include "GameFramework/Pawn.h"

#include "InputMappingContext.h"
#include "UserSettings/EnhancedInputUserSettings.h"

#include "InventoryComponent.h"
#include "Layers/ModularUISubsystem.h"
#include "Messages/ModularMessageSubsystem.h"
#include "ModularUIGameplayTags.h"
#include "ModularUIPauseSubsystem.h"
#include "ModularUITextSubsystem.h"
#include "WorldMarkers/ModularWorldMarkerManagerComponent.h"

AHadesPlayerController::AHadesPlayerController()
{
	PlayerCameraManagerClass = AHadesPlayerCameraManager::StaticClass();

	WorldMarkerManager = CreateDefaultSubobject<UModularWorldMarkerManagerComponent>(TEXT("WorldMarkerManager"));
	HintComponent = CreateDefaultSubobject<UHadesHintComponent>(TEXT("HintComponent"));
	ObjectiveComponent = CreateDefaultSubobject<UHadesObjectiveComponent>(TEXT("ObjectiveComponent"));
	ItemBoxInventory = CreateDefaultSubobject<UInventoryComponent>(TEXT("ItemBoxInventory"));
}

void AHadesPlayerController::ReceivedPlayer()
{
	// CommonGame creates the local player's root layout in here, so the HUD can only be pushed after it.
	Super::ReceivedPlayer();

	if (UHadesPlayerSettings* Settings = UHadesPlayerSettings::Get(GetLocalPlayer()))
	{
		Settings->OnChanged.RemoveAll(this);
		Settings->OnChanged.AddUObject(this, &ThisClass::FollowSettings);
	}
	FollowSettings();

	if (!IsLocalController() || HUDLayout.IsValid() || HUDLayoutClass.IsNull())
	{
		return;
	}

	const TSubclassOf<UCommonActivatableWidget> LayoutClass = HUDLayoutClass.LoadSynchronous();
	UModularUISubsystem* UI = UModularUISubsystem::GetForPlayer(this);
	if (LayoutClass && UI)
	{
		HUDLayout = UI->K2_PushWidgetToLayer(HadesGameplayTags::UI_Layer_Game, LayoutClass);
	}

	if (!HUDLayout.IsValid())
	{
		UE_LOG(LogHadesUI, Warning, TEXT("[UI] %s couldn't push its HUD layout. Check the game instance, local player and UI policy setup."), *GetNameSafe(this));
	}
}

void AHadesPlayerController::BeginPlay()
{
	Super::BeginPlay();

	// Modular UI pauses the world for menus, and fades in the look set in Project Settings > Plugins > Modular UI > Paused Look. The HUD
	// hides meanwhile.
	UModularUIPauseSubsystem* Pause = IsLocalController() ? UModularUIPauseSubsystem::Get(this) : nullptr;
	if (Pause)
	{
		Pause->OnPauseChanged.AddUniqueDynamic(this, &ThisClass::HandlePauseChanged);
		HandlePauseChanged(Pause->IsPauseRequested());
	}

	// Again here, as Enhanced Input may only make its user settings once the player is set up, which can be after input was.
	if (IsLocalController() && bRegisterMappingsWithSettings && !RegisterMappingContextsWithSettings())
	{
		UE_LOG(LogHadesInput, Warning, TEXT("[Input] %s: Enhanced Input has no user settings, so the keys in Default Mapping Contexts and Menu Mapping Contexts can't be rebound. Turn on Enable User Settings in Project Settings > Engine > Enhanced Input."),
			*GetNameSafe(this));
	}
}

void AHadesPlayerController::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UModularUIPauseSubsystem* Pause = UModularUIPauseSubsystem::Get(this))
	{
		Pause->OnPauseChanged.RemoveDynamic(this, &ThisClass::HandlePauseChanged);
	}

	if (UHadesPlayerSettings* Settings = UHadesPlayerSettings::Get(GetLocalPlayer()))
	{
		Settings->OnChanged.RemoveAll(this);
	}

	if (UCommonActivatableWidget* Layout = HUDLayout.Get())
	{
		Layout->DeactivateWidget();
	}

	Super::EndPlay(EndPlayReason);
}

void AHadesPlayerController::SetupInputComponent()
{
	Super::SetupInputComponent();

	if (UEnhancedInputLocalPlayerSubsystem* Subsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(GetLocalPlayer()))
	{
		// Registered before they're added, so the keys the player rebound are the ones added, when the settings exist yet.
		// Begin Play tries again if they don't.
		RegisterMappingContextsWithSettings();
		for (UInputMappingContext* MappingContext : DefaultMappingContexts)
		{
			if (MappingContext)
			{
				Subsystem->AddMappingContext(MappingContext, 0);
			}
		}

		// Above gameplay's, so a gameplay action consuming a key never drops a menu action's mapping of it.
		for (UInputMappingContext* MappingContext : MenuMappingContexts)
		{
			if (MappingContext)
			{
				Subsystem->AddMappingContext(MappingContext, FMath::Max(1, MenuMappingPriority));
			}
		}
	}
}

bool AHadesPlayerController::RegisterMappingContextsWithSettings()
{
	UEnhancedInputLocalPlayerSubsystem* Subsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(GetLocalPlayer());
	UEnhancedInputUserSettings* Settings = bRegisterMappingsWithSettings && Subsystem ? Subsystem->GetUserSettings() : nullptr;
	if (!Settings)
	{
		return false;
	}

	// Registering a context twice does nothing. One registered after it was added only uses the player's keys once the mappings rebuild.
	bool bRegisteredAny = false;
	for (const TArray<TObjectPtr<UInputMappingContext>>* MappingContexts : { &DefaultMappingContexts, &MenuMappingContexts })
	{
		for (UInputMappingContext* MappingContext : *MappingContexts)
		{
			if (MappingContext && Settings->RegisterInputMappingContext(MappingContext))
			{
				bRegisteredAny = true;
				UE_LOG(LogHadesInput, Log, TEXT("[Input] Registered %s with Enhanced Input's user settings. Its player mappable keys can be rebound."), *GetNameSafe(MappingContext));
			}
		}
	}
	if (bRegisteredAny)
	{
		Subsystem->RequestRebuildControlMappings();
	}
	return true;
}

void AHadesPlayerController::FollowSettings()
{
	const UHadesPlayerSettings* Settings = UHadesPlayerSettings::Get(GetLocalPlayer());
	UModularMessageSubsystem* Messages = UModularMessageSubsystem::GetForPlayer(this);
	UModularUITextSubsystem* Texts = UModularUITextSubsystem::GetForPlayer(this);
	if (Settings && Messages && Texts)
	{
		HintComponent->SetHintsShown(Settings->GetShowHints());
		Messages->SetMessageTime(Settings->GetMessageTime());
		Texts->SetTextScale(Settings->GetTextSize());
	}
}

void AHadesPlayerController::ShowNotice(const FText& Notice)
{
	if (UModularMessageSubsystem* Messages = UModularMessageSubsystem::GetForPlayer(this))
	{
		Messages->ShowText(ModularUIGameplayTags::UI_Message_Notice, Notice);
	}
}

void AHadesPlayerController::ShowNoticeTo(const AActor* PlayerPawn, const FText& Notice)
{
	const APawn* AsPawn = Cast<APawn>(PlayerPawn);
	if (AHadesPlayerController* Controller = AsPawn ? AsPawn->GetController<AHadesPlayerController>() : nullptr)
	{
		Controller->ShowNotice(Notice);
	}
}

void AHadesPlayerController::HandlePauseChanged(bool bPaused)
{
	if (UCommonActivatableWidget* Layout = HUDLayout.Get())
	{
		Layout->SetVisibility(bPaused ? ESlateVisibility::Collapsed : ESlateVisibility::SelfHitTestInvisible);
	}
}