#include "Actions/ModularWeaponAction.h"

#include "Abilities/GameplayAbility.h"
#include "AbilitySystemComponent.h"
#include "Perception/AISense_Hearing.h"

#include "Animation/ModularWeaponPlayback.h"
#include "ModularDamageLibrary.h"
#include "ModularWeapon.h"
#include "ModularWeaponComponent.h"
#include "ModularWeaponCues.h"
#include "ModularWeaponDefinition.h"
#include "ModularWeaponHits.h"
#include "ModularWeaponRules.h"
#include "ModularWeaponsTags.h"
#include "Parts/ModularWeaponCost.h"
#include "Parts/ModularWeaponDelivery.h"
#include "Parts/ModularWeaponRecoil.h"
#include "Parts/ModularWeaponTrigger.h"


bool UModularWeaponAction::CanStart_Implementation() const
{
	return true;
}

void UModularWeaponAction::OnStarted_Implementation()
{
}

void UModularWeaponAction::OnPressed_Implementation()
{
}

void UModularWeaponAction::OnReleased_Implementation()
{
}

void UModularWeaponAction::OnTick_Implementation(float DeltaSeconds)
{
}

void UModularWeaponAction::OnEnded_Implementation(bool bInterrupted)
{
}

void UModularWeaponAction::OnWeaponMoment_Implementation()
{
}

void UModularWeaponAction::OnAnimationEnded_Implementation(bool bInterrupted)
{
}

void UModularWeaponAction::Finish()
{
	if (IsRunning())
	{
		GetWeaponComponent()->Finish(*this);
	}
}

void UModularWeaponAction::PlayWeaponAnimation(const FModularWeaponAnimation& WeaponAnimation)
{
	PlayAnimation(WeaponAnimation);
}

bool UModularWeaponAction::PlayAnimation(const FModularWeaponAnimation& WeaponAnimation, float SpeedMultiplier, const TDelegate<int32()>& CountRounds)
{
	// An action of the asset itself has no weapon.
	UModularWeapon* Weapon = GetWeapon();
	if (!Weapon || Weapon->GetState() != EModularWeaponState::Ready)
	{
		return false;
	}

	FModularWeaponPlaybackEvents Events;
	Events.OnMoment.BindUObject(this, &ThisClass::HandleMoment);
	Events.OnEnded.BindUObject(this, &ThisClass::HandleAnimationEnded);
	Events.CountRounds = CountRounds;
	return UModularWeaponComponent::FindPlayback(*Weapon).Play(*Weapon, WeaponAnimation, SpeedMultiplier, *this, Events);
}

double UModularWeaponAction::GetAnimationEndTime() const
{
	return UModularWeaponComponent::FindPlayback(*GetWeapon()).GetEndTime(*this);
}

void UModularWeaponAction::CutShort()
{
	if (IsRunning())
	{
		GetWeaponComponent()->Cancel(*this, UModularWeaponComponent::EStopReason::Canceled);
	}
}

bool UModularWeaponAction::StartOther(UModularWeaponAction& Other) const
{
	UModularWeaponComponent* Component = GetWeaponComponent();
	const TGuardValue<const UModularWeaponAction*> Asking(Component->AskedFor, &Other);
	return Component->Press(Other);
}

void UModularWeaponAction::GiveTag(FGameplayTag GivenTag)
{
	UAbilitySystemComponent* User = GetWeaponComponent()->GetAbilitySystem();
	if (User && GivenTag.IsValid() && !GivenTags.HasTagExact(GivenTag))
	{
		// Noted first, as whoever hears of the tag can end the action, which takes it away again.
		GivenTags.AddTag(GivenTag);
		User->AddLooseGameplayTag(GivenTag);
	}
}

bool UModularWeaponAction::IsRunning() const
{
	return Phase == EModularActionPhase::Starting || Phase == EModularActionPhase::Running;
}

