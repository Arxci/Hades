#include "ModularVitalsComponent.h"

#include "AbilitySystemBlueprintLibrary.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "UObject/UObjectIterator.h"

#include "ModularVitalDefinition.h"
#include "ModularVitalRules.h"
#include "ModularVitalSet.h"
#include "ModularVitals.h"

namespace
{
	/**
	 * The vital sets an ability system holds. An ability system keeps its attribute sets as subobjects of the actor that owns them, so these
	 * are the sets whose outer is an actor with that ability system.
	 */
	TArray<UModularVitalSet*> FindVitalSets(UAbilitySystemComponent* AbilitySystem)
	{
		TArray<UModularVitalSet*> Sets;
		for (TObjectIterator<UModularVitalSet> It; It; ++It)
		{
			UModularVitalSet* Set = *It;
			if (!IsValid(Set) || Set->HasAnyFlags(RF_ClassDefaultObject | RF_ArchetypeObject))
			{
				continue;
			}

			const AActor* SetOwner = Cast<AActor>(Set->GetOuter());
			const TArray<FModularVitalAttributes>& Declared = Set->GetDeclaredVitals();
			if (SetOwner && !Declared.IsEmpty() && UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(SetOwner) == AbilitySystem
				&& AbilitySystem->HasAttributeSetForAttribute(Declared[0].Value))
			{
				Sets.Add(Set);
			}
		}
		return Sets;
	}

	/** The tag of the status that shows at this value, or none. */
	FGameplayTag FindStatusTag(const UModularVitalDefinition* Definition, float Value, float MaxValue)
	{
		const FModularVitalStatus* Status = Definition ? Definition->FindStatus(ModularVitalRules::GetFraction(Value, MaxValue)) : nullptr;
		return Status ? Status->Tag : FGameplayTag();
	}

	/** The tags a vital gives its owner at this value: Empty Tag at 0, Full Tag at the maximum, and the tag of the status that shows. */
	TArray<FGameplayTag> FindWantedTags(const UModularVitalDefinition* Definition, float Value, float MaxValue)
	{
		TArray<FGameplayTag> Tags;
		if (!Definition)
		{
			return Tags;
		}
		if (Definition->EmptyTag.IsValid() && Value <= 0.0f)
		{
			Tags.Add(Definition->EmptyTag);
		}
		if (Definition->FullTag.IsValid() && Value >= MaxValue)
		{
			Tags.Add(Definition->FullTag);
		}
		const FGameplayTag StatusTag = FindStatusTag(Definition, Value, MaxValue);
		if (StatusTag.IsValid())
		{
			Tags.Add(StatusTag);
		}
		return Tags;
	}

	/** Enough for each of a vital's tags to change several times while the owner hears of them. */
	constexpr int32 MaxTagStepsPerRefresh = 16;
}

UModularVitalsComponent::UModularVitalsComponent()
{
	// Ticks only while a vital regenerates.
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = false;
}

UModularVitalsComponent* UModularVitalsComponent::FindVitalsComponent(const AActor* Actor)
{
	return Actor ? Actor->FindComponentByClass<UModularVitalsComponent>() : nullptr;
}

void UModularVitalsComponent::BeginPlay()
{
	Super::BeginPlay();

	if (AbilitySystem)
	{
		return;
	}
	if (UAbilitySystemComponent* OwnerAbilitySystem = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(GetOwner()))
	{
		InitializeWithAbilitySystem(OwnerAbilitySystem);
	}
	else
	{
		UE_LOG(LogVitals, Warning, TEXT("[Vitals] %s has a Vitals Component but no ability system, so it has no vitals yet. Give it an Ability System Component, or call Initialize With Ability System once its ability system is ready."),
			*GetNameSafe(GetOwner()));
	}
}

void UModularVitalsComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	UninitializeFromAbilitySystem();

	Super::EndPlay(EndPlayReason);
}

