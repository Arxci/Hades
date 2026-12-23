#include "ModularWeaponsLog.h"

#include "Engine/World.h"
#include "UObject/ObjectKey.h"

#include "ModularWeapons.h"


bool ModularWeaponsLog::IsFirst(const UObject& WorldContext, const UObject& Asset, FName Mistake)
{
#if UE_BUILD_SHIPPING
	return false;
#else
	static TSet<TTuple<FObjectKey, FObjectKey, FName>> Known;
	bool bIsKnown = false;
	Known.Add(MakeTuple(FObjectKey(WorldContext.GetWorld()), FObjectKey(&Asset), Mistake), &bIsKnown);
	return !bIsKnown;
#endif
}

void ModularWeaponsLog::WarnAboutNoWeapon(const TCHAR* Node)
{
	UE_LOG(LogModularWeapons, Warning, TEXT("[Weapons] %s has no Weapon, so it does nothing. In an ability of a weapon, connect Get Weapon From Ability to it."), Node);
}
