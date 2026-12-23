#pragma once

#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "UObject/Package.h"
#include "UObject/StrongObjectPtr.h"

#include "ModularDamageTestWorld.h"
#include "ModularWeapon.h"
#include "ModularWeaponDefinition.h"
#include "ModularWeaponTestTypes.h"


/** A small world for one test of weapons, with short ways to make a weapon asset, to give it to someone and to let time pass. */
class FModularWeaponTestWorld : public FModularDamageTestWorld
{
public:
	using FModularDamageTestWorld::FModularDamageTestWorld;

	/** Adds someone with a body, an ability system and a Weapon Component, who starts with these weapons. */
	UModularTestWeaponComponent& AddUser(const TArray<FModularStartingWeapon>& StartingWeapons = {}, const FVector& Place = FVector::ZeroVector);

	/** The same for a player, whose ability system is on their player state. */
	UModularTestWeaponComponent& AddPlayerUser(const TArray<FModularStartingWeapon>& StartingWeapons = {}, const FVector& Place = FVector::ZeroVector);

	UModularTestWeaponComponent& AddWeaponComponent(AActor& Actor, const TArray<FModularStartingWeapon>& StartingWeapons = {});

	/** A weapon of someone, by its place among all they have. Without one, the test fails, and goes on with an empty one. */
	UModularWeapon& GetWeapon(const UModularWeaponComponent& Component, int32 Index = 0);

	/** Makes a weapon asset with nothing in it yet. */
	UModularWeaponDefinition& MakeWeapon(FName Name);

	/** Makes a weapon asset with a magazine for this many bullets, and nothing else. */
	UModularWeaponDefinition& MakeGun(FName Name, float MagazineSize);

	/** Makes a part of a weapon asset, such as one of its actions, or a trigger of an attack. */
	template <typename T>
	static T& MakePart(UObject& Owner)
	{
		return *NewObject<T>(&Owner);
	}

	template <typename T>
	static T& AddAction(UModularWeaponDefinition& Weapon)
	{
		T& Action = MakePart<T>(Weapon);
		Weapon.Actions.Add(&Action);
		return Action;
	}

	static void AddStat(UModularWeaponDefinition& Weapon, FGameplayTag Stat, float Number);
	static void AddMagazine(UModularWeaponDefinition& Weapon, FGameplayTag Rounds, const FModularNumber& Size, FGameplayTag Ammo);

	/** Value times a stat. */
	static FModularNumber MakeNumber(float Value, FGameplayTag Stat);

	static FModularStartingWeapon MakeStart(const UModularWeaponDefinition& Weapon, bool bDrawn = true, int32 Level = 1);

	/** Lets one frame pass. */
	void Tick(float Seconds = 1.0f / 60.0f);

	/** Lets time pass in frames of this length. The last one ends at that time or a little after it. */
	void TickFor(double Seconds, float FrameTime = 1.0f / 60.0f);

	double GetTime() const;

private:
	/** The assets the test made, which nothing else may refer to yet. */
	TArray<TStrongObjectPtr<UObject>> Assets;
};

#endif // WITH_DEV_AUTOMATION_TESTS
