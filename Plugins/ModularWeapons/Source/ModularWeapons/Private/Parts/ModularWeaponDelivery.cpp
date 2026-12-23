#include "Parts/ModularWeaponDelivery.h"

#include "Animation/AnimMontage.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "GameFramework/ProjectileMovementComponent.h"

#include "Actions/ModularWeaponAction.h"
#include "Animation/ModularWeaponPlayback.h"
#include "ModularDamageLibrary.h"
#include "ModularWeapon.h"
#include "ModularWeaponComponent.h"
#include "ModularWeaponCues.h"
#include "ModularWeaponDebug.h"
#include "ModularWeaponRules.h"
#include "ModularWeaponSwing.h"
#include "ModularWeaponTrace.h"
#include "ModularWeaponValidation.h"
#include "Parts/ModularWeaponTrigger.h"
#include "Projectiles/ModularProjectile.h"
#include "Projectiles/ModularProjectileLauncher.h"


void UModularWeaponDelivery::Deliver_Implementation(const FModularAttack& Attack)
{
}

void UModularWeaponDelivery::OnTick_Implementation(float DeltaSeconds)
{
}

void UModularWeaponDelivery::Stop_Implementation()
{
}

void UModularWeaponDelivery::ReportHits(const FModularAttack& Attack, const TArray<FHitResult>& HitResults)
{
	if (UModularWeaponAction_Attack* Action = GetTypedOuter<UModularWeaponAction_Attack>())
	{
		Action->LandHits(Attack, HitResults);
	}
}


void UModularWeaponDelivery_Trace::Deliver_Implementation(const FModularAttack& Attack)
{
	const UModularWeapon* Weapon = GetWeapon();
	const UModularWeaponAction_Attack* Action = GetTypedOuter<UModularWeaponAction_Attack>();
	if (!Weapon || !Action)
	{
		return;
	}

	FModularWeaponRays Sent;
	Sent.AimStart = Attack.AimStart;
	Sent.AimDirection = Attack.AimDirection;
	Sent.Spread = Attack.Spread;
	Sent.Count = ModularWeaponRules::ToCount(GetNumber(Rays));
	Sent.Range = GetNumber(Range);
	Sent.Radius = GetNumber(Radius);
	Sent.MaxTargets = ModularWeaponRules::ToCount(GetNumber(MaxTargets));
	Sent.MuzzleSocket = MuzzleSocket;
	Sent.HitEffects = Action->HitEffects;
	const TArray<TArray<FHitResult>> Results = ModularWeaponTrace::FindHits(*Weapon, Sent);

	// Where the muzzle is now, as a hit can take the weapon away.
	const FGameplayTag TrailCue = Action->Cues.Trail;
	const FGameplayCueParameters Muzzle = ModularWeaponCues::MakeParameters(*Weapon, MuzzleSocket);

	TArray<FHitResult> HitResults;
	for (const TArray<FHitResult>& Ray : Results)
	{
		HitResults.Append(Ray);
	}
	ReportHits(Attack, HitResults);

	for (const TArray<FHitResult>& Ray : Results)
	{
		ModularWeaponCues::PlayTrail(*Weapon, TrailCue, Muzzle, Ray.Last());
	}
}


void UModularWeaponDelivery_Projectile::Deliver_Implementation(const FModularAttack& Attack)
{
	const UModularWeapon* Weapon = GetWeapon();
	UModularWeaponAction_Attack* Action = GetTypedOuter<UModularWeaponAction_Attack>();
	UClass* Class = Projectile.LoadSynchronous();
	if (!Weapon || !Action || !Class)
	{
		return;
	}

	// All of it is worked out before the first one starts, as the game's own code in its Begin Play can take the weapon away.
	const FModularProjectileLauncher Launcher(*Weapon, Class, Action->HitEffects, MuzzleSocket, Attack.Strength);
	FVector Direction = ModularWeaponTrace::FindAimedAt(*Weapon, Attack.AimStart, Attack.AimDirection, Action->HitEffects) - Launcher.GetStart();
	if ((Direction | Attack.AimDirection) <= 0.0)
	{
		// It starts past what the user aims at, such as right in front of a wall.
		Direction = Attack.AimDirection;
	}

	float StartSpeed = GetNumber(Speed);
	if (StartSpeed <= 0.0f)
	{
		StartSpeed = GetDefault<AModularProjectile>(Class)->Movement->InitialSpeed;
	}
	if (bChargeChangesSpeed)
	{
		StartSpeed *= Attack.Strength;
	}

	const float Reach = GetNumber(ExplosionRadius);
	TArray<FRotator> Facings;
	const int32 Sent = FMath::Max(ModularWeaponRules::ToCount(GetNumber(Count)), 1);
	for (int32 Index = 0; Index < Sent; ++Index)
	{
		FRotator& Facing = Facings.Add_GetRef(FMath::VRandCone(Direction, FMath::DegreesToRadians(Attack.Spread)).Rotation());
		Facing.Pitch = FMath::Clamp(Facing.Pitch + UpwardAngle, -90.0, 90.0);
	}
	for (const FRotator& Facing : Facings)
	{
		Launcher.Launch(Facing.Vector() * StartSpeed, Facing, Reach, Action);
	}
}


