#pragma once

#include "CoreMinimal.h"

#include "CollisionQueryParams.h"

namespace HadesCollisionChannels
{
	constexpr ECollisionChannel Interaction  = ECC_GameTraceChannel1;

	/** What shots and blades hit. Capsules let it pass, so a body's mesh and its hit zones are what counts. */
	constexpr ECollisionChannel Weapon       = ECC_GameTraceChannel2;
}