bool UModularWeaponAction::MeetsUserRequirements() const
{
	const UModularWeaponComponent* Component = GetWeaponComponent();
	const UAbilitySystemComponent* User = Component ? Component->GetAbilitySystem() : nullptr;
	if (!User || UserRequirements.IsEmpty())
	{
		return User != nullptr;
	}

	FGameplayTagContainer UserTags = User->GetOwnedGameplayTags();
	for (const FGameplayTag& GivenTag : GivenTags)
	{
		if (User->GetTagCount(GivenTag) <= 1)
		{
			UserTags.RemoveTag(GivenTag);
		}
	}
	return UserRequirements.RequirementsMet(UserTags);
}

void UModularWeaponAction::HandleMoment()
{
	if (Phase == EModularActionPhase::Running)
	{
		OnWeaponMoment();
	}
}

void UModularWeaponAction::HandleAnimationEnded(bool bInterrupted)
{
	if (Phase == EModularActionPhase::Running)
	{
		OnAnimationEnded(bInterrupted);
	}
}


UModularWeaponAction_Attack::UModularWeaponAction_Attack()
{
	Tag = ModularWeaponsTags::Weapon_Action_Attack;
}

bool UModularWeaponAction_Attack::CanStart_Implementation() const
{
	return Trigger != nullptr;
}

void UModularWeaponAction_Attack::OnStarted_Implementation()
{
	PressTrigger(!StartedWithoutPress());
}

void UModularWeaponAction_Attack::OnPressed_Implementation()
{
	PressTrigger(true);
}

void UModularWeaponAction_Attack::OnReleased_Implementation()
{
	if (!bTriggerFinished)
	{
		Trigger->OnReleased();
	}
}

void UModularWeaponAction_Attack::OnTick_Implementation(float DeltaSeconds)
{
	if (PendingAttack.IsSet() && Delivery)
	{
		Delivery->Prepare();
	}

	// Once the user doesn't meet its User Requirements anymore, nothing more goes off. Held on, it starts again by itself when they do. A burst goes
	// on to its end, and a press that came early waits for them as long as it can.
	const bool bGoesOnWithoutThem = bTriggerFinished || Trigger->IsInBurst() || Trigger->GetEarlyPressTime() > 0.0f;
	if (!bGoesOnWithoutThem && !MeetsUserRequirements())
	{
		StopTrigger();
	}
	if (!bTriggerFinished)
	{
		Trigger->OnTick(DeltaSeconds);
	}

	// Only here and never as it starts, so an AI that attacks again whenever its attack has ended does that once a frame.
	if (IsRunning() && IsOver() && !bAnimationPlays && IsDue())
	{
		Finish();
	}
}

void UModularWeaponAction_Attack::OnEnded_Implementation(bool bInterrupted)
{
	CallOffPending();
	bAnimationPlays = false;
	bEmptyAnimationPlays = false;
	StopTrigger();
	StopDelivery();
}

void UModularWeaponAction_Attack::OnWeaponMoment_Implementation()
{
	if (PendingAttack.IsSet())
	{
		GoOff(*PendingAttack);
	}
}

void UModularWeaponAction_Attack::OnAnimationEnded_Implementation(bool bInterrupted)
{
	const bool bWasEmptyAnimation = bEmptyAnimationPlays;
	bAnimationPlays = false;
	bEmptyAnimationPlays = false;
	if (bInterrupted)
	{
		CallOffPending();
	}
	else if (bWasEmptyAnimation && bReloadWhenEmpty)
	{
		ReloadMagazine();
	}
}

bool UModularWeaponAction_Attack::StartsWhileHeld() const
{
	return Trigger && Trigger->StartsWhileHeld();
}

bool UModularWeaponAction_Attack::IsDue() const
{
	return !PendingAttack.IsSet() && ModularWeaponRules::IsDue(GetTime(), NextAttackTime);
}

double UModularWeaponAction_Attack::GetDueTime() const
{
	const UModularWeaponComponent* Component = GetWeaponComponent();
	return Component ? ModularWeaponRules::GetAttackTime(Component->GetTime(), Component->GetLastFrameTime(), NextAttackTime) : NextAttackTime;
}

