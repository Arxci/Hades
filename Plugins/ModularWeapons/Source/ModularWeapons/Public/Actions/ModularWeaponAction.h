#pragma once

#include "CoreMinimal.h"

#include "GameplayAbilitySpecHandle.h"
#include "GameplayEffectTypes.h"
#include "GameplayTagContainer.h"
#include "UObject/SoftObjectPtr.h"

#include "ModularAttackTypes.h"
#include "ModularWeaponTypes.h"
#include "Parts/ModularWeaponPart.h"

#include "ModularWeaponAction.generated.h"

class UGameplayAbility;
class UModularWeaponCost;
class UModularWeaponDelivery;
class UModularWeaponRecoil;
class UModularWeaponTrigger;


/** Where an action is between one start and the next. Only the Weapon Component changes it. */
enum class EModularActionPhase : uint8
{
	Idle,

	/** Its ability runs already, and it waits to start. Nobody was told yet. */
	Waiting,

	/** On Action Started is told, and On Started comes next. */
	Starting,

	Running,

	/** Its ability ends, and On Ended runs. It can't start again before that's over. */
	Ending
};


/**
 * Something to do with a weapon, such as an attack, a reload or aiming. It can start once the weapon is out, and ends when the weapon is put
 * away.
 * It's an ability on the user while it runs. To stop it from an ability of the game's own, such as a stagger, put Weapon.Action in that
 * ability's Cancel Abilities With Tag, or Weapon.Action.Attack for attacks alone. Put it in Block Abilities With Tag as well, so none starts before
 * the stagger ends. A Custom Ability goes by its own ability's tags instead.
 * To make your own, such as looking the weapon over, make a child, start from On Started, and call Finish when it's done.
 */
UCLASS(Abstract, Blueprintable)
class MODULARWEAPONS_API UModularWeaponAction : public UModularWeaponPart
{
	GENERATED_BODY()

public:
	/** Whether it can start now, on top of its User Requirements, such as a reload only while rounds are missing. Yes unless overridden. */
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Action", meta = (BlueprintProtected = "true"))
	bool CanStart() const;

	/** It starts: its input was pressed, or Start Action was called. */
	UFUNCTION(BlueprintNativeEvent, Category = "Action")
	void OnStarted();

	/** Its input was pressed again while it runs. */
	UFUNCTION(BlueprintNativeEvent, Category = "Action")
	void OnPressed();

	/** Its input was let go while it runs, or Stop Action was called. */
	UFUNCTION(BlueprintNativeEvent, Category = "Action")
	void OnReleased();

	/** Each frame while it runs. */
	UFUNCTION(BlueprintNativeEvent, Category = "Action")
	void OnTick(float DeltaSeconds);

	/** It ended. Interrupted, something else cut it short, such as a stagger, or the weapon being put away. */
	UFUNCTION(BlueprintNativeEvent, Category = "Action")
	void OnEnded(bool bInterrupted);

	/**
	 * What Play Weapon Animation plays reached its Weapon Moment notify, such as for a door to break as it's kicked. Without that notify, it comes
	 * as the animation ends.
	 */
	UFUNCTION(BlueprintNativeEvent, Category = "Action")
	void OnWeaponMoment();

	/** What Play Weapon Animation plays ended. */
	UFUNCTION(BlueprintNativeEvent, Category = "Action")
	void OnAnimationEnded(bool bInterrupted);

	/** Ends it. */
	UFUNCTION(BlueprintCallable, Category = "Action")
	void Finish();

	/** Plays an animation on the user and the weapon, instead of one that still plays. */
	UFUNCTION(BlueprintCallable, Category = "Action")
	void PlayWeaponAnimation(const FModularWeaponAnimation& WeaponAnimation);

	/** Whether it runs now. */
	UFUNCTION(BlueprintPure, Category = "Action")
	bool IsRunning() const;

#if WITH_EDITOR
	virtual void Validate(FDataValidationContext& Context) const override;
#endif

