#include "ModularWeaponComponent.h"

#include "Abilities/GameplayAbility.h"
#include "AbilitySystemComponent.h"
#include "GameFramework/Actor.h"

#include "Abilities/ModularWeaponAbility.h"
#include "Actions/ModularWeaponAction.h"
#include "Animation/ModularWeaponPlayback.h"
#include "ModularWeapon.h"
#include "ModularWeapons.h"
#include "ModularWeaponsLog.h"
#include "Parts/ModularWeaponRecoil.h"

// The part of the Weapon Component that runs a weapon's actions, each as an ability of the user. Whoever hears of one can stop it, start it
// again or take its weapon away, so everything here looks again after it told something.

namespace
{
	/** The game's own ability runs such an action, and not one of the plugin's. */
	bool IsCustomAbility(const UModularWeaponAction& Action)
	{
		return Action.IsA<UModularWeaponAction_CustomAbility>();
	}

	/** Whether Unreal is still starting an ability: it runs, and its spec doesn't count that yet. Meanwhile it cancels what the ability stops. */
	bool IsStillStarting(const UGameplayAbility* Ability)
	{
		const FGameplayAbilitySpec* Spec = Ability && Ability->IsActive() ? Ability->GetCurrentAbilitySpec() : nullptr;
		return Spec && !Spec->IsActive();
	}

	/**
	 * Presses or lets go of an ability of the game's own, as the user's input does. Some ability systems tell the tasks that wait for input
	 * themselves, and others leave that to whoever passes the input on.
	 */
	void PassInputOn(UAbilitySystemComponent& AbilitySystem, FGameplayAbilitySpec& Spec, bool bPressed)
	{
		// The ability can end as it hears this, and its weapon can go with it. Its spec goes after this then.
		FScopedAbilityListLock Lock(AbilitySystem);

		const auto PassOn = [&AbilitySystem, &Spec, bPressed]() { bPressed ? AbilitySystem.AbilitySpecInputPressed(Spec) : AbilitySystem.AbilitySpecInputReleased(Spec); };
		if (!Spec.IsActive())
		{
			PassOn();
			return;
		}

		const EAbilityGenericReplicatedEvent::Type Event = bPressed ? EAbilityGenericReplicatedEvent::InputPressed : EAbilityGenericReplicatedEvent::InputReleased;
		const TArray<UGameplayAbility*> Instances = Spec.GetAbilityInstances();
		const FPredictionKey Key = Instances.IsEmpty() ? FPredictionKey() : Instances.Last()->GetCurrentActivationInfo().GetActivationPredictionKey();
		const TSharedRef<bool> TasksHeard = MakeShared<bool>(false);
		const FDelegateHandle Listening = AbilitySystem.AbilityReplicatedEventDelegate(Event, Spec.Handle, Key).AddLambda([TasksHeard]() { *TasksHeard = true; });
		PassOn();
		AbilitySystem.AbilityReplicatedEventDelegate(Event, Spec.Handle, Key).Remove(Listening);
		if (!*TasksHeard && Spec.IsActive())
		{
			AbilitySystem.InvokeReplicatedEvent(Event, Spec.Handle, Key);
		}
	}
}


bool UModularWeaponComponent::FHeldAction::IsFor(const UModularWeaponAction& Other) const
{
	return Action == Other.Tag && (!Weapon.IsSet() || *Weapon == Other.GetWeapon());
}

bool UModularWeaponComponent::StartAction(FGameplayTag Action, UModularWeapon* Weapon)
{
	if (!Action.IsValid())
	{
		if (ModularWeaponsLog::IsFirst(*this, *GetOwner()->GetClass(), TEXT("StartAction")))
		{
			UE_LOG(LogModularWeapons, Warning, TEXT("[Weapons] %s was given no action to start. Pick one for Start Action, such as Weapon.Action.Attack."), *GetPathNameSafe(this));
		}
		return false;
	}
	if (Weapon && !Weapons.Contains(Weapon))
	{
		return false;
	}

	// Held from now on, also for a weapon that can't start it yet, as with input.
	FHeldAction Held;
	Held.Action = Action;
	if (Weapon)
	{
		Held.Weapon = Weapon;
	}
	HeldActions.AddUnique(Held);

	bool bStarted = false;
	for (UModularWeaponAction* Found : FindActions(Action, Weapon, false))
	{
		Found->bNeedsNewPress = false;
		Found->bUsedPress = false;
		Found->StoppedBy = nullptr;
		if (Found->GetWeapon()->State != EModularWeaponState::PutAway)
		{
			bStarted |= Press(*Found);
		}
	}
	return bStarted;
}

