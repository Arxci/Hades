#pragma once

#include "CoreMinimal.h"

#include "CollisionQueryParams.h"
#include "Engine/EngineTypes.h"
#include "Engine/HitResult.h"

#include "ModularHitTypes.h"
#include "ModularWeaponTypes.h"

class AActor;
class UModularWeapon;
class UWorld;


/** The rays one attack sends, such as a shotgun's eight. */
struct FModularWeaponRays
{
	/** Where the user aims from, and which way. */
	FVector AimStart = FVector::ZeroVector;
	FVector AimDirection = FVector::ForwardVector;

	/** The most each of them strays from there, in degrees. */
	float Spread = 0.0f;

	/** How many there are. 0 or less counts as 1. */
	int32 Count = 1;

	/** How far each one reaches, in centimeters, and how thick it is. */
	float Range = 0.0f;
	float Radius = 0.0f;

	/** How many targets each one hits before it stops. 0 or less counts as 1. */
	int32 MaxTargets = 1;

	/** Where they come out of the weapon, for the second check. None leaves that check out. */
	FName MuzzleSocket;

	/** They go through whoever none of these is for. Without any, everyone stops them. */
	TConstArrayView<FModularWeaponHitEffect> HitEffects;
};


/** A look ahead of a projectile, along a straight line. */
struct FModularProjectileSweep
{
	FVector Start = FVector::ZeroVector;
	FVector End = FVector::ZeroVector;

	/** How far around its line it hits, in centimeters. 0 only looks along the line itself. */
	float Radius = 0.0f;

	/** What stops it blocks this channel. */
	ECollisionChannel Channel = ECC_WorldDynamic;

	/** What the projectile itself blocks, when Channel is what kind of object it is. */
	FCollisionResponseParams Responses;
	FCollisionQueryParams Params;

	/** Who launched it, and what it does. It goes through whoever none of these is for, seen from the user. */
	FModularHitSource Source;
	TConstArrayView<FModularHitEffect> HitEffects;
};


/** What shots, and whatever else flies from a weapon, would hit. */
namespace ModularWeaponTrace
{
	/**
	 * Follows each ray from where the user aims, and then from the muzzle to what's there. What stops it blocks the project's Weapon Channel.
	 * Returns what each one met, in order. The last one is where it ended: at a wall, at its last target, or in the air, which isn't a blocking
	 * hit and names nobody.
	 */
	TArray<TArray<FHitResult>> FindHits(const UModularWeapon& Weapon, const FModularWeaponRays& Rays);

	/**
	 * Whoever is between two places, nearest first, such as someone so close to the user that a muzzle is past them.
	 * @param HitEffects It goes through whoever none of these is for.
	 */
	TArray<FHitResult> FindTargetsBetween(const UModularWeapon& Weapon, const FVector& Start, const FVector& End, TConstArrayView<FModularWeaponHitEffect> HitEffects);

	/**
	 * Where a socket really is, for a check from there. Unset when nothing has it, such as for an enemy without a mesh. A weapon whose own meshes
	 * miss it gets a warning, once.
	 */
	TOptional<FVector> FindMuzzle(const UModularWeapon& Weapon, FName Socket);

	/** The place the user aims at, up to 100 meters away, for something that flies there. It looks through whoever none of the Hit Effects is for. */
	FVector FindAimedAt(const UModularWeapon& Weapon, const FVector& AimStart, const FVector& AimDirection, TConstArrayView<FModularWeaponHitEffect> HitEffects);

	/** The first thing that would stop a projectile on a line. False when nothing would. */
	bool FindInTheWay(const UWorld& World, const FModularProjectileSweep& Sweep, FHitResult& OutHit);

	/** For a trace that goes through the user and everything attached to them, such as what they hold. It's against complex collision. */
	FCollisionQueryParams MakeParams(const AActor* User);

	/**
	 * Whether an attack goes through an actor: someone none of the Hit Effects is for, what such a one holds, or a projectile that nobody can hit,
	 * such as an arrow that sticks in the next target.
	 */
	bool LetsPass(const AActor* Actor, const AActor* User, TConstArrayView<FModularWeaponHitEffect> HitEffects);
	bool LetsPass(const AActor* Actor, const FModularHitSource& Source, TConstArrayView<FModularHitEffect> HitEffects);
}
