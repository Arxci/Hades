#pragma once

#include "CoreMinimal.h"

#include "Components/ActorComponent.h"
#include "GameplayTagContainer.h"

#include "ModularAttackTypes.h"
#include "ModularHitTypes.h"
#include "ModularWeaponTypes.h"

#include "ModularWeaponComponent.generated.h"

class AActor;
class UAbilitySystemComponent;
class UAnimSequenceBase;
class UGameplayAbility;
class UModularWeapon;
class UModularWeaponAction;
class UModularWeaponAction_Attack;
class UModularWeaponComponent;
class UModularWeaponDefinition;
class UModularWeaponPlayback;
class USkeletalMeshComponent;
struct FAbilityEndedData;
struct FAnimNotifyEventReference;
struct FGameplayAbilitySpec;


DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FModularWeaponSignature, UModularWeaponComponent*, Component, UModularWeapon*, Weapon);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FModularWeaponActionSignature, UModularWeaponComponent*, Component, UModularWeapon*, Weapon, FGameplayTag, Action);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_FourParams(FModularWeaponActionEndedSignature, UModularWeaponComponent*, Component, UModularWeapon*, Weapon, FGameplayTag, Action, bool, bInterrupted);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FModularWeaponAttackSignature, UModularWeaponComponent*, Component, UModularWeapon*, Weapon, const FModularAttack&, Attack);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FModularWeaponHitSignature, UModularWeaponComponent*, Component, UModularWeapon*, Weapon, const FModularHit&, Hit);


/**
 * Gives an actor weapons, and runs drawing them, using them and putting them away. For players, enemies and turrets alike.
 * The actor needs an ability system: each action of a weapon is an ability on it, with the action's Input Tag among its dynamic source tags.
 * An ability system that starts abilities by input tag starts them by itself. One that only takes abilities of its own class, such as Lyra's,
 * has to let others in first. Otherwise, call Start Action when the input is pressed and Stop Action when it's released, as an AI does.
 * An AI aims at what its AI controller focuses on.
 * It starts on Begin Play with the owner's ability system. When the ability system is on another actor or comes later, such as on a player
 * state, call Initialize With Ability System once it is ready.
 */
