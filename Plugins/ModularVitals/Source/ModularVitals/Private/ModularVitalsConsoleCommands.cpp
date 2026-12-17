#include "CoreMinimal.h"

#if !UE_BUILD_SHIPPING

#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"

#include "ModularVitalDefinition.h"
#include "ModularVitalRules.h"
#include "ModularVitals.h"
#include "ModularVitalsComponent.h"
#include "ModularVitalsTags.h"

// Console commands, to try vitals on the local player's pawn without anything that hurts or heals yet.
namespace
{
	/** The first local player's pawn, or null after a warning. */
	APawn* FindLocalPawn(const UWorld* World, const TCHAR* Command)
	{
		const APlayerController* Player = World ? World->GetFirstPlayerController() : nullptr;
		APawn* Pawn = Player ? Player->GetPawn() : nullptr;
		if (!Pawn)
		{
			UE_LOG(LogVitals, Warning, TEXT("%s: there's no local player's pawn. Use it while playing."), Command);
		}
		return Pawn;
	}

	/** The local player's pawn's Vitals Component, or null after a warning that says what's missing. */
	UModularVitalsComponent* FindLocalVitals(const UWorld* World, const TCHAR* Command)
	{
		const APawn* Pawn = FindLocalPawn(World, Command);
		UModularVitalsComponent* Vitals = UModularVitalsComponent::FindVitalsComponent(Pawn);
		if (Pawn && !Vitals)
		{
			UE_LOG(LogVitals, Warning, TEXT("%s: %s has no Vitals Component."), Command, *GetNameSafe(Pawn));
		}
		return Vitals;
	}

	/** The vital the first argument names, or an empty tag after a warning that lists the vitals the pawn has. */
	FGameplayTag FindVitalArgument(const UModularVitalsComponent& Vitals, const TArray<FString>& Args, const TCHAR* Command, const TCHAR* Usage)
	{
		if (Args.IsEmpty())
		{
			UE_LOG(LogVitals, Warning, TEXT("Usage: %s"), Usage);
			return FGameplayTag();
		}

		const FGameplayTagContainer VitalTags = Vitals.GetVitalTags();
		const FGameplayTag Vital = ModularVitalRules::FindVitalByName(VitalTags, Args[0]);
		if (!Vital.IsValid())
		{
			TArray<FString> Names;
			for (const FGameplayTag& Known : VitalTags)
			{
				Names.Add(Known.ToString());
			}
			UE_LOG(LogVitals, Warning, TEXT("%s: %s has no vital named %s. Its vitals: %s"), Command, *GetNameSafe(Vitals.GetOwner()), *Args[0],
				Names.IsEmpty() ? TEXT("none. List a definition in its Vitals Component's Vitals.") : *FString::Join(Names, TEXT(", ")));
		}
		return Vital;
	}

	/** Whether the vital emptied under Stays Empty and waits for Restore. */
	bool IsLockedEmpty(const UModularVitalsComponent& Vitals, FGameplayTag Vital)
	{
		const FModularVitalsSnapshot Snapshot = Vitals.GetSnapshot();
		const FModularVitalSnapshotEntry* Saved = Snapshot.Vitals.FindByPredicate([&Vital](const FModularVitalSnapshotEntry& Entry) { return Entry.Vital == Vital; });
		return Saved && Saved->bLockedEmpty;
	}

