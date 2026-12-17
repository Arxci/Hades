#pragma once

#include "NativeGameplayTags.h"

/**
 * The vitals the plugin's ready-made attribute sets hold, and its cheat. A project names its own vitals under Vital as well, such as
 * Vital.Hunger.
 */
namespace ModularVitalsTags
{
	// Vitals.
	MODULARVITALS_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Vital_Health);
	MODULARVITALS_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Vital_Stamina);
	MODULARVITALS_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Vital_Mana);
	MODULARVITALS_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Vital_Oxygen);

	// Cheats, under a root of their own so they never show where only vitals are offered.
	MODULARVITALS_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Cheat_God);
}
