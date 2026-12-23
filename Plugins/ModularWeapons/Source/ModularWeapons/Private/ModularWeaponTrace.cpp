#include "ModularWeaponTrace.h"

#include "CollisionShape.h"
#include "Components/MeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"

#include "ModularDamageLibrary.h"
#include "ModularWeapon.h"
#include "ModularWeaponDebug.h"
#include "ModularWeaponDefinition.h"
#include "ModularWeaponHits.h"
#include "ModularWeapons.h"
#include "ModularWeaponsLog.h"
#include "ModularWeaponsSettings.h"
#include "Projectiles/ModularProjectile.h"

namespace
{
	/** Finds what the rays of one attack meet. */
	class FRayFinder
	{
	public:
		FRayFinder(const UWorld& InWorld, const AActor* InUser, const FModularWeaponRays& InRays)
			: World(InWorld)
			, User(InUser)
			, Rays(InRays)
			, Channel(GetDefault<UModularWeaponsSettings>()->WeaponChannel)
			, Params(ModularWeaponTrace::MakeParams(InUser))
		{
		}

		/** What a ray meets on a line, in order, and where it ends. */
		TArray<FHitResult> Follow(const FVector& Start, const FVector& Direction) const;

		/** Whether something else is on the way from a place to where something was hit. */
		bool IsBlocked(const FVector& From, const FHitResult& Hit, TArray<const AActor*> LeftOut = {}) const;

	private:
		/**
		 * The first thing on the way to End that stops a ray, or End itself without one. Whoever it goes through is added to LeftOut. Someone who
		 * stops it although they're left out counts as a wall, so nothing looks for the next one forever.
		 */
		FHitResult FindFirst(const FVector& Start, const FVector& End, float Radius, TArray<const AActor*>& LeftOut) const;

		const UWorld& World;
		const AActor* User;
		const FModularWeaponRays& Rays;
		const ECollisionChannel Channel;
		FCollisionQueryParams Params;
	};

	FHitResult FRayFinder::FindFirst(const FVector& Start, const FVector& End, float Radius, TArray<const AActor*>& LeftOut) const
	{
		FCollisionQueryParams RayParams = Params;
		RayParams.AddIgnoredActors(LeftOut);

		FHitResult Met;
		while (Radius > 0.0f
			? World.SweepSingleByChannel(Met, Start, End, FQuat::Identity, Channel, FCollisionShape::MakeSphere(Radius), RayParams)
			: World.LineTraceSingleByChannel(Met, Start, End, Channel, RayParams))
		{
			const AActor* Actor = Met.GetActor();
			if (!ModularWeaponTrace::LetsPass(Actor, User, Rays.HitEffects) || LeftOut.Contains(Actor))
			{
				return Met;
			}
			LeftOut.Add(Actor);
			RayParams.AddIgnoredActor(Actor);
		}

		Met.Location = End;
		Met.ImpactPoint = End;
		Met.Distance = static_cast<float>(FVector::Dist(Start, End));
		return Met;
	}

	bool FRayFinder::IsBlocked(const FVector& From, const FHitResult& Hit, TArray<const AActor*> LeftOut) const
	{
		const FHitResult Met = FindFirst(From, Hit.ImpactPoint, 0.0f, LeftOut);
		const bool bIsThere = FVector::DistSquared(Met.ImpactPoint, Hit.ImpactPoint) < 1.0;

		// Another part of the same target is as good. Another part of the same wall isn't, as a whole house can be one actor.
		const bool bIsSameTarget = Met.GetActor() == Hit.GetActor() && UModularDamageLibrary::CanBeHit(Met.GetActor());
		return !bIsThere && !bIsSameTarget;
	}

