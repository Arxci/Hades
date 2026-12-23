#pragma once

#include "CoreMinimal.h"

#include "AttributeSet.h"
#include "GameplayTagContainer.h"
#include "Templates/SubclassOf.h"

#include "ModularHitTypes.h"
#include "Parts/ModularWeaponPart.h"

#include "ModularWeaponCost.generated.h"

class UGameplayEffect;
struct FGameplayEffectSpecHandle;


/** Something an attack uses up. An attack goes off only when all its costs can be paid, and then pays them all. */
UCLASS(Abstract, Blueprintable)
class MODULARWEAPONS_API UModularWeaponCost : public UModularWeaponPart
{
	GENERATED_BODY()

public:
	/** Whether it can be paid now. */
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Cost", meta = (BlueprintProtected = "true"))
	bool CanPay() const;

	/** Pays for one attack, as it goes off. */
	UFUNCTION(BlueprintNativeEvent, Category = "Cost")
	void Pay();

	/** The attack landed on someone, once for each target, such as to wear a blade down. */
	UFUNCTION(BlueprintNativeEvent, Category = "Cost")
	void OnHit(const FModularHit& Hit);

protected:
	/** Uses up one of the weapon itself, for C++. With the last one, the weapon goes away once the attack has ended. */
	void UseUpWeapon();
};


/** Where an attack's rounds come from. */
UENUM(BlueprintType)
enum class EModularAmmoSource : uint8
{
	/** One of the weapon's Magazines, which a reload fills. */
	Magazine,

	/** Straight from what the user carries, without a reload, such as a bow's arrows. */
	SpareAmmo
};


/** Rounds, from the weapon's magazine or straight from what the user carries. */
UCLASS(meta = (DisplayName = "Ammo"))
class MODULARWEAPONS_API UModularWeaponCost_Ammo : public UModularWeaponCost
{
	GENERATED_BODY()

public:
	virtual bool CanPay_Implementation() const override;
	virtual void Pay_Implementation() override;
#if WITH_EDITOR
	virtual void Validate(FDataValidationContext& Context) const override;
#endif

	/** The rounds one attack takes. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cost")
	FModularNumber Rounds = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cost")
	EModularAmmoSource From = EModularAmmoSource::Magazine;

	/** Which of the weapon's Magazines, by its Rounds, such as Item.Stat.Rounds. Empty is the first one. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cost", meta = (EditCondition = "From == EModularAmmoSource::Magazine", EditConditionHides))
	FGameplayTag Magazine;

	/** Which ammo, such as Item.Ammo.Arrow: items with that tag in the user's inventory, or else the Weapon Component's Spare Ammo. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cost", meta = (EditCondition = "From == EModularAmmoSource::SpareAmmo", EditConditionHides))
	FGameplayTag Ammo;

private:
	/** The rounds one attack takes now. None with the endless ammo cheat. */
	int32 GetRoundsToPay() const;
};


/**
 * Heat: each attack warms the weapon up, and it cools down by itself, also while it's away. At 1 it overheats, and can't attack until it's cool
 * again.
 */
UCLASS(meta = (DisplayName = "Heat"))
class MODULARWEAPONS_API UModularWeaponCost_Heat : public UModularWeaponCost
{
	GENERATED_BODY()

public:
	virtual bool CanPay_Implementation() const override;
	virtual void Pay_Implementation() override;
#if WITH_EDITOR
	virtual void Validate(FDataValidationContext& Context) const override;
#endif

	/** How hot it is, from 0 to 1. */
	UFUNCTION(BlueprintPure, Category = "Cost")
	float GetHeat() const;

	/** Whether it overheated, and can't attack until it has cooled to Cool Enough. */
	UFUNCTION(BlueprintPure, Category = "Cost")
	bool IsOverheated() const;

