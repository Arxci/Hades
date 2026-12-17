#include "ModularVitalSet.h"

#include "GameplayEffect.h"
#include "GameplayEffectExtension.h"
#include "UObject/UObjectHash.h"

#include "ModularVitalDefinition.h"
#include "ModularVitalRules.h"
#include "ModularVitals.h"
#include "ModularVitalsTags.h"

void UModularVitalSet::GetVitals(TArray<FModularVitalAttributes>& OutVitals) const
{
}

const TArray<FModularVitalAttributes>& UModularVitalSet::GetDeclaredVitals() const
{
	if (!bDeclaredVitalsKnown)
	{
		DeclaredVitals.Reset();
		GetVitals(DeclaredVitals);
		bDeclaredVitalsKnown = true;

		// Every rule reads a vital's tag, value and maximum, so an entry without all three is skipped, with what it lacks in the log. Gain and
		// loss are optional.
		TArray<FString> Problems;
		DeclaredVitals.RemoveAll([&Problems](const FModularVitalAttributes& Attributes)
		{
			TArray<FString> Missing;
			if (!Attributes.Vital.IsValid())
			{
				Missing.Add(TEXT("tag"));
			}
			if (!Attributes.Value.IsValid())
			{
				Missing.Add(TEXT("value"));
			}
			if (!Attributes.Max.IsValid())
			{
				Missing.Add(TEXT("maximum"));
			}
			if (Missing.IsEmpty())
			{
				return false;
			}
			Problems.Add(FString::Printf(TEXT("%s is missing its %s"), Attributes.Vital.IsValid() ? *Attributes.Vital.ToString() : TEXT("an entry"), *FString::Join(Missing, TEXT(" and "))));
			return true;
		});
		if (!Problems.IsEmpty())
		{
			UE_LOG(LogVitals, Error, TEXT("[Vitals] %s's Get Vitals lists vitals it can't hold, which are skipped: %s. A vital needs a tag, a value and a maximum; its gain and loss are optional."),
				*GetNameSafe(GetClass()), *FString::Join(Problems, TEXT("; ")));
		}
	}
	return DeclaredVitals;
}

const FModularVitalAttributes* UModularVitalSet::FindVital(FGameplayTag Vital) const
{
	return Vital.IsValid() ? GetDeclaredVitals().FindByPredicate([&Vital](const FModularVitalAttributes& Attributes) { return Attributes.Vital == Vital; }) : nullptr;
}

UClass* UModularVitalSet::FindSetClassFor(FGameplayTag Vital)
{
	if (!Vital.IsValid())
	{
		return nullptr;
	}

	TArray<UClass*> Classes;
	GetDerivedClasses(UModularVitalSet::StaticClass(), Classes, true);

	TArray<UClass*> Declaring;
	for (UClass* Class : Classes)
	{
		if (Class && !Class->HasAnyClassFlags(CLASS_Abstract | CLASS_Deprecated | CLASS_NewerVersionExists) && GetDefault<UModularVitalSet>(Class)->FindVital(Vital))
		{
			Declaring.Add(Class);
		}
	}

	// A subclass of a set declares the vitals its parent does, so the most derived one is the project's own.
	for (UClass* Class : Declaring)
	{
		if (!Declaring.ContainsByPredicate([Class](const UClass* Other) { return Other != Class && Other->IsChildOf(Class); }))
		{
			return Class;
		}
	}
	return nullptr;
}

void UModularVitalSet::SetDefinition(FGameplayTag Vital, const UModularVitalDefinition* Definition)
{
	if (Definition)
	{
		Definitions.Add(Vital, Definition);
	}
	else
	{
		Definitions.Remove(Vital);
	}
}

const UModularVitalDefinition* UModularVitalSet::GetDefinition(FGameplayTag Vital) const
{
	const TWeakObjectPtr<const UModularVitalDefinition>* Found = Definitions.Find(Vital);
	return Found ? Found->Get() : nullptr;
}

