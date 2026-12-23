#pragma once

#include "CoreMinimal.h"

namespace ModularDamageLog
{
#if UE_BUILD_SHIPPING
	constexpr bool bLogHits = false;
#else
	/** Whether the log says how each hit was worked out, a line for each step. The console variable ModularDamage.Log sets it. */
	extern bool bLogHits;
#endif
}