void UModularWeaponComponent::StopAction(FGameplayTag Action, UModularWeapon* Weapon)
{
	for (UModularWeaponAction* Found : LetGo(Action, Weapon, false))
	{
		Release(*Found);
	}
}

bool UModularWeaponComponent::CancelAction(FGameplayTag Action, UModularWeapon* Weapon)
{
	bool bWasRunning = false;
	for (UModularWeaponAction* Found : LetGo(Action, Weapon, true))
	{
		bWasRunning |= Found->IsWaitingOrRunning() || Found->bPressWaits;
		Found->bPressWaits = false;
		Cancel(*Found, EStopReason::Canceled);
		Release(*Found);
	}
	return bWasRunning;
}

bool UModularWeaponComponent::CanStartAction(FGameplayTag Action, UModularWeapon* Weapon) const
{
	return FindActions(Action, Weapon, false).ContainsByPredicate([this](const UModularWeaponAction* Found)
	{
		const UModularWeaponAction_Attack* Attack = Cast<UModularWeaponAction_Attack>(Found);
		if (!Attack)
		{
			return CanActivate(*Found);
		}

		// One that still plays its animation takes a new press as well. A press that would only wait for the user's tags doesn't start it now.
		const bool bWaitsForPress = Attack->IsRunning() && Attack->IsOver() && (Attack->IsDue() || Attack->IsInTime(GetTime()));
		return Attack->IsAllowed() && Attack->CanPayCosts() && ((bWaitsForPress && MayAttackAgain(*Attack)) || CanActivate(*Attack));
	});
}

void UModularWeaponComponent::GrantActions(UModularWeapon& Weapon, bool bCustomAbilities)
{
	UAbilitySystemComponent* Granting = GetAbilitySystem();
	if (!Granting)
	{
		return;
	}

	for (UModularWeaponAction* Action : Weapon.Actions)
	{
		const UModularWeaponAction_CustomAbility* Custom = Cast<UModularWeaponAction_CustomAbility>(Action);
		const TSubclassOf<UGameplayAbility> Class = Custom ? TSubclassOf<UGameplayAbility>(Custom->Ability.Get()) : UModularWeaponAbility::FindClassFor(*Action);
		if ((Custom != nullptr) != bCustomAbilities || !Class || Action->AbilityHandle.IsValid())
		{
			continue;
		}

		FGameplayAbilitySpec Spec(Class, Weapon.Level, INDEX_NONE, Action);
		if (Action->InputTag.IsValid())
		{
			Spec.GetDynamicSpecSourceTags().AddTag(Action->InputTag);
		}
		Action->AbilityHandle = Granting->GiveAbility(Spec);
	}
}

void UModularWeaponComponent::ClearActions(UModularWeapon& Weapon)
{
	for (UModularWeaponAction* Action : Weapon.Actions)
	{
		ClearAction(*Action);
	}
}

void UModularWeaponComponent::ClearAction(UModularWeaponAction& Action)
{
	if (!Action.AbilityHandle.IsValid())
	{
		return;
	}

	FGameplayAbilitySpec* Spec = FindSpec(Action);
	const UGameplayAbility* Ability = FindAbility(Action);
	const FGameplayAbilitySpecHandle Handle = Action.AbilityHandle;
	Action.AbilityHandle = FGameplayAbilitySpecHandle();
	Action.bPressWaits = false;

	const bool bUnrealTellsItsEnd = &Action == EndingCustomAction || (IsCustomAbility(Action) && Action.IsRunning() && Ability && !Ability->IsActive());
	if (Spec && bUnrealTellsItsEnd)
	{
		// Unreal still needs it after that, and takes it away itself then.
		Spec->RemoveAfterActivation = true;
	}
	else if (UAbilitySystemComponent* User = GetAbilitySystem())
	{
		// Also without a spec: while another ability starts, Unreal waits with those it's given, and would add this one later.
		User->ClearAbility(Handle);
	}

	if (Action.IsRunning())
	{
		// It goes in the middle of its own start or end, and Unreal tells nothing more of it then.
		HandleEnded(Action, true, []() {});
	}
}