bool UModularVitalSet::IsLockedEmpty(FGameplayTag Vital) const
{
	return LockedEmpty.Contains(Vital);
}

bool UModularVitalSet::AreLossesBlocked(FGameplayTag Vital) const
{
	const UAbilitySystemComponent* AbilitySystem = GetOwningAbilitySystemComponent();
	if (!AbilitySystem)
	{
		return false;
	}

#if !UE_BUILD_SHIPPING
	if (AbilitySystem->HasMatchingGameplayTag(ModularVitalsTags::Cheat_God))
	{
		return true;
	}
#endif

	const UModularVitalDefinition* Definition = GetDefinition(Vital);
	return Definition && AbilitySystem->HasAnyMatchingGameplayTags(Definition->LossesBlockedByTags);
}

float UModularVitalSet::GetVitalValue(FGameplayTag Vital) const
{
	const FModularVitalAttributes* Attributes = FindVital(Vital);
	const UAbilitySystemComponent* AbilitySystem = GetOwningAbilitySystemComponent();
	return Attributes && AbilitySystem ? AbilitySystem->GetNumericAttribute(Attributes->Value) : 0.0f;
}

float UModularVitalSet::GetVitalMaxValue(FGameplayTag Vital) const
{
	const FModularVitalAttributes* Attributes = FindVital(Vital);
	const UAbilitySystemComponent* AbilitySystem = GetOwningAbilitySystemComponent();
	return Attributes && AbilitySystem ? AbilitySystem->GetNumericAttribute(Attributes->Max) : 0.0f;
}

float UModularVitalSet::GetVitalBaseValue(FGameplayTag Vital) const
{
	const FModularVitalAttributes* Attributes = FindVital(Vital);
	UAbilitySystemComponent* AbilitySystem = GetOwningAbilitySystemComponent();
	return Attributes && AbilitySystem ? AbilitySystem->GetNumericAttributeBase(Attributes->Value) : 0.0f;
}

float UModularVitalSet::GetVitalBaseMaxValue(FGameplayTag Vital) const
{
	const FModularVitalAttributes* Attributes = FindVital(Vital);
	UAbilitySystemComponent* AbilitySystem = GetOwningAbilitySystemComponent();
	return Attributes && AbilitySystem ? AbilitySystem->GetNumericAttributeBase(Attributes->Max) : 0.0f;
}

bool UModularVitalSet::ApplyChange(FGameplayTag Vital, float Amount, AActor* Instigator, AActor* Causer)
{
	const FModularVitalAttributes* Attributes = FindVital(Vital);
	const UAbilitySystemComponent* AbilitySystem = GetOwningAbilitySystemComponent();
	if (!Attributes || !AbilitySystem || Amount == 0.0f || (Amount < 0.0f && AreLossesBlocked(Vital)))
	{
		return false;
	}

	FModularVitalChange Template;
	Template.Source = EModularVitalChangeSource::Call;
	Template.Magnitude = Amount;
	Template.Instigator = Instigator;
	Template.Causer = Causer;
	const float Value = AbilitySystem->GetNumericAttribute(Attributes->Value);
	const float MaxValue = AbilitySystem->GetNumericAttribute(Attributes->Max);
	return WriteVital(*Attributes, {}, ModularVitalRules::ApplyAmount(Value, Amount, MaxValue, IsLockedEmpty(Vital)), Template);
}

bool UModularVitalSet::SetVitalValue(FGameplayTag Vital, float NewValue, EModularVitalChangeSource Source)
{
	const FModularVitalAttributes* Attributes = FindVital(Vital);
	if (!Attributes)
	{
		return false;
	}

	FModularVitalChange Template;
	Template.Source = Source;
	return WriteVital(*Attributes, {}, NewValue, Template);
}