void UModularVitalsComponent::InitializeWithAbilitySystem(UAbilitySystemComponent* InAbilitySystem)
{
	if (AbilitySystem)
	{
		UE_LOG(LogVitals, Warning, TEXT("[Vitals] %s has already started with %s. Call Uninitialize From Ability System first."), *GetPathNameSafe(this), *GetPathNameSafe(AbilitySystem));
		return;
	}
	if (!InAbilitySystem)
	{
		UE_LOG(LogVitals, Warning, TEXT("[Vitals] %s was given no ability system to start with."), *GetPathNameSafe(this));
		return;
	}
	AbilitySystem = InAbilitySystem;

	// Each listed vital needs an attribute set that declares it. One the ability system lacks is added, as Lyra's ability sets add theirs.
	TArray<UModularVitalSet*> Sets = FindVitalSets(InAbilitySystem);
	for (const UModularVitalDefinition* Definition : Vitals)
	{
		if (!Definition || !Definition->Vital.IsValid())
		{
			UE_LOG(LogVitals, Warning, TEXT("[Vitals] %s has an empty entry in Vitals, or a definition without a Vital, which is skipped."), *GetPathNameSafe(this));
			continue;
		}
		if (Sets.ContainsByPredicate([Definition](const UModularVitalSet* Set) { return Set->FindVital(Definition->Vital) != nullptr; }))
		{
			continue;
		}

		UClass* SetClass = UModularVitalSet::FindSetClassFor(Definition->Vital);
		if (!SetClass)
		{
			UE_LOG(LogVitals, Warning, TEXT("[Vitals] No attribute set declares %s, so %s can't have it. Write a subclass of Modular Vital Set that declares it, as the README's Adding a kind of vital shows."),
				*Definition->Vital.ToString(), *GetNameSafe(GetOwner()));
			continue;
		}
		UModularVitalSet* NewSet = NewObject<UModularVitalSet>(InAbilitySystem->GetOwner(), SetClass);
		InAbilitySystem->AddAttributeSetSubobject(NewSet);
		Sets.Add(NewSet);
	}

	// Every vital of every set, with its rules: its definition, or the defaults when it has none.
	for (UModularVitalSet* Set : Sets)
	{
		BoundSets.Add(Set);
		Set->OnVitalChanged.AddUObject(this, &ThisClass::HandleVitalChanged, TWeakObjectPtr<UModularVitalSet>(Set));
		for (const FModularVitalAttributes& Attributes : Set->GetDeclaredVitals())
		{
			if (FindEntry(Attributes.Vital))
			{
				UE_LOG(LogVitals, Warning, TEXT("[Vitals] Two attribute sets on %s declare %s; only the first is used."), *GetNameSafe(GetOwner()), *Attributes.Vital.ToString());
				continue;
			}
			FVitalEntry& Entry = Entries.AddDefaulted_GetRef();
			Entry.Vital = Attributes.Vital;
			Entry.Set = Set;
			Entry.Definition = FindListedDefinition(Attributes.Vital);
			Set->SetDefinition(Attributes.Vital, Entry.Definition);
		}
	}

	// Max Value and Start Fraction, once. Starting isn't a loss, a gain or emptying, so it goes out through On Vital Changed only.
	{
		TGuardValue<bool> Writing(bWritingState, true);
		for (int32 Index = 0; Index < Entries.Num(); ++Index)
		{
			const FVitalEntry Entry = Entries[Index];
			UModularVitalSet* Set = Entry.Set.Get();
			if (Set && Entry.Definition && Entry.Definition->MaxValue > 0.0f)
			{
				Set->ResetVital(Entry.Vital, Entry.Definition->MaxValue, Entry.Definition->MaxValue * Entry.Definition->StartFraction, false);
			}
		}
	}

	TArray<FGameplayTag> VitalTags;
	bool bRegenerates = false;
	for (const FVitalEntry& Entry : Entries)
	{
		VitalTags.Add(Entry.Vital);
		bRegenerates |= Entry.Definition && Entry.Definition->RegenerationRate != 0.0f;
	}
	for (const FGameplayTag& Vital : VitalTags)
	{
		RefreshVitalState(Vital);
	}
	SetComponentTickEnabled(bRegenerates);
}

void UModularVitalsComponent::UninitializeFromAbilitySystem()
{
	// Taken first, as the owner hearing of a removed tag can call back in.
	UAbilitySystemComponent* OldAbilitySystem = AbilitySystem;
	TArray<TObjectPtr<UModularVitalSet>> OldSets = MoveTemp(BoundSets);
	TArray<FVitalEntry> OldEntries = MoveTemp(Entries);
	BoundSets.Reset();
	Entries.Reset();
	AbilitySystem = nullptr;
	SetComponentTickEnabled(false);

	for (UModularVitalSet* Set : OldSets)
	{
		if (Set)
		{
			Set->OnVitalChanged.RemoveAll(this);
			for (const FModularVitalAttributes& Attributes : Set->GetDeclaredVitals())
			{
				Set->SetDefinition(Attributes.Vital, nullptr);
			}
		}
	}
	if (OldAbilitySystem)
	{
		for (const FVitalEntry& Entry : OldEntries)
		{
			for (const FGameplayTag& Tag : Entry.AddedTags)
			{
				OldAbilitySystem->RemoveLooseGameplayTags(FGameplayTagContainer(Tag));
			}
		}
	}
}