	/**
	 * Names the action, such as Weapon.Action.Attack. The user has this tag while it runs, for what goes by it, such as an anim layer, or an
	 * ability that can't start meanwhile.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Action", meta = (Categories = "Weapon.Action"))
	FGameplayTag Tag;

	/** The input that starts it, such as Input.Fire. Empty leaves it to Start Action, such as for an enemy. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Action")
	FGameplayTag InputTag;

	/**
	 * Tags the user must have or must not have for it to start, such as not while exhausted. An attack that goes on while it's held also ends without
	 * them, and starts again once they are back.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Action", meta = (EditCondition = "HasOwnRules()", EditConditionHides))
	FGameplayTagRequirements UserRequirements;

	/**
	 * Abilities and other weapon actions of the user with one of these tags stop when it starts, such as Ability.Run, or Weapon.Action.Aim for a
	 * reload that lowers the sights.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Action", meta = (EditCondition = "HasOwnRules()", EditConditionHides))
	FGameplayTagContainer StopsAbilities;

	// For C++.
	/** Whether only one of its kind runs at a time, for a weapon and what's attached to it together: an attack or a reload. */
	virtual bool TakesTurns() const { return false; }

	/** Whether it starts by itself as soon as it can for as long as its input is held, such as automatic fire once the weapon's Draw has ended. */
	virtual bool StartsWhileHeld() const { return false; }

	/** Whether it goes on when its input is taken away without being let go, such as by a menu. A toggled Aim does. */
	virtual bool StaysOnWithoutInput() const { return false; }

	/** Whether the user meets its User Requirements now. What they only have from the action itself doesn't count, as it isn't there when it starts. */
	bool MeetsUserRequirements() const;

	/** Whether it may start now, by its User Requirements and by its own rules. */
	bool IsAllowed() const { return MeetsUserRequirements() && CanStart(); }

protected:
#if WITH_EDITOR
	/** Whether User Requirements and Stops Abilities count, to show them. */
	UFUNCTION()
	virtual bool HasOwnRules() const { return true; }
#endif

	/**
	 * Play Weapon Animation, for C++. Returns whether a Weapon Moment lies ahead in it.
	 * @param SpeedMultiplier Multiplies its own Speed, such as by an Attack Speed.
	 * @param CountRounds The rounds still to go, for one round at a time: it plays its Loop section once for each. Unbound plays it all once.
	 */
	bool PlayAnimation(const FModularWeaponAnimation& WeaponAnimation, float SpeedMultiplier = 1.0f, const TDelegate<int32()>& CountRounds = TDelegate<int32()>());

	/** When what it plays ends, by the Weapon Component's Get Time, as far as that can be told now. It's now when nothing plays for it. */
	double GetAnimationEndTime() const;

	/** Ends it as interrupted, such as a reload whose animation gave way to another one. */
	void CutShort();

	/** Gives the user another tag until the action ends, besides its own Tag. */
	void GiveTag(FGameplayTag GivenTag);

	/** Starts another action of the same weapon, such as the reload of an attack that ran dry. Returns whether it started, or waits to. */
	bool StartOther(UModularWeaponAction& Other) const;

	/** Whether it goes on with a press that started it before, as its input is still held, and wasn't pressed anew. */
	bool StartedWithoutPress() const { return bStartedWithoutPress; }

	/** When it was pressed, by the Weapon Component's Get Time. */
	double GetPressTime() const { return PressTime; }

	/** What it plays reached a Weapon Moment. That only counts while the action runs. */
	virtual void HandleMoment();

private:
	friend class UModularWeaponComponent;

	/** What it plays ended. That only counts while the action runs, too. */
	void HandleAnimationEnded(bool bInterrupted);

	bool IsWaitingOrRunning() const { return Phase == EModularActionPhase::Waiting || IsRunning(); }

	/** The ability that runs it on the user, once they have an ability system. */
	FGameplayAbilitySpecHandle AbilityHandle;

