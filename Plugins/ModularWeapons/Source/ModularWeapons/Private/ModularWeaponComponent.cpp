#include "ModularWeaponComponent.h"

#include "AIController.h"
#include "AITypes.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "UObject/UObjectIterator.h"

#include "Actions/ModularWeaponAction.h"
#include "Animation/ModularWeaponPlayback.h"
#include "ModularWeapon.h"
#include "ModularWeaponDefinition.h"
#include "ModularWeaponRules.h"
#include "ModularWeapons.h"
#include "Parts/ModularWeaponCost.h"
#include "Parts/ModularWeaponTrigger.h"

namespace
{
	/** A weapon's attacks, in the order of its asset. The first is its main one, whose spread counts for a crosshair. */
	TArray<const UModularWeaponAction_Attack*> FindAttacks(const UModularWeapon& Weapon)
	{
		TArray<const UModularWeaponAction_Attack*> Attacks;
		for (const UModularWeaponAction* Action : Weapon.GetActions())
		{
			if (const UModularWeaponAction_Attack* Attack = Cast<UModularWeaponAction_Attack>(Action))
			{
				Attacks.Add(Attack);
			}
		}
		return Attacks;
	}

	/** Every ammo a weapon uses: first what fills its magazines, then what its attacks shoot straight from what the user carries. */
	TArray<FGameplayTag> FindAmmo(const UModularWeapon& Weapon)
	{
		TArray<FGameplayTag> Ammo;
		for (const FModularWeaponMagazine& Magazine : Weapon.GetDefinition()->Magazines)
		{
			Ammo.Add(Magazine.Ammo);
		}
		for (const UModularWeaponAction_Attack* Attack : FindAttacks(Weapon))
		{
			for (const UModularWeaponCost* Cost : Attack->Costs)
			{
				const UModularWeaponCost_Ammo* Rounds = Cast<UModularWeaponCost_Ammo>(Cost);
				if (Rounds && Rounds->From == EModularAmmoSource::SpareAmmo)
				{
					Ammo.Add(Rounds->Ammo);
				}
			}
		}
		return Ammo;
	}

	/** Someone else who has a weapon out with the same ability system, such as the body a player left behind. Null for most. */
	const UModularWeaponComponent* FindOtherUser(const UModularWeaponComponent& Component, const UAbilitySystemComponent& AbilitySystem)
	{
		for (TObjectIterator<UModularWeaponComponent> Other; Other; ++Other)
		{
			if (*Other != &Component && Other->GetAbilitySystem() == &AbilitySystem && Other->GetDrawnWeapon())
			{
				return *Other;
			}
		}
		return nullptr;
	}
}


UModularWeaponComponent::UModularWeaponComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
}

UModularWeaponComponent* UModularWeaponComponent::FindWeaponComponent(const AActor* Actor)
{
	return Actor ? Actor->FindComponentByClass<UModularWeaponComponent>() : nullptr;
}

void UModularWeaponComponent::BeginPlay()
{
	Super::BeginPlay();

	UAbilitySystemComponent* OwnerAbilitySystem = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(GetOwner());
	if (!AbilitySystem && OwnerAbilitySystem)
	{
		InitializeWithAbilitySystem(OwnerAbilitySystem);
	}
}

void UModularWeaponComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	UninitializeFromAbilitySystem();

	Super::EndPlay(EndPlayReason);
}

void UModularWeaponComponent::OnComponentDestroyed(bool bDestroyingHierarchy)
{
	// One that is destroyed before it begins play gets no End Play, and the user's ability system can stay, such as that of a player state.
	UninitializeFromAbilitySystem();

	Super::OnComponentDestroyed(bDestroyingHierarchy);
}

void UModularWeaponComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	if (!bHasTicked && !AbilitySystem)
	{
		// Not on Begin Play already, as one on a player state only comes once the player has the pawn.
		UE_LOG(LogModularWeapons, Warning, TEXT("[Weapons] %s has a Weapon Component but no ability system, so its weapons can't be used yet. Give it an Ability System Component, or call Initialize With Ability System once its ability system is ready."),
			*GetNameSafe(GetOwner()));
	}
	bHasTicked = true;

	UpdateTime(DeltaTime);
	TickWeapons();
	TickActions(DeltaTime);
}

void UModularWeaponComponent::InitializeWithAbilitySystem(UAbilitySystemComponent* InAbilitySystem)
{
	if (GetAbilitySystem())
	{
		UE_LOG(LogModularWeapons, Warning, TEXT("[Weapons] %s has already started with %s. Call Uninitialize From Ability System first."), *GetPathNameSafe(this), *GetPathNameSafe(AbilitySystem));
		return;
	}
	if (!InAbilitySystem)
	{
		UE_LOG(LogModularWeapons, Warning, TEXT("[Weapons] %s was given no ability system to start with."), *GetPathNameSafe(this));
		return;
	}
	if (const UModularWeaponComponent* Other = FindOtherUser(*this, *InAbilitySystem))
	{
		UE_LOG(LogModularWeapons, Warning, TEXT("[Weapons] %s starts with the ability system that %s still has a weapon out with, so each press uses the weapons of both. If that's a body the player left behind, call Uninitialize From Ability System on it first."),
			*GetPathNameSafe(this), *GetPathNameSafe(Other));
	}
	UpdateTime(0.0f);

	// Weapons the actor has already give their actions now. Those an ability system had before that, which is gone since, don't count anymore.
	for (UModularWeapon* Weapon : GetWeapons())
	{
		ClearActions(*Weapon);
	}
	AbilitySystem = InAbilitySystem;
	AbilitySystem->AbilityActivatedCallbacks.AddUObject(this, &ThisClass::HandleAnyActivated);
	AbilitySystem->OnAbilityEnded.AddUObject(this, &ThisClass::HandleAnyEnded);
	for (UModularWeapon* Weapon : GetWeapons())
	{
		GrantActions(*Weapon, false);
		if (Weapon->State == EModularWeaponState::Ready)
		{
			GrantActions(*Weapon, true);
		}
	}

	GiveStartingWeapons();
}

void UModularWeaponComponent::UninitializeFromAbilitySystem()
{
	// Unreal also ends a component that nobody destroyed as it clears its memory, such as with a whole world. The events of a Blueprint would stop
	// the game then, and what the component had goes along with it anyway.
	if (bIsStopping || HasAnyFlags(RF_BeginDestroyed))
	{
		return;
	}

	{
		TGuardValue<bool> Stopping(bIsStopping, true);
		NextWeapon = nullptr;
		while (!Weapons.IsEmpty())
		{
			RemoveWeapon(*Weapons[0]);
		}
	}
	if (UAbilitySystemComponent* OldAbilitySystem = GetAbilitySystem())
	{
		OldAbilitySystem->AbilityActivatedCallbacks.RemoveAll(this);
		OldAbilitySystem->OnAbilityEnded.RemoveAll(this);
	}
	AbilitySystem = nullptr;
	AnnouncedAbilities.Reset();
	HeldActions.Reset();
	bHasStartingWeapons = false;
}

UAbilitySystemComponent* UModularWeaponComponent::GetAbilitySystem() const
{
	return IsValid(AbilitySystem) ? AbilitySystem : nullptr;
}

double UModularWeaponComponent::GetTime() const
{
	const UWorld* World = GetWorld();
	const AActor* User = GetOwner();
	return World && User ? TickTime + (World->GetTimeSeconds() - WorldTickTime) * User->CustomTimeDilation : TickTime;
}

double UModularWeaponComponent::GetLastFrameTime() const
{
	const UWorld* World = GetWorld();
	const bool bHasTickedNow = World && World->GetTimeSeconds() <= WorldTickTime;
	return bHasTickedNow ? LastTickTime : TickTime;
}