void UModularWeaponComponent::ClearCustomActions(UModularWeapon& Weapon, EModularWeaponState During)
{
	for (const UModularWeapon* Member : GetWithAttached(Weapon))
	{
		for (UModularWeaponAction* Action : Member->Actions)
		{
			if (IsCustomAbility(*Action) && Weapon.State == During)
			{
				ClearAction(*Action);
			}
		}
	}
}

void UModularWeaponComponent::StopActions(UModularWeapon& Weapon)
{
	for (UModularWeaponAction* Action : Weapon.Actions)
	{
		// Whoever hears that one was stopped can take the weapon out again, and then it does as it likes.
		if (Weapon.State != EModularWeaponState::Drawing && Weapon.State != EModularWeaponState::Ready)
		{
			Cancel(*Action, EStopReason::WeaponAway);
		}
	}
}

TArray<UModularWeaponAction*> UModularWeaponComponent::GatherActions() const
{
	TArray<UModularWeaponAction*> Actions;
	for (const UModularWeapon* Weapon : Weapons)
	{
		Actions.Append(ObjectPtrDecay(Weapon->Actions));
	}
	return Actions;
}

TArray<UModularWeaponAction*> UModularWeaponComponent::FindActions(FGameplayTag Action, const UModularWeapon* Weapon, bool bAlsoUnderIt) const
{
	return GatherActions().FilterByPredicate([Action, Weapon, bAlsoUnderIt](const UModularWeaponAction* Candidate)
	{
		const bool bIsMeant = bAlsoUnderIt ? Candidate->Tag.MatchesTag(Action) : Candidate->Tag == Action;
		return Action.IsValid() && bIsMeant && (!Weapon || Candidate->GetWeapon() == Weapon);
	});
}

TArray<UModularWeaponAction*> UModularWeaponComponent::LetGo(FGameplayTag Action, const UModularWeapon* Weapon, bool bAlsoUnderIt)
{
	HeldActions.RemoveAll([Action, Weapon, bAlsoUnderIt](const FHeldAction& Held)
	{
		const bool bIsMeant = bAlsoUnderIt ? Held.Action.MatchesTag(Action) : Held.Action == Action;
		return bIsMeant && (!Weapon || (Held.Weapon.IsSet() && *Held.Weapon == Weapon));
	});

	const TArray<UModularWeaponAction*> Found = FindActions(Action, Weapon, bAlsoUnderIt);
	for (UModularWeaponAction* Each : Found)
	{
		Each->bNeedsNewPress = true;
	}
	return Found;
}

FGameplayAbilitySpec* UModularWeaponComponent::FindSpec(const UModularWeaponAction& Action) const
{
	UAbilitySystemComponent* Granted = GetAbilitySystem();
	return Granted && Action.AbilityHandle.IsValid() ? Granted->FindAbilitySpecFromHandle(Action.AbilityHandle) : nullptr;
}

UGameplayAbility* UModularWeaponComponent::FindAbility(const UModularWeaponAction& Action) const
{
	const FGameplayAbilitySpec* Spec = FindSpec(Action);
	return Spec ? Spec->GetPrimaryInstance() : nullptr;
}

bool UModularWeaponComponent::IsHeld(const UModularWeaponAction& Action) const
{
	const FGameplayAbilitySpec* Spec = FindSpec(Action);
	return (Spec && Spec->InputPressed) || HeldActions.ContainsByPredicate([&Action](const FHeldAction& Held) { return Held.IsFor(Action); });
}

bool UModularWeaponComponent::MayGoOn(const UModularWeaponAction& Action) const
{
	const UGameplayAbility* Stopper = Action.StoppedBy.Get();
	return !Action.bNeedsNewPress && !(Stopper && Stopper->IsActive());
}

bool UModularWeaponComponent::MayAttackAgain(const UModularWeaponAction_Attack& Attack) const
{
	const UGameplayAbility* Ability = FindAbility(Attack);
	return Ability && !AbilitySystem->AreAbilityTagsBlocked(Ability->GetAssetTags()) && !FindBusyAction(Attack)
		&& (Attack.IsAllowed() || Attack.IsInTime(GetTime()));
}

