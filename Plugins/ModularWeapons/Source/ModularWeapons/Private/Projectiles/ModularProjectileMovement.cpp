#include "Projectiles/ModularProjectileMovement.h"

#include "Projectiles/ModularProjectile.h"


UModularProjectileMovement::UModularProjectileMovement(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	PrimaryComponentTick.bCanEverTick = false;

	// Everything it goes through or bounces off uses one up, and what's left of a frame then is lost.
	MaxSimulationIterations = 8;
	BounceAdditionalIterations = 8;
}

void UModularProjectileMovement::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	const AModularProjectile* Projectile = Cast<AModularProjectile>(GetOwner());
	MovedLaunch = Projectile ? Projectile->LaunchCount : 0;
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
}

UProjectileMovementComponent::EHandleBlockingHitResult UModularProjectileMovement::HandleBlockingHit(const FHitResult& Hit, float TimeTick, const FVector& MoveDelta, float& SubTickTimeRemaining)
{
	AModularProjectile* Projectile = Cast<AModularProjectile>(GetOwner());
	if (Projectile && Projectile->IsOver(MovedLaunch))
	{
		// Unreal calls Event Hit before this, and that has launched it another way already.
		return EHandleBlockingHitResult::Abort;
	}

	const AModularProjectile::EMeeting Meeting = Projectile ? Projectile->Meet(Hit, TimeTick) : AModularProjectile::EMeeting::Bounce;
	if (Meeting == AModularProjectile::EMeeting::Bounce)
	{
		return Super::HandleBlockingHit(Hit, TimeTick, MoveDelta, SubTickTimeRemaining);
	}
	if (Meeting == AModularProjectile::EMeeting::GoThrough)
	{
		bWentThrough = true;
		SubTickTimeRemaining = TimeTick * (1.0f - Hit.Time);
		return EHandleBlockingHitResult::AdvanceNextSubstep;
	}
	return EHandleBlockingHitResult::Abort;
}

bool UModularProjectileMovement::HandleSliding(FHitResult& Hit, float& SubTickTimeRemaining)
{
	bWentThrough = false;
	const bool bGoesOn = Super::HandleSliding(Hit, SubTickTimeRemaining);
	if (bWentThrough)
	{
		// Or Unreal takes them and the ground it slides on for the two sides of a corner, and stops it there.
		Hit.Time = 1.0f;
	}
	return bGoesOn;
}

bool UModularProjectileMovement::ResolvePenetrationImpl(const FVector& Adjustment, const FHitResult& Hit, const FQuat& NewRotation)
{
	// One that bounces is pushed out of whatever it begins a move in. Not out of someone it goes through, and not before it has hit a new target.
	AModularProjectile* Projectile = Cast<AModularProjectile>(GetOwner());
	AActor* Other = Hit.GetActor();
	if (Projectile && Other && Projectile->GoesThrough(*Other))
	{
		Projectile->IgnoreEachOther(*Other);
		return true;
	}
	if (Projectile && Projectile->IsNewTarget(Other))
	{
		return false;
	}
	return Super::ResolvePenetrationImpl(Adjustment, Hit, NewRotation);
}