bool UModularWeaponAction_Attack::IsInTime(double PressedAt) const
{
	// Without an Early Press Time, a press counts as it comes or not at all.
	const UModularWeaponComponent* Component = GetWeaponComponent();
	const float EarlyPressTime = Trigger ? Trigger->GetEarlyPressTime() : 0.0f;
	return Component && EarlyPressTime > 0.0f && ModularWeaponRules::IsPressInTime(PressedAt, NextAttackTime, Component->GetLastFrameTime(), EarlyPressTime);
}

bool UModularWeaponAction_Attack::IsBetweenAttacks() const
{
	if (PendingAttack.IsSet() || (Trigger && Trigger->IsInBurst()))
	{
		return false;
	}
	if (!Trigger || AttackCount == 0)
	{
		return true;
	}

	// Not when the next one is due, as that can be later, such as after a burst.
	return ModularWeaponRules::IsDue(GetTime(), LastAttackTime + ModularWeaponRules::GetInterval(Trigger->TimeBetweenAttacks, GetNumber(Trigger->AttackSpeed)));
}

bool UModularWeaponAction_Attack::IsOver() const
{
	return bTriggerFinished && !PendingAttack.IsSet();
}

void UModularWeaponAction_Attack::TickDelivery(float DeltaSeconds)
{
	if (bDelivers)
	{
		Delivery->OnTick(DeltaSeconds);
	}
}

bool UModularWeaponAction_Attack::CanPayCosts() const
{
	const UModularWeapon* Weapon = GetWeapon();
	return Weapon && !Weapon->IsUsedUp() && !Costs.ContainsByPredicate([](const UModularWeaponCost* Cost) { return Cost && !Cost->CanPay(); });
}

bool UModularWeaponAction_Attack::CanGoOff() const
{
	return !bTriggerFinished && IsRunning() && IsDue() && (Trigger->IsInBurst() || MeetsUserRequirements());
}

bool UModularWeaponAction_Attack::AttackOnce(float Strength, double ReadyTime)
{
	if (!CanGoOff())
	{
		return false;
	}
	if (!CanPayCosts())
	{
		HandleEmpty();
		return false;
	}

	// The last one's Delivery stops first. That can be the game's own code, so look again whether it can still start.
	StopDelivery();
	if (!CanGoOff())
	{
		return false;
	}

	const UModularWeaponComponent& Component = *GetWeaponComponent();
	const float AttackSpeed = GetNumber(Trigger->AttackSpeed);
	LastAttackTime = ModularWeaponRules::GetAttackTime(Component.GetTime(), Component.GetLastFrameTime(), FMath::Max(NextAttackTime, ReadyTime));
	NextAttackTime = ModularWeaponRules::GetNextAttackTime(Component.GetTime(), LastAttackTime, ModularWeaponRules::GetInterval(Trigger->TimeBetweenAttacks, AttackSpeed));
	PendingAttack = FMath::Max(ModularWeaponRules::MakeSafe(Strength), 0.0f);
	bAnimationPlays = true;
	bEmptyAnimationPlays = false;
	if (Delivery)
	{
		Delivery->Prepare();
	}

	// An animation that takes no time reaches its Weapon Moment and ends in here.
	const int32 ThisAttack = ++AttackCount;
	const bool bHasMoment = PlayAnimation(Animation, AttackSpeed);
	if (!bHasMoment && AttackCount == ThisAttack && PendingAttack.IsSet())
	{
		GoOff(*PendingAttack);
	}
	return true;
}

void UModularWeaponAction_Attack::FinishTrigger()
{
	if (IsRunning())
	{
		StopTrigger();
	}
}