UModularWeaponComponent::EStart UModularWeaponComponent::FindStart(const UModularWeaponAction& Action) const
{
	const UModularWeaponAction_Attack* Attack = Cast<UModularWeaponAction_Attack>(&Action);
	const bool bIsReload = Action.IsA<UModularWeaponAction_Reload>();
	const bool bGoesOn = GoingOn == &Action;
	const bool bWaits = Action.Phase == EModularActionPhase::Waiting;

	// An attack that was pressed a moment too early waits, also for the Draw to end, and for the user to get the tags it needs.
	const bool bIsInTime = Attack && !bGoesOn && Attack->IsInTime(bWaits ? Action.PressTime : GetTime());
	const EStart Otherwise = bIsInTime ? EStart::Later : EStart::No;
	if (Attack && Action.GetWeapon()->State == EModularWeaponState::Drawing && (bWaits || Action.Phase == EModularActionPhase::Idle))
	{
		return Otherwise;
	}

	if (!CanBegin(Action))
	{
		return EStart::No;
	}
	if (!Action.IsAllowed())
	{
		return Otherwise;
	}
	if (!Action.TakesTurns())
	{
		return EStart::Now;
	}
	if (Attack && bGoesOn && !Attack->CanPayCosts())
	{
		// Held on with an empty weapon, it would click each frame.
		return EStart::No;
	}
	if (Attack && !Attack->IsDue())
	{
		return Otherwise;
	}
	if (bIsReload && !bWaits && AskedFor != &Action && CouldParentReload(Action))
	{
		return EStart::No;
	}

	const UModularWeaponAction* Busy = FindBusyAction(Action);
	if (!Busy)
	{
		return EStart::Now;
	}
	if (const UModularWeaponAction_Attack* BusyAttack = Cast<UModularWeaponAction_Attack>(Busy))
	{
		if (bIsReload)
		{
			return BusyAttack->IsBetweenAttacks() ? EStart::Now : EStart::Later;
		}
		return BusyAttack->IsOver() && BusyAttack->IsDue() ? EStart::Now : Otherwise;
	}

	// Only a press that didn't start this attack before stops a reload. Fire that was held until the magazine ran empty waits for all of it.
	const UModularWeaponAction_Reload* BusyReload = Cast<UModularWeaponAction_Reload>(Busy);
	const bool bLetsAttacksStopIt = BusyReload && BusyReload->IsRunning() && BusyReload->bAttackStopsIt;
	const bool bIsNewPress = !bGoesOn || !Action.bUsedPress;
	return Attack && bLetsAttacksStopIt && bIsNewPress && Attack->CanPayCosts() ? EStart::Now : Otherwise;
}

bool UModularWeaponComponent::CanBegin(const UModularWeaponAction& Action) const
{
	const bool bIsNotRunning = Action.Phase == EModularActionPhase::Idle || Action.Phase == EModularActionPhase::Waiting;
	return GetAbilitySystem() && bIsNotRunning && Action.GetWeapon()->State == EModularWeaponState::Ready;
}

UModularWeaponAction* UModularWeaponComponent::FindBusyAction(const UModularWeaponAction& Action) const
{
	if (!Action.TakesTurns())
	{
		return nullptr;
	}

	UModularWeaponAction* WaitingReload = nullptr;
	for (const UModularWeapon* Weapon : GetWithAttached(FindTopWeapon(*Action.GetWeapon())))
	{
		for (UModularWeaponAction* Other : Weapon->Actions)
		{
			if (Other == &Action || !Other->TakesTurns())
			{
				continue;
			}
			if (Other->IsRunning())
			{
				return Other;
			}
			if (Other->Phase == EModularActionPhase::Waiting && Other->IsA<UModularWeaponAction_Reload>())
			{
				WaitingReload = Other;
			}
		}
	}
	return Action.IsA<UModularWeaponAction_Reload>() ? nullptr : WaitingReload;
}

bool UModularWeaponComponent::CouldParentReload(const UModularWeaponAction& Reload) const
{
	const auto CouldReload = [this](const UModularWeaponAction* Other) { return Other->IsA<UModularWeaponAction_Reload>() && CanBegin(*Other) && Other->IsAllowed(); };
	for (const UModularWeapon* Parent = Reload.GetWeapon()->GetParentWeapon(); Parent; Parent = Parent->GetParentWeapon())
	{
		if (Parent->Actions.ContainsByPredicate(CouldReload))
		{
			return true;
		}
	}
	return false;
}

