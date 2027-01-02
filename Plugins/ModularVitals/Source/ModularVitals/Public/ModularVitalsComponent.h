#pragma once

#include "CoreMinimal.h"

#include "Components/ActorComponent.h"
#include "GameplayTagContainer.h"

#include "ModularVitalTypes.h"

#include "ModularVitalsComponent.generated.h"

class AActor;
class UAbilitySystemComponent;
class UModularVitalDefinition;
class UModularVitalSet;
class UModularVitalsComponent;


DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FModularVitalChangedSignature, UModularVitalsComponent*, Component, const FModularVitalChange&, Change);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_FourParams(FModularVitalStatusChangedSignature, UModularVitalsComponent*, Component, FGameplayTag, Vital, FGameplayTag, OldStatus, FGameplayTag, NewStatus);


/**
 * Gives an actor its vitals, such as health and stamina, and runs the rules that need time, tags or the world: regeneration, the tags it
 * gives its owner, statuses, and the gameplay event sent when a vital empties. It turns the attribute sets' reports into Blueprint events.
 * List each vital's definition in Vitals. When the ability system lacks the attribute set a listed vital needs, the component adds it. A
 * vital whose set is already on the ability system works without a definition, with the default rules.
 * It starts on Begin Play with the owner's ability system. When the ability system is on another actor or comes later, such as on a player
 * state, call Initialize With Ability System once it is ready.
 */
UCLASS(Blueprintable, ClassGroup = (Vitals), meta = (BlueprintSpawnableComponent))
class MODULARVITALS_API UModularVitalsComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UModularVitalsComponent();

	UFUNCTION(BlueprintPure, Category = "Vitals", meta = (DefaultToSelf = "Actor"))
	static UModularVitalsComponent* FindVitalsComponent(const AActor* Actor);

	/**
	 * Starts the vitals on an ability system: adds the attribute sets listed vitals need, gives each vital its rules, sets Max Value and
	 * Start Fraction once, then the tags and statuses. Begin Play calls it with the owner's ability system when nothing called it first.
	 */
	UFUNCTION(BlueprintCallable, Category = "Vitals")
	void InitializeWithAbilitySystem(UAbilitySystemComponent* InAbilitySystem);

	/** Stops: removes every tag the component added and stops listening. End Play calls it. */
	UFUNCTION(BlueprintCallable, Category = "Vitals")
	void UninitializeFromAbilitySystem();

	/** Whether it runs on an ability system now, so Has Vital says which vitals the actor has. */
	bool HasStarted() const { return AbilitySystem != nullptr; }

	// Queries. Each takes the vital's tag, such as Vital.Health.
	/** Whether the actor has the vital: an attribute set on its ability system declares it. False until the component has started. */
	UFUNCTION(BlueprintPure, Category = "Vitals")
	bool HasVital(UPARAM(meta = (Categories = "Vital")) FGameplayTag Vital) const;

	/** The value now. 0 for a vital the actor doesn't have. */
	UFUNCTION(BlueprintPure, Category = "Vitals")
	float GetValue(UPARAM(meta = (Categories = "Vital")) FGameplayTag Vital) const;

	/** The maximum now. 0 for a vital the actor doesn't have. */
	UFUNCTION(BlueprintPure, Category = "Vitals")
	float GetMaxValue(UPARAM(meta = (Categories = "Vital")) FGameplayTag Vital) const;

	/** The value as a part of the maximum, from 0 to 1. 0 when the maximum is 0. */
	UFUNCTION(BlueprintPure, Category = "Vitals")
	float GetFraction(UPARAM(meta = (Categories = "Vital")) FGameplayTag Vital) const;

	/** Whether the value is 0. */
	UFUNCTION(BlueprintPure, Category = "Vitals")
	bool IsEmpty(UPARAM(meta = (Categories = "Vital")) FGameplayTag Vital) const;

	/** Whether the value is at the maximum. */
	UFUNCTION(BlueprintPure, Category = "Vitals")
	bool IsFull(UPARAM(meta = (Categories = "Vital")) FGameplayTag Vital) const;

	/** The tag of the status that shows now. Empty when none does. */
	UFUNCTION(BlueprintPure, Category = "Vitals")
	FGameplayTag GetStatus(UPARAM(meta = (Categories = "Vital")) FGameplayTag Vital) const;

	/** The vital's definition in Vitals. Null when it has none and follows the default rules. */
	UFUNCTION(BlueprintPure, Category = "Vitals")
	const UModularVitalDefinition* GetDefinition(UPARAM(meta = (Categories = "Vital")) FGameplayTag Vital) const;

	/** Every vital the actor has. */
	UFUNCTION(BlueprintPure, Category = "Vitals")
	FGameplayTagContainer GetVitalTags() const;

	// Calls. Each returns whether the value changed.
	/** Takes Amount, a positive number, as an effect's loss would. Does nothing while losses are blocked. Instigator and Causer may be empty. */
	UFUNCTION(BlueprintCallable, Category = "Vitals")
	bool ApplyLoss(UPARAM(meta = (Categories = "Vital")) FGameplayTag Vital, float Amount, AActor* Instigator, AActor* Causer);

	/** Adds Amount, a positive number, as an effect's gain would. Does nothing while the vital is locked empty. Instigator and Causer may be empty. */
	UFUNCTION(BlueprintCallable, Category = "Vitals")
	bool ApplyGain(UPARAM(meta = (Categories = "Vital")) FGameplayTag Vital, float Amount, AActor* Instigator, AActor* Causer);

	/** Sets the value, such as for a script or a cheat, even while losses are blocked. Does nothing while the vital is locked empty. */
	UFUNCTION(BlueprintCallable, Category = "Vitals")
	bool SetValue(UPARAM(meta = (Categories = "Vital")) FGameplayTag Vital, float NewValue);

	/** Clears the Stays Empty lock and fills the vital, such as to revive. */
	UFUNCTION(BlueprintCallable, Category = "Vitals")
	bool Restore(UPARAM(meta = (Categories = "Vital")) FGameplayTag Vital);

	/** Takes the value to 0, even while losses are blocked, such as for a fall out of the world. Reported as a loss of all of it. */
	UFUNCTION(BlueprintCallable, Category = "Vitals")
	bool Empty(UPARAM(meta = (Categories = "Vital")) FGameplayTag Vital, AActor* Instigator, AActor* Causer);

	// Save data.
	/**
	 * Every vital's value, maximum and Stays Empty lock, for a save. The value and maximum are base values, without what lasting effects add,
	 * as those effects are applied again after loading.
	 */
	UFUNCTION(BlueprintPure, Category = "Vitals")
	FModularVitalsSnapshot GetSnapshot() const;

	/**
	 * Puts back what Get Snapshot returned: each vital's maximum, then its value and lock, reported through On Vital Changed only, never as a
	 * loss, a gain or emptying. Then refreshes tags and statuses. Call it once the component has started, such as after Begin Play, and after
	 * the lasting effects that raise a maximum are applied again, so a value above the base maximum still fits.
	 */
	UFUNCTION(BlueprintCallable, Category = "Vitals")
	void ApplySnapshot(const FModularVitalsSnapshot& Snapshot);

	// Events. Tags and the status are up to date when they fire.
	/** Any change of a vital's value or maximum, regeneration included. */
	UPROPERTY(BlueprintAssignable, Category = "Vitals")
	FModularVitalChangedSignature OnVitalChanged;

	/** A loss from an effect or a call, such as a hit. Never from regeneration. */
	UPROPERTY(BlueprintAssignable, Category = "Vitals")
	FModularVitalChangedSignature OnVitalLost;

	/** A gain from an effect or a call, such as a heal. Never from regeneration. */
	UPROPERTY(BlueprintAssignable, Category = "Vitals")
	FModularVitalChangedSignature OnVitalGained;

	/**
	 * The value reached 0 from above, once each time, whatever took it there, a drain included, such as to start dying. The definition's
	 * Emptied Event is sent just after. Not for start values or Apply Snapshot.
	 */
	UPROPERTY(BlueprintAssignable, Category = "Vitals")
	FModularVitalChangedSignature OnVitalEmptied;

	/** Another status shows. Old Status or New Status is empty where no status shows. */
	UPROPERTY(BlueprintAssignable, Category = "Vitals")
	FModularVitalStatusChangedSignature OnVitalStatusChanged;

