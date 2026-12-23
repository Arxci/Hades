#pragma once

#include "CoreMinimal.h"

#include "Engine/EngineTypes.h"

#include "ModularAttackTypes.h"
#include "Parts/ModularWeaponPart.h"

#include "ModularWeaponDelivery.generated.h"

class AModularProjectile;
class FModularWeaponSwing;


/** How an attack reaches its targets. What happens to them is up to the attack's Hit Effects. */
UCLASS(Abstract, Blueprintable)
class MODULARWEAPONS_API UModularWeaponDelivery : public UModularWeaponPart
{
	GENERATED_BODY()

public:
	/** The attack goes off: find what it hits, now or over the next frames, and call Report Hits. */
	UFUNCTION(BlueprintNativeEvent, Category = "Delivery")
	void Deliver(const FModularAttack& Attack);

	/** Each frame from Deliver until Stop. */
	UFUNCTION(BlueprintNativeEvent, Category = "Delivery")
	void OnTick(float DeltaSeconds);

	/** The attack ended or was cut short, or the next one starts, such as for a swing to stop. */
	UFUNCTION(BlueprintNativeEvent, Category = "Delivery")
	void Stop();

	/** Tells the attack what it hit, walls included. All of one target's results count as one hit. Applies the Hit Effects and plays the Hit cue. */
	UFUNCTION(BlueprintCallable, Category = "Delivery")
	void ReportHits(const FModularAttack& Attack, const TArray<FHitResult>& HitResults);

#if WITH_EDITOR
	/** Whether the attack's Spread does anything for it, to show that setting. */
	virtual bool UsesSpread() const { return true; }

	/** Whether it can ever hit the user, or a Hit Effect that is only for them does nothing. */
	virtual bool CanReachUser() const { return true; }
#endif

	// For C++.
	/** The socket on the weapon's mesh where the attack comes out, for its cues. None plays them at the weapon's mesh itself. */
	virtual FName GetMuzzleSocket() const { return NAME_None; }

	/** An attack starts, and then each frame while it still waits for its Weapon Moment. Deliver follows, or Call Off when it never goes off. */
	virtual void Prepare() {}
	virtual void CallOff() {}
};


/**
 * Straight and at once, such as a bullet, pellets or a beam. It goes from where the user aims, then from the muzzle to what's there, so it
 * hits what the crosshair is on and never through a wall the weapon is behind. What it can hit blocks the project's Weapon Channel.
 */
UCLASS(meta = (DisplayName = "Trace"))
class MODULARWEAPONS_API UModularWeaponDelivery_Trace : public UModularWeaponDelivery
{
	GENERATED_BODY()

public:
	virtual void Deliver_Implementation(const FModularAttack& Attack) override;
	virtual FName GetMuzzleSocket() const override { return MuzzleSocket; }
#if WITH_EDITOR
	virtual bool CanReachUser() const override { return false; }
	virtual void Validate(FDataValidationContext& Context) const override;
#endif

	/** How many rays each attack sends, such as 8 for a shotgun. Each one gives the whole Amount of the Hit Effects. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Delivery")
	FModularNumber Rays = 1.0f;

	/** How far it reaches, in centimeters. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Delivery")
	FModularNumber Range = 5000.0f;

	/** How far around its line each ray hits, in centimeters: 0 for a bullet, more for something easier to hit with. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Delivery")
	FModularNumber Radius;

	/**
	 * How many targets each ray can hit, such as 2 for a bullet that goes through the first one. A wall stops it either way. It always goes
	 * through someone none of the Hit Effects is for, such as a friend when Who is Enemies.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Delivery")
	FModularNumber MaxTargets = 1.0f;

	/** The socket on the weapon's mesh where it comes out, for the second check and the cues. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Delivery")
	FName MuzzleSocket = TEXT("Muzzle");
};


/** Something that flies, such as a grenade, an arrow or a rocket. What it does when it lands is set on the projectile. */
UCLASS(meta = (DisplayName = "Projectile"))
class MODULARWEAPONS_API UModularWeaponDelivery_Projectile : public UModularWeaponDelivery
{
	GENERATED_BODY()

public:
	virtual void Deliver_Implementation(const FModularAttack& Attack) override;
	virtual FName GetMuzzleSocket() const override { return MuzzleSocket; }
#if WITH_EDITOR
	virtual bool CanReachUser() const override;
	virtual void Validate(FDataValidationContext& Context) const override;
#endif