bool UModularWeaponComponent::CanActivate(const UModularWeaponAction& Action) const
{
	const FGameplayAbilitySpec* Spec = FindSpec(Action);
	if (!Spec || Spec->IsActive())
	{
		return false;
	}
	const UGameplayAbility* Ability = Spec->GetPrimaryInstance() ? Spec->GetPrimaryInstance() : Spec->Ability.Get();
	return Ability && Ability->CanActivateAbility(Spec->Handle, AbilitySystem->AbilityActorInfo.Get());
}

bool UModularWeaponComponent::Press(UModularWeaponAction& Action)
{
	// Also when it comes from whoever hears that the action goes on by itself.
	const TGuardValue<const UModularWeaponAction*> PressGuard(GoingOn, nullptr);
	FGameplayAbilitySpec* Spec = FindSpec(Action);
	Action.bPressWaits = false;
	if (!Spec)
	{
		// While another ability starts, Unreal waits with those it's given, such as for an ability that equips a weapon and attacks at once.
		const UAbilitySystemComponent* User = GetAbilitySystem();
		Action.bPressWaits = User && User->FindAbilitySpecFromHandle(Action.AbilityHandle, EConsiderPending::PendingAdd);
		return Action.bPressWaits;
	}
	if (IsCustomAbility(Action))
	{
		if (Spec->IsActive())
		{
			PassInputOn(*AbilitySystem, *Spec, true);
			return Action.IsRunning();
		}
		Spec->InputPressed = true;
		return AbilitySystem->TryActivateAbility(Action.AbilityHandle);
	}

	const UModularWeaponAction_Attack* Attack = Cast<UModularWeaponAction_Attack>(&Action);
	const int32 AttacksBefore = Attack ? Attack->CountAttacks() : 0;

	// A press for the next attack can also wait to be allowed, such as for a tag of the user, and that may never come.
	const bool bIsForNext = Attack && (!Action.IsRunning() || Attack->IsOver());
	const bool bOnlyHopes = bIsForNext && !Action.IsAllowed();
	bool bTakesPress = false;
	if (Action.Phase == EModularActionPhase::Idle)
	{
		bTakesPress = AbilitySystem->TryActivateAbility(Action.AbilityHandle);
	}
	else
	{
		HandlePressed(Action);
		bTakesPress = Action.IsWaitingOrRunning();
	}
	if (!Attack)
	{
		return bTakesPress;
	}

	// It can run and only click, and it can have ended again since it went off.
	const bool bWaitsOrGoesOn = Action.Phase == EModularActionPhase::Waiting || (Action.IsRunning() && !Attack->IsOver());
	return Attack->CountAttacks() != AttacksBefore || (bWaitsOrGoesOn && !bOnlyHopes);
}

void UModularWeaponComponent::Release(UModularWeaponAction& Action)
{
	if (!IsCustomAbility(Action))
	{
		HandleReleased(Action);
		return;
	}

	FGameplayAbilitySpec* Spec = FindSpec(Action);
	if (Spec && Spec->InputPressed)
	{
		PassInputOn(*AbilitySystem, *Spec, false);
	}
}

void UModularWeaponComponent::Finish(UModularWeaponAction& Action)
{
	if (UModularWeaponAbility* Ability = Cast<UModularWeaponAbility>(FindAbility(Action)))
	{
		Ability->Finish();
	}
	else
	{
		// Only an ability of the game's own can say that it's done.
		Cancel(Action, EStopReason::Canceled);
	}
}

void UModularWeaponComponent::Cancel(UModularWeaponAction& Action, EStopReason Reason, UGameplayAbility* By)
{
	if (Action.IsWaitingOrRunning() && FindSpec(Action))
	{
		const TGuardValue<FStop> StopGuard(CurrentStop, FStop{ Reason, By });
		AbilitySystem->CancelAbilityHandle(Action.AbilityHandle);
	}
}

void UModularWeaponComponent::Run(UModularWeaponAction& Action)
{
	const int32 ThisStart = Action.StartCount;
	const auto StillWaits = [&Action, ThisStart]() { return Action.StartCount == ThisStart && Action.Phase == EModularActionPhase::Waiting; };

	UModularWeaponAction* Busy = FindBusyAction(Action);
	const UModularWeaponAction_Attack* BusyAttack = Cast<UModularWeaponAction_Attack>(Busy);
	if (BusyAttack && BusyAttack->IsOver())
	{
		// Only its animation is left.
		Finish(*Busy);
	}
	else if (Busy)
	{
		Cancel(*Busy, EStopReason::AnotherAction, FindAbility(Action));
	}

	if (StillWaits())
	{
		ApplyStopsAbilities(Action);
	}

	// Whoever heard of all that can have started another attack, and then this one has to wait for its turn again.
	if (StillWaits() && !FindBusyAction(Action))
	{
		Begin(Action);
	}
}

