#pragma once

#include "CoreMinimal.h"

#include "AbilitySystemComponent.h"
#include "AttributeSet.h"
#include "GameplayTagContainer.h"

#include "ModularVitalTypes.h"

#include "ModularVitalSet.generated.h"

class AActor;
class UModularVitalDefinition;
struct FGameplayEffectModCallbackData;

/**
 * Declares the four accessors of one attribute of a vital set, such as GetHealth, SetHealth, InitHealth and GetHealthAttribute. Write it
 * once for each attribute, under public.
 */
#define MODULAR_VITAL_ATTRIBUTE(ClassName, PropertyName) \
	GAMEPLAYATTRIBUTE_PROPERTY_GETTER(ClassName, PropertyName) \
	GAMEPLAYATTRIBUTE_VALUE_GETTER(PropertyName) \
	GAMEPLAYATTRIBUTE_VALUE_SETTER(PropertyName) \
	GAMEPLAYATTRIBUTE_VALUE_INITTER(PropertyName)


/**
 * Which of a set's attributes make up one vital. Vital, Value and Max must be set: a vital without them is skipped, with an error in the log.
 * Gain and Loss may be left unset for a vital no effect adds to.
 */
struct MODULARVITALS_API FModularVitalAttributes
{
	/** Names the vital, such as Vital.Health. */
	FGameplayTag Vital;

	/** The value, from 0 to the maximum, such as Health. */
	FGameplayAttribute Value;

	/** The maximum, 1 or more, such as Max Health. */
	FGameplayAttribute Max;

	/** What effects add to for a gain, such as Healing. It goes back to 0 once the gain is applied. */
	FGameplayAttribute Gain;

	/** What effects add to for a loss, such as Damage. It goes back to 0 once the loss is applied. */
	FGameplayAttribute Loss;
};


DECLARE_MULTICAST_DELEGATE_OneParam(FModularVitalChangedNativeSignature, const FModularVitalChange& /*Change*/);


/**
 * An attribute set that holds vitals and runs their rules inside the ability system, so no path gets around them: values stay within 0 and
 * the maximum, effects change a vital through its gain and loss, losses can be blocked by tags, a vital can stay empty until restored, a
 * new maximum takes the value with it as the vital's rules say, and every change is reported once, with who caused it.
 * Write a subclass that declares its attributes and lists them in Get Vitals, such as Modular Health Set. A Vitals Component gives each
 * vital its rules and turns the reports into Blueprint events.
 */
UCLASS(Abstract)
class MODULARVITALS_API UModularVitalSet : public UAttributeSet
{
	GENERATED_BODY()

public:
	/** The vitals this set holds. Called on the class default object too, so it must not depend on an owner. */
	virtual void GetVitals(TArray<FModularVitalAttributes>& OutVitals) const;

	/** The vitals Get Vitals gives, worked out once. */
	const TArray<FModularVitalAttributes>& GetDeclaredVitals() const;

	/** A vital's attributes, or null when this set doesn't hold it. */
	const FModularVitalAttributes* FindVital(FGameplayTag Vital) const;

	/** The loaded attribute set class that declares a vital, the most derived one, or null when none does. */
	static UClass* FindSetClassFor(FGameplayTag Vital);

	/** Gives a vital the rules it follows. Null goes back to the default rules. */
	void SetDefinition(FGameplayTag Vital, const UModularVitalDefinition* Definition);

	/** The rules a vital follows; null for the default rules. */
	const UModularVitalDefinition* GetDefinition(FGameplayTag Vital) const;

	/** Whether the vital emptied under Stays Empty and waits for Restore. */
	bool IsLockedEmpty(FGameplayTag Vital) const;

	/** Whether a loss would change nothing now: the owner has one of the vital's Losses Blocked By Tags, or the god cheat outside shipping builds. */
	bool AreLossesBlocked(FGameplayTag Vital) const;

	float GetVitalValue(FGameplayTag Vital) const;
	float GetVitalMaxValue(FGameplayTag Vital) const;

	/** The value and the maximum without what lasting effects add to them, as a save keeps them. */
	float GetVitalBaseValue(FGameplayTag Vital) const;
	float GetVitalBaseMaxValue(FGameplayTag Vital) const;