	/** A Blueprint child of Modular Projectile, such as BP_Projectile_Grenade. It takes its own copy of the Hit Effects along. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Delivery")
	TSoftClassPtr<AModularProjectile> Projectile;

	/** How many each attack sends. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Delivery")
	FModularNumber Count = 1.0f;

	/** How fast it starts, in centimeters a second. 0 keeps the Initial Speed of the projectile's movement. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Delivery")
	FModularNumber Speed;

	/** An attack that isn't fully charged also starts it slower, such as the arrow of a half-drawn bow. For the Charge trigger. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Delivery")
	bool bChargeChangesSpeed = false;

	/** Starts it this many degrees above where the user aims, such as 10 for a throw. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Delivery", meta = (Units = "deg"))
	float UpwardAngle = 0.0f;

	/** How far its explosion reaches, in centimeters, such as 500 times Item.Stat.BlastRadius. 0 keeps the Radius of the projectile's Explosion. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Delivery")
	FModularNumber ExplosionRadius;

	/** The socket on the weapon's mesh it's seen to leave from. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Delivery")
	FName MuzzleSocket = TEXT("Muzzle");
};


/**
 * A blade, a club or claws. It checks between two sockets, from where they were to where they are now, so a fast swing misses nothing, also when
 * nobody sees it, such as an enemy's behind the player. A wall between the user and a target protects the target. What it can hit blocks the
 * project's Weapon Channel.
 * It's dangerous during the Weapon Swing notify in the attack's User Montage. Without that notify, for as long as the attack's Animation takes.
 * With a Weapon Moment in the montage too, nothing before that hits.
 */
UCLASS(meta = (DisplayName = "Swing"))
class MODULARWEAPONS_API UModularWeaponDelivery_Swing : public UModularWeaponDelivery
{
	GENERATED_BODY()

public:
	virtual void Deliver_Implementation(const FModularAttack& Attack) override;
	virtual void OnTick_Implementation(float DeltaSeconds) override;
	virtual void Stop_Implementation() override;
	virtual void Prepare() override;
	virtual void CallOff() override;
#if WITH_EDITOR
	virtual bool UsesSpread() const override { return false; }
	virtual bool CanReachUser() const override { return false; }
	virtual void Validate(FDataValidationContext& Context) const override;
#endif

	/** One end of what is dangerous: a socket on the weapon's mesh, or a bone or socket of the user, such as for claws. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Delivery")
	FName StartSocket = TEXT("BladeStart");

	/** The other end. The same as Start Socket is a single point, such as a fist. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Delivery")
	FName EndSocket = TEXT("BladeEnd");

	/** How far it reaches around the line between the two sockets, in centimeters: half its thickness. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Delivery")
	FModularNumber Radius = 5.0f;

	/** How many targets one swing can hit, each of them once. 0 is everyone it passes. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Delivery")
	FModularNumber MaxTargets;

private:
	/** Follows the blade from when the attack starts until its animation has ended. */
	TSharedPtr<FModularWeaponSwing> Swing;

	/** The attack that went off last. */
	UPROPERTY(Transient)
	FModularAttack LastAttack;
};


/** Everyone in front of the user or around them, at once, such as a flamethrower, a shout or a ground slam. */
UCLASS(meta = (DisplayName = "Area"))
class MODULARWEAPONS_API UModularWeaponDelivery_Area : public UModularWeaponDelivery
{
	GENERATED_BODY()

public:
	virtual void Deliver_Implementation(const FModularAttack& Attack) override;
	virtual FName GetMuzzleSocket() const override { return MuzzleSocket; }
#if WITH_EDITOR
	virtual bool UsesSpread() const override { return false; }
	virtual void Validate(FDataValidationContext& Context) const override;
#endif

	/** How far it reaches, in centimeters. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Delivery")
	FModularNumber Range = 500.0f;

	/** How far it reaches to each side of where the user aims, in degrees: 15 for a narrow flame, 180 for all around. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Delivery")
	FModularNumber Angle = 30.0f;

	/** Leaves out whoever is behind something that blocks Wall Channel. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Delivery")
	bool bBlockedByWalls = true;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Delivery", meta = (EditCondition = "bBlockedByWalls"))
	TEnumAsByte<ECollisionChannel> WallChannel = ECC_Visibility;

	/** The socket it starts from, such as a flamethrower's Muzzle. Empty is where the user aims from. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Delivery")
	FName MuzzleSocket;
};


/** The user, such as an injection. Set the Who of its Hit Effects to The user or Anyone. */
UCLASS(meta = (DisplayName = "Self"))
class MODULARWEAPONS_API UModularWeaponDelivery_Self : public UModularWeaponDelivery
{
	GENERATED_BODY()

public:
	virtual void Deliver_Implementation(const FModularAttack& Attack) override;
#if WITH_EDITOR
	virtual bool UsesSpread() const override { return false; }
#endif
};