	EModularActionPhase Phase = EModularActionPhase::Idle;

	/** Counts its starts, so one stops halfway when whoever hears of it ends the action and starts it again. */
	int32 StartCount = 0;

	/** What the user has from it while it runs: its Tag, and those it gave them besides. */
	FGameplayTagContainer GivenTags;

	/** Its input was let go, or never held. */
	bool bReleased = false;

	/** The press that holds it, or held it last, has started it already. */
	bool bUsedPress = false;
	bool bStartedWithoutPress = false;
	double PressTime = 0.0;

	/** What stopped it, or kept it from starting, while it was held. It goes on by itself once that has ended. */
	TWeakObjectPtr<UGameplayAbility> StoppedBy;

	/** It was stopped for good, or let go while its input is still held. So it doesn't go on by itself before it's pressed again. */
	bool bNeedsNewPress = false;

	/** It was pressed before Unreal gave the user its ability, as another ability was starting. The next frame presses it. */
	bool bPressWaits = false;
};


/**
 * Fires, swings or throws the weapon. Each part decides one thing: Trigger when it goes off, Costs what it uses up, Delivery how it reaches a
 * target, and Hit Effects what happens there. The rest is how it feels, looks and sounds.
 * One attack or reload runs at a time, for a weapon and what's attached to it together. A reload pressed during an attack starts once Time
 * Between Attacks has passed, and cuts short what still plays.
 */
UCLASS(meta = (DisplayName = "Attack"))
class MODULARWEAPONS_API UModularWeaponAction_Attack : public UModularWeaponAction
{
	GENERATED_BODY()

public:
	UModularWeaponAction_Attack();

	virtual bool CanStart_Implementation() const override;
	virtual void OnStarted_Implementation() override;
	virtual void OnPressed_Implementation() override;
	virtual void OnReleased_Implementation() override;
	virtual void OnTick_Implementation(float DeltaSeconds) override;
	virtual void OnEnded_Implementation(bool bInterrupted) override;
	virtual void OnWeaponMoment_Implementation() override;
	virtual void OnAnimationEnded_Implementation(bool bInterrupted) override;
#if WITH_EDITOR
	virtual void Validate(FDataValidationContext& Context) const override;
#endif

	/** When it goes off, such as once for each press, or for as long as it's held. */
	UPROPERTY(EditAnywhere, Instanced, BlueprintReadOnly, Category = "Attack")
	TObjectPtr<UModularWeaponTrigger> Trigger;

	/** What each attack uses up, such as a round. It goes off only when all of them can be paid. Leave it empty for an attack that's free. */
	UPROPERTY(EditAnywhere, Instanced, BlueprintReadOnly, Category = "Attack")
	TArray<TObjectPtr<UModularWeaponCost>> Costs;

	/**
	 * Starts the weapon's Reload when it's pressed without enough rounds, or runs dry while held, if there are any to load. The Empty Animation plays
	 * first.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Attack")
	bool bReloadWhenEmpty = false;

	/** How it reaches its targets, such as a Trace for a bullet, or a Swing for a blade. */
	UPROPERTY(EditAnywhere, Instanced, BlueprintReadOnly, Category = "Attack")
	TObjectPtr<UModularWeaponDelivery> Delivery;

	/**
	 * What it does to whoever it hits, such as damage, and a chance to set them on fire. To give the user something for each hit, such as health,
	 * use the Weapon Component's On Hit.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Attack", meta = (TitleProperty = "Effect"))
	TArray<FModularWeaponHitEffect> HitEffects;

	/** How far its shots stray. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Attack", meta = (EditCondition = "UsesSpread()", EditConditionHides))
	FModularWeaponSpread Spread;

	/** How it moves the user's aim. None leaves it alone. */
	UPROPERTY(EditAnywhere, Instanced, BlueprintReadOnly, Category = "Attack")
	TObjectPtr<UModularWeaponRecoil> Recoil;