void UModularWeaponDelivery_Swing::Prepare()
{
	UModularWeapon* Weapon = GetWeapon();
	const UModularWeaponAction_Attack* Action = GetTypedOuter<UModularWeaponAction_Attack>();
	if (!Weapon || !Action)
	{
		return;
	}

	if (Swing)
	{
		Swing->Skip();
	}
	else
	{
		Swing = MakeShared<FModularWeaponSwing>(*Weapon, StartSocket, EndSocket, GetWeaponComponent());
	}

	// What the animation went through until now doesn't count either, so both go on from the same moment.
	UModularWeaponComponent::FindPlayback(*Weapon).TakeSwingParts(*Action);
}

void UModularWeaponDelivery_Swing::CallOff()
{
	Swing.Reset();
}

void UModularWeaponDelivery_Swing::Deliver_Implementation(const FModularAttack& Attack)
{
	LastAttack = Attack;
}

void UModularWeaponDelivery_Swing::OnTick_Implementation(float DeltaSeconds)
{
	UModularWeapon* Weapon = GetWeapon();
	const UModularWeaponAction_Attack* Action = GetTypedOuter<UModularWeaponAction_Attack>();
	if (!Swing || !Weapon || !Action)
	{
		return;
	}

	// Only a Max Targets of 0 itself is everyone, and not one that a stat makes that small.
	const int32 Targets = MaxTargets.Value > 0.0f ? FMath::Max(ModularWeaponRules::ToCount(GetNumber(MaxTargets)), 1) : 0;
	const TArray<FModularWeaponSwingPart> Parts = UModularWeaponComponent::FindPlayback(*Weapon).TakeSwingParts(*Action);
	const TArray<TArray<FHitResult>> Results = Swing->Follow(GetNumber(Radius), Parts, Action->HitEffects, Targets);

	// What a hit sets off can end the attack, or start the next one, and then nothing more of this one counts.
	const TSharedPtr<FModularWeaponSwing> ThisSwing = Swing;
	const FModularAttack Attack = LastAttack;
	for (const TArray<FHitResult>& HitResults : Results)
	{
		for (const FHitResult& HitResult : HitResults)
		{
			if (Swing == ThisSwing)
			{
				ReportHits(Attack, { HitResult });
			}
		}
	}
	if (Swing == ThisSwing && !Action->IsAnimationPlaying())
	{
		Swing.Reset();
	}
}

void UModularWeaponDelivery_Swing::Stop_Implementation()
{
	Swing.Reset();
}