void UModularWeaponComponent::UpdateTime(float SecondsSinceLastTick)
{
	const UWorld* World = GetWorld();
	TickTime = GetTime();
	LastTickTime = TickTime - SecondsSinceLastTick;
	WorldTickTime = World ? World->GetTimeSeconds() : 0.0;
}

void UModularWeaponComponent::GiveStartingWeapons()
{
	if (bHasStartingWeapons)
	{
		return;
	}
	bHasStartingWeapons = true;

	// All of them first, so whoever hears of one finds the others too.
	TArray<UModularWeapon*> StartOut;
	for (const FModularStartingWeapon& Start : TArray<FModularStartingWeapon>(StartingWeapons))
	{
		if (!Start.Weapon)
		{
			UE_LOG(LogModularWeapons, Warning, TEXT("[Weapons] %s has an empty entry in Starting Weapons, which is skipped. Pick a weapon asset for it, or remove it."), *GetPathNameSafe(this));
			continue;
		}
		UModularWeapon* Weapon = NewObject<UModularWeapon>(this);
		RegisterWeapon(*Weapon, *Start.Weapon, Start.Level, nullptr, true);
		if (Start.bDrawn)
		{
			StartOut.Add(Weapon);
		}
	}
	DrawAtOnce(StartOut);
}

UModularWeapon* UModularWeaponComponent::EquipWeapon(const UModularWeaponDefinition* Weapon, bool bDrawn, int32 Level)
{
	if (!Weapon)
	{
		UE_LOG(LogModularWeapons, Warning, TEXT("[Weapons] %s was given no weapon to equip. Pick a weapon asset for Equip Weapon."), *GetPathNameSafe(this));
		return nullptr;
	}

	// Whoever hears of it can take it away again.
	UModularWeapon* NewWeapon = NewObject<UModularWeapon>(this);
	AddWeapon(NewWeapon, Weapon, Level, bDrawn);
	return Weapons.Contains(NewWeapon) ? NewWeapon : nullptr;
}

void UModularWeaponComponent::AddWeapon(UModularWeapon* NewWeapon, const UModularWeaponDefinition* Definition, int32 Level, bool bDrawn, UModularWeapon* ParentWeapon)
{
	check(NewWeapon && NewWeapon->GetOuter() == this && Definition);

	RegisterWeapon(*NewWeapon, *Definition, Level, ParentWeapon, false);
	if (!Weapons.Contains(NewWeapon))
	{
		return;
	}
	if (ParentWeapon)
	{
		// What's attached to a weapon is out whenever that one is.
		CatchUpWithParent(*NewWeapon);
	}
	else if (bDrawn)
	{
		// Not through Switch To Weapon, as a child class may do that in a way of its own, such as by equipping an item.
		StartSwitch(NewWeapon);
	}
}

void UModularWeaponComponent::RegisterWeapon(UModularWeapon& NewWeapon, const UModularWeaponDefinition& Definition, int32 Level, UModularWeapon* ParentWeapon, bool bLoadAtOnce, const TMap<FGameplayTag, float>& KeptValues)
{
	if (bIsStopping)
	{
		return;
	}

	NewWeapon.SetUp(Definition, Level, ParentWeapon);
	for (const TPair<FGameplayTag, float>& Kept : KeptValues)
	{
		NewWeapon.Values.Add(Kept.Key, ModularWeaponRules::ClampKeptValue(Kept.Value));
	}
	if (!ParentWeapon)
	{
		NewWeapon.Playback = NewObject<UModularWeaponPlayback>(&NewWeapon);
	}

	Weapons.Add(&NewWeapon);
	NewWeapon.LoadAssets(bLoadAtOnce);
	GrantActions(NewWeapon, false);
	OnWeaponEquipped.Broadcast(this, &NewWeapon);
}