UCLASS(Blueprintable, ClassGroup = (Weapons), meta = (BlueprintSpawnableComponent))
class MODULARWEAPONS_API UModularWeaponComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UModularWeaponComponent();

	UFUNCTION(BlueprintPure, Category = "Weapons", meta = (DefaultToSelf = "Actor"))
	static UModularWeaponComponent* FindWeaponComponent(const AActor* Actor);

	/**
	 * Gives the weapons' actions to an ability system. Begin Play calls it with the owner's ability system when nothing called it first.
	 * When a player goes on in another body with the same ability system, call Uninitialize From Ability System on the old one first. Otherwise each
	 * press uses the weapons of both.
	 */
	UFUNCTION(BlueprintCallable, Category = "Weapons")
	void InitializeWithAbilitySystem(UAbilitySystemComponent* InAbilitySystem);

	/** Takes every weapon away and stops. End Play calls it. */
	UFUNCTION(BlueprintCallable, Category = "Weapons")
	void UninitializeFromAbilitySystem();

	// Having weapons, and taking them out.
	/**
	 * Gives the actor a weapon. Drawn, it's taken out in place of what is out, as Switch To Weapon does. Otherwise it waits for Switch To
	 * Weapon.
	 */
	UFUNCTION(BlueprintCallable, Category = "Weapons", meta = (AdvancedDisplay = "Level"))
	UModularWeapon* EquipWeapon(const UModularWeaponDefinition* Weapon, bool bDrawn = true, int32 Level = 1);

	/**
	 * Takes a weapon away at once, without its Put Away. What it kept, such as its loaded rounds, is gone with it. A weapon that is an item is
	 * only unequipped, and the item keeps its rounds.
	 */
	UFUNCTION(BlueprintCallable, Category = "Weapons")
	virtual void UnequipWeapon(UModularWeapon* Weapon);

	/**
	 * Puts away what is out, then takes this weapon out. Called again meanwhile, the last call wins, and the weapon that is being put away comes
	 * back out when it's the one. A Put Away that something cuts short, such as a stagger, still finishes the switch.
	 */
	UFUNCTION(BlueprintCallable, Category = "Weapons")
	virtual void SwitchToWeapon(UModularWeapon* Weapon);

	/**
	 * Puts a weapon away, and keeps it. Without a Put Away it's away at once. A weapon that is an item is unequipped once it's away.
	 * @param Weapon Empty is everything that is out.
	 */
	UFUNCTION(BlueprintCallable, Category = "Weapons")
	virtual void PutAwayWeapon(UModularWeapon* Weapon = nullptr);

	/** Every weapon the actor has, out or put away. */
	UFUNCTION(BlueprintPure, Category = "Weapons")
	TArray<UModularWeapon*> GetWeapons() const;

	/** The weapon that is out, or being taken out or put away. The first of them when there are several. Null with empty hands. */
	UFUNCTION(BlueprintPure, Category = "Weapons")
	UModularWeapon* GetDrawnWeapon() const;

	// Using them.
	/**
	 * Starts an action, such as Weapon.Action.Attack, as pressing its input does. For an AI, or input of the game's own. Returns whether it
	 * started, or waits to, such as a reload for the shot before it. It's false for an attack while the user doesn't meet its User Requirements,
	 * although it still goes off when they do within its Early Press Time.
	 * @param Weapon Empty is every weapon that is out and has the action.
	 */
	UFUNCTION(BlueprintCallable, Category = "Weapons")
	bool StartAction(UPARAM(meta = (Categories = "Weapon.Action")) FGameplayTag Action, UModularWeapon* Weapon = nullptr);

	/**
	 * Lets go of an action, as releasing its input does: an automatic weapon stops firing, and a charged shot goes off.
	 * @param Weapon Empty is every weapon that is out and has the action.
	 */
	UFUNCTION(BlueprintCallable, Category = "Weapons")
	void StopAction(UPARAM(meta = (Categories = "Weapon.Action")) FGameplayTag Action, UModularWeapon* Weapon = nullptr);

	/**
	 * Ends an action without what it was for, such as a drawn bow that's lowered again. Takes every action with a tag under it along, such as
	 * Weapon.Action.Attack.Heavy with Weapon.Action.Attack. Returns whether it was running.
	 * @param Weapon Empty is every weapon that is out and has the action.
	 */
	UFUNCTION(BlueprintCallable, Category = "Weapons")
	bool CancelAction(UPARAM(meta = (Categories = "Weapon.Action")) FGameplayTag Action, UModularWeapon* Weapon = nullptr);

	/**
	 * Whether Start Action would start it now, for an AI that chooses between attacking and reloading. An attack's costs have to be payable too, so
	 * it's false for an empty gun, which would only click.
	 * @param Weapon Empty is any that is out and has the action.
	 */
	UFUNCTION(BlueprintPure, Category = "Weapons")
	bool CanStartAction(UPARAM(meta = (Categories = "Weapon.Action")) FGameplayTag Action, UModularWeapon* Weapon = nullptr) const;

	// Numbers, such as for a HUD.
	/**
	 * A stat of the weapon, such as Item.Stat.Damage, with its level and attachments counted. 1 for a stat it doesn't have.
	 * @param Weapon Empty is the one that is out. With empty hands it's 0.
	 */
	UFUNCTION(BlueprintPure, Category = "Weapons")
	float GetStat(FGameplayTag Stat, const UModularWeapon* Weapon = nullptr) const;

	/**
	 * What made up Get Stat, a line for each part, to print while looking for why a weapon does what it does.
	 * @param Weapon Empty is the one that is out.
	 */
	UFUNCTION(BlueprintPure, Category = "Weapons")
	FString ExplainStat(FGameplayTag Stat, const UModularWeapon* Weapon = nullptr) const;

	/**
	 * The rounds loaded in the weapon's first magazine.
	 * @param Weapon Empty is the one that is out. With empty hands it's 0.
	 */
	UFUNCTION(BlueprintPure, Category = "Weapons")
	int32 GetRounds(const UModularWeapon* Weapon = nullptr) const;

	/**
	 * How many rounds fit in the weapon's first magazine.
	 * @param Weapon Empty is the one that is out. With empty hands it's 0.
	 */
	UFUNCTION(BlueprintPure, Category = "Weapons")
	int32 GetMagazineSize(const UModularWeapon* Weapon = nullptr) const;

	/**
	 * The rounds left to load the weapon's first magazine with, or to shoot for a weapon without one, such as a bow. -1 when they never run out.
	 * @param Weapon Empty is the one that is out. With empty hands it's 0.
	 */
	UFUNCTION(BlueprintPure, Category = "Weapons")
	int32 GetSpareRounds(const UModularWeapon* Weapon = nullptr) const;

	/**
	 * How far the weapon's shots stray now, in degrees from the middle, such as to open a crosshair.
	 * @param Weapon Empty is the one that is out. With empty hands it's 0.
	 */
	UFUNCTION(BlueprintPure, Category = "Weapons")
	float GetSpread(const UModularWeapon* Weapon = nullptr) const;

	/**
	 * How steady the weapon's aim is now, from 0 to 1: 1 once nothing is left of what was added to its spread, and 0 at the Max Added of its spread.
	 * Such as for a crosshair that shows a steady aim, or a hit that does more with one. A weapon whose spread never grows is always at 1.
	 * @param Weapon Empty is the one that is out. With empty hands it's 0.
	 */
	UFUNCTION(BlueprintPure, Category = "Weapons")
	float GetFocus(const UModularWeapon* Weapon = nullptr) const;

	/**
	 * How far a charged attack is charged, from 0 to 1.
	 * @param Weapon Empty is the one that is out. With empty hands it's 0.
	 */
	UFUNCTION(BlueprintPure, Category = "Weapons")
	float GetCharge(const UModularWeapon* Weapon = nullptr) const;

	/**
	 * How hot a weapon with a Heat cost is, from 0 to 1.
	 * @param Weapon Empty is the one that is out. With empty hands it's 0.
	 */
	UFUNCTION(BlueprintPure, Category = "Weapons")
	float GetHeat(const UModularWeapon* Weapon = nullptr) const;

	/** Adds to Spare Ammo, such as from a pickup in a game without an inventory. */
	UFUNCTION(BlueprintCallable, Category = "Weapons")
	virtual void AddSpareAmmo(FGameplayTag Ammo, int32 Count);

	/**
	 * Where the actor aims from, and which way: the player's camera, moved forward to the actor when it's behind them, or an AI's eyes toward
	 * its focus. Override it for something else that aims, such as a turret's barrel or a cursor.
	 */
	UFUNCTION(BlueprintNativeEvent, BlueprintPure, Category = "Weapons")
	void GetAim(FVector& Start, FVector& Direction) const;

	// Save data, for weapons that aren't items. An item keeps its own numbers, and the inventory saves them.
	UFUNCTION(BlueprintPure, Category = "Weapons")
	FModularWeaponsSnapshot GetSnapshot() const;

	/** Gives back the weapons and spare ammo Get Snapshot returned, in place of those the actor has that aren't items. No Draw plays. */
	UFUNCTION(BlueprintCallable, Category = "Weapons")
	void ApplySnapshot(const FModularWeaponsSnapshot& Snapshot);

	// Events.
	/** The actor got a weapon. */
	UPROPERTY(BlueprintAssignable, Category = "Weapons")
	FModularWeaponSignature OnWeaponEquipped;

	/**
	 * A weapon comes out, also one the actor had already: its Draw starts now, or it's ready at once, as one they start with. What's attached to it
	 * comes along without an event of its own.
	 */
	UPROPERTY(BlueprintAssignable, Category = "Weapons")
	FModularWeaponSignature OnWeaponDrawn;

	/**
	 * A weapon is away: its Put Away ended, or it had none. The actor still has it. What's attached to it goes along without an event of its own.
	 */
	UPROPERTY(BlueprintAssignable, Category = "Weapons")
	FModularWeaponSignature OnWeaponPutAway;

	/** The actor no longer has a weapon. */
	UPROPERTY(BlueprintAssignable, Category = "Weapons")
	FModularWeaponSignature OnWeaponUnequipped;

	UPROPERTY(BlueprintAssignable, Category = "Weapons")
	FModularWeaponActionSignature OnActionStarted;

	/** An action ended. Interrupted, something else cut it short, such as a stagger, or the weapon being put away. */
	UPROPERTY(BlueprintAssignable, Category = "Weapons")
	FModularWeaponActionEndedSignature OnActionEnded;

	/** An attack went off, whether it hits or not: once for each shot, swing or throw. */
	UPROPERTY(BlueprintAssignable, Category = "Weapons")
	FModularWeaponAttackSignature OnAttack;

	/** An attack landed on someone, once for each target, such as for a hit marker. A projectile's hits come here too, even once the weapon is away. */
	UPROPERTY(BlueprintAssignable, Category = "Weapons")
	FModularWeaponHitSignature OnHit;

	/** The rounds in a weapon, how many fit, or those left for it changed. Once for a reload, after its rounds went in. */
	UPROPERTY(BlueprintAssignable, Category = "Weapons")
	FModularWeaponSignature OnAmmoChanged;

	/**
	 * An attack couldn't go off because one of its costs couldn't be paid, such as with an empty magazine. Once for each press, also when it
	 * runs dry while held.
	 */
	UPROPERTY(BlueprintAssignable, Category = "Weapons")
	FModularWeaponActionSignature OnEmpty;

	// For C++, such as the parts of a weapon.
	/** The user's ability system. Null before it's there, and once it's gone, such as with a player state that was destroyed. */
	UAbilitySystemComponent* GetAbilitySystem() const;

	/** The mesh that plays the user's montages: User Mesh, or else the character's mesh, or else the first skeletal mesh the user has. */
	USkeletalMeshComponent* FindUserMesh() const;

	/** Whether one press aims and the next one stops. */
	bool TogglesAim() const { return bToggleAim; }

	/** What the multipliers whose tag the user has make together. */
	float GetTagMultiplier(const TArray<FModularTagMultiplier>& Multipliers) const;

	/** Whether the user has the tags something needs, and none it can't be with. */
	bool MeetsRequirements(const FGameplayTagRequirements& Requirements) const;

	/** What Get Aim returns, for whatever goes along it. Direction always has a length of 1, also when the game's own Get Aim leaves it empty. */
	void FindAim(FVector& Start, FVector& Direction) const;

	/**
	 * The time everything about weapons goes by, so slow motion and a pause just work: the world's, at the pace of the actor's own Custom Time
	 * Dilation, as with their animations.
	 */
	double GetTime() const;

	/** What the time was when the component ticked before this frame. Whatever became due since then happens now, also with a Tick Interval. */
	double GetLastFrameTime() const;

	/** A Weapon Moment notify came up in what a mesh of the user plays. */
	void HandleWeaponMoment(const USkeletalMeshComponent* Mesh, const UAnimSequenceBase* Animation, const FAnimNotifyEventReference& EventReference);

