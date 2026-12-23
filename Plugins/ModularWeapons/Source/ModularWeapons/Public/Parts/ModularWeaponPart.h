#pragma once

#include "CoreMinimal.h"

#include "UObject/Object.h"

#include "ModularWeaponTypes.h"

#include "ModularWeaponPart.generated.h"

class AActor;
class FDataValidationContext;
class UModularWeapon;
class UModularWeaponAction;
class UModularWeaponComponent;


/**
 * What everything a weapon is made of has in common: its actions, and the parts of an attack.
 * To add one of your own, make a Blueprint or C++ child of Action, Trigger, Cost, Delivery or Recoil. It then shows in that list in every
 * weapon asset. Each weapon has its own copies, so a part can keep what it needs in variables, such as how far a charge got.
 */
UCLASS(Abstract, BlueprintType, EditInlineNew, DefaultToInstanced, CollapseCategories)
class MODULARWEAPONS_API UModularWeaponPart : public UObject
{
	GENERATED_BODY()

public:
	/** The weapon it's a part of. */
	UFUNCTION(BlueprintPure, Category = "Weapon Part")
	UModularWeapon* GetWeapon() const;

	/** The action it's a part of. An action returns itself. */
	UFUNCTION(BlueprintPure, Category = "Weapon Part")
	UModularWeaponAction* GetAction() const;

	UFUNCTION(BlueprintPure, Category = "Weapon Part")
	UModularWeaponComponent* GetWeaponComponent() const;

	/** Who has the weapon, such as the character. */
	UFUNCTION(BlueprintPure, Category = "Weapon Part")
	AActor* GetUser() const;

	/** A number of the part with its Stat counted, as the weapon has it now. */
	UFUNCTION(BlueprintPure, Category = "Weapon Part")
	float GetNumber(const FModularNumber& Number) const;

#if WITH_EDITOR
	/** Checks its settings for the weapon asset's data validation, such as a setting that would do nothing. */
	virtual void Validate(FDataValidationContext& Context) const {}

	/** Adds a warning to that, for C++. It starts with the part it's about, such as "Trace of Attack (Weapon.Action.Attack)". */
	void AddWarning(FDataValidationContext& Context, const FText& Warning) const;
#endif

	//~ Begin UObject Interface
	virtual UWorld* GetWorld() const override;
	//~ End UObject Interface
};
