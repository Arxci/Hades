#pragma once

#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "ModularProjectileTestTypes.h"
#include "ModularTargetTestWorld.h"

class APawn;
class UAIPerceptionComponent;


/** A small world with someone whose weapon launches projectiles. How those are is up to the test. */
class FModularProjectileTestWorld : public FModularTargetTestWorld
{
public:
	explicit FModularProjectileTestWorld(FAutomationTestBase& InTest);
	~FModularProjectileTestWorld();

	/** Where someone at the middle aims from. */
	static const FVector Eyes;

	/** How projectiles are from now on. Those that are there already stay as they are. */
	void SetProjectiles(const FModularTestProjectileSettings& Settings);

	/** Makes a weapon asset whose attack launches one projectile, which does 10 damage. */
	UModularWeaponDefinition& MakeLauncher(FName Name);

	/** Adds someone at the middle who looks along X, with such a weapon. Its muzzle is where they aim from, unless a test puts it elsewhere. */
	UModularTestWeaponComponent& AddLauncher(const FVector& Muzzle = Eyes);
	UModularTestWeaponComponent& AddLauncher(const UModularWeaponDefinition& Weapon, const FVector& Muzzle = Eyes);

	/** Lets the attack of someone's first weapon go off once, and returns the one projectile it launched. */
	AModularTestProjectile& Launch(UModularTestWeaponComponent& Weapons, float Strength = 1.0f);

	/** The same, and lets time pass. Returns the hits On Hit told, such as "Goblin 10". */
	FString Shoot(UModularTestWeaponComponent& Weapons, double Seconds = 1.0, double FrameRate = 60.0);

	/** Adds a projectile without a weapon, such as a dart from a trap. */
	AModularTestProjectile& Spawn(const FVector& Place, const FRotator& Facing = FRotator::ZeroRotator, AActor* From = nullptr, APawn* By = nullptr);

	/** A hit effect with this amount and nothing else. */
	static FModularHitEffect MakeDamage(float Amount);

	/** Every projectile that started since the last time it was asked, in order. Null for one that's gone already. */
	TArray<AModularTestProjectile*> TakeStarted();

	int32 CountProjectiles() const;

	/** What the projectiles told since the last time it was asked. */
	TArray<FModularTestProjectileEvent> TakeTold();

	/**
	 * The same as text, with places along X, such as "Goblin at 950, explodes at 940": where it hit something, and where it was as it exploded.
	 * That one is rounded to 10, as Unreal stops a moving thing a little before what it hits.
	 */
	FString TakeEvents();

	/** Adds a box that can be hit, and remembers each hit. */
	UModularTestHitReceiver& AddListener(FName Name, const FVector& Place, const FVector& HalfSize = FVector(50.0));

	/** The same for a pawn on a team. */
	UModularTestHitReceiver& AddPerson(FName Name, const FVector& Place, uint8 Team);

	/** The hits someone heard of since the last time they were asked, such as "Goblin 10 by Hero". */
	static FString TakeReceived(UModularTestHitReceiver& Receiver);

	/** Moves an actor to a place as one that walks there. Returns what stopped it, or None. */
	static FString Walk(AActor& Actor, const FVector& Place);

	/** Adds someone who hears everything. */
	UAIPerceptionComponent& AddEars(const FVector& Place);

	/** The tag of the noise they heard of someone since the last time they were asked, or None. */
	FName TakeNoise(UAIPerceptionComponent& Ears, const AActor& Noisy);
};

#endif // WITH_DEV_AUTOMATION_TESTS