bool UModularVitalSet::EmptyVital(FGameplayTag Vital, AActor* Instigator, AActor* Causer)
{
	const FModularVitalAttributes* Attributes = FindVital(Vital);
	if (!Attributes)
	{
		return false;
	}

	// Reported as a loss of everything left, so it counts as a loss everywhere a loss does.
	FModularVitalChange Template;
	Template.Source = EModularVitalChangeSource::Call;
	Template.Magnitude = -GetVitalValue(Vital);
	Template.Instigator = Instigator;
	Template.Causer = Causer;
	return WriteVital(*Attributes, {}, 0.0f, Template);
}

bool UModularVitalSet::RestoreVital(FGameplayTag Vital)
{
	const FModularVitalAttributes* Attributes = FindVital(Vital);
	if (!Attributes)
	{
		return false;
	}

	LockedEmpty.Remove(Vital);
	FModularVitalChange Template;
	Template.Source = EModularVitalChangeSource::Call;
	return WriteVital(*Attributes, {}, GetVitalMaxValue(Vital), Template);
}

bool UModularVitalSet::ResetVital(FGameplayTag Vital, float NewMaxValue, float NewValue, bool bLockedEmpty)
{
	const FModularVitalAttributes* Attributes = FindVital(Vital);
	if (!Attributes)
	{
		return false;
	}

	LockedEmpty.Remove(Vital);
	FModularVitalChange Template;
	Template.Source = EModularVitalChangeSource::Call;
	const bool bValueChanged = WriteVital(*Attributes, NewMaxValue > 0.0f ? TOptional<float>(NewMaxValue) : TOptional<float>(), bLockedEmpty ? 0.0f : NewValue, Template);

	// The lock is what the caller says, even where writing 0 just locked it, so a vital that starts empty isn't locked.
	if (bLockedEmpty)
	{
		LockedEmpty.Add(Vital);
	}
	else
	{
		LockedEmpty.Remove(Vital);
	}
	return bValueChanged;
}

bool UModularVitalSet::PreGameplayEffectExecute(FGameplayEffectModCallbackData& Data)
{
	if (!Super::PreGameplayEffectExecute(Data))
	{
		return false;
	}

	// A loss while losses are blocked changes nothing and is reported nowhere, as Lyra's damage immunity does.
	for (const FModularVitalAttributes& Vital : GetDeclaredVitals())
	{
		if (Vital.Loss.IsValid() && Data.EvaluatedData.Attribute == Vital.Loss && AreLossesBlocked(Vital.Vital))
		{
			Data.EvaluatedData.Magnitude = 0.0f;
			return false;
		}
	}

	// Every vital as it is now, so the whole execution is reported once, after it. This also replaces anything an execution that never
	// finished left behind.
	RememberValues(ValuesBeforeEffect);
	bEffectExecuting = true;
	return true;
}

void UModularVitalSet::PostGameplayEffectExecute(const FGameplayEffectModCallbackData& Data)
{
	Super::PostGameplayEffectExecute(Data);

	FGameplayTag ChangedVital;
	float Magnitude = 0.0f;
	if (UAbilitySystemComponent* AbilitySystem = GetOwningAbilitySystemComponent())
	{
		for (const FModularVitalAttributes& Vital : GetDeclaredVitals())
		{
			const bool bGain = Vital.Gain.IsValid() && Data.EvaluatedData.Attribute == Vital.Gain;
			const bool bLoss = Vital.Loss.IsValid() && Data.EvaluatedData.Attribute == Vital.Loss;
			if (!bGain && !bLoss)
			{
				continue;
			}

			// Gain and loss are meta attributes: what the effect added moves into the value, and they go back to 0 for the next effect. The base
			// value is what the effect added, so a lasting modifier on them is ignored. A negative amount does nothing, so a loss never raises
			// the value and a gain never lowers it.
			const FGameplayAttribute& Meta = bGain ? Vital.Gain : Vital.Loss;
			const float Amount = FMath::Max(AbilitySystem->GetNumericAttributeBase(Meta), 0.0f);
			AbilitySystem->SetNumericAttributeBase(Meta, 0.0f);

			ChangedVital = Vital.Vital;
			Magnitude = bGain ? Amount : -Amount;
			const float Value = AbilitySystem->GetNumericAttribute(Vital.Value);
			const float MaxValue = AbilitySystem->GetNumericAttribute(Vital.Max);
			AbilitySystem->SetNumericAttributeBase(Vital.Value, ModularVitalRules::ApplyAmount(Value, Magnitude, MaxValue, IsLockedEmpty(Vital.Vital)));
			break;
		}
	}

	bEffectExecuting = false;

	const FGameplayEffectContextHandle& EffectContext = Data.EffectSpec.GetEffectContext();
	FModularVitalChange Template;
	Template.Source = EModularVitalChangeSource::Effect;
	Template.Magnitude = Magnitude;
	Template.Instigator = EffectContext.GetOriginalInstigator();
	Template.Causer = EffectContext.GetEffectCauser();
	Template.EffectContext = EffectContext;
	Data.EffectSpec.GetAllAssetTags(Template.EffectTags);
	BroadcastChanges(ValuesBeforeEffect, Template, ChangedVital);
}

