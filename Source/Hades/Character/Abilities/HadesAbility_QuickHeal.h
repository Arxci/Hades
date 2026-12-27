#pragma once

#include "CoreMinimal.h"

#include "Hades/AbilitySystem/HadesAbility.h"

#include "HadesAbility_QuickHeal.generated.h"


/**
 * Uses the best healing item the hero carries with one press of the quick heal key: of the items with an Item.Stat.Healing value that can be
 * used now, the smallest that gives back all the health missing, or when none is enough, the largest. The heal hint names the same item.
 * Full health has no rule of its own here: a healing item's User Requirements refuse it, so the item menu's Use and quick heal always agree,
 * and the player is told that item's Unmet Requirements Reason, such as "Your health is full."
 */
UCLASS()
class HADES_API UHadesAbility_QuickHeal : public UHadesAbility
{
	GENERATED_BODY()

public:
	UHadesAbility_QuickHeal();

protected:
	//~ Begin UGameplayAbility Interface
	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;
	//~ End UGameplayAbility Interface

	/** What the player is told when they carry no healing item. */
	UPROPERTY(EditDefaultsOnly, Category = "Quick Heal")
	FText NoItemsMessage;

	/** What the player is told when no healing item can be used now and the first one gives no reason of its own. */
	UPROPERTY(EditDefaultsOnly, Category = "Quick Heal")
	FText BlockedMessage;

private:
	/** Uses the item, or tells the player why there is none to use. Nothing while health is empty. */
	void HealHero(AActor* Hero) const;
};
