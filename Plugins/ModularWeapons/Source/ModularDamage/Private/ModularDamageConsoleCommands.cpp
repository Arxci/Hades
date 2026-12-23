#include "ModularDamageLog.h"

#if !UE_BUILD_SHIPPING

#include "HAL/IConsoleManager.h"

bool ModularDamageLog::bLogHits = false;

namespace
{
	FAutoConsoleVariableRef LogHitsVariable(
		TEXT("ModularDamage.Log"),
		ModularDamageLog::bLogHits,
		TEXT("ModularDamage.Log 1: logs how each hit is worked out, a line for each step: what each hit effect does, how far the user's bonuses and the target's resistances change it, and what Modify Hit makes of it. 0 ends it."),
		ECVF_Cheat);
}

#endif // !UE_BUILD_SHIPPING
