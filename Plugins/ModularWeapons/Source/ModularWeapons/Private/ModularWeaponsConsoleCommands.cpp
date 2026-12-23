#include "CoreMinimal.h"

#if !UE_BUILD_SHIPPING

#include "AbilitySystemComponent.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"

#include "Actions/ModularWeaponAction.h"
#include "ModularWeapon.h"
#include "ModularWeaponComponent.h"
#include "ModularWeaponDebug.h"
#include "ModularWeaponDefinition.h"
#include "ModularWeapons.h"
#include "ModularWeaponsTags.h"

float ModularWeaponDebug::DrawnSeconds = 0.0f;

// Console commands, to see what weapons reach and can do, and to try them without running out of rounds.
namespace
{
	/** The local player's pawn's Weapon Component, or null after a warning that says what's missing. */
	const UModularWeaponComponent* FindLocalWeapons(const UWorld* World, const TCHAR* Command)
	{
		const APlayerController* Player = World ? World->GetFirstPlayerController() : nullptr;
		const APawn* Pawn = Player ? Player->GetPawn() : nullptr;
		if (!Pawn)
		{
			UE_LOG(LogModularWeapons, Warning, TEXT("%s: there's no local player's pawn. Use it while playing."), Command);
			return nullptr;
		}

		const UModularWeaponComponent* Weapons = UModularWeaponComponent::FindWeaponComponent(Pawn);
		if (!Weapons)
		{
			UE_LOG(LogModularWeapons, Warning, TEXT("%s: %s has no Weapon Component."), Command, *GetNameSafe(Pawn));
			return nullptr;
		}
		if (!Weapons->GetAbilitySystem())
		{
			UE_LOG(LogModularWeapons, Warning, TEXT("%s: the Weapon Component of %s has no ability system."), Command, *GetNameSafe(Pawn));
			return nullptr;
		}
		return Weapons;
	}

	/** Which of a weapon's actions run, and which could start now. */
	FString DescribeActions(const UModularWeaponComponent& Weapons, UModularWeapon& Weapon)
	{
		TArray<FString> Actions;
		for (const UModularWeaponAction* Action : Weapon.GetActions())
		{
			if (Action)
			{
				const TCHAR* State = Action->IsRunning() ? TEXT("runs") : Weapons.CanStartAction(Action->Tag, &Weapon) ? TEXT("can start") : TEXT("can't start now");
				Actions.Add(FString::Printf(TEXT("%s %s"), *Action->Tag.ToString(), State));
			}
		}
		return Actions.IsEmpty() ? FString(TEXT("none")) : FString::Join(Actions, TEXT(", "));
	}

	void ListWeapons(const TArray<FString>& Args, UWorld* World)
	{
		const TCHAR* Command = TEXT("ModularWeapons.List");
		const UModularWeaponComponent* Weapons = FindLocalWeapons(World, Command);
		if (!Weapons)
		{
			return;
		}

		const TArray<UModularWeapon*> Owned = Weapons->GetWeapons();
		if (Owned.IsEmpty())
		{
			UE_LOG(LogModularWeapons, Display, TEXT("%s: %s has no weapons."), Command, *GetNameSafe(Weapons->GetOwner()));
		}
		for (UModularWeapon* Weapon : Owned)
		{
			const int32 SpareRounds = Weapons->GetSpareRounds(Weapon);
			UE_LOG(LogModularWeapons, Display, TEXT("%s: %s, level %d: %s. Rounds: %d of %d, and %s spare. Actions: %s."), Command, *GetNameSafe(Weapon->GetDefinition()), Weapon->GetLevel(),
				*UEnum::GetDisplayValueAsText(Weapon->GetState()).ToString(), Weapons->GetRounds(Weapon), Weapons->GetMagazineSize(Weapon),
				SpareRounds < 0 ? TEXT("endless") : *FString::FromInt(SpareRounds), *DescribeActions(*Weapons, *Weapon));
		}
		UE_LOG(LogModularWeapons, Display, TEXT("%s: endless ammo is %s."), Command,
			Weapons->GetAbilitySystem()->HasMatchingGameplayTag(ModularWeaponsTags::Cheat_EndlessAmmo) ? TEXT("on") : TEXT("off"));
	}

	void SetEndlessAmmo(const TArray<FString>& Args, UWorld* World)
	{
		const TCHAR* Command = TEXT("ModularWeapons.EndlessAmmo");
		const UModularWeaponComponent* Weapons = FindLocalWeapons(World, Command);
		if (!Weapons)
		{
			return;
		}
		if (Args.IsValidIndex(0) && Args[0] != TEXT("0") && Args[0] != TEXT("1"))
		{
			UE_LOG(LogModularWeapons, Warning, TEXT("Usage: ModularWeapons.EndlessAmmo [0|1]. 1 turns it on, 0 off, and nothing flips it."));
			return;
		}

		// A count of exactly 1 or 0, so turning it on twice never needs turning off twice.
		UAbilitySystemComponent& AbilitySystem = *Weapons->GetAbilitySystem();
		const bool bOn = Args.IsValidIndex(0) ? Args[0] == TEXT("1") : !AbilitySystem.HasMatchingGameplayTag(ModularWeaponsTags::Cheat_EndlessAmmo);
		AbilitySystem.SetLooseGameplayTagCount(ModularWeaponsTags::Cheat_EndlessAmmo, bOn ? 1 : 0);
		UE_LOG(LogModularWeapons, Display, TEXT("%s: endless ammo is %s for %s%s"), Command, bOn ? TEXT("on") : TEXT("off"), *GetNameSafe(Weapons->GetOwner()),
			bOn ? TEXT(", so no attack uses up rounds.") : TEXT("."));
	}

	FAutoConsoleVariableRef DebugVariable(
		TEXT("ModularWeapons.Debug"),
		ModularWeaponDebug::DrawnSeconds,
		TEXT("ModularWeapons.Debug <Seconds>: draws every ray, swing, flight, area and explosion of a weapon for so long, red where it reaches someone and white where it doesn't, with a point at each thing it met. 0 ends it."),
		ECVF_Cheat);

	FAutoConsoleCommandWithWorldAndArgs ListCommand(
		TEXT("ModularWeapons.List"),
		TEXT("ModularWeapons.List: logs each weapon of the local player's pawn, with whether it's out, its level, its rounds and which of its actions run or can start, and whether endless ammo is on."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&ListWeapons), ECVF_Cheat);

	FAutoConsoleCommandWithWorldAndArgs EndlessAmmoCommand(
		TEXT("ModularWeapons.EndlessAmmo"),
		TEXT("ModularWeapons.EndlessAmmo [0|1]: 1 lets the local player's pawn attack without using up rounds, also with an empty magazine, 0 ends it, and nothing flips it."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&SetEndlessAmmo), ECVF_Cheat);
}

#endif // !UE_BUILD_SHIPPING
