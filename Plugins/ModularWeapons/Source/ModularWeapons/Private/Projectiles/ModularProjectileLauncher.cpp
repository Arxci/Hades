#include "Projectiles/ModularProjectileLauncher.h"

#include "Components/SphereComponent.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"

#include "ModularWeapon.h"
#include "ModularWeaponTrace.h"
#include "Projectiles/ModularProjectile.h"


FModularProjectileLauncher::FModularProjectileLauncher(const UModularWeapon& Weapon, TSubclassOf<AModularProjectile> InClass, const TArray<FModularWeaponHitEffect>& InHitEffects, FName MuzzleSocket, float Strength)
	: Class(InClass)
	, User(Weapon.GetUser())
	, Source(Weapon.MakeHitSource(Strength))
	, HitEffects(Weapon.GetHitEffects(InHitEffects))
	, Start(FindStart(Weapon, MuzzleSocket))
{
}

FVector FModularProjectileLauncher::FindStart(const UModularWeapon& Weapon, FName MuzzleSocket) const
{
	// Only for its warning about a weapon whose mesh misses that socket. It starts where the player sees the socket, which can be elsewhere.
	ModularWeaponTrace::FindMuzzle(Weapon, MuzzleSocket);
	const FVector Muzzle = Weapon.GetWeaponSocketTransform(MuzzleSocket, true).GetLocation();

	const UWorld* World = Weapon.GetWorld();
	const USphereComponent* Collision = Class ? GetDefault<AModularProjectile>(Class)->Collision : nullptr;
	if (!World || !Collision || !Collision->IsQueryCollisionEnabled())
	{
		return Muzzle;
	}

	// From their eyes, as a camera over the shoulder can be on the other side of a wall. What isn't a pawn has none, so from where it aims.
	const APawn* Pawn = Cast<APawn>(User);
	FModularProjectileSweep Sweep;
	Sweep.Start = Pawn ? Pawn->GetPawnViewLocation() : Weapon.GetWeaponSocketTransform(NAME_None).GetLocation();
	Sweep.End = Muzzle;
	Sweep.Radius = static_cast<float>(Collision->GetUnscaledSphereRadius() * Collision->GetRelativeScale3D().GetAbsMin());
	Sweep.Channel = Collision->GetCollisionObjectType();
	Sweep.Responses.CollisionResponse = Collision->GetCollisionResponseToChannels();
	Sweep.Params = ModularWeaponTrace::MakeParams(User.Get());
	Sweep.Params.bTraceComplex = Collision->bTraceComplexOnMove;
	Sweep.Source = Source;
	Sweep.HitEffects = HitEffects;

	FHitResult Met;
	if (!ModularWeaponTrace::FindInTheWay(*World, Sweep, Met))
	{
		return Muzzle;
	}

	// A little before what's there, so it isn't inside it already.
	float Distance = 1.0f;
	if (Met.bStartPenetrating)
	{
		// It's too thick to fit at their eyes, such as under a low ceiling, so its middle has to do.
		Distance = Sweep.Radius;
		Sweep.Radius = 0.0f;
		if (!ModularWeaponTrace::FindInTheWay(*World, Sweep, Met))
		{
			return Muzzle;
		}
	}
	return Met.Location - (Muzzle - Sweep.Start).GetSafeNormal() * FMath::Min(Distance, Met.Distance);
}

AModularProjectile* FModularProjectileLauncher::Launch(const FVector& Velocity, const FRotator& Facing, float ExplosionRadius, UModularWeaponAction_Attack* Attack) const
{
	AActor* Owner = User.Get();
	UWorld* World = Owner ? Owner->GetWorld() : nullptr;
	if (!World || !Class)
	{
		return nullptr;
	}

	APawn* Pawn = Cast<APawn>(Owner);
	const FTransform Transform(Facing, Start);
	AModularProjectile* Projectile = World->SpawnActorDeferred<AModularProjectile>(Class, Transform, Owner, Pawn ? Pawn : Owner->GetInstigator(), ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (!Projectile)
	{
		return nullptr;
	}
	Projectile->Launch(Source, HitEffects, Velocity, ExplosionRadius);
	Projectile->Attack = Attack;
	Projectile->FinishSpawning(Transform);
	return IsValid(Projectile) ? Projectile : nullptr;
}
