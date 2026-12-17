#pragma once

#include "CoreMinimal.h"

#include "GameplayEffectTypes.h"
#include "GameplayTagContainer.h"

#include "ModularVitalTypes.generated.h"

class AActor;


/** What a vital's value does when its maximum changes, such as from an upgrade. */
UENUM(BlueprintType)
enum class EModularVitalMaxChange : uint8
{
	/** The value only comes down if it is above the new maximum. */
	KeepValue,

	/** The value keeps the same part of the maximum, up or down, such as half full staying half full. */
	KeepFraction,

	/** A higher maximum adds the difference to the value. A lower one only brings the value down if it is above the new maximum. */
	AddDifference
};


/** Where a change of a vital came from. */
UENUM(BlueprintType)
enum class EModularVitalChangeSource : uint8
{
	/** A gameplay effect that executed, instant or periodic, such as on the vital's gain, loss or maximum. */
	Effect,

	/** A call, such as Apply Loss, Set Value, Restore or Apply Snapshot, and the start values the Vitals Component sets. */
	Call,

	/** Regeneration, or draining when the rate is negative. */
	Regeneration,

	/** Anything else, such as a duration effect on the maximum, or code that set an attribute directly. */
	Other
};


/** A named range of a vital's fill, such as Tired below 30% stamina. */
USTRUCT(BlueprintType)
struct MODULARVITALS_API FModularVitalStatus
{
	GENERATED_BODY()

	/**
	 * Names the status for code and widgets, such as Status.Stamina.Tired. The owner's ability system has this tag while the status shows, so
	 * abilities and effects can check it.
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Status")
	FGameplayTag Tag;

	/** Shows while the value is at least this part of the maximum, from 0 to 1, unless a status with a higher Min Fraction is also met. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Status", meta = (ClampMin = "0", ClampMax = "1"))
	float MinFraction = 0.0f;

	/** What widgets show for the status, such as Tired. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Status")
	FText DisplayName;

	/** The color widgets show the status in, such as on a meter. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Status")
	FLinearColor Color = FLinearColor::White;
};


/** One change of a vital's value or maximum, and where it came from. */
USTRUCT(BlueprintType)
struct MODULARVITALS_API FModularVitalChange
{
	GENERATED_BODY()

	/** Which vital changed, such as Vital.Health. */
	UPROPERTY(BlueprintReadOnly, Category = "Vitals")
	FGameplayTag Vital;

	UPROPERTY(BlueprintReadOnly, Category = "Vitals")
	float OldValue = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "Vitals")
	float NewValue = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "Vitals")
	float OldMaxValue = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "Vitals")
	float NewMaxValue = 0.0f;

	/**
	 * The amount asked for before limits, such as -30 for a hit of 30 that took the last 10. Negative for a loss, positive for a gain, and 0 for
	 * a change that is neither, such as a new maximum or regeneration.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Vitals")
	float Magnitude = 0.0f;

	UPROPERTY(BlueprintReadOnly, Category = "Vitals")
	EModularVitalChangeSource Source = EModularVitalChangeSource::Other;

	/** Who caused the change, such as an attacker. Empty when no one was given. */
	UPROPERTY(BlueprintReadOnly, Category = "Vitals")
	TObjectPtr<AActor> Instigator;

	/** What caused the change, such as a projectile or a trap. Empty when nothing was given. */
	UPROPERTY(BlueprintReadOnly, Category = "Vitals")
	TObjectPtr<AActor> Causer;

	/** The effect's context, for a change from an effect. */
	UPROPERTY(BlueprintReadOnly, Category = "Vitals")
	FGameplayEffectContextHandle EffectContext;

	/** The effect's own tags, for a change from an effect, such as to tell fire damage from a fall. */
	UPROPERTY(BlueprintReadOnly, Category = "Vitals")
	FGameplayTagContainer EffectTags;
};


/** One vital as a save keeps it. */
USTRUCT(BlueprintType)
struct MODULARVITALS_API FModularVitalSnapshotEntry
{
	GENERATED_BODY()

	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Vitals")
	FGameplayTag Vital;

	/** The base value, without what lasting effects add. */
	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Vitals")
	float Value = 0.0f;

	/** The base maximum, without what lasting effects add, such as an upgrade's effect. */
	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Vitals")
	float MaxValue = 0.0f;

	/** Emptied under Stays Empty and waiting for Restore. */
	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Vitals")
	bool bLockedEmpty = false;
};


/** Every vital of an actor as a save keeps it: what Get Snapshot returns and Apply Snapshot takes. */
USTRUCT(BlueprintType)
struct MODULARVITALS_API FModularVitalsSnapshot
{
	GENERATED_BODY()

	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Vitals")
	TArray<FModularVitalSnapshotEntry> Vitals;
};
