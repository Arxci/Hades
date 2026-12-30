#pragma once

#include "CoreMinimal.h"

#include "Sound/SoundBase.h"

#include "Hades/Condition/HadesConditionComponent.h"
#include "Hades/UI/HUD/HadesHUDLayout.h"
#include "Hades/UI/Inventory/HadesQuickSlotWidget.h"

#include "InputAction.h"
#include "Messages/ModularMessageFeed.h"
#include "ModularActivatableWidget.h"

#include "HadesTestTypes.generated.h"

// Classes that tests need. A build without tests has none of them, and the editor never offers them.
#if WITH_TESTS

/** The hero's condition, which writes down what it plays to the player, as a test has no speakers. */
UCLASS(NotBlueprintable, HideDropdown)
class UHadesTestConditionComponent : public UHadesConditionComponent
{
	GENERATED_BODY()

public:
	struct FPlayed
	{
		const USoundBase* Sound = nullptr;
		float Volume = 0.0f;
	};

	/** Every sound so far, in order. */
	TArray<FPlayed> Played;

protected:
	virtual void PlayLocalSound(USoundBase& Sound, float Volume) override
	{
		Played.Add({ &Sound, Volume });
	}
};


/** A screen with nothing on it, for tests of what opens. */
UCLASS(NotBlueprintable, HideDropdown)
class UHadesTestScreen : public UModularActivatableWidget
{
	GENERATED_BODY()
};


/** A pause menu with nothing on it. */
UCLASS(NotBlueprintable, HideDropdown)
class UHadesTestPauseMenu : public UModularActivatableWidget
{
	GENERATED_BODY()
};


/** A HUD with nothing on it, whose keys open the test screens. */
UCLASS(NotBlueprintable, HideDropdown)
class UHadesTestHUDLayout : public UHadesHUDLayout
{
	GENERATED_BODY()

public:
	UHadesTestHUDLayout(const FObjectInitializer& ObjectInitializer) : Super(ObjectInitializer)
	{
		PauseMenuClass = UHadesTestPauseMenu::StaticClass();
		InventoryScreenClass = UHadesTestScreen::StaticClass();
		PauseInputAction = CreateDefaultSubobject<UInputAction>(TEXT("Pause"));
		InventoryInputAction = CreateDefaultSubobject<UInputAction>(TEXT("Inventory"));
	}
};


/** A quick slot on the HUD that refuses an item when it's asked to. */
UCLASS(NotBlueprintable, HideDropdown)
class UHadesTestQuickSlot : public UHadesQuickSlotWidget
{
	GENERATED_BODY()

public:
	void Refuse() { NativeOnAssignRefused(FInventoryItemHandle()); }
};


/** Hears what the player is told, as a Blueprint can. */
UCLASS(NotBlueprintable, HideDropdown)
class UHadesTestListener : public UObject
{
	GENERATED_BODY()

public:
	UFUNCTION()
	void HearMessage(const FModularMessage& Message) { Heard.Add(Message.Body.ToString()); }

	/** Everything so far, in order. */
	TArray<FString> Heard;
};

#endif // WITH_TESTS
