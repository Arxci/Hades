#pragma once

#include "CoreMinimal.h"

#include "AbilitySystemComponent.h"
#include "AttributeSet.h"
#include "Engine/HitResult.h"
#include "GameplayEffect.h"

#include "ModularWeapon.h"
#include "Parts/ModularWeaponCost.h"
#include "Parts/ModularWeaponDelivery.h"

#include "ModularWeaponPartTestTypes.generated.h"


/** A delivery as a designer makes one in Blueprint: it overrides Deliver, finds its targets in its own way, and calls Report Hits. */
UCLASS(HideDropdown, NotBlueprintable)
class UModularTestDelivery_Reporting : public UModularWeaponDelivery
{
	GENERATED_BODY()

public:
	/** What it finds. */
	TArray<FHitResult> HitResults;

	//~ Begin UModularWeaponDelivery Interface
	virtual void Deliver_Implementation(const FModularAttack& Attack) override;
	//~ End UModularWeaponDelivery Interface
};


/** A cost as a designer makes one in Blueprint, such as one that jams. It remembers what happened to it. */
UCLASS(HideDropdown, NotBlueprintable)
class UModularTestCost_Jam : public UModularWeaponCost
{
	GENERATED_BODY()

public:
	/** A setting of its own, for data validation to find. */
	UPROPERTY()
	FModularNumber Odds = 0.02f;

	bool bJams = false;
	int32 TimesPaid = 0;
	int32 Hits = 0;

	/** What the cost does for a hit, such as to put the weapon away. */
	TFunction<void(const FModularHit& Hit)> ReactToHit;

	//~ Begin UModularWeaponCost Interface
	virtual bool CanPay_Implementation() const override;
	virtual void Pay_Implementation() override;
	virtual void OnHit_Implementation(const FModularHit& Hit) override;
	//~ End UModularWeaponCost Interface
};


/** What a game's own attribute set holds, for a cost to take. */
UCLASS()
class UModularTestStaminaSet : public UAttributeSet
{
	GENERATED_BODY()

public:
	GAMEPLAYATTRIBUTE_PROPERTY_GETTER(UModularTestStaminaSet, Stamina)
	GAMEPLAYATTRIBUTE_PROPERTY_GETTER(UModularTestStaminaSet, StaminaLoss)

	UPROPERTY()
	FGameplayAttributeData Stamina;

	/** What effects add to instead, in a game that works out itself what comes off Stamina. */
	UPROPERTY()
	FGameplayAttributeData StaminaLoss;
};


/** Takes 20 off Stamina. */
UCLASS(HideDropdown, NotBlueprintable)
class UModularTestEffect_Tire : public UGameplayEffect
{
	GENERATED_BODY()

public:
	UModularTestEffect_Tire();
};


/** Adds 20 to Stamina Loss. */
UCLASS(HideDropdown, NotBlueprintable)
class UModularTestEffect_Exhaust : public UGameplayEffect
{
	GENERATED_BODY()

public:
	UModularTestEffect_Exhaust();
};


/** Several of the same weapon, as an item with a stack is. */
UCLASS()
class UModularTestWeapon_Stack : public UModularWeapon
{
	GENERATED_BODY()

public:
	int32 Count = 3;

protected:
	//~ Begin UModularWeapon Interface
	virtual bool UseUpOne() override;
	//~ End UModularWeapon Interface
};
