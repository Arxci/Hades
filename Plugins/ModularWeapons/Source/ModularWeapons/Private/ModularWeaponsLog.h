#pragma once

#include "CoreMinimal.h"

class UObject;


namespace ModularWeaponsLog
{
	/**
	 * Whether a mistake comes up for the first time in a world, so its warning is given once and not by every enemy with the same asset.
	 * @param Asset What the mistake is in, such as a weapon asset or an actor's class.
	 * @param Mistake Tells the mistakes in one asset apart, such as the name of what's missing.
	 */
	bool IsFirst(const UObject& WorldContext, const UObject& Asset, FName Mistake);

	/** Warns that a Blueprint node was called without a weapon. */
	void WarnAboutNoWeapon(const TCHAR* Node);
}