void UModularWeaponComponent::ApplyStopsAbilities(UModularWeaponAction& Action)
{
	if (Action.StopsAbilities.IsEmpty())
	{
		return;
	}

	// Whoever hears that one was stopped can stop this one too, and then it stops nothing more.
	const auto StillWaits = [&Action, ThisStart = Action.StartCount]() { return Action.StartCount == ThisStart && Action.Phase == EModularActionPhase::Waiting; };

	// Unreal goes by the tags of an ability's class, and an action's Tag isn't among those.
	UGameplayAbility* OwnAbility = FindAbility(Action);
	for (UModularWeaponAction* Other : GatherActions())
	{
		if (StillWaits() && Other != &Action && Other->Tag.MatchesAny(Action.StopsAbilities))
		{
			Cancel(*Other, EStopReason::AnotherAction, OwnAbility);
		}
	}
	if (StillWaits())
	{
		const TGuardValue<FStop> StopGuard(CurrentStop, FStop{ EStopReason::AnotherAction, OwnAbility });
		AbilitySystem->CancelAbilities(&Action.StopsAbilities, nullptr, OwnAbility);
	}
}

void UModularWeaponComponent::Begin(UModularWeaponAction& Action)
{
	const int32 ThisStart = Action.StartCount;
	const auto IsStill = [&Action, ThisStart](EModularActionPhase Phase) { return Action.StartCount == ThisStart && Action.Phase == Phase; };

	Action.GiveTag(Action.Tag);
	if (IsStill(EModularActionPhase::Waiting))
	{
		Action.Phase = EModularActionPhase::Starting;
		OnActionStarted.Broadcast(this, Action.GetWeapon(), Action.Tag);
	}
	if (IsStill(EModularActionPhase::Starting))
	{
		// One that was let go already hears so after it started.
		const bool bWasReleased = Action.bReleased;
		Action.bReleased = false;
		Action.Phase = EModularActionPhase::Running;
		Action.OnStarted();
		if (bWasReleased && IsStill(EModularActionPhase::Running))
		{
			HandleReleased(Action);
		}
	}
}

void UModularWeaponComponent::HoldBack(UModularWeaponAction& Action, const FStop& Stop)
{
	switch (Stop.Reason)
	{
	case EStopReason::AnotherAbility:
		if (UGameplayAbility* Stopper = FindStopper())
		{
			Action.StoppedBy = Stopper;

			// So does everything else that's held, such as fire that waited for the reload it stopped.
			for (UModularWeaponAction* Other : GatherActions())
			{
				if (Other->Phase == EModularActionPhase::Idle && IsHeld(*Other))
				{
					Other->StoppedBy = Stopper;
				}
			}
		}
		else
		{
			Action.bNeedsNewPress = true;
		}
		break;

	case EStopReason::AnotherAction:
		Action.StoppedBy = Stop.By;
		break;

	case EStopReason::WeaponAway:
		break;

	case EStopReason::Canceled:
		Action.bNeedsNewPress = true;
		break;
	}
}

UGameplayAbility* UModularWeaponComponent::FindStopper() const
{
	const int32 Last = AnnouncedAbilities.FindLastByPredicate([](const TWeakObjectPtr<UGameplayAbility>& Announced) { return IsStillStarting(Announced.Get()); });
	return Last != INDEX_NONE ? AnnouncedAbilities[Last].Get() : nullptr;
}

bool UModularWeaponComponent::HandleActivated(UModularWeaponAction& Action)
{
	// Asked again, as whoever heard that its ability starts can have taken the weapon away since.
	const EStart Start = FindStart(Action);
	if (Start == EStart::No)
	{
		return false;
	}

	++Action.StartCount;
	Action.Phase = EModularActionPhase::Waiting;
	Action.PressTime = GetTime();
	Action.bReleased = !IsHeld(Action);
	Action.bStartedWithoutPress = GoingOn == &Action && Action.bUsedPress;
	Action.bUsedPress = true;
	Action.bNeedsNewPress = false;
	Action.StoppedBy = nullptr;
	if (Start == EStart::Now)
	{
		Run(Action);
	}
	return true;
}

