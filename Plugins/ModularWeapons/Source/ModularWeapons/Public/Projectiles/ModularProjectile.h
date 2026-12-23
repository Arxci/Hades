#pragma once

#include "CoreMinimal.h"

#include "Engine/EngineTypes.h"
#include "Engine/HitResult.h"
#include "GameFramework/Actor.h"
#include "GameplayTagContainer.h"
#include "GenericTeamAgentInterface.h"

#include "ModularHitTypes.h"

#include "ModularProjectile.generated.h"

class ULevel;
class UModularWeaponAction_Attack;
class UPrimitiveComponent;
class UProjectileMovementComponent;
class USphereComponent;


/** What a projectile does when it hits something. */
UENUM(BlueprintType)
enum class EModularProjectileImpact : uint8
{
	/** It's gone, such as a bullet or a dart. An Explosion doesn't go off then. For that, pick Explode. */
	Disappear,

	/** It explodes, such as a rocket. Set how under Explosion. */
	Explode,

	/** It stays in what it hit and moves along with it, such as an arrow or a sticky mine. When that is destroyed, a mine goes off, and an arrow is gone too. */
	Stick,

	/** It bounces off, such as a grenade. How well is up to Movement's Bounciness and Friction. */
	Bounce
};


/** How a projectile explodes, and what sets it off besides When It Hits. */
USTRUCT(BlueprintType)
struct MODULARWEAPONS_API FModularProjectileExplosion
{
	GENERATED_BODY()

	/** How far it reaches. By Distance in the Hit Effects makes it weaker further away. 0 doesn't explode. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Explosion", meta = (ClampMin = "0", Units = "cm"))
	float Radius = 0.0f;

	/** Explodes this many seconds after it was launched, such as a grenade. 0 never does. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Explosion", meta = (ClampMin = "0", Units = "s"))
	float AfterSeconds = 0.0f;

	/** Explodes when a pawn that its Hit Effects work on comes this near, such as a mine. Whoever launched it never sets it off. 0 never does. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Explosion", meta = (ClampMin = "0", Units = "cm"))
	float WhenNear = 0.0f;

	/** Seconds after it was launched before When Near counts, so whoever places a mine can step away. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Explosion", meta = (ClampMin = "0", Units = "s"))
	float ArmingTime = 1.0f;

	/** Leaves out whoever is behind something that blocks Wall Channel. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Explosion")
	bool bBlockedByWalls = true;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Explosion", meta = (EditCondition = "bBlockedByWalls"))
	TEnumAsByte<ECollisionChannel> WallChannel = ECC_Visibility;

	/** How loud the blast is to an AI, from where it explodes. 0 makes no noise. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Explosion", meta = (ClampMin = "0"))
	float Loudness = 1.0f;
};


/**
 * Something that flies and hits: a grenade, an arrow, a rocket, a sticky mine. Make a Blueprint child, add its mesh without collision, and set its
 * speed, gravity and bounce on Movement. A weapon's Projectile delivery launches it with the weapon's Hit Effects.
 * Without a weapon, such as a dart from a trap, just spawn it: it flies ahead at Movement's Initial Speed, with its Own Hit Effects, and the
 * credit goes to its Instigator, or else its Owner.
 * It hits what its Collision blocks, but never who launched it, its Owner, or what's attached to them. With an Explosion Radius of 0, it does its
 * Hit Effects to what it hits. Otherwise only its explosion does, to everyone in reach, whoever launched it included when Who takes them in.
 * Without an Initial Life Span, one that still flies after 60 seconds is gone.
 */
UCLASS(Abstract, Blueprintable)
class MODULARWEAPONS_API AModularProjectile : public AActor, public IGenericTeamAgentInterface
{
	GENERATED_BODY()

public:
	AModularProjectile();

	/**
	 * Sends it off with hit effects of its own to carry, so what changes on the weapon meanwhile doesn't change it. A delivery calls this. Call it
	 * again to send it another way, such as when someone deflects it: it belongs to its new user then, and can hit everyone anew, once it's out of
	 * whoever it's in. Its After Seconds, Arming Time and Initial Life Span start again.
	 * @param ExplosionRadius How far its explosion reaches, in centimeters. 0 keeps the Radius of its Explosion.
	 */
	UFUNCTION(BlueprintCallable, Category = "Projectile")
	void Launch(const FModularHitSource& Source, const TArray<FModularHitEffect>& HitEffects, FVector Velocity, float ExplosionRadius = 0.0f);