	TArray<FHitResult> FRayFinder::Follow(const FVector& Start, const FVector& Direction) const
	{
		const FVector End = Start + Direction * FMath::Max(Rays.Range, 0.0f);
		const int32 MaxTargets = FMath::Max(Rays.MaxTargets, 1);
		TArray<const AActor*> Passed;
		TArray<FHitResult> HitResults;

		// Its middle comes first, as that's what the user aims at.
		FHitResult Met = FindFirst(Start, End, 0.0f, Passed);
		while (UModularDamageLibrary::CanBeHit(Met.GetActor()) && !Passed.Contains(Met.GetActor()))
		{
			HitResults.Add(Met);
			if (HitResults.Num() == MaxTargets)
			{
				return HitResults;
			}
			Passed.Add(Met.GetActor());
			Met = FindFirst(Start, End, 0.0f, Passed);
		}
		const FHitResult Ended = Met;

		// Then whom the rest of a thick one touches, up to there. A wall only stops its middle, or it would catch on every door frame, but nobody is
		// hit through a wall beside it.
		if (Rays.Radius > 0.0f && Ended.Distance > 0.0f)
		{
			TArray<const AActor*> Touched = Passed;
			Met = FindFirst(Start, Ended.Location, Rays.Radius, Touched);
			while (Met.bBlockingHit && !Touched.Contains(Met.GetActor()) && HitResults.Num() < MaxTargets)
			{
				if (UModularDamageLibrary::CanBeHit(Met.GetActor()) && !IsBlocked(Met.Location, Met, Passed))
				{
					HitResults.Add(Met);
					Passed.Add(Met.GetActor());
				}
				Touched.Add(Met.GetActor());
				Met = FindFirst(Start, Ended.Location, Rays.Radius, Touched);
			}
			HitResults.StableSort([](const FHitResult& First, const FHitResult& Second) { return First.Distance < Second.Distance; });
		}

		if (HitResults.Num() < MaxTargets)
		{
			HitResults.Add(Ended);
		}
		return HitResults;
	}

	/** For a weapon's user, or for the source of a projectile's hits. */
	template <typename HitEffectType, typename UserType>
	bool IsPassed(const AActor* Actor, const UserType& User, TConstArrayView<HitEffectType> HitEffects)
	{
		const AActor* Holder = Actor;
		while (Holder && !UModularDamageLibrary::CanBeHit(Holder))
		{
			if (Holder->IsA<AModularProjectile>())
			{
				return true;
			}
			Holder = Holder->GetAttachParentActor();
		}
		return Holder && !ModularWeaponHits::AreFor(HitEffects, User, *Holder);
	}
}


TArray<TArray<FHitResult>> ModularWeaponTrace::FindHits(const UModularWeapon& Weapon, const FModularWeaponRays& Rays)
{
	TArray<TArray<FHitResult>> Results;
	const UWorld* World = Weapon.GetWorld();
	if (!World)
	{
		return Results;
	}

	const FRayFinder Finder(*World, Weapon.GetUser(), Rays);
	const TOptional<FVector> Muzzle = FindMuzzle(Weapon, Rays.MuzzleSocket);
	for (int32 Index = 0; Index < FMath::Max(Rays.Count, 1); ++Index)
	{
		FVector Start = Rays.AimStart;
		FVector Direction = FMath::VRandCone(Rays.AimDirection, FMath::DegreesToRadians(Rays.Spread));
		TArray<FHitResult>& Ray = Results.Add_GetRef(Finder.Follow(Start, Direction));
		if (Muzzle)
		{
			// With something else in between, such as the wall the weapon is behind, it starts at the muzzle instead. A muzzle that is past what's there
			// changes nothing.
			const FVector Way = Ray[0].ImpactPoint - *Muzzle;
			if ((Way | Direction) > 0.0 && Finder.IsBlocked(*Muzzle, Ray[0]))
			{
				Start = *Muzzle;
				Direction = Way.GetSafeNormal();
				Ray = Finder.Follow(Start, Direction);
			}
		}
		ModularWeaponDebug::DrawRay(*World, Start, Direction, Rays.Radius, Ray);
	}
	return Results;
}