void UModularVitalSet::PreAttributeBaseChange(const FGameplayAttribute& Attribute, float& NewValue) const
{
	Super::PreAttributeBaseChange(Attribute, NewValue);
	ClampAttribute(Attribute, NewValue);
}

void UModularVitalSet::PreAttributeChange(const FGameplayAttribute& Attribute, float& NewValue)
{
	Super::PreAttributeChange(Attribute, NewValue);
	ClampAttribute(Attribute, NewValue);
}

void UModularVitalSet::PostAttributeChange(const FGameplayAttribute& Attribute, float OldValue, float NewValue)
{
	Super::PostAttributeChange(Attribute, OldValue, NewValue);

	UAbilitySystemComponent* AbilitySystem = GetOwningAbilitySystemComponent();
	const FModularVitalAttributes* Vital = FindVitalByValueOrMax(Attribute);
	if (!AbilitySystem || !Vital || OldValue == NewValue)
	{
		return;
	}

	const UModularVitalDefinition* Definition = GetDefinition(Vital->Vital);
	FModularVitalChange Change;
	Change.Vital = Vital->Vital;
	Change.Source = EModularVitalChangeSource::Other;

	if (Attribute == Vital->Value)
	{
		// Stays Empty locks the vital the moment it reaches 0, whatever took it there.
		if (NewValue <= 0.0f && Definition && Definition->bStaysEmpty)
		{
			LockedEmpty.Add(Vital->Vital);
		}
		Change.OldValue = OldValue;
		Change.NewValue = NewValue;
		Change.OldMaxValue = AbilitySystem->GetNumericAttribute(Vital->Max);
		Change.NewMaxValue = Change.OldMaxValue;
	}
	else
	{
		// A new maximum takes the value with it, as the vital's When Max Changes says. The value's change is part of this one change.
		const EModularVitalMaxChange Rule = Definition ? Definition->WhenMaxChanges : EModularVitalMaxChange::KeepValue;
		const float Value = AbilitySystem->GetNumericAttribute(Vital->Value);
		const float NewVitalValue = ModularVitalRules::ValueAfterMaxChange(Rule, Value, OldValue, NewValue);
		{
			TGuardValue<int32> Hold(HeldReports, HeldReports + 1);
			if (NewVitalValue != Value)
			{
				AbilitySystem->SetNumericAttributeBase(Vital->Value, NewVitalValue);
			}
		}
		Change.OldValue = Value;
		Change.NewValue = AbilitySystem->GetNumericAttribute(Vital->Value);
		Change.OldMaxValue = OldValue;
		Change.NewMaxValue = NewValue;
	}

	if (!IsReportingHeld())
	{
		OnVitalChanged.Broadcast(Change);
	}
}

const FModularVitalAttributes* UModularVitalSet::FindVitalByValueOrMax(const FGameplayAttribute& Attribute) const
{
	return GetDeclaredVitals().FindByPredicate([&Attribute](const FModularVitalAttributes& Vital) { return Attribute == Vital.Value || Attribute == Vital.Max; });
}

