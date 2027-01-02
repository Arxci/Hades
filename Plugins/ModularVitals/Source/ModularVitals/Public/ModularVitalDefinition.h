#pragma once

#include "CoreMinimal.h"

#include "Engine/DataAsset.h"
#include "GameplayTagContainer.h"

#include "ModularVitalTypes.h"

#include "ModularVitalDefinition.generated.h"


/**
 * One vital's rules, such as health's: how it starts, regenerates and empties, the tags it gives its owner, and its statuses. List it in a
 * Vitals Component's Vitals. A vital an actor has without a definition keeps the values its attribute set starts with, stays within 0 and
 * the maximum, and has no regeneration, blocked losses, lock, tags, statuses or event.
 */
UCLASS(BlueprintType, Const)
class MODULARVITALS_API UModularVitalDefinition : public UDataAsset
{
	GENERATED_BODY()

public:
	/** The status that shows at a fill from 0 to 1: the one with the highest Min Fraction it meets. Null when none is met. */
	const FModularVitalStatus* FindStatus(float Fraction) const;

#if WITH_EDITOR
	virtual EDataValidationResult IsDataValid(FDataValidationContext& Context) const override;
#endif

	/** Which vital these rules are for, such as Vital.Health. An attribute set must declare it. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Vital", meta = (Categories = "Vital"))
	FGameplayTag Vital;

	/** The vital's name for widgets of your own to show, such as Health. Modular Vital Widget doesn't show it. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Vital")
	FText DisplayName;

	/** The maximum it starts with, such as 100. 0 leaves the maximum the attribute set or the project's own effects give it. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Start", meta = (ClampMin = "0"))
	float MaxValue = 100.0f;

	/** How full it starts, from 0 to 1, such as 1 for full. Only used when Max Value is above 0. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Start", meta = (ClampMin = "0", ClampMax = "1"))
	float StartFraction = 1.0f;

	/** What the value does when the maximum changes, such as from an upgrade. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Start")
	EModularVitalMaxChange WhenMaxChanges = EModularVitalMaxChange::KeepValue;

	/** How much it gains each second by itself, such as 5. Negative drains it, such as oxygen under water. 0 is off. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Regeneration")
	float RegenerationRate = 0.0f;

	/** Seconds after the last loss before regeneration resumes, such as 3. A drain from a negative rate isn't a loss. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Regeneration", meta = (ClampMin = "0", Units = "s"))
	float RegenerationDelay = 0.0f;

	/** Regeneration pauses while the owner's ability system has any of these tags, such as a tag a sprint ability adds. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Regeneration")
	FGameplayTagContainer RegenerationBlockedByTags;

	/**
	 * Losses change nothing while the owner's ability system has any of these tags, such as an invulnerable tag during a cutscene. Set Value
	 * and Empty still work.
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Limits")
	FGameplayTagContainer LossesBlockedByTags;

	/** Once the value reaches 0 it stays 0, such as for death: gains, regeneration and Set Value do nothing until Restore is called. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Limits")
	bool bStaysEmpty = false;

	/** The owner's ability system has this tag while the value is 0, such as Status.Exhausted. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Limits")
	FGameplayTag EmptyTag;

	/** The owner's ability system has this tag while the value is at the maximum, such as to refuse healing at full health. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Limits")
	FGameplayTag FullTag;

	/**
	 * A gameplay event sent to the owner each time the vital empties, such as to start a death ability. It carries the instigator, the owner as
	 * target, the amount of the loss that emptied it and the effect's context.
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Limits")
	FGameplayTag EmptiedEvent;

	/** Named ranges of fill, such as Tired below 30%. The one with the highest Min Fraction the fill meets shows. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Statuses", meta = (TitleProperty = "Tag"))
	TArray<FModularVitalStatus> Statuses;
};
