#pragma once

#include "CoreMinimal.h"

#include "GameFramework/ProjectileMovementComponent.h"

#include "ModularProjectileMovement.generated.h"


/**
 * Unreal's projectile movement, which asks its projectile about everything it meets. So it can go through someone, and still use up the rest of the
 * frame. The projectile moves it, and not Unreal's tick.
 */
UCLASS()
class UModularProjectileMovement : public UProjectileMovementComponent
{
	GENERATED_BODY()

public:
	UModularProjectileMovement(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());

	//~ Begin UActorComponent Interface
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;
	//~ End UActorComponent Interface

protected:
	//~ Begin UProjectileMovementComponent Interface
	virtual EHandleBlockingHitResult HandleBlockingHit(const FHitResult& Hit, float TimeTick, const FVector& MoveDelta, float& SubTickTimeRemaining) override;
	virtual bool HandleSliding(FHitResult& Hit, float& SubTickTimeRemaining) override;
	//~ End UProjectileMovementComponent Interface

	//~ Begin UMovementComponent Interface
	virtual bool ResolvePenetrationImpl(const FVector& Adjustment, const FHitResult& Hit, const FQuat& NewRotation) override;
	//~ End UMovementComponent Interface

private:
	/** Which launch of the projectile this move belongs to. */
	int32 MovedLaunch = 0;

	/** Whether it went through someone in the middle of a slide. */
	bool bWentThrough = false;
};