	/** Explodes now, such as from a detonator, or when it's shot. Does nothing with an Explosion Radius of 0. */
	UFUNCTION(BlueprintCallable, Category = "Projectile")
	void Explode();

	/** Whether its Blueprint does something itself in On Impact or On Exploded, such as the smoke of a grenade. Then it can do without Hit Effects. */
	bool HasOwnEvents() const;

	/** Who launched it, and with what. */
	UFUNCTION(BlueprintPure, Category = "Projectile")
	const FModularHitSource& GetHitSource() const { return HitSource; }

	/** What it does to whoever it hits, such as to launch it again with the same. */
	UFUNCTION(BlueprintPure, Category = "Projectile")
	const TArray<FModularHitEffect>& GetHitEffects() const { return CarriedHitEffects; }

	//~ Begin IGenericTeamAgentInterface Interface
	virtual FGenericTeamId GetGenericTeamId() const override { return Team; }
	//~ End IGenericTeamAgentInterface Interface

#if WITH_EDITOR
	//~ Begin UObject Interface
	virtual EDataValidationResult IsDataValid(class FDataValidationContext& Context) const override;
	//~ End UObject Interface
#endif

protected:
	//~ Begin AActor Interface
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void Tick(float DeltaSeconds) override;
	//~ End AActor Interface

	/** It hit something, a wall included. Without an explosion, its Hit Effects are applied by now. With one, they come when it explodes. */
	UFUNCTION(BlueprintImplementableEvent, Category = "Projectile")
	void OnImpact(const FHitResult& HitResult);

	/** It exploded, after its Hit Effects were applied. It's destroyed right after. */
	UFUNCTION(BlueprintImplementableEvent, Category = "Projectile")
	void OnExploded();

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Projectile")
	TObjectPtr<USphereComponent> Collision;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Projectile")
	TObjectPtr<UProjectileMovementComponent> Movement;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Projectile")
	EModularProjectileImpact WhenItHits = EModularProjectileImpact::Disappear;

	/**
	 * How many targets it can hit before it does what When It Hits says, such as 2 for an arrow that goes through the first one. A wall stops it
	 * either way. It always goes through someone none of its Hit Effects is for, such as a friend when Who is Enemies.
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Projectile", meta = (ClampMin = "1"))
	int32 MaxTargets = 1;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Projectile")
	FModularProjectileExplosion Explosion;

	/** What it does when no weapon launched it, such as a dart from a trap. A weapon's Hit Effects take their place. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Projectile", meta = (TitleProperty = "Effect"))
	TArray<FModularHitEffect> OwnHitEffects;

	/**
	 * Plays where it hits something, such as an arrow's thud or a grenade's clink. Its Raw Magnitude is how fast it went into the surface, in
	 * centimeters a second, such as for a clink that gets quieter.
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Projectile", meta = (Categories = "GameplayCue"))
	FGameplayTag ImpactCue;

	/** Plays where it explodes. Its Raw Magnitude is how far the explosion reaches, in centimeters. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Projectile", meta = (Categories = "GameplayCue"))
	FGameplayTag ExplosionCue;

private:
	friend class FModularProjectileLauncher;
	friend class UModularProjectileMovement;
	friend class UModularWeaponDelivery_Projectile;

	/** How it goes on after it met something. */
	enum class EMeeting : uint8
	{
		GoThrough,
		Bounce,
		Stop
	};

	/** Takes along what it's launched with. */
	void Carry(const FModularHitSource& Source, const TArray<FModularHitEffect>& HitEffects, const FVector& Velocity);

	/** Its flight begins now, where it is. */
	void Start();

	/** How long the next part of a frame is. It ends as soon as a time of the Explosion is up, so that's on time at any frame rate. */
	double FindStep(double Left, double Shortest) const;

	/** Flies on for a part of a frame. */
	void Move(double Seconds);

	/** It lies still from now on. Nobody bumps into it, and what it lies on or sticks in can move. */
	void Settle();

	/** Ends that, as it moves again. */
	void Unsettle();

	/** Whether it neither moves nor is about to, such as a grenade that came to rest, or a charge that was only placed. */
	bool LiesStill() const;

	/**
	 * The surface it's at: what it met last, wherever that is by now, or else what blocks the explosion's Wall Channel right beside it, such as the
	 * door a charge was placed on. Unset in the air.
	 */
	TOptional<FHitResult> FindSurface() const;

	/** Movement asks this about everything in its way, with how long the move there would have taken. */
	EMeeting Meet(const FHitResult& Met, float Seconds);