void UModularVitalSet::ClampAttribute(const FGameplayAttribute& Attribute, float& NewValue) const
{
	const FModularVitalAttributes* Vital = FindVitalByValueOrMax(Attribute);
	if (!Vital)
	{
		return;
	}

	if (Attribute == Vital->Max)
	{
		NewValue = ModularVitalRules::ClampMaxValue(NewValue);
		return;
	}

	const UAbilitySystemComponent* AbilitySystem = GetOwningAbilitySystemComponent();
	const float MaxValue = AbilitySystem ? AbilitySystem->GetNumericAttribute(Vital->Max) : TNumericLimits<float>::Max();
	NewValue = ModularVitalRules::ClampValue(NewValue, MaxValue, IsLockedEmpty(Vital->Vital));
}

void UModularVitalSet::RememberValues(TArray<FVitalValues>& OutValues) const
{
	OutValues.Reset();
	const UAbilitySystemComponent* AbilitySystem = GetOwningAbilitySystemComponent();
	for (const FModularVitalAttributes& Vital : GetDeclaredVitals())
	{
		FVitalValues& Values = OutValues.AddDefaulted_GetRef();
		if (AbilitySystem)
		{
			Values.Value = AbilitySystem->GetNumericAttribute(Vital.Value);
			Values.MaxValue = AbilitySystem->GetNumericAttribute(Vital.Max);
		}
	}
}

void UModularVitalSet::BroadcastChanges(const TArray<FVitalValues>& Before, const FModularVitalChange& Template, FGameplayTag MagnitudeVital)
{
	const UAbilitySystemComponent* AbilitySystem = GetOwningAbilitySystemComponent();
	const TArray<FModularVitalAttributes>& Vitals = GetDeclaredVitals();
	if (!AbilitySystem || Before.Num() != Vitals.Num())
	{
		return;
	}

	TArray<FModularVitalChange> Changes;
	for (int32 Index = 0; Index < Vitals.Num(); ++Index)
	{
		const float Value = AbilitySystem->GetNumericAttribute(Vitals[Index].Value);
		const float MaxValue = AbilitySystem->GetNumericAttribute(Vitals[Index].Max);
		if (Value == Before[Index].Value && MaxValue == Before[Index].MaxValue)
		{
			continue;
		}

		FModularVitalChange& Change = Changes.Emplace_GetRef(Template);
		Change.Vital = Vitals[Index].Vital;
		Change.OldValue = Before[Index].Value;
		Change.NewValue = Value;
		Change.OldMaxValue = Before[Index].MaxValue;
		Change.NewMaxValue = MaxValue;
		if (Change.Vital != MagnitudeVital)
		{
			Change.Magnitude = 0.0f;
		}
	}

	// Reported once every change is known, as a listener can change a vital again.
	for (const FModularVitalChange& Change : Changes)
	{
		OnVitalChanged.Broadcast(Change);
	}
}

bool UModularVitalSet::WriteVital(const FModularVitalAttributes& Vital, TOptional<float> NewMaxValue, float NewValue, const FModularVitalChange& Template)
{
	UAbilitySystemComponent* AbilitySystem = GetOwningAbilitySystemComponent();
	if (!AbilitySystem)
	{
		return false;
	}

	TArray<FVitalValues> Before;
	RememberValues(Before);
	const float OldValue = AbilitySystem->GetNumericAttribute(Vital.Value);
	{
		TGuardValue<int32> Hold(HeldReports, HeldReports + 1);
		if (NewMaxValue.IsSet())
		{
			AbilitySystem->SetNumericAttributeBase(Vital.Max, NewMaxValue.GetValue());
		}
		AbilitySystem->SetNumericAttributeBase(Vital.Value, NewValue);
	}
	const bool bValueChanged = AbilitySystem->GetNumericAttribute(Vital.Value) != OldValue;
	BroadcastChanges(Before, Template, Vital.Vital);
	return bValueChanged;
}