void UModularWeaponAction_Attack::HandleEmpty()
{
	if (!IsRunning())
	{
		return;
	}

	// A weapon that was used up by its last attack goes away on its own, without a click.
	StopTrigger();
	UModularWeapon* Weapon = GetWeapon();
	if (Weapon->IsUsedUp())
	{
		return;
	}

	// Whoever hears of it can press the attack again, reload themselves, or take the weapon away.
	UModularWeaponComponent* Component = GetWeaponComponent();
	const int32 ThisPress = PressCount;
	const auto GoesOn = [this, Component, ThisPress]() { return IsValid(Component) && IsRunning() && PressCount == ThisPress; };
	if (!bWasEmpty)
	{
		bWasEmpty = true;
		{
			const TGuardValue<bool> Telling(bTellsEmpty, true);
			Component->OnEmpty.Broadcast(Component, Weapon, Tag);
			if (IsValid(Component))
			{
				PlayCue(Cues.Empty);
			}
		}
		if (EmptyAnimation.IsSet() && GoesOn())
		{
			// The reload comes once it has ended. The next press counts from then on, or a little before that, as after an attack.
			bAnimationPlays = true;
			bEmptyAnimationPlays = true;
			PlayAnimation(EmptyAnimation);
			NextAttackTime = FMath::Max(NextAttackTime, GetAnimationEndTime());
			return;
		}
	}
	if (bReloadWhenEmpty && GoesOn())
	{
		ReloadMagazine();
	}
}

void UModularWeaponAction_Attack::SetTimeAfterLastAttack(double Seconds)
{
	NextAttackTime = ModularWeaponRules::GetNextAttackTime(GetTime(), LastAttackTime, Seconds);
}

void UModularWeaponAction_Attack::SetCharging(bool bCharges)
{
	if (bCharging != bCharges)
	{
		bCharging = bCharges;
		SetLastingCue(Cues.Charge, bCharges);
	}
}

double UModularWeaponAction_Attack::GetAttackTime() const
{
	const UModularWeaponComponent* Component = GetWeaponComponent();
	return Component ? ModularWeaponRules::GetAttackTime(Component->GetTime(), Component->GetLastFrameTime(), LastAttackTime) : LastAttackTime;
}

float UModularWeaponAction_Attack::GetSpread() const
{
	return GetSpreadAt(GetTime());
}

float UModularWeaponAction_Attack::GetFocus() const
{
	return ModularWeaponRules::GetFocus(GetAddedSpreadAt(GetTime()), GetMaxAddedSpread());
}

void UModularWeaponAction_Attack::TickSpread()
{
	UpdateSpreadChange(GetTime());
}

void UModularWeaponAction_Attack::LandHits(const FModularAttack& Attack, const TArray<FHitResult>& HitResults)
{
	const UModularWeapon* Weapon = GetWeapon();
	if (!Weapon)
	{
		return;
	}

	// The Hit cue plays on walls too, but not on someone none of the Hit Effects is for, such as a friend in an area for enemies. That's found out
	// before the first hit, as whoever hears of one can remove the user, and with them who is a friend.
	const FGameplayTag HitCue = Cues.Hit;
	TArray<FHitResult> Marks;
	for (const FHitResult& HitResult : HitResults)
	{
		const AActor* Actor = HitResult.GetActor();
		const bool bIsForThem = !UModularDamageLibrary::CanBeHit(Actor) || ModularWeaponHits::AreFor(HitEffects, Weapon->GetUser(), *Actor);
		if ((Actor || HitResult.bBlockingHit) && bIsForThem)
		{
			Marks.Add(HitResult);
		}
	}

	ModularWeaponHits::Land(*Weapon, HitResults, HitEffects, Attack.Strength, [this](const FModularHit& Hit) { HandleHit(Hit); });
	for (const FHitResult& Mark : Marks)
	{
		ModularWeaponCues::PlayHit(*Weapon, HitCue, Mark);
	}
}

void UModularWeaponAction_Attack::HandleHit(const FModularHit& Hit)
{
	ModularWeaponHits::Tell(GetWeapon(), Hit);

	// Whoever heard of it can have removed the user.
	const UModularWeaponComponent* Component = GetWeaponComponent();
	for (UModularWeaponCost* Cost : Costs)
	{
		if (Cost && IsValid(Component))
		{
			Cost->OnHit(Hit);
		}
	}
}