	/** What plays for each attack. With a Weapon Moment notify in the User Montage, the attack goes off there, such as a throw as the hand opens. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Attack")
	FModularWeaponAnimation Animation;

	/**
	 * What plays when it's pressed without enough rounds, such as the trigger, and the gun dipping for a moment. It's once for each press, and nothing
	 * else goes off before it has ended, so its Time also limits how fast an empty gun clicks. Without a User Montage, it's the Time that says when it
	 * ends, and not the Motion, so make it as long as that. Leave it empty to play nothing.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Attack")
	FModularWeaponAnimation EmptyAnimation;

	/** What it looks and sounds like. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Attack")
	FModularWeaponCues Cues;

	/** What an AI hears of it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Attack")
	FModularWeaponNoise Noise;

	// For C++, such as its trigger and its delivery.
	virtual bool TakesTurns() const override { return true; }
	virtual bool StartsWhileHeld() const override;

	/** Whether the next one can go off now: Time Between Attacks has passed, and no earlier one still waits for its Weapon Moment. */
	bool IsDue() const;

	/** The time that counts for what begins as soon as the next one is due, such as a charge: now, or a little earlier, within this frame. */
	double GetDueTime() const;

	/** Whether a press that came too early still counts, as the next attack can be due soon enough after it. */
	bool IsInTime(double PressedAt) const;

	/** Whether a reload can take its turn: Time Between Attacks has passed, nothing waits for its Weapon Moment, and no burst is under way. */
	bool IsBetweenAttacks() const;

	/** Whether nothing more goes off before the next press, so another attack can take its turn. What it plays may still go on. */
	bool IsOver() const;

	/** Whether what the last attack plays still goes on, such as for a swing that ends with it. */
	bool IsAnimationPlaying() const { return bAnimationPlays; }

	/** Lets its Delivery go on, such as a swing. The Weapon Component calls it each frame before the actions go on, as one that waited can end this one. */
	void TickDelivery(float DeltaSeconds);

	/** Whether all its costs can be paid now. */
	bool CanPayCosts() const;

	/**
	 * What the trigger's Attack Once and Finish do.
	 * @param ReadyTime When the trigger had what it waited for, such as a full charge, for a rate that doesn't depend on the frame rate.
	 */
	bool AttackOnce(float Strength, double ReadyTime = 0.0);
	void FinishTrigger();

	/**
	 * An attack couldn't be paid, so nothing more goes off: On Empty, the click and the Empty Animation, once for each press, and then the reload if
	 * there is one to do.
	 */
	void HandleEmpty();

	/** Sets how long after the last attack the next one is due, such as the time between two bursts. */
	void SetTimeAfterLastAttack(double Seconds);

	/** It charges from now on, or no longer does, for the Charge cue. */
	void SetCharging(bool bCharges);

	/** How many have started so far. */
	int32 CountAttacks() const { return AttackCount; }

	/** The time for whatever counts from an attack that goes off now, such as heat. It's when it was due, which can be a little earlier than now. */
	double GetAttackTime() const;

	/** How far its shots stray now, in degrees. */
	float GetSpread() const;

	/** How steady the aim is now, from 0 to 1: 1 once nothing is left of what was added to the spread. */
	float GetFocus() const;

	/** Lets what was added to the spread go away, or grow, by the tags the user has now. The Weapon Component calls it each frame. */
	void TickSpread();

	/** Hits everyone among what an attack met, and plays the Hit cue wherever it met something. */
	void LandHits(const FModularAttack& Attack, const TArray<FHitResult>& HitResults);

	/** One of its hits landed on someone, also one that comes late, such as a projectile's once the weapon is away. */
	void HandleHit(const FModularHit& Hit);

protected:
#if WITH_EDITOR
	/** Whether the Delivery goes by Spread, to show it. */
	UFUNCTION()
	bool UsesSpread() const;
#endif

private:
	void PressTrigger(bool bIsNewPress);

	/** Whether the trigger can make it go off now, whether it can be paid or not. */
	bool CanGoOff() const;

