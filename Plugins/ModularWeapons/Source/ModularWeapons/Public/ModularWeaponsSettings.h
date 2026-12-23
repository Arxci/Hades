#pragma once

#include "CoreMinimal.h"

#include "Engine/DeveloperSettings.h"
#include "Engine/EngineTypes.h"

#include "ModularWeaponsSettings.generated.h"


/** Project-wide Modular Weapons settings, under Project Settings > Plugins > Modular Weapons. Saved to DefaultGame.ini. */
UCLASS(config = Game, defaultconfig, meta = (DisplayName = "Modular Weapons"))
class MODULARWEAPONS_API UModularWeaponsSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	UModularWeaponsSettings();

	/**
	 * What blocks this trace channel can be hit by a Trace or a Swing. Unreal's characters ignore Visibility, so give weapons a channel of their
	 * own, under Project Settings > Collision. Let a character's mesh block it and their capsule ignore it, so hit zones work.
	 */
	UPROPERTY(config, EditAnywhere, Category = "Hits")
	TEnumAsByte<ECollisionChannel> WeaponChannel = ECC_Visibility;
};
