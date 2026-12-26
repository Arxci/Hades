#pragma once

#include "CoreMinimal.h"

#include "Abilities/GameplayAbility.h"

#include "HadesAbility.generated.h"

class AHadesCharacterBase;


UCLASS(Abstract)
class HADES_API UHadesAbility : public UGameplayAbility
{
	GENERATED_BODY()

public:
	UHadesAbility();

	//~ Begin UGameplayAbility Interface
	virtual void InputPressed(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo) override;
	virtual void InputReleased(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo) override;
	//~ End UGameplayAbility Interface

	UFUNCTION(BlueprintPure, Category = "Hades Ability")
	AHadesCharacterBase* GetHadesCharacterFromActorInfo() const;

	const FGameplayTag& GetInputTag() const { return InputTag; }
	bool EndsOnInputRelease() const { return bEndOnInputRelease; }
	bool IsInputToggled(const FGameplayAbilityActorInfo* ActorInfo) const;

	/** Whether a character with this tag can't use the ability. */
	bool IsBlockedBy(const FGameplayTag& Tag) const { return Tag.MatchesAny(ActivationBlockedTags); }

	/** Whether the ability ends another one as it starts. */
	bool Cancels(const UGameplayAbility& Other) const { return Other.GetAssetTags().HasAny(CancelAbilitiesWithTag); }

protected:
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Input", meta = (Categories = "Input"))
	FGameplayTag InputTag;

	/**
	 * Ends the ability when its input is released, or when the character gets a tag that blocks it. While the input is held, the ability starts
	 * again once what ended or blocked it is over, but it never ends another one that was pressed later. If the player set this input to toggle,
	 * the next press ends it instead, and it doesn't start again by itself.
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Input")
	bool bEndOnInputRelease = false;
};