void UModularWeaponComponent::HandlePressed(UModularWeaponAction& Action)
{
	// Once an attack is over, a press is for the next one, which has to be allowed as if it started anew. It can still go on by itself later.
	const bool bIsRunning = Action.Phase == EModularActionPhase::Running;
	const UModularWeaponAction_Attack* Attack = bIsRunning ? Cast<UModularWeaponAction_Attack>(&Action) : nullptr;
	const bool bIsRefused = Attack && Attack->IsOver() && !MayAttackAgain(*Attack);

	Action.PressTime = GetTime();
	Action.bReleased = false;
	Action.bUsedPress = !bIsRefused;
	Action.bStartedWithoutPress = false;
	Action.bNeedsNewPress = false;
	Action.StoppedBy = nullptr;
	if (bIsRunning && !bIsRefused)
	{
		Action.OnPressed();
	}
}

void UModularWeaponComponent::HandleReleased(UModularWeaponAction& Action)
{
	if (Action.bReleased)
	{
		return;
	}
	Action.bReleased = true;
	if (Action.Phase == EModularActionPhase::Running)
	{
		Action.OnReleased();
	}
}

void UModularWeaponComponent::HandleEnded(UModularWeaponAction& Action, bool bInterrupted, TFunctionRef<void()> EndAbility)
{
	if (Action.Phase == EModularActionPhase::Idle)
	{
		// Its ability ran, and the action never did.
		EndAbility();
		return;
	}
	if (Action.Phase == EModularActionPhase::Ending)
	{
		return;
	}

	const bool bHadStarted = Action.Phase == EModularActionPhase::Running;
	const bool bWasTold = Action.IsRunning();
	Action.Phase = EModularActionPhase::Ending;

	// Whoever hears of this can stop other actions, for a reason of its own.
	const FStop Stop = CurrentStop;
	const TGuardValue<FStop> StopGuard(CurrentStop, FStop());
	if (bInterrupted)
	{
		HoldBack(Action, Stop);
	}

	UModularWeapon& Weapon = *Action.GetWeapon();
	const FGameplayTagContainer GivenTags = Action.GivenTags;
	Action.GivenTags.Reset();
	{
		// When its weapon goes meanwhile, its ability goes after this, as Unreal still needs it. An ability system that's gone took its tags along.
		TOptional<FScopedAbilityListLock> Lock;
		if (UAbilitySystemComponent* User = GetAbilitySystem())
		{
			// All of them at once, so whoever hears of one finds none of the others anymore.
			Lock.Emplace(*User);
			User->RemoveLooseGameplayTags(GivenTags);
		}
		if (bInterrupted)
		{
			FindPlayback(Weapon).Stop(Action);
		}
		else
		{
			FindPlayback(Weapon).LetGo(Action);
		}
		EndAbility();
	}

	if (bHadStarted)
	{
		Action.OnEnded(bInterrupted);
	}
	Action.Phase = EModularActionPhase::Idle;
	if (bWasTold)
	{
		OnActionEnded.Broadcast(this, &Weapon, Action.Tag, bInterrupted);
	}
}

void UModularWeaponComponent::HandleAnyActivated(UGameplayAbility* Ability)
{
	AnnouncedAbilities.RemoveAll([](const TWeakObjectPtr<UGameplayAbility>& Announced) { return !IsStillStarting(Announced.Get()); });
	if (!Ability || !Ability->IsInstantiated())
	{
		// Nothing can tell how long one runs that has no object of its own.
		return;
	}
	AnnouncedAbilities.Add(Ability);

	UModularWeaponAction* Action = FindCustomAction(Ability);
	if (Action && Action->Phase == EModularActionPhase::Idle)
	{
		++Action->StartCount;
		Action->Phase = EModularActionPhase::Waiting;
		Action->PressTime = GetTime();
		Begin(*Action);
	}
}