protected:
	//~ Begin UActorComponent Interface
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;
	//~ End UActorComponent Interface

	/** The vitals this actor has and their rules, one definition each, such as DA_Vital_Health. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Vitals")
	TArray<TObjectPtr<UModularVitalDefinition>> Vitals;

private:
	/** What the component keeps for one vital. */
	struct FVitalEntry
	{
		FGameplayTag Vital;
		TWeakObjectPtr<UModularVitalSet> Set;

		/** Kept loaded by Vitals. Null for the default rules. */
		const UModularVitalDefinition* Definition = nullptr;

		/** The status that shows now. */
		FGameplayTag Status;

		/** The loose tags the component added to the owner for this vital, one count each. */
		TArray<FGameplayTag> AddedTags;

		bool bHasLost = false;
		double LastLossTime = 0.0;
	};

	/** A set's report. Ignored when another set holds the vital for this component. */
	void HandleVitalChanged(const FModularVitalChange& Change, TWeakObjectPtr<UModularVitalSet> FromSet);

	/** Works out a vital's tags and status from its value, adds and removes the tags that changed, and reports a new status. */
	void RefreshVitalState(FGameplayTag Vital);

	/** Sends the definition's Emptied Event to the owner, as the ability system's gameplay events go. */
	void SendEmptiedEvent(const FModularVitalChange& Change, const UModularVitalDefinition* Definition);

	const UModularVitalDefinition* FindListedDefinition(FGameplayTag Vital) const;
	UModularVitalSet* FindSet(FGameplayTag Vital) const;
	FVitalEntry* FindEntry(FGameplayTag Vital);
	const FVitalEntry* FindEntry(FGameplayTag Vital) const;

	UPROPERTY(Transient)
	TObjectPtr<UAbilitySystemComponent> AbilitySystem;

	/** The attribute sets the component listens to. */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UModularVitalSet>> BoundSets;

	TArray<FVitalEntry> Entries;

	/** Set while starting values or a snapshot are written: their changes go out through On Vital Changed only. */
	bool bWritingState = false;
};
