#include "ModularVitalsTags.h"

namespace ModularVitalsTags
{
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Vital_Health, "Vital.Health", "Health: what an actor can take before it empties, such as before it dies. Held by Modular Health Set.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Vital_Stamina, "Vital.Stamina", "Stamina: what actions such as sprinting or swinging cost. Held by Modular Stamina Set.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Vital_Mana, "Vital.Mana", "Mana: what spells cost. Held by Modular Mana Set.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Vital_Oxygen, "Vital.Oxygen", "Oxygen: air left, such as under water. Held by Modular Oxygen Set.");

	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Cheat_God, "ModularVitals.Cheat.God", "No vital takes a loss while the owner has this tag. The console command ModularVitals.God adds it; it works only outside shipping builds.");
}