void UModularWeaponDelivery_Area::Deliver_Implementation(const FModularAttack& Attack)
{
	const UModularWeapon* Weapon = GetWeapon();
	const UModularWeaponAction_Attack* Action = GetTypedOuter<UModularWeaponAction_Attack>();
	const UWorld* World = GetWorld();
	const float Reach = GetNumber(Range);
	const float ToEachSide = GetNumber(Angle);
	if (!Weapon || !Action || !World || Reach <= 0.0f)
	{
		return;
	}

	FVector Center = Attack.AimStart;
	if (const TOptional<FVector> Muzzle = ModularWeaponTrace::FindMuzzle(*Weapon, MuzzleSocket))
	{
		// It never starts behind a wall that the weapon is pushed through.
		FHitResult Wall;
		const bool bIsBehindWall = bBlockedByWalls && World->LineTraceSingleByChannel(Wall, Center, *Muzzle, WallChannel, ModularWeaponTrace::MakeParams(GetUser()));
		Center = bIsBehindWall ? Wall.ImpactPoint + Wall.ImpactNormal * 10.0 : *Muzzle;
	}

	// Someone right against the user can have the muzzle past them already, and it still reaches them.
	TArray<FHitResult> Targets = ModularWeaponTrace::FindTargetsBetween(*Weapon, Attack.AimStart, Center, Action->HitEffects);
	for (const FHitResult& Target : UModularDamageLibrary::FindTargetsInArea(Weapon->MakeHitSource(Attack.Strength), Center, Reach, Attack.AimDirection, ToEachSide, bBlockedByWalls, WallChannel))
	{
		if (!Targets.ContainsByPredicate([&Target](const FHitResult& Closer) { return Closer.GetActor() == Target.GetActor(); }))
		{
			Targets.Add(Target);
		}
	}
	ModularWeaponDebug::DrawArea(*World, Center, Reach, Attack.AimDirection, ToEachSide, Targets);
	ReportHits(Attack, Targets);
}


void UModularWeaponDelivery_Self::Deliver_Implementation(const FModularAttack& Attack)
{
	if (AActor* User = GetUser())
	{
		FHitResult HitResult;
		HitResult.HitObjectHandle = FActorInstanceHandle(User);
		ReportHits(Attack, { HitResult });
	}
}


#if WITH_EDITOR
#define LOCTEXT_NAMESPACE "ModularWeaponDelivery"

void UModularWeaponDelivery_Trace::Validate(FDataValidationContext& Context) const
{
	Super::Validate(Context);

	if (ModularWeaponValidation::IsZero(Range))
	{
		AddWarning(Context, LOCTEXT("TraceWithoutRange", "Range is 0, so it reaches nobody. Set how far it reaches, in centimeters."));
	}
	if (ModularWeaponValidation::IsZero(Rays))
	{
		AddWarning(Context, LOCTEXT("NoRays", "Rays is 0, which counts as 1. Set how many rays each attack sends."));
	}
	if (ModularWeaponValidation::IsZero(MaxTargets))
	{
		AddWarning(Context, LOCTEXT("NoMaxTargets", "Max Targets is 0, which counts as 1. Set how many targets each ray can hit, such as 100 to go through everyone."));
	}
	ModularWeaponValidation::CheckWeaponChannel(*this, Context);
}

void UModularWeaponDelivery_Projectile::Validate(FDataValidationContext& Context) const
{
	Super::Validate(Context);

	if (ModularWeaponValidation::IsZero(Count))
	{
		AddWarning(Context, LOCTEXT("NoCount", "Count is 0, which counts as 1. Set how many each attack sends."));
	}
	const UModularWeaponAction_Attack* Action = GetTypedOuter<UModularWeaponAction_Attack>();
	const UModularWeaponTrigger* Trigger = Action ? Action->Trigger : nullptr;
	if (bChargeChangesSpeed && Trigger && (Trigger->IsA<UModularWeaponTrigger_Press>() || Trigger->IsA<UModularWeaponTrigger_Hold>() || Trigger->IsA<UModularWeaponTrigger_Burst>()))
	{
		AddWarning(Context, LOCTEXT("SpeedWithoutCharge", "Charge Changes Speed does nothing, because the Trigger doesn't charge. Use the Charge trigger, or turn it off."));
	}

	const UClass* Class = Projectile.LoadSynchronous();
	if (!Class)
	{
		AddWarning(Context, LOCTEXT("NoProjectile", "Its Projectile is empty, so it launches nothing. Pick a Blueprint child of Modular Projectile."));
		return;
	}
	const AModularProjectile* Defaults = GetDefault<AModularProjectile>(Class);
	const FText Name = Class->GetDisplayNameText();
	if (ModularWeaponValidation::IsZero(Speed) && Defaults->Movement->InitialSpeed <= 0.0f)
	{
		AddWarning(Context, FText::Format(LOCTEXT("ProjectileWithoutSpeed", "Speed is 0, and so is the Initial Speed of {0}, so it drops where it starts. Set how fast it starts, or set Speed to 1 when it's only dropped."), Name));
	}
	if (!ModularWeaponValidation::IsZero(ExplosionRadius) && Defaults->Explosion.Radius <= 0.0f && !Defaults->HasFuse())
	{
		AddWarning(Context, FText::Format(LOCTEXT("ProjectileWithoutFuse", "Explosion Radius leaves the Hit Effects to the explosion, and nothing sets that off in {0}, so they reach nobody. There, set When It Hits to Explode, or set After Seconds or When Near. When its Blueprint calls Explode, set the Radius of its Explosion too."), Name));
	}
}