bool UModularVitalsComponent::HasVital(FGameplayTag Vital) const
{
	return FindSet(Vital) != nullptr;
}

float UModularVitalsComponent::GetValue(FGameplayTag Vital) const
{
	const UModularVitalSet* Set = FindSet(Vital);
	return Set ? Set->GetVitalValue(Vital) : 0.0f;
}

float UModularVitalsComponent::GetMaxValue(FGameplayTag Vital) const
{
	const UModularVitalSet* Set = FindSet(Vital);
	return Set ? Set->GetVitalMaxValue(Vital) : 0.0f;
}

float UModularVitalsComponent::GetFraction(FGameplayTag Vital) const
{
	return ModularVitalRules::GetFraction(GetValue(Vital), GetMaxValue(Vital));
}

bool UModularVitalsComponent::IsEmpty(FGameplayTag Vital) const
{
	return HasVital(Vital) && GetValue(Vital) <= 0.0f;
}

bool UModularVitalsComponent::IsFull(FGameplayTag Vital) const
{
	return HasVital(Vital) && GetValue(Vital) >= GetMaxValue(Vital);
}

FGameplayTag UModularVitalsComponent::GetStatus(FGameplayTag Vital) const
{
	const FVitalEntry* Entry = FindEntry(Vital);
	return Entry ? Entry->Status : FGameplayTag();
}

const UModularVitalDefinition* UModularVitalsComponent::GetDefinition(FGameplayTag Vital) const
{
	return FindListedDefinition(Vital);
}

FGameplayTagContainer UModularVitalsComponent::GetVitalTags() const
{
	FGameplayTagContainer Tags;
	for (const FVitalEntry& Entry : Entries)
	{
		Tags.AddTag(Entry.Vital);
	}
	return Tags;
}

bool UModularVitalsComponent::ApplyLoss(FGameplayTag Vital, float Amount, AActor* Instigator, AActor* Causer)
{
	UModularVitalSet* Set = FindSet(Vital);
	return Set && Amount > 0.0f && Set->ApplyChange(Vital, -Amount, Instigator, Causer);
}

bool UModularVitalsComponent::ApplyGain(FGameplayTag Vital, float Amount, AActor* Instigator, AActor* Causer)
{
	UModularVitalSet* Set = FindSet(Vital);
	return Set && Amount > 0.0f && Set->ApplyChange(Vital, Amount, Instigator, Causer);
}

bool UModularVitalsComponent::SetValue(FGameplayTag Vital, float NewValue)
{
	UModularVitalSet* Set = FindSet(Vital);
	return Set && Set->SetVitalValue(Vital, NewValue, EModularVitalChangeSource::Call);
}

bool UModularVitalsComponent::Restore(FGameplayTag Vital)
{
	UModularVitalSet* Set = FindSet(Vital);
	return Set && Set->RestoreVital(Vital);
}

bool UModularVitalsComponent::Empty(FGameplayTag Vital, AActor* Instigator, AActor* Causer)
{
	UModularVitalSet* Set = FindSet(Vital);
	return Set && Set->EmptyVital(Vital, Instigator, Causer);
}

FModularVitalsSnapshot UModularVitalsComponent::GetSnapshot() const
{
	FModularVitalsSnapshot Snapshot;
	for (const FVitalEntry& Entry : Entries)
	{
		if (const UModularVitalSet* Set = Entry.Set.Get())
		{
			// Base values, without what lasting effects add: those effects are applied again after loading, and would otherwise count twice.
			FModularVitalSnapshotEntry& Saved = Snapshot.Vitals.AddDefaulted_GetRef();
			Saved.Vital = Entry.Vital;
			Saved.Value = Set->GetVitalBaseValue(Entry.Vital);
			Saved.MaxValue = Set->GetVitalBaseMaxValue(Entry.Vital);
			Saved.bLockedEmpty = Set->IsLockedEmpty(Entry.Vital);
		}
	}
	return Snapshot;
}

