#pragma once

#include "CoreMinimal.h"

#include "ModularWeaponTypes.h"
#include "Parts/ModularWeaponPart.h"

#include "ModularWeaponTrigger.generated.h"

class UModularWeaponAction_Attack;


/**
 * When an attack goes off: what pressing, holding and letting go of its input does. For an AI, Start Action presses it and Stop Action lets
 * go.
 */
UCLASS(Abstract, Blueprintable)
class MODULARWEAPONS_API UModularWeaponTrigger : public UModularWeaponPart
{
	GENERATED_BODY()

public:
	/** The input was pressed. */
	UFUNCTION(BlueprintNativeEvent, Category = "Trigger")
	void OnPressed();

	/** The input was let go. */
	UFUNCTION(BlueprintNativeEvent, Category = "Trigger")
	void OnReleased();

	/** Each frame from when it's pressed until Finish. */
	UFUNCTION(BlueprintNativeEvent, Category = "Trigger")
	void OnTick(float DeltaSeconds);

	/** How far a charge got, from 0 to 1, for a HUD. 0 for a trigger that doesn't charge. */
	UFUNCTION(BlueprintNativeEvent, BlueprintPure, Category = "Trigger")
	float GetCharge() const;

	/**
	 * Makes the attack go off once, if Time Between Attacks has passed, the user meets its User Requirements, and its costs can be paid. Too early,
	 * nothing happens, so call it again from On Tick. Without enough to pay, On Empty fires instead, and nothing goes off until the next press. With a
	 * Weapon Moment notify in the attack's User Montage, it goes off there. Returns whether it started.
	 * @param Strength Multiplies what its hits do, such as by how far it was charged.
	 */
	UFUNCTION(BlueprintCallable, Category = "Trigger")
	bool AttackOnce(float Strength = 1.0f);

	/** Ends the attack, once what it plays has ended. Call it when nothing more goes off until the next press. */
	UFUNCTION(BlueprintCallable, Category = "Trigger")
	void Finish();

#if WITH_EDITOR
	virtual void Validate(FDataValidationContext& Context) const override;
#endif

	/** Seconds from one attack to the next, such as 0.075 for 800 rounds a minute. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Trigger", meta = (ClampMin = "0", Units = "s"))
	float TimeBetweenAttacks = 0.2f;

	/** How fast it attacks, such as 1 times Item.Stat.FireRate. 2 halves Time Between Attacks, and plays the attack's Animation twice as fast. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Trigger")
	FModularNumber AttackSpeed = 1.0f;

	// For C++.
	/** Whether the attack starts by itself as soon as it can for as long as its input is held, such as automatic fire after a reload. */
	virtual bool StartsWhileHeld() const { return false; }

	/** Seconds before an attack is possible in which a press already counts. */
	virtual float GetEarlyPressTime() const { return 0.0f; }

	/** Whether several attacks belong together, and more of them are still to go off. A reload waits for them. */
	virtual bool IsInBurst() const { return false; }

	/** Nothing more goes off before the next press: it finished, ran dry or was cut short. Forgets what was under way, such as a charge. */
	virtual void Reset() {}

protected:
	/** The attack it's the trigger of. Null anywhere else. */
	UModularWeaponAction_Attack* GetAttack() const;
};


/** One attack for each press, such as a pistol or a knife. */
UCLASS(meta = (DisplayName = "Press"))
class MODULARWEAPONS_API UModularWeaponTrigger_Press : public UModularWeaponTrigger
{
	GENERATED_BODY()

public:
	virtual void OnPressed_Implementation() override;
	virtual void OnTick_Implementation(float DeltaSeconds) override;

	/**
	 * A press this many seconds before the next attack is possible still counts, so quick presses aren't lost. That's also one before the weapon is out,
	 * or before the user meets the attack's User Requirements.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Trigger", meta = (ClampMin = "0", Units = "s"))
	float EarlyPressTime = 0.15f;

	// For C++.
	virtual float GetEarlyPressTime() const override { return EarlyPressTime; }
	virtual void Reset() override { PressedAt.Reset(); }

private:
	/** Attacks once it can and may, or gives the press up when that takes too long. */
	void TryAttack();

	/** When it was pressed, for as long as that press waits for its attack. */
	TOptional<double> PressedAt;
};


