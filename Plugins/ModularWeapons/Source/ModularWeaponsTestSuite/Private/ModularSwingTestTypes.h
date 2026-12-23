#pragma once

#include "CoreMinimal.h"

#include "Animation/AnimNotifies/AnimNotify.h"
#include "Engine/HitResult.h"

#include "ModularWeaponActionTestTypes.h"

#include "ModularSwingTestTypes.generated.h"

class UModularAbilityTask_WeaponSwing;


/** An ability of the game's own that swings the weapon it came with, until it's told to end. It remembers what it hit, in order. */
UCLASS(HideDropdown, NotBlueprintable)
class UModularTestAbility_Swing : public UModularTestAbility
{
	GENERATED_BODY()

public:
	/** What it hit since the last time it was asked, such as "Goblin, Wall". */
	FString TakeHits();

	/** Ends the task with End Task, while the ability goes on. */
	void EndSwing();

	/** It ends as soon as it hears of a hit. */
	bool bEndsWithHit = false;

protected:
	//~ Begin UGameplayAbility Interface
	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;
	//~ End UGameplayAbility Interface

private:
	UFUNCTION()
	void HandleHit(const FHitResult& HitResult);

	TWeakObjectPtr<UModularAbilityTask_WeaponSwing> Task;
	TArray<FString> Hits;
};


/** Sends the montage it's in to its section Next, as a game does to skip the rest of a swing. */
UCLASS(HideDropdown, NotBlueprintable)
class UModularTestNotify_GoToNext : public UAnimNotify
{
	GENERATED_BODY()

public:
	//~ Begin UAnimNotify Interface
	virtual void Notify(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, const FAnimNotifyEventReference& EventReference) override;
	//~ End UAnimNotify Interface
};