void UModularVitalsComponent::ApplySnapshot(const FModularVitalsSnapshot& Snapshot)
{
	// Loading a save isn't a loss, a gain or emptying, so it goes out through On Vital Changed only.
	{
		TGuardValue<bool> Writing(bWritingState, true);
		for (const FModularVitalSnapshotEntry& Saved : Snapshot.Vitals)
		{
			if (UModularVitalSet* Set = FindSet(Saved.Vital))
			{
				Set->ResetVital(Saved.Vital, Saved.MaxValue, Saved.Value, Saved.bLockedEmpty);
			}
			else
			{
				UE_LOG(LogVitals, Warning, TEXT("[Vitals] %s has no %s, so its saved values are skipped."), *GetNameSafe(GetOwner()), *Saved.Vital.ToString());
			}
		}
	}

	// A lock can change without the value changing, so every vital's tags and status are worked out again.
	TArray<FGameplayTag> VitalTags;
	for (const FVitalEntry& Entry : Entries)
	{
		VitalTags.Add(Entry.Vital);
	}
	for (const FGameplayTag& Vital : VitalTags)
	{
		RefreshVitalState(Vital);
	}
}

void UModularVitalsComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	const UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	// Game time, so regeneration and its delay pause with the game.
	const double Now = World->GetTimeSeconds();
	TArray<FGameplayTag> VitalTags;
	for (const FVitalEntry& Entry : Entries)
	{
		VitalTags.Add(Entry.Vital);
	}

	for (const FGameplayTag& Vital : VitalTags)
	{
		const FVitalEntry* Entry = FindEntry(Vital);
		UModularVitalSet* Set = Entry ? Entry->Set.Get() : nullptr;
		const UModularVitalDefinition* Definition = Entry ? Entry->Definition : nullptr;
		if (!Set || !Definition || !AbilitySystem || Definition->RegenerationRate == 0.0f)
		{
			continue;
		}

		const float Value = Set->GetVitalValue(Vital);
		const float MaxValue = Set->GetVitalMaxValue(Vital);
		const bool bBlockedByTag = AbilitySystem->HasAnyMatchingGameplayTags(Definition->RegenerationBlockedByTags);
		const bool bWaitingAfterLoss = ModularVitalRules::IsWaitingAfterLoss(Entry->bHasLost, Now - Entry->LastLossTime, Definition->RegenerationDelay);
		if (ModularVitalRules::ShouldRegenerate(Value, MaxValue, Definition->RegenerationRate, Set->IsLockedEmpty(Vital), bBlockedByTag, bWaitingAfterLoss))
		{
			Set->SetVitalValue(Vital, ModularVitalRules::RegenerationStep(Value, MaxValue, Definition->RegenerationRate, DeltaTime), EModularVitalChangeSource::Regeneration);
		}
	}
}

void UModularVitalsComponent::HandleVitalChanged(const FModularVitalChange& Change, TWeakObjectPtr<UModularVitalSet> FromSet)
{
	FVitalEntry* Entry = FindEntry(Change.Vital);
	if (!Entry || !FromSet.IsValid() || Entry->Set.Get() != FromSet.Get())
	{
		return;
	}

	// Worked out first, as anyone who hears of the change can change the vitals again.
	const UModularVitalDefinition* Definition = Entry->Definition;
	const bool bFromEffectOrCall = Change.Source == EModularVitalChangeSource::Effect || Change.Source == EModularVitalChangeSource::Call;
	const bool bLoss = !bWritingState && bFromEffectOrCall && Change.Magnitude < 0.0f;
	const bool bGain = !bWritingState && bFromEffectOrCall && Change.Magnitude > 0.0f;
	const bool bEmptied = !bWritingState && Change.OldValue > 0.0f && Change.NewValue <= 0.0f;
	if (bLoss)
	{
		// Regeneration waits its delay from the last loss.
		const UWorld* World = GetWorld();
		Entry->bHasLost = true;
		Entry->LastLossTime = World ? World->GetTimeSeconds() : 0.0;
	}

	// Tags and the status first, so they're up to date for everyone who hears of the change.
	RefreshVitalState(Change.Vital);

	OnVitalChanged.Broadcast(this, Change);
	if (bLoss)
	{
		OnVitalLost.Broadcast(this, Change);
	}
	if (bGain)
	{
		OnVitalGained.Broadcast(this, Change);
	}
	if (bEmptied)
	{
		OnVitalEmptied.Broadcast(this, Change);
		SendEmptiedEvent(Change, Definition);
	}
}