void UModularWeaponAction_Attack::PressTrigger(bool bIsNewPress)
{
	++PressCount;
	if (bIsNewPress && !bTellsEmpty)
	{
		bWasEmpty = false;
	}

	bTriggerFinished = Trigger == nullptr;
	if (Trigger)
	{
		Trigger->OnPressed();
	}
}

void UModularWeaponAction_Attack::StopTrigger()
{
	bTriggerFinished = true;
	if (Trigger)
	{
		Trigger->Reset();
	}
	SetCharging(false);
	SetLoopCue(false);
}

void UModularWeaponAction_Attack::GoOff(float Strength)
{
	if (!CanPayCosts())
	{
		CallOffPending();
		HandleEmpty();
		return;
	}
	PendingAttack.Reset();

	// From the first cost on, each line can run the game's own code. It can take the weapon away, and the attack still goes off, as it's paid for.
	// Once the user is gone, nothing more happens.
	UModularWeapon* Weapon = GetWeapon();
	UModularWeaponComponent* Component = GetWeaponComponent();
	const int32 ThisAttack = AttackCount;
	const double AttackTime = GetAttackTime();
	NextAttackTime = FMath::Max(NextAttackTime, AttackTime);
	for (UModularWeaponCost* Cost : Costs)
	{
		if (Cost && IsValid(Component))
		{
			Cost->Pay();
		}
	}
	if (!IsValid(Component))
	{
		if (Delivery)
		{
			Delivery->CallOff();
		}
		return;
	}

	FModularAttack Attack;
	Attack.Weapon = Weapon;
	Attack.Action = this;
	Attack.Strength = Strength;
	Component->FindAim(Attack.AimStart, Attack.AimDirection);
	Attack.Spread = GetSpreadAt(AttackTime);
	Component->OnAttack.Broadcast(Component, Weapon, Attack);
	if (IsValid(Component))
	{
		PlayCue(Cues.Use);
	}
	if (IsRunning() && !bTriggerFinished)
	{
		SetLoopCue(true);
	}

	if (Delivery && !IsValid(Component))
	{
		Delivery->CallOff();
	}
	else if (Delivery)
	{
		Delivery->Deliver(Attack);

		// A hit can end the attack, or start the next one, and the Delivery belongs to that one then.
		if (AttackCount == ThisAttack)
		{
			bDelivers = IsRunning();
			if (!bDelivers)
			{
				Delivery->Stop();
			}
		}
	}
	if (Recoil && IsValid(Component))
	{
		Recoil->Kick(Attack);
	}
	if (IsValid(Component))
	{
		AddedSpread = FMath::Clamp(GetAddedSpreadAt(AttackTime) + GetNumber(Spread.AddedPerAttack), 0.0f, GetMaxAddedSpread());
		AddedSpreadTime = AttackTime;
		SpreadRecoveryTime = AttackTime + Spread.RecoveryDelay;
		UpdateSpreadChange(AttackTime);
		MakeNoise();
	}
}

void UModularWeaponAction_Attack::CallOffPending()
{
	if (PendingAttack.IsSet())
	{
		PendingAttack.Reset();
		if (Delivery)
		{
			Delivery->CallOff();
		}
	}
}

void UModularWeaponAction_Attack::StopDelivery()
{
	if (bDelivers)
	{
		bDelivers = false;
		Delivery->Stop();
	}
}

void UModularWeaponAction_Attack::SetLoopCue(bool bPlays)
{
	if (bLoopCuePlays != bPlays)
	{
		bLoopCuePlays = bPlays;
		SetLastingCue(Cues.Loop, bPlays);
	}
}

void UModularWeaponAction_Attack::PlayCue(FGameplayTag Cue) const
{
	ModularWeaponCues::Play(*GetWeapon(), Cue, ModularWeaponCues::MakeParameters(*GetWeapon(), GetMuzzleSocket()));
}

void UModularWeaponAction_Attack::SetLastingCue(FGameplayTag Cue, bool bPlays) const
{
	const FGameplayCueParameters Parameters = ModularWeaponCues::MakeParameters(*GetWeapon(), GetMuzzleSocket());
	if (bPlays)
	{
		ModularWeaponCues::Start(*GetWeapon(), Cue, Parameters);
	}
	else
	{
		ModularWeaponCues::End(*GetWeapon(), Cue, Parameters);
	}
}