void UModularWeaponComponent::UnequipWeapon(UModularWeapon* Weapon)
{
	if (Weapon && Weapons.Contains(Weapon))
	{
		RemoveWeapon(*Weapon);
		UpdateSwitch();
	}
}

void UModularWeaponComponent::RemoveWeapon(UModularWeapon& Weapon)
{
	// Off the list first, so whoever hears of anything here finds none of it anymore.
	const TArray<UModularWeapon*> Family = GetWithAttached(Weapon);
	for (UModularWeapon* Member : Family)
	{
		Weapons.Remove(Member);
		Member->State = EModularWeaponState::PutAway;
	}
	if (Family.Contains(NextWeapon))
	{
		NextWeapon = nullptr;
	}
	HeldActions.RemoveAll([&Family](const FHeldAction& Held) { return Held.Weapon.IsSet() && Family.Contains(Held.Weapon->Get()); });

	FindPlayback(Weapon).Stop(Weapon);
	for (UModularWeapon* Member : Family)
	{
		StopActions(*Member);
	}
	for (UModularWeapon* Member : Family)
	{
		ClearActions(*Member);
		RemoveLook(*Member);
		Member->ReleaseAssets();
	}
	if (Weapon.Playback)
	{
		Weapon.Playback->ResetMotion();
	}
	for (UModularWeapon* Member : Family)
	{
		OnWeaponUnequipped.Broadcast(this, Member);
	}
}

TArray<UModularWeapon*> UModularWeaponComponent::GetWithAttached(UModularWeapon& Weapon) const
{
	// Something that's attached always comes after what it's attached to.
	TArray<UModularWeapon*> Family = { &Weapon };
	for (UModularWeapon* Other : Weapons)
	{
		if (Other->ParentWeapon && Family.Contains(Other->ParentWeapon))
		{
			Family.Add(Other);
		}
	}
	return Family;
}

TArray<UModularWeapon*> UModularWeaponComponent::GetWeapons() const
{
	return ObjectPtrDecay(Weapons);
}

UModularWeapon* UModularWeaponComponent::GetDrawnWeapon() const
{
	const TObjectPtr<UModularWeapon>* Drawn = Weapons.FindByPredicate([](const UModularWeapon* Weapon) { return !Weapon->ParentWeapon && Weapon->State != EModularWeaponState::PutAway; });
	return Drawn ? *Drawn : nullptr;
}

float UModularWeaponComponent::GetStat(FGameplayTag Stat, const UModularWeapon* Weapon) const
{
	const UModularWeapon* Found = FindWeapon(Weapon);
	return Found ? ModularWeaponRules::MakeSafe(Found->FindStat(Stat).Get(1.0f)) : 0.0f;
}

FString UModularWeaponComponent::ExplainStat(FGameplayTag Stat, const UModularWeapon* Weapon) const
{
	const UModularWeapon* Found = FindWeapon(Weapon);
	if (!Found)
	{
		return FString::Printf(TEXT("%s has no weapon out."), *GetNameSafe(GetOwner()));
	}

	TArray<FString> Lines = { FString::Printf(TEXT("%s of %s is %s:"), *Stat.ToString(), *GetNameSafe(Found->GetDefinition()), *FString::SanitizeFloat(GetStat(Stat, Found))) };
	Found->ExplainStat(Stat, Lines);
	if (Lines.Num() == 1)
	{
		Lines.Add(TEXT("It's found nowhere, so it counts as 1. Add it to the Stats of the weapon asset."));
	}
	return FString::Join(Lines, TEXT("\n"));
}

int32 UModularWeaponComponent::GetRounds(const UModularWeapon* Weapon) const
{
	const UModularWeapon* Found = FindWeapon(Weapon);
	const FModularWeaponMagazine* Magazine = Found ? Found->GetDefinition()->FindMagazine(FGameplayTag()) : nullptr;
	return Magazine ? Found->GetRounds(*Magazine) : 0;
}