void UModularVitalsComponent::RefreshVitalState(FGameplayTag Vital)
{
	// One tag at a time, worked out again after each, as the owner hearing of a tag can change the vital again. Only the tags that changed
	// are added or removed, one count each, so a tag two vitals share stays while either still wants it.
	for (int32 Step = 0; Step < MaxTagStepsPerRefresh; ++Step)
	{
		FVitalEntry* Entry = FindEntry(Vital);
		const UModularVitalSet* Set = Entry ? Entry->Set.Get() : nullptr;
		UAbilitySystemComponent* CurrentAbilitySystem = AbilitySystem;
		if (!Set || !CurrentAbilitySystem)
		{
			return;
		}

		const TArray<FGameplayTag> Wanted = FindWantedTags(Entry->Definition, Set->GetVitalValue(Vital), Set->GetVitalMaxValue(Vital));
		TArray<FGameplayTag> NotWanted = Entry->AddedTags;
		FGameplayTag Missing;
		for (const FGameplayTag& Tag : Wanted)
		{
			if (NotWanted.RemoveSingle(Tag) == 0 && !Missing.IsValid())
			{
				Missing = Tag;
			}
		}

		if (!NotWanted.IsEmpty())
		{
			Entry->AddedTags.RemoveSingle(NotWanted[0]);
			CurrentAbilitySystem->RemoveLooseGameplayTags(FGameplayTagContainer(NotWanted[0]));
		}
		else if (Missing.IsValid())
		{
			Entry->AddedTags.Add(Missing);
			CurrentAbilitySystem->AddLooseGameplayTags(FGameplayTagContainer(Missing));
		}
		else
		{
			break;
		}
	}

	// The status is reported once its tag is in place, and only when it differs from the one reported last.
	FVitalEntry* Entry = FindEntry(Vital);
	const UModularVitalSet* Set = Entry ? Entry->Set.Get() : nullptr;
	if (!Set)
	{
		return;
	}
	const FGameplayTag NewStatus = FindStatusTag(Entry->Definition, Set->GetVitalValue(Vital), Set->GetVitalMaxValue(Vital));
	const FGameplayTag OldStatus = Entry->Status;
	if (OldStatus != NewStatus)
	{
		Entry->Status = NewStatus;
		OnVitalStatusChanged.Broadcast(this, Vital, OldStatus, NewStatus);
	}
}

void UModularVitalsComponent::SendEmptiedEvent(const FModularVitalChange& Change, const UModularVitalDefinition* Definition)
{
	AActor* OwnerActor = GetOwner();
	if (!OwnerActor || !Definition || !Definition->EmptiedEvent.IsValid())
	{
		return;
	}

	FGameplayEventData Payload;
	Payload.EventTag = Definition->EmptiedEvent;
	Payload.Instigator = Change.Instigator.Get();
	Payload.Target = OwnerActor;
	// The amount of the loss that emptied it, as a positive number, as Lyra's death event carries its damage. 0 for a drain or Set Value.
	Payload.EventMagnitude = FMath::Abs(Change.Magnitude);
	Payload.ContextHandle = Change.EffectContext;
	UAbilitySystemBlueprintLibrary::SendGameplayEventToActor(OwnerActor, Definition->EmptiedEvent, Payload);
}

const UModularVitalDefinition* UModularVitalsComponent::FindListedDefinition(FGameplayTag Vital) const
{
	if (!Vital.IsValid())
	{
		return nullptr;
	}
	for (const UModularVitalDefinition* Definition : Vitals)
	{
		if (Definition && Definition->Vital == Vital)
		{
			return Definition;
		}
	}
	return nullptr;
}

UModularVitalSet* UModularVitalsComponent::FindSet(FGameplayTag Vital) const
{
	const FVitalEntry* Entry = FindEntry(Vital);
	return Entry ? Entry->Set.Get() : nullptr;
}

UModularVitalsComponent::FVitalEntry* UModularVitalsComponent::FindEntry(FGameplayTag Vital)
{
	return Entries.FindByPredicate([&Vital](const FVitalEntry& Entry) { return Entry.Vital == Vital; });
}

const UModularVitalsComponent::FVitalEntry* UModularVitalsComponent::FindEntry(FGameplayTag Vital) const
{
	return Entries.FindByPredicate([&Vital](const FVitalEntry& Entry) { return Entry.Vital == Vital; });
}