void UModularWeaponAction_Attack::MakeNoise() const
{
	AActor* User = GetUser();
	const float Loudness = GetNumber(Noise.Loudness);
	if (User && Loudness > 0.0f)
	{
		UAISense_Hearing::ReportNoiseEvent(User, User->GetActorLocation(), Loudness, User, FMath::Max(GetNumber(Noise.Range), 0.0f), Tag.GetTagName());
	}
}

void UModularWeaponAction_Attack::ReloadMagazine()
{
	// A copy, as a start runs the game's own code.
	const TArray<TObjectPtr<UModularWeaponAction>> Others = GetWeapon()->GetActions();
	for (const UModularWeaponCost* Cost : Costs)
	{
		const UModularWeaponCost_Ammo* Ammo = Cast<UModularWeaponCost_Ammo>(Cost);
		if (!Ammo || Ammo->From != EModularAmmoSource::Magazine || Ammo->CanPay())
		{
			continue;
		}

		const FModularWeaponMagazine* Magazine = GetWeapon()->GetDefinition()->FindMagazine(Ammo->Magazine);
		for (UModularWeaponAction* Other : Others)
		{
			UModularWeaponAction_Reload* Reload = Cast<UModularWeaponAction_Reload>(Other);
			if (Reload && Magazine && Reload->FindMagazine() == Magazine && StartOther(*Reload))
			{
				return;
			}
		}
	}
}

double UModularWeaponAction_Attack::GetTime() const
{
	const UModularWeaponComponent* Component = GetWeaponComponent();
	return Component ? Component->GetTime() : 0.0;
}

FName UModularWeaponAction_Attack::GetMuzzleSocket() const
{
	return Delivery ? Delivery->GetMuzzleSocket() : NAME_None;
}

float UModularWeaponAction_Attack::GetMaxAddedSpread() const
{
	return FMath::Max(GetNumber(Spread.MaxAdded), 0.0f);
}

float UModularWeaponAction_Attack::GetAddedSpreadAt(double Time) const
{
	const double Seconds = Time - AddedSpreadTime;
	if (!bSpreadRecovers)
	{
		return ModularWeaponRules::GetGrownAfter(AddedSpread, Seconds, SpreadChangePerSecond, GetMaxAddedSpread());
	}
	const float DelayLeft = static_cast<float>(FMath::Max(SpreadRecoveryTime - AddedSpreadTime, 0.0));
	return ModularWeaponRules::GetLeftAfter(AddedSpread, Seconds, DelayLeft, SpreadChangePerSecond);
}

float UModularWeaponAction_Attack::GetSpreadAt(double Time) const
{
	const UModularWeaponComponent* Component = GetWeaponComponent();
	const float Multiplier = Component ? Component->GetTagMultiplier(Spread.Multipliers) : 1.0f;
	return FMath::Max((GetNumber(Spread.Angle) + GetAddedSpreadAt(Time)) * Multiplier, 0.0f);
}

void UModularWeaponAction_Attack::UpdateSpreadChange(double Time)
{
	const UModularWeaponComponent& Component = *GetWeaponComponent();
	const bool bRecovers = Component.MeetsRequirements(Spread.RecoversWhile);
	const float PerSecond = bRecovers ? GetNumber(Spread.RecoveryPerSecond) * Component.GetTagMultiplier(Spread.RecoveryMultipliers) : GetNumber(Spread.GrowthPerSecond);
	if (bSpreadRecovers != bRecovers || SpreadChangePerSecond != PerSecond)
	{
		AddedSpread = GetAddedSpreadAt(Time);
		AddedSpreadTime = Time;
		bSpreadRecovers = bRecovers;
		SpreadChangePerSecond = PerSecond;
	}
}


UModularWeaponAction_Reload::UModularWeaponAction_Reload()
{
	Tag = ModularWeaponsTags::Weapon_Action_Reload;
}

