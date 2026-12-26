#pragma once

#include "CoreMinimal.h"

#include "AbilitySystemComponent.h"

#include "HadesAbilitySystemComponent.generated.h"


UCLASS(ClassGroup=(Custom), meta=(BlueprintSpawnableComponent))
class HADES_API UHadesAbilitySystemComponent : public UAbilitySystemComponent
{
	GENERATED_BODY()

public:
	void AbilityInputTagPressed(FGameplayTag InputTag);
	void AbilityInputTagReleased(FGameplayTag InputTag);

	/** Forgets held input and cancels the abilities it keeps active, toggled ones included. For when the pawn loses its player. */
	void ClearAbilityInput();

protected:
	//~ Begin UAbilitySystemComponent Interface
	virtual void NotifyAbilityEnded(FGameplayAbilitySpecHandle Handle, UGameplayAbility* Ability, bool bWasCancelled) override;
	virtual void OnRemoveAbility(FGameplayAbilitySpec& AbilitySpec) override;
	virtual void OnTagUpdated(const FGameplayTag& Tag, bool TagExists) override;
	//~ End UAbilitySystemComponent Interface

private:
	/**
	 * Cancels the abilities that end with their input.
	 * @param BlockedBy Only those this tag blocks. Without one, all of them.
	 */
	void CancelHeldAbilities(const FGameplayTag& BlockedBy = FGameplayTag());

	/**
	 * Starts the abilities again whose input is still held, although something else ended them or kept them from starting.
	 * @param BlockedBy Only those this tag blocks. Without one, all of them.
	 */
	void TryActivateHeldAbilities(const FGameplayTag& BlockedBy = FGameplayTag());

	/** The abilities whose input is held, and those that run on without it, such as a toggled crouch. The oldest press comes first. */
	TArray<FGameplayAbilitySpecHandle> PressedSpecHandles;

	bool bActivatingHeldAbilities = false;
};
