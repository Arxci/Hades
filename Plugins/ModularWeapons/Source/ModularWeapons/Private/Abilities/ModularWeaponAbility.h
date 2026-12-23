#pragma once

#include "CoreMinimal.h"

#include "Abilities/GameplayAbility.h"

#include "ModularWeaponAbility.generated.h"

class UModularWeaponAction;


/**
 * Runs an action of a weapon as an ability of its user. It decides nothing itself, and only tells the Weapon Component what happens to it. The
 * action is the source object of its spec.
 */
UCLASS(HideDropdown, NotBlueprintable)
class UModularWeaponAbility : public UGameplayAbility
{
	GENERATED_BODY()

public:
	UModularWeaponAbility();

	/** The class that runs an action. Unreal cancels abilities by the tags of their class alone, so each kind of action has one. */
	static TSubclassOf<UGameplayAbility> FindClassFor(const UModularWeaponAction& Action);

	/** Ends it because its action is done. */
	void Finish();

	//~ Begin UGameplayAbility Interface
	virtual bool CanActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayTagContainer* SourceTags = nullptr, const FGameplayTagContainer* TargetTags = nullptr,
		FGameplayTagContainer* OptionalRelevantTags = nullptr) const override;
	virtual void InputPressed(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo) override;
	virtual void InputReleased(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo) override;

protected:
	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;
	virtual void EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled) override;
	//~ End UGameplayAbility Interface

private:
	/**
	 * The action it runs, or null once that is gone. An action is a part of its Weapon Component, so where there's one, the component is there too,
	 * if only to hear how the action ends while the component itself is destroyed.
	 */
	UModularWeaponAction* FindAction(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo) const;

	/** It ends because its action is done. Unreal calls an ability canceled only when something cancels it, and not when it's taken away. */
	bool bIsDone = false;
};


UCLASS(HideDropdown, NotBlueprintable)
class UModularWeaponAbility_Attack : public UModularWeaponAbility
{
	GENERATED_BODY()

public:
	UModularWeaponAbility_Attack();
};


UCLASS(HideDropdown, NotBlueprintable)
class UModularWeaponAbility_Reload : public UModularWeaponAbility
{
	GENERATED_BODY()

public:
	UModularWeaponAbility_Reload();
};


UCLASS(HideDropdown, NotBlueprintable)
class UModularWeaponAbility_Aim : public UModularWeaponAbility
{
	GENERATED_BODY()

public:
	UModularWeaponAbility_Aim();
};