bool UModularWeaponAction_Reload::CanStart_Implementation() const
{
	return CountRoundsToLoad() > 0;
}

void UModularWeaponAction_Reload::OnStarted_Implementation()
{
	TDelegate<int32()> CountRounds;
	if (Style == EModularReloadStyle::OneAtATime)
	{
		CountRounds.BindUObject(this, &ThisClass::CountRoundsToGo);
	}
	bNothingWentIn = false;
	PlayAnimation(Animation, 1.0f, CountRounds);
}

void UModularWeaponAction_Reload::OnWeaponMoment_Implementation()
{
	const int32 Missing = CountRoundsToLoad();
	const int32 Count = Style == EModularReloadStyle::OneAtATime ? FMath::Min(Missing, 1) : Missing;
	if (Count > 0)
	{
		GetWeapon()->LoadRounds(*FindMagazine(), Count);
	}
}

void UModularWeaponAction_Reload::OnAnimationEnded_Implementation(bool bInterrupted)
{
	if (bInterrupted)
	{
		CutShort();
	}
	else
	{
		Finish();
	}
}

const FModularWeaponMagazine* UModularWeaponAction_Reload::FindMagazine() const
{
	const UModularWeapon* Weapon = GetWeapon();
	return Weapon ? Weapon->GetDefinition()->FindMagazine(Magazine) : nullptr;
}

int32 UModularWeaponAction_Reload::CountRoundsToLoad() const
{
	const UModularWeapon* Weapon = GetWeapon();
	const FModularWeaponMagazine* Filled = FindMagazine();
	if (!Filled || !Filled->Rounds.IsValid())
	{
		// Without a name for its rounds, whatever goes in would be lost.
		return 0;
	}
	return ModularWeaponRules::GetRoundsToLoad(Weapon->GetRounds(*Filled), Weapon->GetMagazineSize(*Filled), Weapon->CountSpareAmmo(Filled->Ammo));
}

void UModularWeaponAction_Reload::HandleMoment()
{
	const UModularWeapon* Weapon = GetWeapon();
	const FModularWeaponMagazine* Filled = FindMagazine();
	const int32 RoundsBefore = Filled ? Weapon->GetRounds(*Filled) : 0;
	Super::HandleMoment();
	bNothingWentIn = !Filled || Weapon->GetRounds(*Filled) <= RoundsBefore;
}

int32 UModularWeaponAction_Reload::CountRoundsToGo() const
{
	return bNothingWentIn ? 0 : CountRoundsToLoad();
}


UModularWeaponAction_Aim::UModularWeaponAction_Aim()
{
	Tag = ModularWeaponsTags::Weapon_Action_Aim;
}

void UModularWeaponAction_Aim::OnStarted_Implementation()
{
	AimedTime = GetWeaponComponent()->GetTime() + GetRaiseSeconds();
	UpdateAimed();
}

void UModularWeaponAction_Aim::OnPressed_Implementation()
{
	if (IsToggled())
	{
		Finish();
	}
}

void UModularWeaponAction_Aim::OnReleased_Implementation()
{
	if (!IsToggled())
	{
		Finish();
	}
}

void UModularWeaponAction_Aim::OnTick_Implementation(float DeltaSeconds)
{
	UpdateAimed();
}

float UModularWeaponAction_Aim::GetRaiseSeconds() const
{
	return FMath::Max(GetNumber(RaiseTime), 0.0f);
}

bool UModularWeaponAction_Aim::IsToggled() const
{
	const UModularWeaponComponent* Component = GetWeaponComponent();
	return Component && Component->TogglesAim();
}

void UModularWeaponAction_Aim::UpdateAimed()
{
	if (ModularWeaponRules::IsDue(GetWeaponComponent()->GetTime(), AimedTime))
	{
		GiveTag(ModularWeaponsTags::Weapon_State_Aimed);
	}
}


#if WITH_EDITOR
bool UModularWeaponAction_Attack::UsesSpread() const
{
	return Delivery && Delivery->UsesSpread();
}
#endif
