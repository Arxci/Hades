#pragma once

#include "CoreMinimal.h"

#include "Engine/HitResult.h"
#include "GameplayTagContainer.h"

#include "ModularHitTypes.h"
#include "Projectiles/ModularProjectile.h"

#include "ModularProjectileTestTypes.generated.h"

class AModularTestProjectile;
class UStaticMeshComponent;


/** How the projectiles of a test are. They have no gravity unless a test gives them some, so a distance is a speed times a time. */
struct FModularTestProjectileSettings
{
	EModularProjectileImpact WhenItHits = EModularProjectileImpact::Disappear;
	int32 MaxTargets = 1;
	FModularProjectileExplosion Explosion;
	TArray<FModularHitEffect> OwnHitEffects;
	FGameplayTag ImpactCue;
	FGameplayTag ExplosionCue;

	float Radius = 5.0f;
	float InitialSpeed = 2000.0f;
	float MaxSpeed = 0.0f;
	float Gravity = 0.0f;
	float Bounciness = 0.6f;
	float Friction = 0.2f;
	float LifeSpan = 0.0f;

	/** Its mesh has collision too, as one that a designer adds has at first. */
	bool bMeshCollides = false;

	/** Off for one that only moves once it's launched, such as a grenade in someone's hand. */
	bool bAutoActivate = true;

	/** What the game does in its Begin Play. */
	TFunction<void(AModularTestProjectile& Projectile)> OnBeginPlay;

	/** What the game does in Unreal's Event Hit, which comes before On Impact. */
	TFunction<void(AModularTestProjectile& Projectile)> OnEventHit;

	/** What the game does in On Impact and On Exploded, such as to launch it again. */
	TFunction<void(AModularTestProjectile& Projectile, const FHitResult& HitResult)> OnImpact;
	TFunction<void(AModularTestProjectile& Projectile)> OnExploded;
};


/** On Impact or On Exploded of a projectile, as it was at that moment. */
struct FModularTestProjectileEvent
{
	/** What On Impact told. Unset for On Exploded. */
	TOptional<FHitResult> HitResult;

	/** The name of what it hit, as that can be gone later. */
	FString Name;

	/** Where the projectile was, and when. */
	FVector Place = FVector::ZeroVector;
	double Time = 0.0;
};


/** A projectile that is as a test says. It remembers what its Blueprint would hear. */
UCLASS(HideDropdown, NotBlueprintable)
class AModularTestProjectile : public AModularProjectile
{
	GENERATED_BODY()

public:
	AModularTestProjectile();

	/** How each one is that is made from now on. The class itself too, as a weapon looks there before it launches one. */
	static void SetUpAll(const FModularTestProjectileSettings& NewSettings);

	/** What all of them told, in order. */
	static TArray<FModularTestProjectileEvent> Told;

	/** Every one that started, in order. */
	static TArray<TWeakObjectPtr<AModularTestProjectile>> Started;

	using AModularProjectile::Collision;
	using AModularProjectile::Explosion;
	using AModularProjectile::Movement;

	//~ Begin UObject Interface
	virtual void ProcessEvent(UFunction* Function, void* Parameters) override;
	//~ End UObject Interface

	//~ Begin AActor Interface
	virtual void NotifyHit(UPrimitiveComponent* MyComp, AActor* Other, UPrimitiveComponent* OtherComp, bool bSelfMoved, FVector HitLocation, FVector HitNormal, FVector NormalImpulse,
		const FHitResult& Hit) override;
	//~ End AActor Interface

protected:
	//~ Begin AActor Interface
	virtual void BeginPlay() override;
	//~ End AActor Interface

private:
	void SetUp();
	FModularTestProjectileEvent& AddEvent() const;

	static FModularTestProjectileSettings Settings;

	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Mesh;
};