#if WITH_EDITOR
	virtual EDataValidationResult IsDataValid(FDataValidationContext& Context) const override;
#endif

protected:
	//~ Begin UActorComponent Interface
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void OnComponentDestroyed(bool bDestroyingHierarchy) override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;
	//~ End UActorComponent Interface

	/** Gives the actor a weapon object made elsewhere, such as one that reads its numbers from an item. Equip Weapon does this with a plain one. */
	void AddWeapon(UModularWeapon* NewWeapon, const UModularWeaponDefinition* Definition, int32 Level, bool bDrawn, UModularWeapon* ParentWeapon = nullptr);

	/** The rounds of an ammo the actor has besides those loaded, or -1 when they never run out. */
	virtual int32 CountSpareAmmo(FGameplayTag Ammo) const;

	/** Takes up to Count rounds of an ammo from what the actor has. Returns how many there were. */
	virtual int32 TakeSpareAmmo(FGameplayTag Ammo, int32 Count);

	/**
	 * Takes up to Count rounds from what the actor has and puts them into one of a weapon's magazines, as a reload does. Returns how many went in.
	 * On Ammo Changed comes after both. Override it where both have to be one change elsewhere too, such as in an inventory.
	 */
	virtual int32 LoadRounds(UModularWeapon& Weapon, const FModularWeaponMagazine& Magazine, int32 Count);

	// For a component whose weapons come from elsewhere, such as from items.
	/** Gives the actor the weapons they start with, out and ready. It comes with each ability system the component starts with. */
	virtual void GiveStartingWeapons();

	/** Adds a weapon, put away. Kept Values take the place of what it starts with. */
	void RegisterWeapon(UModularWeapon& NewWeapon, const UModularWeaponDefinition& Definition, int32 Level, UModularWeapon* ParentWeapon, bool bLoadAtOnce,
		const TMap<FGameplayTag, float>& KeptValues = {});

	/** Goes to a weapon in place of what was pending. Null leaves it at that. */
	virtual void StartSwitch(UModularWeapon* Weapon);

	/**
	 * Goes on with it: puts away everything but the weapon it goes to, and takes that one out once the others are away. It comes each time a weapon
	 * is away.
	 */
	virtual void UpdateSwitch();

	/**
	 * Leaves out the weapon it goes to, such as when another one can't be put away for it. Unlike Start Switch, it's no call of its own, so a Put
	 * Away Weapon for everything goes on with the rest.
	 */
	void ForgetNextWeapon() { NextWeapon = nullptr; }

	/** Takes a weapon out, next to those that are out already. */
	void BeginDraw(UModularWeapon& Weapon, bool bSkipDraw = false);

	/** Puts a weapon away. At once is without its Put Away, such as when its meshes are gone already. */
	virtual void BeginPutAway(UModularWeapon& Weapon, bool bAtOnce = false);

	/** Takes out each weapon that waited for what is there now, such as its item's meshes. Without it, that happens in the next frame. */
	void DrawWaitingWeapons();

	void NotifyAmmoChanged(UModularWeapon& Weapon);

	/** The ability that runs an action. Null while the user has none for it. */
	FGameplayAbilitySpec* FindSpec(const UModularWeaponAction& Action) const;

	/** The weapons the actor starts with, such as an enemy's rifle or claws. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapons", meta = (TitleProperty = "Weapon"))
	TArray<FModularStartingWeapon> StartingWeapons;

	/**
	 * The mesh that plays the user's montages, by name or component tag, such as a first-person character's arms. Empty is the character's
	 * mesh.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapons")
	FName UserMesh;

	/** One press aims and the next one stops, instead of holding, for the Aim of every weapon. Set it from the player's settings. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Weapons")
	bool bToggleAim = false;

	/**
	 * Spare ammo never runs out, as for most enemies: a reload always finds rounds, and a bow always has an arrow. Magazines still empty. Off,
	 * rounds come out of the user's inventory, or else Spare Ammo.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapons")
	bool bEndlessSpareAmmo = true;

	/** The rounds the actor has besides those loaded, by a magazine's Ammo, such as Item.Ammo.Handgun. For a game without an inventory. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ammo", meta = (EditCondition = "!bEndlessSpareAmmo"))
	TMap<FGameplayTag, int32> SpareAmmo;

private:
	friend class UModularWeapon;
	friend class UModularWeaponAbility;
	friend class UModularWeaponAction;
	friend class UModularWeaponDelivery_Swing;
	friend class UModularWeaponPlayback;

	/** What starting an action does now. */
	enum class EStart : uint8
	{
		No,

		/** Its ability runs, and it waits to start: a reload for an attack to end, or an attack that was pressed a moment too early. */
		Later,

		Now
	};

	/** What stops an action, for whether it goes on by itself while its input is still held. */
	enum class EStopReason : uint8
	{
		/** An ability of the game's own, such as a stagger. It goes on after that. */
		AnotherAbility,

		/** Another action of a weapon, such as a reload. It goes on after that. */
		AnotherAction,

		/** Its weapon is put away. It goes on once that's out again. */
		WeaponAway,

		/** Cancel Action, or its input was taken away. It takes a new press. */
		Canceled
	};

	/** Why actions stop now. */
	struct FStop
	{
		EStopReason Reason = EStopReason::AnotherAbility;

		/** The other action's ability. One of the game's own has to be looked for. */
		TWeakObjectPtr<UGameplayAbility> By;
	};

	/** What Start Action holds until Stop Action. */
	struct FHeldAction
	{
		FGameplayTag Action;

		/** Not set, it's held for every weapon, also for one that comes out later. */
		TOptional<TWeakObjectPtr<UModularWeapon>> Weapon;

		bool IsFor(const UModularWeaponAction& Other) const;
		bool operator==(const FHeldAction& Other) const { return Action == Other.Action && Weapon == Other.Weapon; }
	};

	// Having weapons.
	/** Takes a weapon away, with everything attached to it. */
	void RemoveWeapon(UModularWeapon& Weapon);

	/** The weapon given, or else the one that is out. */
	const UModularWeapon* FindWeapon(const UModularWeapon* Weapon) const { return Weapon ? Weapon : GetDrawnWeapon(); }

	/** A weapon, and then everything attached to it. */
	TArray<UModularWeapon*> GetWithAttached(UModularWeapon& Weapon) const;

	/** Tells every weapon that uses an ammo. */
	void NotifySpareAmmoChanged(FGameplayTag Ammo);

	/** Load Rounds, with On Ammo Changed held back until it's done, so nobody finds rounds that are neither with the user nor in the weapon. */
	int32 LoadRoundsAtOnce(UModularWeapon& Weapon, const FModularWeaponMagazine& Magazine, int32 Count);

	// Taking them out, and putting them away.
	/** Takes weapons out next to each other, without their Draw. */
	void DrawAtOnce(const TArray<UModularWeapon*>& NewWeapons);

	/** Shows the weapon and plays its Draw, once all it needs is loaded. */
	void TryPlayDraw(UModularWeapon& Weapon);
	void FinishDraw(UModularWeapon& Weapon);
	void FinishPutAway(UModularWeapon& Weapon);

	/** Plays a Draw or a Put Away, and calls what it's for at its Weapon Moment, or else once it ends. */
	void PlaySwitch(UModularWeapon& Weapon, const FModularWeaponAnimation& Animation, void (UModularWeaponComponent::*Finish)(UModularWeapon&));

	/** Takes an attached weapon out next to its parent, when it was attached to one that is out already. */
	void CatchUpWithParent(UModularWeapon& Weapon);

	/** Sets it for a weapon and everything attached to it. */
	void SetState(UModularWeapon& Weapon, EModularWeaponState NewState);
	void AddLook(UModularWeapon& Weapon);
	void RemoveLook(UModularWeapon& Weapon);

	/** The weapon itself, or the one it's attached to, such as the rifle a grenade launcher is under. */
	static UModularWeapon& FindTopWeapon(UModularWeapon& Weapon);

	/** What plays the animations of a weapon and of everything attached to it. */
	static UModularWeaponPlayback& FindPlayback(UModularWeapon& Weapon);

	// Using them.
	/** Gives the user an ability for each of a weapon's actions. Those of Custom Abilities only while it's out. */
	void GrantActions(UModularWeapon& Weapon, bool bCustomAbilities);
	void ClearActions(UModularWeapon& Weapon);
	void ClearAction(UModularWeaponAction& Action);

	/**
	 * Takes the abilities of Custom Abilities away, also those of what's attached to the weapon, for as long as it's in this state. Whoever hears
	 * one end can switch, which deals with the others and can give new ones.
	 */
	void ClearCustomActions(UModularWeapon& Weapon, EModularWeaponState During);

	/** Stops whatever a weapon does, as it's put away or gone. */
	void StopActions(UModularWeapon& Weapon);

	/** Every action of every weapon. Those of a weapon come before those of what's attached to it. */
	TArray<UModularWeaponAction*> GatherActions() const;

	/** Every action that goes by a tag, on one weapon or on all of them. */
	TArray<UModularWeaponAction*> FindActions(FGameplayTag Action, const UModularWeapon* Weapon, bool bAlsoUnderIt) const;

	/** Forgets what Start Action holds. Those actions don't go on by themselves before they are pressed again, also when their input holds them. */
	TArray<UModularWeaponAction*> LetGo(FGameplayTag Action, const UModularWeapon* Weapon, bool bAlsoUnderIt);

	/** The object that runs an action. Null for an ability of the game's own that Unreal makes anew for each start. */
	UGameplayAbility* FindAbility(const UModularWeaponAction& Action) const;

	/** Whether its input is held, or Start Action holds it. */
	bool IsHeld(const UModularWeaponAction& Action) const;

	/** Whether an action that's held may start by itself, for all that stopped it. */
	bool MayGoOn(const UModularWeaponAction& Action) const;

	/** Whether an attack that is over but still runs may go off again for a new press, or soon after one, by all that could keep it from starting. */
	bool MayAttackAgain(const UModularWeaponAction_Attack& Attack) const;
	EStart FindStart(const UModularWeaponAction& Action) const;

	/** Whether an action doesn't run yet, and its weapon is ready for it. */
	bool CanBegin(const UModularWeaponAction& Action) const;

	/**
	 * What an attack or a reload can't run along with, on its weapon and what's attached to it: another one that runs. For an attack it's also a
	 * reload that waits for its turn, or an attack that starts again and again would never let it have one.
	 */
	UModularWeaponAction* FindBusyAction(const UModularWeaponAction& Action) const;

	/** Whether a weapon that a reload's own one is attached to could reload now. That one goes first. */
	bool CouldParentReload(const UModularWeaponAction& Reload) const;

	/** Whether its ability can start now. Asking changes nothing, and tells nobody when it can't. */
	bool CanActivate(const UModularWeaponAction& Action) const;

	/** Presses an action, as its input does. Returns whether it started, or waits to. An attack that only clicks, or only hopes to be allowed, did neither. */
	bool Press(UModularWeaponAction& Action);
	void Release(UModularWeaponAction& Action);

	/** Ends an action that is done, or stops one. */
	void Finish(UModularWeaponAction& Action);
	void Cancel(UModularWeaponAction& Action, EStopReason Reason, UGameplayAbility* By = nullptr);

	/** Starts an action whose ability runs, once what has its turn now has ended and what it stops has stopped. */
	void Run(UModularWeaponAction& Action);
	void ApplyStopsAbilities(UModularWeaponAction& Action);

	/** Puts an action's Tag on the user, and tells that it starts. */
	void Begin(UModularWeaponAction& Action);

	/** Keeps an action that was stopped from starting by itself right away. */
	void HoldBack(UModularWeaponAction& Action, const FStop& Stop);

	/** The ability of the game's own that stops others now. */
	UGameplayAbility* FindStopper() const;

	// What an action's ability tells.
	/** Returns false when it can't start after all. */
	bool HandleActivated(UModularWeaponAction& Action);
	void HandlePressed(UModularWeaponAction& Action);
	void HandleReleased(UModularWeaponAction& Action);

	/** @param EndAbility What Unreal does as the ability ends. The user no longer has the action's Tag then, and nobody was told yet. */
	void HandleEnded(UModularWeaponAction& Action, bool bInterrupted, TFunctionRef<void()> EndAbility);

	// What the user's ability system tells about all of its abilities.
	void HandleAnyActivated(UGameplayAbility* Ability);
	void HandleAnyEnded(const FAbilityEndedData& EndedData);

	/** The Custom Ability that gave the user an ability. Null for every other ability. */
	UModularWeaponAction* FindCustomAction(const UGameplayAbility* Ability) const;

	/** Goes on with the time to now, and with the pace the actor has from now on. */
	void UpdateTime(float SecondsSinceLastTick);
	void TickWeapons();
	void TickActions(float DeltaTime);
	void TickAction(UModularWeaponAction& Action, float DeltaTime);

	UPROPERTY(Transient)
	TArray<TObjectPtr<UModularWeapon>> Weapons;

	UPROPERTY(Transient)
	TObjectPtr<UAbilitySystemComponent> AbilitySystem;

	/** The weapon that comes out once the others are away. */
	UPROPERTY(Transient)
	TObjectPtr<UModularWeapon> NextWeapon;

	/** Counts every call that takes a weapon out or puts one away, so one stops halfway when whoever hears of it makes another. */
	int32 SwitchCount = 0;

	/** On Ammo Changed is held back now, and the weapons it's for. */
	bool bHoldsAmmoChanged = false;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UModularWeapon>> WeaponsWithNewAmmo;

	TArray<FHeldAction> HeldActions;

	/** Abilities that Unreal announced as activated, and that it may still be starting. The last one was announced last. */
	TArray<TWeakObjectPtr<UGameplayAbility>> AnnouncedAbilities;
	FStop CurrentStop;

	/** The action that starts by itself now because it's still held, and not because it was pressed. */
	const UModularWeaponAction* GoingOn = nullptr;

	/** The action that another one starts now, such as the reload of an attack that ran dry. */
	const UModularWeaponAction* AskedFor = nullptr;

	/** The Custom Ability whose end Unreal tells now. Unreal still needs its ability after that. */
	const UModularWeaponAction* EndingCustomAction = nullptr;

	/** The time as of the last tick, the time before that one, and the world's own time then. */
	double TickTime = 0.0;
	double LastTickTime = 0.0;
	double WorldTickTime = 0.0;

	/** It ticked already. By then the ability system should be there. */
	bool bHasTicked = false;

	/** Starting Weapons were given out, or a snapshot took their place. */
	bool bHasStartingWeapons = false;

	/** Every weapon is taken away now, so nothing gives another one, such as whoever hears that the last one is gone. */
	bool bIsStopping = false;

	/** The game's own Get Aim runs now. It can ask for a socket itself, such as a turret's barrel, and where there is none that asks for the aim. */
	mutable bool bFindsAim = false;
};