int32 UModularWeaponComponent::GetMagazineSize(const UModularWeapon* Weapon) const
{
	const UModularWeapon* Found = FindWeapon(Weapon);
	const FModularWeaponMagazine* Magazine = Found ? Found->GetDefinition()->FindMagazine(FGameplayTag()) : nullptr;
	return Magazine ? Found->GetMagazineSize(*Magazine) : 0;
}

int32 UModularWeaponComponent::GetSpareRounds(const UModularWeapon* Weapon) const
{
	const UModularWeapon* Found = FindWeapon(Weapon);
	const TArray<FGameplayTag> Ammo = Found ? FindAmmo(*Found) : TArray<FGameplayTag>();
	return Ammo.IsEmpty() ? 0 : CountSpareAmmo(Ammo[0]);
}

float UModularWeaponComponent::GetSpread(const UModularWeapon* Weapon) const
{
	const UModularWeapon* Found = FindWeapon(Weapon);
	const TArray<const UModularWeaponAction_Attack*> Attacks = Found ? FindAttacks(*Found) : TArray<const UModularWeaponAction_Attack*>();
	return Attacks.IsEmpty() ? 0.0f : Attacks[0]->GetSpread();
}

float UModularWeaponComponent::GetFocus(const UModularWeapon* Weapon) const
{
	const UModularWeapon* Found = FindWeapon(Weapon);
	const TArray<const UModularWeaponAction_Attack*> Attacks = Found ? FindAttacks(*Found) : TArray<const UModularWeaponAction_Attack*>();
	return Attacks.IsEmpty() ? 0.0f : Attacks[0]->GetFocus();
}

float UModularWeaponComponent::GetCharge(const UModularWeapon* Weapon) const
{
	float Charge = 0.0f;
	if (const UModularWeapon* Found = FindWeapon(Weapon))
	{
		// Only one attack runs at a time, such as the heavy one that is held now.
		for (const UModularWeaponAction_Attack* Attack : FindAttacks(*Found))
		{
			Charge = FMath::Max(Charge, Attack->Trigger ? Attack->Trigger->GetCharge() : 0.0f);
		}
	}
	return Charge;
}

float UModularWeaponComponent::GetHeat(const UModularWeapon* Weapon) const
{
	float Heat = 0.0f;
	if (const UModularWeapon* Found = FindWeapon(Weapon))
	{
		for (const UModularWeaponAction_Attack* Attack : FindAttacks(*Found))
		{
			for (const UModularWeaponCost* Cost : Attack->Costs)
			{
				const UModularWeaponCost_Heat* HeatCost = Cast<UModularWeaponCost_Heat>(Cost);
				Heat = FMath::Max(Heat, HeatCost ? HeatCost->GetHeat() : 0.0f);
			}
		}
	}
	return Heat;
}

void UModularWeaponComponent::AddSpareAmmo(FGameplayTag Ammo, int32 Count)
{
	if (!Ammo.IsValid())
	{
		UE_LOG(LogModularWeapons, Warning, TEXT("[Weapons] %s was given spare ammo without a name, so no weapon can use it. Set Ammo, as in the weapon's Magazines."), *GetPathNameSafe(this));
		return;
	}

	const int32 OldCount = CountSpareAmmo(Ammo);
	const int64 NewCount = static_cast<int64>(SpareAmmo.FindRef(Ammo)) + Count;
	SpareAmmo.Add(Ammo, static_cast<int32>(FMath::Clamp<int64>(NewCount, 0, MAX_int32)));
	if (CountSpareAmmo(Ammo) != OldCount)
	{
		NotifySpareAmmoChanged(Ammo);
	}
}

int32 UModularWeaponComponent::CountSpareAmmo(FGameplayTag Ammo) const
{
	return bEndlessSpareAmmo ? INDEX_NONE : FMath::Max(SpareAmmo.FindRef(Ammo), 0);
}