bool UModularWeaponDelivery_Projectile::CanReachUser() const
{
	// Only by its explosion.
	const UClass* Class = Projectile.LoadSynchronous();
	return !Class || !ModularWeaponValidation::IsZero(ExplosionRadius) || GetDefault<AModularProjectile>(Class)->Explosion.Radius > 0.0f;
}

void UModularWeaponDelivery_Swing::Validate(FDataValidationContext& Context) const
{
	Super::Validate(Context);

	if (StartSocket.IsNone() || EndSocket.IsNone())
	{
		AddWarning(Context, LOCTEXT("SwingWithoutSocket", "Its Start Socket or End Socket is empty, so it hits nobody. Name a socket for each end of the blade, or the same one twice for a single point, such as a fist."));
	}
	if (const UModularWeaponAction_Attack* Action = GetTypedOuter<UModularWeaponAction_Attack>())
	{
		const FModularWeaponAnimation& Animation = Action->Animation;
		const UAnimMontage* Montage = Animation.UserMontage.LoadSynchronous();
		const TArray<FFloatInterval> Swings = Montage ? FModularWeaponMarks(*Montage).Swings : TArray<FFloatInterval>{ FFloatInterval(0.0f, Animation.Time) };
		if (!Montage && Animation.Time <= 0.0f)
		{
			AddWarning(Context, LOCTEXT("SwingWithoutTime", "The attack's Animation has no User Montage and a Time of 0, so the swing is over at once and hits nobody. Pick the montage it's swung in, or set how long it takes."));
		}
		else if (Montage && Swings.IsEmpty())
		{
			AddWarning(Context, FText::Format(LOCTEXT("SwingBeforeMoment", "The attack goes off at the Weapon Moment of {0}, and nothing of the swing is left after that, so it hits nobody. Move that notify to before the swing, or remove it."),
				FText::FromName(Montage->GetFName())));
		}
		else if (Action->Trigger && !Animation.Speed.Stat.IsValid())
		{
			// Attack Speed makes both shorter alike. What a stat does to the Speed is only known in the game.
			const float Speed = ModularWeaponRules::ClampSpeed(Animation.Speed.Value) * (Montage ? Montage->RateScale : 1.0f);
			const float SwingEnd = Speed > 0.0f ? Swings[0].Max / Speed : 0.0f;
			if (Action->Trigger->TimeBetweenAttacks < SwingEnd - 0.01f)
			{
				AddWarning(Context, FText::Format(LOCTEXT("SwingCutShort", "The next attack can start after {0} seconds, and this one's swing only ends after {1}, so a quick next press cuts it short, and it can miss everyone. Set the Trigger's Time Between Attacks to {1} or more, or let the swing end sooner, such as with a Weapon Swing notify that marks only the part of the montage that hits."),
					FText::AsNumber(Action->Trigger->TimeBetweenAttacks), FText::AsNumber(SwingEnd)));
			}
		}
	}
	ModularWeaponValidation::CheckWeaponChannel(*this, Context);
}

void UModularWeaponDelivery_Area::Validate(FDataValidationContext& Context) const
{
	Super::Validate(Context);

	if (ModularWeaponValidation::IsZero(Range))
	{
		AddWarning(Context, LOCTEXT("AreaWithoutRange", "Range is 0, so it reaches nobody. Set how far it reaches, in centimeters."));
	}
	if (ModularWeaponValidation::IsZero(Angle))
	{
		AddWarning(Context, LOCTEXT("AreaWithoutAngle", "Angle is 0, so it only reaches what is exactly where the user aims. Set how many degrees it reaches to each side, such as 30, or 180 for all around."));
	}
}

#undef LOCTEXT_NAMESPACE
#endif // WITH_EDITOR
