#pragma once

#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Engine/HitResult.h"

#include "ModularTargetTestTypes.h"
#include "ModularWeaponTestWorld.h"

class AAIController;
class UBoxComponent;
class USphereComponent;


/** A small world with someone who shoots, and boxes to aim at: some that can be hit, and some that only stand in the way. */
class FModularTargetTestWorld : public FModularWeaponTestWorld
{
public:
	using FModularWeaponTestWorld::FModularWeaponTestWorld;

	/** Adds a pawn that looks along X, with a Weapon Component. Nobody controls it until a test gives it to a player or an AI. */
	UModularTestWeaponComponent& AddShooter(const TArray<FModularStartingWeapon>& StartingWeapons = {}, const FVector& Place = FVector::ZeroVector);

	/** The pawn of Add Shooter, such as for the cues that played on it. */
	static AModularTestShooter& GetShooter(const UModularWeaponComponent& Weapons);

	/** Gives a shooter to a player, who looks from its eyes along X until a test moves the camera. */
	AModularTestCamera& AddPlayerController(const UModularWeaponComponent& Weapons);

	/** Gives a shooter to an AI. */
	AAIController& AddAIController(const UModularWeaponComponent& Weapons);

	/** Adds someone who aims where a socket of their weapon points. */
	UModularTestWeaponComponent_Turret& AddTurret(const TArray<FModularStartingWeapon>& StartingWeapons, FName Barrel);

	/** Adds an attack to a weapon asset, which does 10 damage to whoever it hits. Returns how it reaches them. */
	template <typename T>
	static T& AddAttack(UModularWeaponDefinition& Weapon)
	{
		UModularWeaponAction_Attack& Attack = AddAction<UModularWeaponAction_Attack>(Weapon);
		Attack.HitEffects.AddDefaulted_GetRef().Amount = 10.0f;
		T& Delivery = MakePart<T>(Attack);
		Attack.Delivery = &Delivery;
		return Delivery;
	}

	/** The attack of someone's first weapon, and how it reaches whoever it hits. They are the weapon's own copies. */
	UModularWeaponAction_Attack& GetAttack(const UModularWeaponComponent& Weapons);

	template <typename T>
	T& GetDelivery(const UModularWeaponComponent& Weapons)
	{
		return *CastChecked<T>(GetAttack(Weapons).Delivery);
	}

	/** Makes the attack of someone's first weapon, as it is when it goes off. */
	FModularAttack MakeAttack(const UModularWeaponComponent& Weapons, float Strength = 1.0f);

	/**
	 * Lets the attack of someone's first weapon reach whoever it hits, without its trigger, its costs and all the rest. Returns the hits On Hit
	 * told, with their damage, such as "Goblin 10, Troll 5".
	 */
	FString Deliver(UModularTestWeaponComponent& Weapons, float Strength = 1.0f);

	/** The hits On Hit told since the last time it was asked, as Deliver returns them. */
	static FString TakeHits(UModularTestWeaponComponent& Weapons);

	/** Adds a mesh with a socket to an actor, placed from the actor's middle. */
	static UModularTestMesh& AddSocket(AActor& Actor, FName Socket, const FTransform& Offset);

	/** Adds a box that can be hit. Its name shows in the lists a test compares, so each one is there once. */
	AActor& AddTarget(FName Name, const FVector& Place, const FVector& HalfSize = FVector(50.0));

	/** Adds a box that only stands in the way. */
	AActor& AddWall(FName Name, const FVector& Place, const FVector& HalfSize);

	/** Adds someone on a team, whose body is a box as large as that of a target. */
	AModularTestShooter& AddFighter(FName Name, const FVector& Place, uint8 Team);

	/** Puts a pawn on a team, through an AI that controls it. */
	void SetTeam(APawn& Pawn, uint8 Team);

	/** Attaches an actor to another one where it is, such as a shield. */
	static void Attach(AActor& Actor, AActor& Parent);

	/** Adds one more box to an actor, placed from the actor's middle. */
	static UBoxComponent& AddPart(AActor& Actor, FName Name, const FVector& Offset, const FVector& HalfSize);

	/** Adds a sphere that only notices who comes near, such as what an enemy sees with. */
	static USphereComponent& AddTrigger(AActor& Actor, float Radius);

	/** Whom hit results name, in their order, such as "Goblin, Wall". */
	static FString GetNames(const TArray<FHitResult>& HitResults);
};

#endif // WITH_DEV_AUTOMATION_TESTS