int32 UModularWeaponComponent::TakeSpareAmmo(FGameplayTag Ammo, int32 Count)
{
	if (bEndlessSpareAmmo)
	{
		return FMath::Max(Count, 0);
	}

	const int32 OldCount = CountSpareAmmo(Ammo);
	const int32 Taken = FMath::Clamp(Count, 0, OldCount);
	if (Taken > 0)
	{
		SpareAmmo.Add(Ammo, OldCount - Taken);
		NotifySpareAmmoChanged(Ammo);
	}
	return Taken;
}

int32 UModularWeaponComponent::LoadRounds(UModularWeapon& Weapon, const FModularWeaponMagazine& Magazine, int32 Count)
{
	// Whoever hears that ammo was taken can change the rounds as well, so they're counted after that.
	const int32 Loaded = TakeSpareAmmo(Magazine.Ammo, Count);
	Weapon.SetWeaponValue(Magazine.Rounds, static_cast<float>(Weapon.GetRounds(Magazine) + Loaded));
	return Loaded;
}

int32 UModularWeaponComponent::LoadRoundsAtOnce(UModularWeapon& Weapon, const FModularWeaponMagazine& Magazine, int32 Count)
{
	if (bHoldsAmmoChanged)
	{
		// Whoever heard of the rounds of one weapon loads another. All of it is told together.
		return LoadRounds(Weapon, Magazine, Count);
	}

	int32 Loaded = 0;
	{
		TGuardValue<bool> Holding(bHoldsAmmoChanged, true);
		Loaded = LoadRounds(Weapon, Magazine, Count);
	}
	const TArray<UModularWeapon*> Changed = ObjectPtrDecay(WeaponsWithNewAmmo);
	WeaponsWithNewAmmo.Reset();
	for (UModularWeapon* Other : Changed)
	{
		if (Weapons.Contains(Other))
		{
			NotifyAmmoChanged(*Other);
		}
	}
	return Loaded;
}

void UModularWeaponComponent::NotifyAmmoChanged(UModularWeapon& Weapon)
{
	if (bHoldsAmmoChanged)
	{
		WeaponsWithNewAmmo.AddUnique(&Weapon);
		return;
	}
	OnAmmoChanged.Broadcast(this, &Weapon);
}

void UModularWeaponComponent::NotifySpareAmmoChanged(FGameplayTag Ammo)
{
	for (UModularWeapon* Weapon : GetWeapons())
	{
		if (Weapons.Contains(Weapon) && FindAmmo(*Weapon).Contains(Ammo))
		{
			NotifyAmmoChanged(*Weapon);
		}
	}
}

FModularWeaponsSnapshot UModularWeaponComponent::GetSnapshot() const
{
	FModularWeaponsSnapshot Snapshot;
	Snapshot.SpareAmmo = SpareAmmo;
	for (const UModularWeapon* Weapon : Weapons)
	{
		// What's attached to a weapon comes with it again.
		if (Weapon->ParentWeapon || Weapon->IsKeptElsewhere())
		{
			continue;
		}

		FModularWeaponSnapshotEntry& Entry = Snapshot.Weapons.AddDefaulted_GetRef();
		Entry.Weapon = FSoftObjectPath(Weapon->GetDefinition());
		Entry.Level = Weapon->Level;
		Entry.Values = Weapon->Values;

		// In the middle of a switch, it's as if that was over.
		const bool bIsOut = Weapon->State == EModularWeaponState::Drawing || Weapon->State == EModularWeaponState::Ready;
		Entry.bDrawn = NextWeapon ? Weapon == NextWeapon : bIsOut;
	}
	return Snapshot;
}