void UModularWeaponComponent::HandleAnyEnded(const FAbilityEndedData& EndedData)
{
	UModularWeaponAction* Action = FindCustomAction(EndedData.AbilityThatEnded);
	const FGameplayAbilitySpec* Spec = Action ? AbilitySystem->FindAbilitySpecFromHandle(EndedData.AbilitySpecHandle) : nullptr;
	if (!Action || (Spec && Spec->IsActive()))
	{
		// When Unreal makes it anew for each start, the action runs until the last one has ended.
		return;
	}

	// Unreal doesn't call it canceled when the ability is taken away with its weapon.
	const bool bInterrupted = EndedData.bWasCancelled || Action->GetWeapon()->State != EModularWeaponState::Ready;
	const TGuardValue<const UModularWeaponAction*> EndingGuard(EndingCustomAction, Action);
	HandleEnded(*Action, bInterrupted, []() {});
}

UModularWeaponAction* UModularWeaponComponent::FindCustomAction(const UGameplayAbility* Ability) const
{
	UModularWeaponAction* Action = Ability && Ability->IsInstantiated() ? Cast<UModularWeaponAction_CustomAbility>(Ability->GetCurrentSourceObject()) : nullptr;
	return Action && Action->GetWeaponComponent() == this ? Action : nullptr;
}

void UModularWeaponComponent::TickActions(float DeltaTime)
{
	// What an attack still does goes on before all of them, such as its swing, or its last frame would be lost when what waited takes its turn.
	for (UModularWeaponAction* Action : GatherActions())
	{
		if (UModularWeaponAction_Attack* Attack = Cast<UModularWeaponAction_Attack>(Action))
		{
			Attack->TickDelivery(DeltaTime);
		}
	}

	// Then what waits comes first, or an attack that's held would go off again each time a reload could take its turn.
	TArray<UModularWeaponAction*> Actions = GatherActions();
	Actions.StableSort([](const UModularWeaponAction& Left, const UModularWeaponAction& Right)
	{
		return Left.Phase == EModularActionPhase::Waiting && Right.Phase != EModularActionPhase::Waiting;
	});
	for (UModularWeaponAction* Action : Actions)
	{
		TickAction(*Action, DeltaTime);
	}

	// The spread and the view come back also once the attack has ended.
	for (UModularWeaponAction* Action : GatherActions())
	{
		UModularWeaponAction_Attack* Attack = Cast<UModularWeaponAction_Attack>(Action);
		if (Attack && Attack->GetWeapon()->State != EModularWeaponState::PutAway)
		{
			Attack->TickSpread();
			if (Attack->Recoil)
			{
				Attack->Recoil->OnTick(DeltaTime);
			}
		}
	}

	// What an attack used up goes once that has ended.
	for (UModularWeapon* Weapon : GetWeapons())
	{
		const bool bAttacks = Weapon->Actions.ContainsByPredicate([](const UModularWeaponAction* Action)
		{
			return Action->IsRunning() && Action->IsA<UModularWeaponAction_Attack>();
		});
		if (Weapon->IsUsedUp() && !bAttacks && Weapons.Contains(Weapon))
		{
			UnequipWeapon(Weapon);
		}
	}
}

void UModularWeaponComponent::TickAction(UModularWeaponAction& Action, float DeltaTime)
{
	const bool bIsHeld = IsHeld(Action);
	if (!bIsHeld)
	{
		Action.bNeedsNewPress = false;
		Action.bUsedPress = false;
		Action.StoppedBy = nullptr;
		if (!Action.bReleased && !Action.StaysOnWithoutInput() && !IsCustomAbility(Action))
		{
			// Its input was taken away, such as by a menu. A drawn bow is lowered then, and doesn't shoot.
			Cancel(Action, EStopReason::Canceled);
		}
	}

	switch (Action.Phase)
	{
	case EModularActionPhase::Idle:
		if (Action.bPressWaits)
		{
			Press(Action);
			if (!bIsHeld)
			{
				Release(Action);
			}
		}
		else if (bIsHeld && Action.StartsWhileHeld() && MayGoOn(Action))
		{
			const TGuardValue<const UModularWeaponAction*> GoingOnGuard(GoingOn, &Action);
			if (CanActivate(Action))
			{
				AbilitySystem->TryActivateAbility(Action.AbilityHandle);
			}
		}
		break;

	case EModularActionPhase::Waiting:
	{
		const EStart Start = FindStart(Action);
		if (Start == EStart::Now)
		{
			Run(Action);
		}
		else if (Start == EStart::No)
		{
			Finish(Action);
		}
		break;
	}

	case EModularActionPhase::Running:
		Action.OnTick(DeltaTime);
		break;

	default:
		break;
	}
}
