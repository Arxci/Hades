#pragma once

#include "NativeGameplayTags.h"

/** The one tag hits need. A project names its own kinds of damage and hit zones, such as Damage.Type.Fire and Hit.Zone.Head. */
namespace ModularDamageTags
{
	/** What an effect finds a hit's amount under: the Data Tag of a Set By Caller magnitude. */
	MODULARDAMAGE_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Hit_Amount);
}