void UModularWeaponComponent::ApplySnapshot(const FModularWeaponsSnapshot& InSnapshot)
{
	// A copy, as whoever hears of a weapon can save again, into the one that was handed in.
	const FModularWeaponsSnapshot Snapshot = InSnapshot;

	// Its weapons take the place of the Starting Weapons, also when those are still to come.
	bHasStartingWeapons = true;
	for (UModularWeapon* Weapon : GetWeapons())
	{
		if (Weapons.Contains(Weapon) && !Weapon->ParentWeapon && !Weapon->IsKeptElsewhere())
		{
			RemoveWeapon(*Weapon);
		}
	}

	SpareAmmo = Snapshot.SpareAmmo;
	TArray<UModularWeapon*> StartOut;
	for (const FModularWeaponSnapshotEntry& Entry : Snapshot.Weapons)
	{
		const UModularWeaponDefinition* Definition = Entry.Weapon.LoadSynchronous();
		if (!Definition)
		{
			UE_LOG(LogModularWeapons, Warning, TEXT("[Weapons] The weapon asset %s in a snapshot is gone, so %s doesn't get it back."), *Entry.Weapon.ToString(), *GetNameSafe(GetOwner()));
			continue;
		}
		UModularWeapon* Weapon = NewObject<UModularWeapon>(this);
		RegisterWeapon(*Weapon, *Definition, Entry.Level, nullptr, true, Entry.Values);
		if (Entry.bDrawn)
		{
			StartOut.Add(Weapon);
		}
	}
	DrawAtOnce(StartOut);
	UpdateSwitch();
}

void UModularWeaponComponent::GetAim_Implementation(FVector& Start, FVector& Direction) const
{
	const AActor* User = GetOwner();
	FRotator View = FRotator::ZeroRotator;
	if (User)
	{
		User->GetActorEyesViewPoint(Start, View);
	}
	Direction = View.Vector();

	const APawn* Pawn = Cast<APawn>(User);
	const AController* Controller = Pawn ? Pawn->GetController() : nullptr;
	if (const APlayerController* Player = Cast<APlayerController>(Controller))
	{
		const FVector Eyes = Start;
		Player->GetPlayerViewPoint(Start, View);
		Direction = View.Vector();

		// What's between a camera behind them and themselves is never in the way.
		Start += Direction * FMath::Max(FVector::DotProduct(Eyes - Start, Direction), 0.0);
	}
	else if (const AAIController* AI = Cast<AAIController>(Controller))
	{
		const FVector Focus = AI->GetFocalPoint();
		if (FAISystem::IsValidLocation(Focus))
		{
			Direction = (Focus - Start).GetSafeNormal(UE_SMALL_NUMBER, Direction);
		}
	}
}

void UModularWeaponComponent::FindAim(FVector& Start, FVector& Direction) const
{
	Start = FVector::ZeroVector;
	Direction = FVector::ZeroVector;
	if (bFindsAim)
	{
		// This class's own, and not the one that asks.
		UModularWeaponComponent::GetAim_Implementation(Start, Direction);
	}
	else
	{
		TGuardValue<bool> Finding(bFindsAim, true);
		GetAim(Start, Direction);
	}
	Direction = Direction.GetSafeNormal(UE_SMALL_NUMBER, GetOwner() ? GetOwner()->GetActorForwardVector() : FVector::ForwardVector);
}

float UModularWeaponComponent::GetTagMultiplier(const TArray<FModularTagMultiplier>& Multipliers) const
{
	const UAbilitySystemComponent* UserAbilitySystem = GetAbilitySystem();
	float Result = 1.0f;
	for (const FModularTagMultiplier& Multiplier : Multipliers)
	{
		if (UserAbilitySystem && UserAbilitySystem->HasMatchingGameplayTag(Multiplier.Tag))
		{
			Result *= FMath::Max(ModularWeaponRules::MakeSafe(Multiplier.Multiplier), 0.0f);
		}
	}
	return Result;
}

bool UModularWeaponComponent::MeetsRequirements(const FGameplayTagRequirements& Requirements) const
{
	const UAbilitySystemComponent* UserAbilitySystem = GetAbilitySystem();
	return Requirements.IsEmpty() || (UserAbilitySystem && Requirements.RequirementsMet(UserAbilitySystem->GetOwnedGameplayTags()));
}
