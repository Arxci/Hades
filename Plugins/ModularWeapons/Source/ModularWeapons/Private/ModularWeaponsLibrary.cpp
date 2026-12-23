#include "ModularWeaponsLibrary.h"

#include "Abilities/GameplayAbility.h"

#include "Actions/ModularWeaponAction.h"
#include "ModularWeapon.h"
#include "ModularWeaponComponent.h"
#include "ModularWeaponHits.h"
#include "ModularWeapons.h"
#include "ModularWeaponsLog.h"
#include "ModularWeaponTrace.h"
#include "Projectiles/ModularProjectile.h"
#include "Projectiles/ModularProjectileLauncher.h"


UModularWeapon* UModularWeaponsLibrary::GetWeaponFromAbility(const UGameplayAbility* Ability)
{
	// Unreal can also ask an ability's class whether it can start, which has no user and no weapon.
	const bool bHasUser = Ability && Ability->IsInstantiated() && Ability->GetCurrentActorInfo();
	const UModularWeaponPart* Source = bHasUser ? Cast<UModularWeaponPart>(Ability->GetCurrentSourceObject()) : nullptr;
	return Source ? Source->GetWeapon() : nullptr;
}

TArray<FHitResult> UModularWeaponsLibrary::WeaponTrace(UModularWeapon* Weapon, float Range, int32 Rays, float Spread, float Radius, FName MuzzleSocket)
{
	TArray<FHitResult> HitResults;
	if (!Weapon)
	{
		ModularWeaponsLog::WarnAboutNoWeapon(TEXT("Weapon Trace"));
		return HitResults;
	}

	if (const UModularWeaponComponent* Component = Weapon->GetWeaponComponent())
	{
		FModularWeaponRays Sent;
		Component->FindAim(Sent.AimStart, Sent.AimDirection);
		Sent.Spread = Spread;
		Sent.Count = Rays;
		Sent.Range = Range;
		Sent.Radius = Radius;
		Sent.MuzzleSocket = MuzzleSocket;
		for (const TArray<FHitResult>& Ray : ModularWeaponTrace::FindHits(*Weapon, Sent))
		{
			HitResults.Add(Ray.Last());
		}
	}
	return HitResults;
}

AModularProjectile* UModularWeaponsLibrary::LaunchWeaponProjectile(UModularWeapon* Weapon, TSubclassOf<AModularProjectile> Projectile, const TArray<FModularWeaponHitEffect>& HitEffects,
	FVector Velocity, float Strength, FName MuzzleSocket)
{
	if (!Weapon)
	{
		ModularWeaponsLog::WarnAboutNoWeapon(TEXT("Launch Weapon Projectile"));
		return nullptr;
	}
	if (!Projectile)
	{
		UE_LOG(LogModularWeapons, Warning, TEXT("[Weapons] Launch Weapon Projectile has no Projectile, so it launches nothing. Pick a Blueprint child of Modular Projectile."));
		return nullptr;
	}

	// One that is only dropped faces the way its user does.
	const AActor* User = Weapon->GetUser();
	const FRotator Facing = Velocity.IsNearlyZero() && User ? User->GetActorRotation() : Velocity.Rotation();
	return FModularProjectileLauncher(*Weapon, Projectile, HitEffects, MuzzleSocket, Strength).Launch(Velocity, Facing);
}

int32 UModularWeaponsLibrary::ApplyWeaponHits(UModularWeapon* Weapon, const TArray<FHitResult>& HitResults, const TArray<FModularWeaponHitEffect>& HitEffects, float Strength)
{
	if (!Weapon)
	{
		ModularWeaponsLog::WarnAboutNoWeapon(TEXT("Apply Weapon Hits"));
		return 0;
	}

	int32 Landed = 0;
	ModularWeaponHits::Land(*Weapon, HitResults, HitEffects, Strength, [Weapon, &Landed](const FModularHit& Hit)
	{
		++Landed;
		ModularWeaponHits::Tell(Weapon, Hit);
	});
	return Landed;
}
