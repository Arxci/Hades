#pragma once

#include "CoreMinimal.h"

#if WITH_EDITOR

#include "GameplayTagContainer.h"

#include "ModularWeaponTypes.h"

class FDataValidationContext;
class UModularWeaponPart;

/** What several parts of a weapon asset check in the same way, for its data validation. */
namespace ModularWeaponValidation
{
	/** Whether a number is 0 or less on its own. 0 times a stat gets a warning from Check Settings, whatever the number is for. */
	inline bool IsZero(const FModularNumber& Number)
	{
		return Number.Value <= 0.0f && !Number.Stat.IsValid();
	}

	/** Warns about numbers, animations and multipliers that do nothing as they are, also in a part of the game's own. */
	void CheckSettings(const UObject& Object, TFunctionRef<void(const FText& Warning)> AddWarning);

	/**
	 * Warns about a User Montage that loops forever, where it has to end by itself, such as in a Draw.
	 * @param Name What the animation is called in the editor.
	 */
	void CheckEnds(const FModularWeaponAnimation& Animation, const FText& Name, TFunctionRef<void(const FText& Warning)> AddWarning);

	/** Warns when the weapon has no magazine with the Rounds that a part goes by, or none at all. */
	void CheckMagazine(const UModularWeaponPart& Part, FGameplayTag Rounds, FDataValidationContext& Context);

	/** Warns when what goes by the project's Weapon Channel, such as a Trace, goes through Unreal's characters. */
	void CheckWeaponChannel(const UModularWeaponPart& Part, FDataValidationContext& Context);
}

#endif // WITH_EDITOR