/** Attacks for as long as it's held, such as an automatic rifle or a flamethrower. Held while the weapon's Draw plays, it starts once that ends. */
UCLASS(meta = (DisplayName = "Hold"))
class MODULARWEAPONS_API UModularWeaponTrigger_Hold : public UModularWeaponTrigger
{
	GENERATED_BODY()

public:
	virtual void OnPressed_Implementation() override;
	virtual void OnReleased_Implementation() override;
	virtual void OnTick_Implementation(float DeltaSeconds) override;
#if WITH_EDITOR
	virtual void Validate(FDataValidationContext& Context) const override;
#endif

	// For C++.
	virtual bool StartsWhileHeld() const override { return true; }

private:
	/** Attacks as often as was due since the last frame, so the fire rate doesn't depend on the frame rate. */
	void AttackWhileDue();
};


/** Several attacks for each press, such as a rifle that fires three rounds. Letting go doesn't cut a burst short. */
UCLASS(meta = (DisplayName = "Burst"))
class MODULARWEAPONS_API UModularWeaponTrigger_Burst : public UModularWeaponTrigger
{
	GENERATED_BODY()

public:
	virtual void OnPressed_Implementation() override;
	virtual void OnReleased_Implementation() override;
	virtual void OnTick_Implementation(float DeltaSeconds) override;
#if WITH_EDITOR
	virtual void Validate(FDataValidationContext& Context) const override;
#endif

	/** The attacks in one burst. Time Between Attacks is between them. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Trigger", meta = (ClampMin = "2"))
	int32 AttacksPerBurst = 3;

	/** Seconds from the last attack of a burst to the first of the next. Attack Speed shortens it too. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Trigger", meta = (ClampMin = "0", Units = "s"))
	float TimeBetweenBursts = 0.4f;

	/** Another burst follows for as long as it's held. Off, each burst takes a press of its own. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Trigger")
	bool bRepeatWhileHeld = false;

	// For C++.
	virtual bool StartsWhileHeld() const override { return bRepeatWhileHeld; }
	virtual bool IsInBurst() const override { return AttacksDone > 0; }
	virtual void Reset() override;

private:
	void AttackWhileDue();

	/** How many attacks of this burst have started. 0 between two bursts. */
	int32 AttacksDone = 0;

	/** Another burst is to come: it was pressed since the last one began, or it's held with Repeat While Held. */
	bool bWantsBurst = false;
};


/** Charges while it's held, and attacks when it's let go, such as a bow. The further it charged, the stronger the attack. */
UCLASS(meta = (DisplayName = "Charge"))
class MODULARWEAPONS_API UModularWeaponTrigger_Charge : public UModularWeaponTrigger
{
	GENERATED_BODY()

public:
	virtual void OnPressed_Implementation() override;
	virtual void OnReleased_Implementation() override;
	virtual void OnTick_Implementation(float DeltaSeconds) override;
	virtual float GetCharge_Implementation() const override;
#if WITH_EDITOR
	virtual void Validate(FDataValidationContext& Context) const override;
#endif

	/** Seconds to charge fully, such as 1.2 times a stat for an upgrade that shortens it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Trigger")
	FModularNumber ChargeTime = 1.0f;

	/** Let go below this charge, from 0 to 1, nothing goes off, and nothing is paid. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Trigger", meta = (ClampMin = "0", ClampMax = "1"))
	float MinCharge = 0.0f;

	/** The strength of an attack that wasn't charged at all, from 0 to 1. A full charge has a strength of 1. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Trigger", meta = (ClampMin = "0", ClampMax = "1"))
	float StrengthAtNoCharge = 0.2f;

	/** Attacks by itself each time it's fully charged, for as long as it's held. Off, it waits until it's let go. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Trigger")
	bool bAttackAtFullCharge = false;

	// For C++.
	virtual bool StartsWhileHeld() const override { return true; }
	virtual void Reset() override;

private:
	/** Charges for as long as it's held, and attacks by itself as often as it was fully charged since the last frame, if it should. */
	void GoOnCharging();

	/** Starts to charge once the next attack is possible. Returns whether it charges now. */
	bool TryCharge();

	/** Attacks as strong as it's charged, and counts it from when it was ready: as it was let go, or fully charged. Returns whether it started. */
	bool AttackAsCharged(double ReadyTime);

	bool bHeld = false;
	bool bCharging = false;

	/** When it started to charge. */
	double ChargeStart = 0.0;
};