	/** What each attack adds, such as 0.05 for a weapon that overheats after 20. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cost")
	FModularNumber HeatPerAttack = 0.1f;

	/** What it loses each second. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cost")
	FModularNumber CoolingPerSecond = 0.5f;

	/** Seconds after an attack before it starts to cool. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cost", meta = (ClampMin = "0", Units = "s"))
	float CoolingDelay = 0.5f;

	/** Once it overheated, it can attack again at this heat, from 0 to 1. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cost", meta = (ClampMin = "0", ClampMax = "1"))
	float CoolEnough = 0.0f;

private:
	/** How hot it would be at a time. It cools by the time that passed, so it needs no frames, also while it's away. */
	float GetHeatAt(double Time) const;

	/** How hot the last attack made it, and when that was. */
	float HeatAfterAttack = 0.0f;
	double AttackTime = 0.0;
	bool bOverheated = false;
};


/** What a Weapon Value cost is paid for. */
UENUM(BlueprintType)
enum class EModularValueCostTime : uint8
{
	/** Each attack, such as a flamethrower's fuel. */
	EachAttack,

	/** Each target hit, such as a blade that wears down. Swinging at nothing is free. */
	EachHit
};


/** What happens when there isn't enough of a weapon's value left. */
UENUM(BlueprintType)
enum class EModularValueCostEmpty : uint8
{
	/** The attack doesn't go off, until the value goes up again, such as by a repair. */
	CantAttack,

	/**
	 * The weapon is used up as the value reaches 0, such as a knife that breaks, and goes away once the attack has ended. With an inventory, its
	 * item goes too.
	 */
	Breaks
};


/**
 * A number the weapon keeps, such as its durability, fuel or battery. The item that is the weapon keeps it, as its tag value. Without one
 * there, or without an item, it starts as the one in the weapon asset's Stats.
 */
UCLASS(meta = (DisplayName = "Weapon Value"))
class MODULARWEAPONS_API UModularWeaponCost_WeaponValue : public UModularWeaponCost
{
	GENERATED_BODY()

public:
	virtual bool CanPay_Implementation() const override;
	virtual void Pay_Implementation() override;
	virtual void OnHit_Implementation(const FModularHit& Hit) override;
#if WITH_EDITOR
	virtual void Validate(FDataValidationContext& Context) const override;
#endif

	/** Names the value, such as Item.Stat.Durability. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cost")
	FGameplayTag Value;

	/** How much it takes. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cost")
	FModularNumber Amount = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cost")
	EModularValueCostTime PaidFor = EModularValueCostTime::EachAttack;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cost")
	EModularValueCostEmpty WhenEmpty = EModularValueCostEmpty::CantAttack;

private:
	/** Takes the Amount once, and breaks the weapon when that was the last of it. */
	void TakeAmount();
};


/** A Gameplay Effect on the user, such as one that takes stamina or mana. It can't be paid when they have less than the effect takes. */
UCLASS(meta = (DisplayName = "Effect"))
class MODULARWEAPONS_API UModularWeaponCost_Effect : public UModularWeaponCost
{
	GENERATED_BODY()

public:
	virtual bool CanPay_Implementation() const override;
	virtual void Pay_Implementation() override;
#if WITH_EDITOR
	virtual void Validate(FDataValidationContext& Context) const override;
#endif

	/** An instant effect, such as GE_Cost_Swing. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cost")
	TSubclassOf<UGameplayEffect> Effect;

	/**
	 * The attribute that must hold what the effect takes, such as Mana for an effect that adds to Mana Loss. Empty looks at the attributes the
	 * effect changes itself.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cost")
	FGameplayAttribute PaidFrom;

private:
	/** The effect as the user would get it now, from this weapon and at its level. Empty without a user's ability system to take it. */
	FGameplayEffectSpecHandle MakeSpec() const;
};


/**
 * The weapon itself, such as a grenade. With an inventory, it's one of its item's stack. With the last one, the weapon goes away once the attack
 * has ended.
 */
UCLASS(meta = (DisplayName = "Use Up Item"))
class MODULARWEAPONS_API UModularWeaponCost_UseUp : public UModularWeaponCost
{
	GENERATED_BODY()

public:
	virtual bool CanPay_Implementation() const override;
	virtual void Pay_Implementation() override;
};
