#pragma once

#include "CoreMinimal.h"

#include "Abilities/GameplayAbility.h"
#include "AbilitySystemComponent.h"

#include "Actions/ModularWeaponAction.h"

#include "ModularWeaponActionTestTypes.generated.h"

class UModularWeapon;
class UModularWeaponComponent;

/** Presses and lets go of inputs as many games do: their ability system starts whatever ability has the input's tag. */
namespace ModularWeaponTestInput
{
	void Press(const UModularWeaponComponent& User, FGameplayTag Input);
	void Release(const UModularWeaponComponent& User, FGameplayTag Input);

	/** Forgets every input that is held without letting go of it, as some games do when a menu opens. */
	void Forget(const UModularWeaponComponent& User);
}


/** An action as a designer makes one in Blueprint, such as to look a weapon over. It remembers what it heard, in order. */
UCLASS(HideDropdown, NotBlueprintable)
class UModularTestAction : public UModularWeaponAction
{
	GENERATED_BODY()

public:
	/** What it heard since the last time it was asked, such as "started, released". Frames aren't among it, only in Ticks. */
	FString TakeCalls();
	int32 Ticks = 0;

	/** What it does when it hears something, such as to end itself. */
	TFunction<void(const FString& Call)> React;

	UPROPERTY()
	bool bCanStart = true;

	UPROPERTY()
	bool bStartsWhileHeld = false;

	//~ Begin UModularWeaponAction Interface
	virtual bool CanStart_Implementation() const override { return bCanStart; }
	virtual void OnStarted_Implementation() override { AddCall(TEXT("started")); }
	virtual void OnPressed_Implementation() override { AddCall(TEXT("pressed")); }
	virtual void OnReleased_Implementation() override { AddCall(TEXT("released")); }
	virtual void OnTick_Implementation(float DeltaSeconds) override { ++Ticks; }
	virtual void OnEnded_Implementation(bool bInterrupted) override { AddCall(bInterrupted ? TEXT("interrupted") : TEXT("ended")); }
	virtual void OnWeaponMoment_Implementation() override { AddCall(TEXT("moment")); }
	virtual void OnAnimationEnded_Implementation(bool bInterrupted) override { AddCall(bInterrupted ? TEXT("animation interrupted") : TEXT("animation ended")); }
	virtual bool StartsWhileHeld() const override { return bStartsWhileHeld; }
	//~ End UModularWeaponAction Interface

private:
	void AddCall(const FString& Call);

	TArray<FString> Calls;
};


/**
 * An ability of the game's own that runs until it's told to end, such as one that aims in a special way. It has the tag Weapon.Action.Aim, so
 * whatever stops aiming stops it too. It remembers what it heard, in order.
 */
UCLASS(HideDropdown, NotBlueprintable)
class UModularTestAbility : public UGameplayAbility
{
	GENERATED_BODY()

public:
	UModularTestAbility();

	/** What it heard since the last time it was asked, such as "started, released". What a task that waits for input hears is in brackets. */
	FString TakeCalls();
	void End();

	/** The weapon it came with, as it finds out itself when it starts. */
	TWeakObjectPtr<UModularWeapon> Weapon;

	//~ Begin UGameplayAbility Interface
	virtual void InputPressed(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo) override;
	virtual void InputReleased(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo) override;

protected:
	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;
	virtual void EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled) override;
	//~ End UGameplayAbility Interface

private:
	TArray<FString> Calls;
};


/** Cuts every weapon action short as it starts, as being hit does in many games. */
UCLASS(HideDropdown, NotBlueprintable)
class UModularTestAbility_Stagger : public UModularTestAbility
{
	GENERATED_BODY()

public:
	UModularTestAbility_Stagger();
};


/** Unreal makes a new one each time it starts, so it can run several times at once. */
UCLASS(HideDropdown, NotBlueprintable)
class UModularTestAbility_PerStart : public UModularTestAbility
{
	GENERATED_BODY()

public:
	UModularTestAbility_PerStart();
};


/** Tells an ability's tasks about its input itself, as Lyra's ability system does. Unreal's own leaves that to whoever passes the input on. */
UCLASS(HideDropdown, NotBlueprintable)
class UModularTestAbilitySystem_TellsTasks : public UAbilitySystemComponent
{
	GENERATED_BODY()

public:
	//~ Begin UAbilitySystemComponent Interface
	virtual void AbilitySpecInputPressed(FGameplayAbilitySpec& Spec) override;
	virtual void AbilitySpecInputReleased(FGameplayAbilitySpec& Spec) override;
	//~ End UAbilitySystemComponent Interface

private:
	void TellTasks(const FGameplayAbilitySpec& Spec, EAbilityGenericReplicatedEvent::Type Event);
};