	/** Whether a loss of the vital changes nothing now: the god cheat, or a tag in its Losses Blocked By Tags. */
	bool AreLossesBlocked(const UModularVitalsComponent& Vitals, FGameplayTag Vital)
	{
		const UAbilitySystemComponent* AbilitySystem = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Vitals.GetOwner());
		const UModularVitalDefinition* Definition = Vitals.GetDefinition(Vital);
		return AbilitySystem && (AbilitySystem->HasMatchingGameplayTag(ModularVitalsTags::Cheat_God)
			|| (Definition && AbilitySystem->HasAnyMatchingGameplayTags(Definition->LossesBlockedByTags)));
	}

	void LogChange(const TCHAR* Command, const UModularVitalsComponent& Vitals, FGameplayTag Vital, float OldValue)
	{
		UE_LOG(LogVitals, Display, TEXT("%s: %s of %s went from %.1f to %.1f, of %.1f."), Command, *Vital.ToString(), *GetNameSafe(Vitals.GetOwner()), OldValue,
			Vitals.GetValue(Vital), Vitals.GetMaxValue(Vital));
	}

	void ListVitals(const TArray<FString>& Args, UWorld* World)
	{
		const TCHAR* Command = TEXT("ModularVitals.List");
		const UModularVitalsComponent* Vitals = FindLocalVitals(World, Command);
		if (!Vitals)
		{
			return;
		}

		const FGameplayTagContainer VitalTags = Vitals->GetVitalTags();
		if (VitalTags.IsEmpty())
		{
			UE_LOG(LogVitals, Warning, TEXT("%s: %s has no vitals. List a definition in its Vitals Component's Vitals."), Command, *GetNameSafe(Vitals->GetOwner()));
		}
		for (const FGameplayTag& Vital : VitalTags)
		{
			const FGameplayTag Status = Vitals->GetStatus(Vital);
			UE_LOG(LogVitals, Display, TEXT("%s: %s %.1f of %.1f. Status: %s.%s%s"), Command, *Vital.ToString(), Vitals->GetValue(Vital), Vitals->GetMaxValue(Vital),
				Status.IsValid() ? *Status.ToString() : TEXT("none"),
				IsLockedEmpty(*Vitals, Vital) ? TEXT(" Locked empty until ModularVitals.Restore.") : TEXT(""),
				Vitals->GetDefinition(Vital) ? TEXT("") : TEXT(" No definition, so the default rules."));
		}

		const UAbilitySystemComponent* AbilitySystem = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Vitals->GetOwner());
		UE_LOG(LogVitals, Display, TEXT("%s: god mode is %s."), Command, AbilitySystem && AbilitySystem->HasMatchingGameplayTag(ModularVitalsTags::Cheat_God) ? TEXT("on") : TEXT("off"));
	}

	void SetVital(const TArray<FString>& Args, UWorld* World)
	{
		const TCHAR* Command = TEXT("ModularVitals.Set");
		const TCHAR* Usage = TEXT("ModularVitals.Set <Vital> <Value>, such as ModularVitals.Set Health 50");
		UModularVitalsComponent* Vitals = FindLocalVitals(World, Command);
		const FGameplayTag Vital = Vitals ? FindVitalArgument(*Vitals, Args, Command, Usage) : FGameplayTag();
		if (!Vital.IsValid())
		{
			return;
		}
		if (!Args.IsValidIndex(1) || !ModularVitalRules::IsNumberArgument(Args[1]))
		{
			UE_LOG(LogVitals, Warning, TEXT("Usage: %s"), Usage);
			return;
		}

		const float OldValue = Vitals->GetValue(Vital);
		if (Vitals->SetValue(Vital, FCString::Atof(*Args[1])))
		{
			LogChange(Command, *Vitals, Vital, OldValue);
		}
		else if (IsLockedEmpty(*Vitals, Vital))
		{
			UE_LOG(LogVitals, Warning, TEXT("%s: %s stays 0, as it's locked empty. ModularVitals.Restore %s clears the lock."), Command, *Vital.ToString(), *Args[0]);
		}
		else
		{
			UE_LOG(LogVitals, Display, TEXT("%s: %s is already %.1f."), Command, *Vital.ToString(), OldValue);
		}
	}

	void AddToVital(const TArray<FString>& Args, UWorld* World)
	{
		const TCHAR* Command = TEXT("ModularVitals.Add");
		const TCHAR* Usage = TEXT("ModularVitals.Add <Vital> <Amount>, such as ModularVitals.Add Health -30. A negative amount is a loss.");
		UModularVitalsComponent* Vitals = FindLocalVitals(World, Command);
		const FGameplayTag Vital = Vitals ? FindVitalArgument(*Vitals, Args, Command, Usage) : FGameplayTag();
		if (!Vital.IsValid())
		{
			return;
		}
		const float Amount = Args.IsValidIndex(1) && ModularVitalRules::IsNumberArgument(Args[1]) ? FCString::Atof(*Args[1]) : 0.0f;
		if (Amount == 0.0f)
		{
			UE_LOG(LogVitals, Warning, TEXT("Usage: %s"), Usage);
			return;
		}

		// Through Apply Loss and Apply Gain, so blocked losses and the Stays Empty lock apply as they do to effects.
		const float OldValue = Vitals->GetValue(Vital);
		const bool bChanged = Amount < 0.0f ? Vitals->ApplyLoss(Vital, -Amount, nullptr, nullptr) : Vitals->ApplyGain(Vital, Amount, nullptr, nullptr);
		if (bChanged)
		{
			LogChange(Command, *Vitals, Vital, OldValue);
		}
		else if (Amount < 0.0f && AreLossesBlocked(*Vitals, Vital))
		{
			UE_LOG(LogVitals, Warning, TEXT("%s: losses of %s are blocked, by ModularVitals.God or a tag in its definition's Losses Blocked By Tags."), Command, *Vital.ToString());
		}
		else if (Amount > 0.0f && IsLockedEmpty(*Vitals, Vital))
		{
			UE_LOG(LogVitals, Warning, TEXT("%s: %s stays 0, as it's locked empty. ModularVitals.Restore %s clears the lock."), Command, *Vital.ToString(), *Args[0]);
		}
		else
		{
			UE_LOG(LogVitals, Display, TEXT("%s: %s is already %s."), Command, *Vital.ToString(), Amount < 0.0f ? TEXT("empty") : TEXT("full"));
		}
	}

	void RestoreVital(const TArray<FString>& Args, UWorld* World)
	{
		const TCHAR* Command = TEXT("ModularVitals.Restore");
		UModularVitalsComponent* Vitals = FindLocalVitals(World, Command);
		const FGameplayTag Vital = Vitals ? FindVitalArgument(*Vitals, Args, Command, TEXT("ModularVitals.Restore <Vital>, such as ModularVitals.Restore Health")) : FGameplayTag();
		if (!Vital.IsValid())
		{
			return;
		}

		const float OldValue = Vitals->GetValue(Vital);
		if (Vitals->Restore(Vital))
		{
			LogChange(Command, *Vitals, Vital, OldValue);
		}
		else
		{
			UE_LOG(LogVitals, Display, TEXT("%s: %s is already full, and not locked empty."), Command, *Vital.ToString());
		}
	}

	void SetGodMode(const TArray<FString>& Args, UWorld* World)
	{
		const TCHAR* Command = TEXT("ModularVitals.God");
		const APawn* Pawn = FindLocalPawn(World, Command);
		UAbilitySystemComponent* AbilitySystem = Pawn ? UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Pawn) : nullptr;
		if (!AbilitySystem)
		{
			if (Pawn)
			{
				UE_LOG(LogVitals, Warning, TEXT("%s: %s has no ability system."), Command, *GetNameSafe(Pawn));
			}
			return;
		}
		if (Args.IsValidIndex(0) && Args[0] != TEXT("0") && Args[0] != TEXT("1"))
		{
			UE_LOG(LogVitals, Warning, TEXT("Usage: ModularVitals.God [0|1]. 1 turns it on, 0 off, and nothing flips it."));
			return;
		}

		// A count of exactly 1 or 0, so turning it on twice never needs turning off twice.
		const bool bOn = Args.IsValidIndex(0) ? Args[0] == TEXT("1") : !AbilitySystem->HasMatchingGameplayTag(ModularVitalsTags::Cheat_God);
		AbilitySystem->SetLooseGameplayTagCount(ModularVitalsTags::Cheat_God, bOn ? 1 : 0);
		UE_LOG(LogVitals, Display, TEXT("%s: god mode is %s for %s%s"), Command, bOn ? TEXT("on") : TEXT("off"), *GetNameSafe(Pawn), bOn ? TEXT(", so no vital takes a loss.") : TEXT("."));
	}

	FAutoConsoleCommandWithWorldAndArgs ListCommand(
		TEXT("ModularVitals.List"),
		TEXT("ModularVitals.List: logs each vital of the local player's pawn, with its value, maximum and status, and whether god mode is on."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&ListVitals), ECVF_Cheat);

	FAutoConsoleCommandWithWorldAndArgs SetCommand(
		TEXT("ModularVitals.Set"),
		TEXT("ModularVitals.Set <Vital> <Value>: sets a vital of the local player's pawn, even while losses are blocked. Vital is its tag or the tag's last part, such as Health."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&SetVital), ECVF_Cheat);

	FAutoConsoleCommandWithWorldAndArgs AddCommand(
		TEXT("ModularVitals.Add"),
		TEXT("ModularVitals.Add <Vital> <Amount>: a gain for the local player's pawn, or a loss for a negative amount, which blocked losses stop. Vital is its tag or the tag's last part, such as Health."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&AddToVital), ECVF_Cheat);

	FAutoConsoleCommandWithWorldAndArgs RestoreCommand(
		TEXT("ModularVitals.Restore"),
		TEXT("ModularVitals.Restore <Vital>: clears the Stays Empty lock of a vital of the local player's pawn and fills it. Vital is its tag or the tag's last part, such as Health."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&RestoreVital), ECVF_Cheat);

	FAutoConsoleCommandWithWorldAndArgs GodCommand(
		TEXT("ModularVitals.God"),
		TEXT("ModularVitals.God [0|1]: 1 blocks every loss of the local player's pawn, 0 ends it, and nothing flips it."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&SetGodMode), ECVF_Cheat);
}

#endif // !UE_BUILD_SHIPPING