	/** Nothing more goes off before the trigger is pressed again. */
	void StopTrigger();

	/** Pays for the attack that was started, and sends it off. */
	void GoOff(float Strength);

	/** The attack that was started never goes off, such as when something cuts it short before its Weapon Moment. */
	void CallOffPending();
	void StopDelivery();
	void SetLoopCue(bool bPlays);

	void PlayCue(FGameplayTag Cue) const;

	/** Begins or ends a cue that lasts. It's this weapon's own, so with two weapons out that have the same one, each stops alone. */
	void SetLastingCue(FGameplayTag Cue, bool bPlays) const;
	void MakeNoise() const;

	/** Starts the reload of the magazine that ran out, if there is one to do. */
	void ReloadMagazine();

	double GetTime() const;
	FName GetMuzzleSocket() const;

	/** The most that can be added to the spread. */
	float GetMaxAddedSpread() const;

	/** What was added to the spread at a time, and the whole spread then. */
	float GetAddedSpreadAt(double Time) const;
	float GetSpreadAt(double Time) const;

	/** Looks from a time on which way what was added goes, and how fast. */
	void UpdateSpreadChange(double Time);

	/** The strength of the attack that was started and didn't go off yet, such as one that waits for its Weapon Moment. */
	TOptional<float> PendingAttack;

	/** When the last one was due, or when it started if that was later, and when the next one is due. */
	double LastAttackTime = 0.0;
	double NextAttackTime = 0.0;
	int32 AttackCount = 0;

	/** Counts the presses, to notice one that comes from whoever hears of On Empty. */
	int32 PressCount = 0;

	bool bTriggerFinished = true;
	bool bAnimationPlays = false;
	bool bDelivers = false;
	bool bCharging = false;
	bool bLoopCuePlays = false;

	/** What plays is the Empty Animation. */
	bool bEmptyAnimationPlays = false;

	/** On Empty was sent since the last press. */
	bool bWasEmpty = false;

	/** On Empty is told right now. A press that answers it doesn't click again, or the two would go on without an end. */
	bool bTellsEmpty = false;

	/**
	 * What was added to the spread, as it was at a time, and how it changes since then. It's kept like that, and not counted up and down in each frame,
	 * so the frame rate makes no difference.
	 */
	float AddedSpread = 0.0f;
	double AddedSpreadTime = 0.0;
	float SpreadChangePerSecond = 0.0f;

	/** It goes away since then, and doesn't grow. It starts to at a time of its own, for the Recovery Delay of the last attack. */
	bool bSpreadRecovers = false;
	double SpreadRecoveryTime = 0.0;
};


/** How a reload puts the rounds in. */
UENUM(BlueprintType)
enum class EModularReloadStyle : uint8
{
	/** All that fit, at one moment, such as a magazine. */
	AllAtOnce,

	/** One after another until it's full, such as a shotgun's shells. */
	OneAtATime
};


/**
 * Fills one of the weapon's Magazines from the ammo the user has. It can start while rounds are missing and there are some to load. When a weapon
 * and something attached to it could both reload, the weapon goes first.
 */
UCLASS(meta = (DisplayName = "Reload"))
class MODULARWEAPONS_API UModularWeaponAction_Reload : public UModularWeaponAction
{
	GENERATED_BODY()

public:
	UModularWeaponAction_Reload();

	virtual bool CanStart_Implementation() const override;
	virtual void OnStarted_Implementation() override;
	virtual void OnWeaponMoment_Implementation() override;
	virtual void OnAnimationEnded_Implementation(bool bInterrupted) override;
#if WITH_EDITOR
	virtual void Validate(FDataValidationContext& Context) const override;
#endif

