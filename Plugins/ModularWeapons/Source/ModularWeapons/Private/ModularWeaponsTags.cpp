#include "ModularWeaponsTags.h"

namespace ModularWeaponsTags
{
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Weapon_Action, "Weapon.Action", "Everything done with a weapon. Put it in an ability's Cancel Abilities With Tag, such as a stagger's, to stop all of it, but for a Custom Ability, which goes by its own ability's tags.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Weapon_Action_Attack, "Weapon.Action.Attack", "An attack with a weapon: a shot, a swing, a throw. The user has it while the attack runs.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Weapon_Action_Reload, "Weapon.Action.Reload", "Loading a weapon. The user has it while the reload runs.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Weapon_Action_Aim, "Weapon.Action.Aim", "Aiming with a weapon. The user has it for as long as they aim, for what goes by it, such as less spread.");

	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Weapon_State_Aimed, "Weapon.State.Aimed", "The weapon is up: the user aims, and the Raise Time of the Aim has passed. Put it in an attack's User Requirements for a weapon that only fires then.");

	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Cheat_EndlessAmmo, "ModularWeapons.Cheat.EndlessAmmo", "No attack uses up rounds while the user has this tag. The console command ModularWeapons.EndlessAmmo adds it; it works only outside shipping builds.");
}
