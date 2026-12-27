#pragma once

#include "CoreMinimal.h"

#include "Hints/ModularHintComponent.h"

#include "HadesHintComponent.generated.h"

class APawn;
class UInventoryItemDefinition;


/**
 * The player's hints, a Modular Hint Component that adds what only this game knows to the tags a hint's Show While asks for: Hint.GunInHand,
 * Hint.FewRounds, Hint.LightOff and Hint.CanHeal. It also looks after Heal Hint, which names the item that quick heal would use. No hint
 * shows while the hero is dead, or the player has none.
 */
UCLASS()
class HADES_API UHadesHintComponent : public UModularHintComponent
{
	GENERATED_BODY()

public:
	UHadesHintComponent(const FObjectInitializer& ObjectInitializer);

	static UHadesHintComponent* FindHintComponent(const APawn* Pawn);

	/** Shows Heal Hint again while its moment lasts, such as after every hit at critical health. */
	void ShowHealHint();

	//~ Begin UActorComponent Interface
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;
	//~ End UActorComponent Interface

protected:
	//~ Begin UModularHintComponent Interface
	virtual void AddPlayerTags_Implementation(FGameplayTagContainer& Tags) const override;
	//~ End UModularHintComponent Interface

	/** Which of Hints teaches quick heal. {Item} in its words is the item the key would use now, and every hit shows it again. */
	UPROPERTY(EditAnywhere, Category = "Hints")
	TObjectPtr<const UModularHint> HealHint;

	/** How full a gun is at most while it counts as having few rounds left, for Hint.FewRounds: 0.3 is 30%, where the ammo counter turns red. */
	UPROPERTY(EditAnywhere, Category = "Hints", meta = (ClampMin = "0", ClampMax = "1"))
	float FewRoundsFraction = 0.3f;

private:
	const APawn* GetPawn() const;

	/** The item quick heal would use now, or null. Looked for once a frame. */
	TWeakObjectPtr<const UInventoryItemDefinition> HealItem;
};