	/** Which of the weapon's Magazines it fills, by its Rounds, such as Item.Stat.Rounds. Empty is the first one. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Reload")
	FGameplayTag Magazine;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Reload")
	EModularReloadStyle Style = EModularReloadStyle::AllAtOnce;

	/**
	 * What plays. The rounds go in at the Weapon Moment notify. One At A Time needs sections named Start, Loop and End in its montages, and plays
	 * Loop once for each round. A plain Weapon Animation plays once for each round then too. Without a User Montage, Time is for the whole reload,
	 * or for each round.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Reload")
	FModularWeaponAnimation Animation;

	/** A press of an attack cuts it short when there's a round to fire. What went in already stays. Off, no attack starts before it ends. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Reload")
	bool bAttackStopsIt = false;

	// For C++.
	virtual bool TakesTurns() const override { return true; }

	/** The magazine it fills. Null when the weapon has none of that name. */
	const FModularWeaponMagazine* FindMagazine() const;

	/** The rounds it would put in now: what's missing, as far as the user has them. */
	int32 CountRoundsToLoad() const;

protected:
	virtual void HandleMoment() override;

private:
	/** The rounds still to go, one at a time. */
	int32 CountRoundsToGo() const;

	/** The last Weapon Moment put nothing in, such as in a child that forgets to call its parent there. It ends then, or it would go on forever. */
	bool bNothingWentIn = false;
};


/**
 * Aims for as long as its input is held, or until the next press with the Weapon Component's Toggle Aim. All it does is give the user its Tag,
 * for everything that goes by it: the spread's Multipliers, the crosshair, the camera's zoom, the anim layer. Once the weapon is up, they have the
 * tag Weapon.State.Aimed too.
 * It can run along with an attack and with a reload. Held on through something that stopped it, it starts again after that. Toggled, it stays
 * off then.
 */
UCLASS(meta = (DisplayName = "Aim"))
class MODULARWEAPONS_API UModularWeaponAction_Aim : public UModularWeaponAction
{
	GENERATED_BODY()

public:
	UModularWeaponAction_Aim();

	virtual void OnStarted_Implementation() override;
	virtual void OnPressed_Implementation() override;
	virtual void OnReleased_Implementation() override;
	virtual void OnTick_Implementation(float DeltaSeconds) override;

	/**
	 * Seconds until the weapon is up, such as 0.3 times a stat for an attachment that slows it down. An attack with Weapon.State.Aimed in its User
	 * Requirements waits for that. 0 is at once.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Aim")
	FModularNumber RaiseTime;

	/**
	 * Where the weapon is while it's up, from its own place, such as closer to the eye. It gets there in Raise Time, and back as long after the aim. It's
	 * for a weapon that no animated arms hold. With arms, leave it as it is: their anim layer raises them, and the weapon along with them.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Aim")
	FModularWeaponPose RaisedPose;

	// For C++.
	/** The Raise Time with its stat counted. */
	float GetRaiseSeconds() const;

	virtual bool StartsWhileHeld() const override { return !IsToggled(); }
	virtual bool StaysOnWithoutInput() const override { return IsToggled(); }

private:
	/** Whether one press aims and the next one stops. */
	bool IsToggled() const;

	/** Tells once the weapon is up. */
	void UpdateAimed();

	/** When it's up. */
	double AimedTime = 0.0;
};


/**
 * An ability of the game's own, for what the other actions can't do, or for one that exists already. The user has it while the weapon is out,
 * and the ability's own tags decide what stops it and what it stops.
 * In the ability, Get Weapon From Ability gives the weapon. Weapon Trace, Weapon Swing, Launch Weapon Projectile and Apply Weapon Hits do the
 * steps of an attack. Cues and costs are up to the ability.
 */
UCLASS(meta = (DisplayName = "Custom Ability"))
class MODULARWEAPONS_API UModularWeaponAction_CustomAbility : public UModularWeaponAction
{
	GENERATED_BODY()

public:
#if WITH_EDITOR
	virtual void Validate(FDataValidationContext& Context) const override;
#endif

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Custom Ability")
	TSoftClassPtr<UGameplayAbility> Ability;

protected:
#if WITH_EDITOR
	virtual bool HasOwnRules() const override { return false; }
#endif
};
