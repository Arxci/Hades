#pragma once

#include "NativeGameplayTags.h"

/**
 * The names of a weapon's usual actions and of its states, and the plugin's cheat. A project names its own actions under Weapon.Action as well,
 * such as Weapon.Action.Attack.Heavy.
 */
namespace ModularWeaponsTags
{
	// Actions. The user has an action's tag while it runs. Weapon.Action is all of them, such as for an ability that cancels whatever they do.
	MODULARWEAPONS_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Weapon_Action);
	MODULARWEAPONS_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Weapon_Action_Attack);
	MODULARWEAPONS_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Weapon_Action_Reload);
	MODULARWEAPONS_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Weapon_Action_Aim);

	// States. The user has one for as long as it's so.
	MODULARWEAPONS_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Weapon_State_Aimed);

	// Cheats, under a root of their own so they never show where only weapons' tags are offered.
	MODULARWEAPONS_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Cheat_EndlessAmmo);
}
