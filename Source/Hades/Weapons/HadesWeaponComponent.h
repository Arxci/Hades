#pragma once

#include "CoreMinimal.h"

#include "InventoryWeaponComponent.h"

#include "HadesWeaponComponent.generated.h"


/**
 * The hero's weapons: the items in hand. Their montages play on the first-person arms, and aiming is held or toggled as the player's setting
 * for Input.Aim says.
 */
UCLASS(ClassGroup = (Weapons), meta = (BlueprintSpawnableComponent))
class HADES_API UHadesWeaponComponent : public UInventoryWeaponComponent
{
	GENERATED_BODY()

public:
	UHadesWeaponComponent();

protected:
	//~ Begin UActorComponent Interface
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;
	//~ End UActorComponent Interface
};
