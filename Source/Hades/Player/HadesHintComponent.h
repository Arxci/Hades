#pragma once

#include "CoreMinimal.h"

#include "Hints/ModularHintComponent.h"

#include "HadesHintComponent.generated.h"

class APawn;
class UInventoryItemDefinition;


/**
 * The player's hints, a Modular Hint Component that adds what only this game knows to the tags a hint's Show While asks for: Hint.GunInHand,
 * Hint.FewRounds, Hint.LightOff and Hint.CanHeal. No hint shows while the hero is dead, or the player has none.
 * The first of Hints whose Show While asks for Hint.CanHeal is the heal hint, the one that teaches quick heal: {Item} in its words is the item
 * the key would use now, and a hit shows it again.
 */
UCLASS()
class HADES_API UHadesHintComponent : public UModularHintComponent
{
	GENERATED_BODY()

public:
	UHadesHintComponent(const FObjectInitializer& ObjectInitializer);

	static UHadesHintComponent* FindHintComponent(const APawn* Pawn);

	/** Shows the heal hint again while its moment lasts, such as after every hit at critical health. */
	void ShowHealHint();

	//~ Begin UActorComponent Interface
	virtual void BeginPlay() override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;
	//~ End UActorComponent Interface

protected:
	//~ Begin UModularHintComponent Interface
	virtual void AddPlayerTags_Implementation(FGameplayTagContainer& Tags) const override;
	//~ End UModularHintComponent Interface

	/** How full a gun is at most while it counts as having few rounds left, for Hint.FewRounds: 0.3 is 30%, where the ammo counter turns red. */
	UPROPERTY(EditAnywhere, Category = "Hints", meta = (ClampMin = "0", ClampMax = "1"))
	float FewRoundsFraction = 0.3f;

private:
	const APawn* GetPawn() const;

	/** Null while none of Hints asks for Hint.CanHeal. */
	const UModularHint* FindHealHint() const;

	/** The item quick heal would use now, or null. Looked for once a frame. */
	TWeakObjectPtr<const UInventoryItemDefinition> HealItem;
};