	/**
	 * A gain, a positive amount, or a loss, a negative one, without an effect, by the same rules as an effect's: a loss does nothing while
	 * losses are blocked, and a gain nothing while the vital is locked empty. Reported as a call with the instigator and causer given.
	 * Returns whether the value changed.
	 */
	bool ApplyChange(FGameplayTag Vital, float Amount, AActor* Instigator, AActor* Causer);

	/** Sets the value, ignoring Losses Blocked By Tags. Does nothing while the vital is locked empty. Returns whether the value changed. */
	bool SetVitalValue(FGameplayTag Vital, float NewValue, EModularVitalChangeSource Source);

	/** Takes the value to 0, even while losses are blocked, reported as a loss of all of it. Returns whether the value changed. */
	bool EmptyVital(FGameplayTag Vital, AActor* Instigator, AActor* Causer);

	/** Clears the Stays Empty lock and fills the vital. Returns whether the value changed. */
	bool RestoreVital(FGameplayTag Vital);

	/**
	 * Writes a vital's maximum, then its value, as one change, such as to start it or to load a save. Clears the Stays Empty lock first, then
	 * sets it again when Locked Empty says so. A maximum of 0 or less leaves the maximum as it is. Returns whether the value changed.
	 */
	bool ResetVital(FGameplayTag Vital, float NewMaxValue, float NewValue, bool bLockedEmpty);

	/** Broadcast once for every change of a vital's value or maximum, from any source, and never when nothing changed. */
	FModularVitalChangedNativeSignature OnVitalChanged;

	//~ Begin UAttributeSet Interface
	virtual bool PreGameplayEffectExecute(FGameplayEffectModCallbackData& Data) override;
	virtual void PostGameplayEffectExecute(const FGameplayEffectModCallbackData& Data) override;
	virtual void PreAttributeBaseChange(const FGameplayAttribute& Attribute, float& NewValue) const override;
	virtual void PreAttributeChange(const FGameplayAttribute& Attribute, float& NewValue) override;
	virtual void PostAttributeChange(const FGameplayAttribute& Attribute, float OldValue, float NewValue) override;
	//~ End UAttributeSet Interface

private:
	/** One vital's value and maximum at a moment. */
	struct FVitalValues
	{
		float Value = 0.0f;
		float MaxValue = 0.0f;
	};

	/** The vital whose value or maximum this attribute is; null for its gain and loss, and for anything else. */
	const FModularVitalAttributes* FindVitalByValueOrMax(const FGameplayAttribute& Attribute) const;

	/** Keeps values within 0 and the maximum, and at 0 while locked empty, and maximums at 1 or more. */
	void ClampAttribute(const FGameplayAttribute& Attribute, float& NewValue) const;

	/** Every vital's value and maximum now, in the order of Get Declared Vitals. */
	void RememberValues(TArray<FVitalValues>& OutValues) const;

	/**
	 * Reports every vital that changed since Before, with Template's source, instigator, causer and effect. Only Magnitude Vital keeps
	 * Template's magnitude.
	 */
	void BroadcastChanges(const TArray<FVitalValues>& Before, const FModularVitalChange& Template, FGameplayTag MagnitudeVital);

	/** Writes a vital's maximum, when one is given, then its value, and reports the change once. Returns whether the value changed. */
	bool WriteVital(const FModularVitalAttributes& Vital, TOptional<float> NewMaxValue, float NewValue, const FModularVitalChange& Template);

	/** No change is reported on its own while an effect executes or a write is under way: the whole of it is reported once it's done. */
	bool IsReportingHeld() const { return bEffectExecuting || HeldReports > 0; }

	/**
	 * The rules each vital follows, given by a Vitals Component, whose Vitals keeps them loaded. A vital with none follows the defaults. Not a
	 * property: the editor offers every property of an attribute set as an attribute, so a set's only properties are its attributes.
	 */
	TMap<FGameplayTag, TWeakObjectPtr<const UModularVitalDefinition>> Definitions;

	/** The vitals that emptied under Stays Empty and wait for Restore. */
	TSet<FGameplayTag> LockedEmpty;

	mutable TArray<FModularVitalAttributes> DeclaredVitals;
	mutable bool bDeclaredVitalsKnown = false;

	/** Every vital as it was when the effect executing now started. */
	TArray<FVitalValues> ValuesBeforeEffect;
	bool bEffectExecuting = false;
	int32 HeldReports = 0;
};