TArray<FHitResult> ModularWeaponTrace::FindTargetsBetween(const UModularWeapon& Weapon, const FVector& Start, const FVector& End, TConstArrayView<FModularWeaponHitEffect> HitEffects)
{
	const UWorld* World = Weapon.GetWorld();
	const FVector Way = End - Start;
	if (!World || Way.IsNearlyZero())
	{
		return {};
	}

	FModularWeaponRays Rays;
	Rays.Range = static_cast<float>(Way.Size());
	Rays.MaxTargets = MAX_int32;
	Rays.HitEffects = HitEffects;
	return FRayFinder(*World, Weapon.GetUser(), Rays).Follow(Start, Way.GetSafeNormal()).FilterByPredicate([](const FHitResult& HitResult)
	{
		return UModularDamageLibrary::CanBeHit(HitResult.GetActor());
	});
}

FVector ModularWeaponTrace::FindAimedAt(const UModularWeapon& Weapon, const FVector& AimStart, const FVector& AimDirection, TConstArrayView<FModularWeaponHitEffect> HitEffects)
{
	FModularWeaponRays Rays;
	Rays.Range = 10000.0f;
	Rays.HitEffects = HitEffects;
	const UWorld* World = Weapon.GetWorld();
	return World ? FRayFinder(*World, Weapon.GetUser(), Rays).Follow(AimStart, AimDirection).Last().ImpactPoint : AimStart + AimDirection * Rays.Range;
}

bool ModularWeaponTrace::FindInTheWay(const UWorld& World, const FModularProjectileSweep& Sweep, FHitResult& OutHit)
{
	FCollisionQueryParams Params = Sweep.Params;
	TArray<const AActor*> LeftOut;
	while (World.SweepSingleByChannel(OutHit, Sweep.Start, Sweep.End, FQuat::Identity, Sweep.Channel, FCollisionShape::MakeSphere(Sweep.Radius), Params, Sweep.Responses))
	{
		// Someone who is there again although they're left out stops it, so this ends.
		const AActor* Actor = OutHit.GetActor();
		if (!LetsPass(Actor, Sweep.Source, Sweep.HitEffects) || LeftOut.Contains(Actor))
		{
			return true;
		}
		LeftOut.Add(Actor);
		Params.AddIgnoredActor(Actor);
	}
	return false;
}

TOptional<FVector> ModularWeaponTrace::FindMuzzle(const UModularWeapon& Weapon, FName Socket)
{
	if (const UMeshComponent* Mesh = Weapon.FindMeshWithSocket(Socket))
	{
		return Mesh->GetSocketLocation(Socket);
	}

	if (!Socket.IsNone() && Weapon.FindMesh() && Weapon.GetDefinition() && ModularWeaponsLog::IsFirst(Weapon, *Weapon.GetDefinition(), Socket))
	{
		UE_LOG(LogModularWeapons, Warning, TEXT("[Weapons] The meshes of %s have no socket named %s, so its attacks only go by where its user aims from. Add that socket, or correct the Muzzle Socket that names it."),
			*GetNameSafe(Weapon.GetDefinition()), *Socket.ToString());
	}
	return {};
}

FCollisionQueryParams ModularWeaponTrace::MakeParams(const AActor* User)
{
	FCollisionQueryParams Params(SCENE_QUERY_STAT(ModularWeaponTrace), true, User);
	Params.bReturnPhysicalMaterial = true;
	if (User)
	{
		TArray<AActor*> Held;
		User->GetAttachedActors(Held, true, true);
		Params.AddIgnoredActors(Held);
	}
	return Params;
}

bool ModularWeaponTrace::LetsPass(const AActor* Actor, const AActor* User, TConstArrayView<FModularWeaponHitEffect> HitEffects)
{
	return IsPassed(Actor, User, HitEffects);
}

bool ModularWeaponTrace::LetsPass(const AActor* Actor, const FModularHitSource& Source, TConstArrayView<FModularHitEffect> HitEffects)
{
	return IsPassed(Actor, Source, HitEffects);
}