	/** Does its Hit Effects to someone it flew into. */
	void HitTarget(AActor& Target, const FHitResult& HitResult);

	/** Stays in what it hit. */
	void StickTo(const FHitResult& HitResult);

	/** Whether nothing stops it there: whoever launched it, someone none of its Hit Effects is for, or what left the weapon along with it. */
	bool GoesThrough(const AActor& Other) const;

	/** Whether this is someone it can hit now. */
	bool IsNewTarget(const AActor* Actor) const;

	/**
	 * What is behind the capsule of someone it met, where it really hits them: a part of their body, or a shield they hold. Unset when that isn't in
	 * its way, or when it met a part of them already.
	 */
	TOptional<FHitResult> FindBody(const FHitResult& Met) const;

	/** Whether its time is up, or someone came near. */
	bool IsSetOff() const;
	bool IsSomeoneNear() const;

	/** Whether it exploded, is gone, or was launched again since a launch, all of which the game's own code can do in the middle of a hit. */
	bool IsOver(int32 Launched) const;

	/** Whether Movement still moves it. */
	bool IsMoved() const;

	/** Neither of the two is in the way of the other. It goes back when it's launched again, or gone. */
	void IgnoreEachOther(AActor& Other);

	/** Undoes Ignore Each Other for those Whom returns true for. */
	void StopIgnoring(TFunctionRef<bool(const AActor&)> Whom);

	/** Whom it has to get out of first when it's launched from where it is now: someone it has hit, or who holds what it hit. */
	TArray<TWeakObjectPtr<AActor>> FindWhoToLeave() const;

	/** Lets it hit those again that it's out of by now, such as when it comes back. */
	void LeaveBehind();

	/** Whoever blocks its Collision where it is. Margin is how much larger than that it looks, in centimeters. */
	TArray<AActor*> FindTouched(float Margin) const;

	/** Its hits come from here. Once its user is gone, it stands for them, with their team. */
	FModularHitSource MakeSource() const;

	/** Whether its Hit Effects are applied at all. An empty list from a weapon isn't, as its attack has a warning about that already. */
	bool HasHitEffects() const;

	/** Who its cues play on, and who an AI hears, as it's gone itself right after: its user, or else the world. */
	AActor& FindWhoStays() const;

#if WITH_EDITOR
	/** Whether something in its settings sets it off. */
	bool HasFuse() const;
#endif

	UPROPERTY(Transient)
	FModularHitSource HitSource;

	UPROPERTY(Transient)
	TArray<FModularHitEffect> CarriedHitEffects;

	/** The attack that launched it, which hears of its hits, also once the weapon is gone. Null for any other launch. */
	UPROPERTY(Transient)
	TObjectPtr<UModularWeaponAction_Attack> Attack;

	/** Whom it has hit since it was launched. */
	TArray<TWeakObjectPtr<AActor>> HitTargets;

	/** Whom it doesn't collide with. */
	TArray<TWeakObjectPtr<AActor>> IgnoredActors;

	/** Whoever it was in, or right at, when it was launched again, such as the enemy it flies on from. It goes through them until it's out. */
	TArray<TWeakObjectPtr<AActor>> Leaving;

	/** What it's stuck in. When that's gone, so is it. */
	TWeakObjectPtr<UPrimitiveComponent> StuckTo;

	/** The last thing it hit, for where its explosion plays. */
	FHitResult LastImpact;

	FVector LaunchVelocity = FVector::ZeroVector;
	FVector LaunchLocation = FVector::ZeroVector;

	/** When it was launched, in the world's time. */
	double LaunchTime = 0.0;

	/** The seconds since then, by its own clock, and how many of them it was moving. */
	double Age = 0.0;
	double FlightTime = 0.0;

	/** How often it was launched. 0 before it starts. */
	int32 LaunchCount = 0;

	/** Its user's, kept for when they're gone. */
	FGenericTeamId Team;

	/** How far its flight is drawn, for ModularWeapons.Debug. */
	FVector DrawnTo = FVector::ZeroVector;

	bool bExploded = false;
	bool bIsStuck = false;

	/** What it blocks when it moves. Set while it lies still, when it's in nobody's way. */
	TOptional<FCollisionResponseContainer> FlyingResponses;

	/** Where it was when it was attached to what it met last, as that can have moved since. */
	FTransform AttachedAt;

	/** The level of what it sticks in. When that is gone too, it was only streamed out. */
	TWeakObjectPtr<ULevel> StuckLevel;
};
