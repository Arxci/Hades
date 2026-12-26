#pragma once

#include "CoreMinimal.h"

#include "GameplayTagContainer.h"
#include "UObject/Object.h"

#include "ModularWeaponTypes.h"

#include "ModularWeapon.generated.h"

class AActor;
class UMeshComponent;
class UModularWeaponAction;
class UModularWeaponComponent;
class UModularWeaponDefinition;
class UModularWeaponPlayback;
class USkeletalMeshComponent;
struct FStreamableHandle;


/**
 * A weapon someone has, made from a weapon asset by their Weapon Component. It has its own copies of the asset's actions, so two enemies with
 * the same asset never share a charge or a cooldown.
 */
UCLASS(BlueprintType)
class MODULARWEAPONS_API UModularWeapon : public UObject
{
	GENERATED_BODY()

public:
	/** The weapon asset it was made from. */
	UFUNCTION(BlueprintPure, Category = "Weapon")
	const UModularWeaponDefinition* GetDefinition() const { return Definition; }

	UFUNCTION(BlueprintPure, Category = "Weapon")
	UModularWeaponComponent* GetWeaponComponent() const;

	/** Who has it, such as the character. */
	UFUNCTION(BlueprintPure, Category = "Weapon")
	AActor* GetUser() const;

	UFUNCTION(BlueprintPure, Category = "Weapon")
	int32 GetLevel() const { return Level; }

	/** Whether it's out, put away, or in between. */
	UFUNCTION(BlueprintPure, Category = "Weapon")
	EModularWeaponState GetState() const { return State; }

	/** The weapon this one is attached to, such as the rifle a grenade launcher is under. They are drawn and put away together. Null for most. */
	UFUNCTION(BlueprintPure, Category = "Weapon")
	UModularWeapon* GetParentWeapon() const { return ParentWeapon; }

	/** The weapon asset's tags, and those of its item, such as one an attachment gives. */
	UFUNCTION(BlueprintPure, Category = "Weapon")
	virtual FGameplayTagContainer GetWeaponTags() const;

	/** The weapon's own copy of an action, by its tag, such as Weapon.Action.Attack. Null when it has none. */
	UFUNCTION(BlueprintPure, Category = "Weapon")
	UModularWeaponAction* FindAction(UPARAM(meta = (Categories = "Weapon.Action")) FGameplayTag Action) const;

	/**
	 * What the weapon keeps under a name, such as its loaded rounds, durability or fuel. The item that is the weapon keeps it, as its tag value.
	 * Without one there, or without an item, it starts as the one in the weapon asset's Stats.
	 */
	UFUNCTION(BlueprintPure, Category = "Weapon")
	virtual float GetWeaponValue(FGameplayTag Value) const;

	/** Changes what Get Weapon Value returns, such as to repair a blade. */
	UFUNCTION(BlueprintCallable, Category = "Weapon")
	virtual void SetWeaponValue(FGameplayTag Value, float NewValue);

	/** The weapon's mesh that has a socket, or the user's, such as for an enemy's claws. Null when none has it. */
	UFUNCTION(BlueprintPure, Category = "Weapon")
	UMeshComponent* FindMeshWithSocket(FName Socket) const;

	/**
	 * Where a socket of the weapon is, such as Muzzle, in the world. As Seen is where the player sees it instead, for what starts there, such as
	 * a tracer: first-person meshes are drawn with a scale and a field of view of their own. Without the socket, it's where the user aims from.
	 */
	UFUNCTION(BlueprintPure, Category = "Weapon")
	FTransform GetWeaponSocketTransform(FName Socket, bool bAsSeen = false) const;

	// For C++.
	/** A number with its stat counted. */
	float GetNumber(const FModularNumber& Number) const;

	/** A hit effect with its Amount Stat and Chance Stat counted, such as for a projectile to take along. */
	FModularHitEffect GetHitEffect(const FModularWeaponHitEffect& HitEffect) const;

	/** All of an attack's, without any whose Amount Stat is 0, such as fire damage on a weapon that has none. */
	TArray<FModularHitEffect> GetHitEffects(const TArray<FModularWeaponHitEffect>& HitEffects) const;

	/** Who and what a hit of this weapon comes from. */
	FModularHitSource MakeHitSource(float Strength = 1.0f) const;

	/** The rounds in one of its magazines, and how many fit. */
	int32 GetRounds(const FModularWeaponMagazine& Magazine) const;
	int32 GetMagazineSize(const FModularWeaponMagazine& Magazine) const;

	/** The rounds of an ammo its user has besides those loaded, or -1 when they never run out. */
	int32 CountSpareAmmo(FGameplayTag Ammo) const;

	/** Takes up to Count rounds of an ammo from what its user has. Returns how many there were. */
	int32 TakeSpareAmmo(FGameplayTag Ammo, int32 Count) const;

	/** Takes up to Count rounds from what its user has and puts them into one of its magazines, as one change. Returns how many went in. */
	int32 LoadRounds(const FModularWeaponMagazine& Magazine, int32 Count);

	/** Whether the last one was used up, such as a thrown grenade. The user loses it once its attack has ended. */
	bool IsUsedUp() const { return bUsedUp; }

	const TArray<TObjectPtr<UModularWeaponAction>>& GetActions() const { return Actions; }

	/** The first mesh of the weapon, or else of the one it's attached to. Null when they have none. */
	UMeshComponent* FindMesh() const;

	/**
	 * Where a cue of the weapon plays, as its user sees it, and the mesh it can attach to: at a socket, or without that socket at the weapon's
	 * first mesh. For a weapon without a mesh it's where the user aims from, and the mesh is null.
	 */
	FTransform FindCuePlace(FName Socket, UMeshComponent*& OutMesh) const;

	/** The weapon's own mesh that plays its Weapon Animations. Null when it has no skeletal mesh. */
	USkeletalMeshComponent* FindSkeletalMesh() const;

	/** Whether a mesh is one of the weapon's own. */
	bool HasMesh(const UMeshComponent* Mesh) const;

	//~ Begin UObject Interface
	virtual UWorld* GetWorld() const override;
	virtual void BeginDestroy() override;
	//~ End UObject Interface

protected:
	friend class UModularWeaponComponent;

	/** A stat of the weapon, such as Item.Stat.Damage. Unset when it has none. Override it for another place to keep stats, such as an item. */
	virtual TOptional<float> FindStat(FGameplayTag Stat) const;

	/** What made up a stat, a line for each part, for the Weapon Component's Explain Stat. */
	virtual void ExplainStat(FGameplayTag Stat, TArray<FString>& OutLines) const;

	/** The weapon's own meshes, such as those of its Look. */
	virtual void GatherMeshes(TArray<UMeshComponent*>& OutMeshes) const;

	/**
	 * Takes one of the weapon itself, such as a thrown grenade. Returns whether there was one. With the last one, the Weapon Component unequips
	 * the weapon once its attack has ended.
	 */
	virtual bool UseUpOne();

	/** Sets what the weapon keeps, as the actor gets it: a magazine that isn't in Stats starts full. Override it for another place to keep that. */
	virtual void InitializeValues();

	/** Whether it can come out: what it needs is loaded. Override it for what else has to be there first, such as an item's meshes. */
	virtual bool IsReadyToDraw() const;

	/** Whether something else saves the weapon and gives it back, such as an inventory with its item. Then Get Snapshot leaves it out. */
	virtual bool IsKeptElsewhere() const { return false; }

	UPROPERTY(Transient)
	TObjectPtr<const UModularWeaponDefinition> Definition;

	UPROPERTY(Transient)
	TObjectPtr<UModularWeapon> ParentWeapon;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UModularWeaponAction>> Actions;

	/** What Look attached to the user. */
	UPROPERTY(Transient)
	TObjectPtr<AActor> LookActor;

	/** What the weapon keeps itself. With an item, only what that has no number of its own for. */
	TMap<FGameplayTag, float> Values;

	int32 Level = 1;
	EModularWeaponState State = EModularWeaponState::PutAway;

	/** The last one of it was used up, so it's unequipped once its attack has ended. */
	bool bUsedUp = false;

private:
	friend class UModularWeaponCost;
	friend class UModularWeaponPlayback;

	/** Makes it a weapon of its asset, with its own copies of the actions. */
	void SetUp(const UModularWeaponDefinition& InDefinition, int32 InLevel, UModularWeapon* InParentWeapon);

	/** The weapon's own meshes, and then those of what it's attached to. */
	TArray<UMeshComponent*> FindMeshes() const;

	/** Loads everything its asset refers to, at once or over the next frames. What is loaded already is there at once either way. */
	void LoadAssets(bool bAtOnce);
	void ReleaseAssets();

	/** Plays its animations, and those of what's attached to it. Null for a weapon that's attached itself. */
	UPROPERTY(Transient)
	TObjectPtr<UModularWeaponPlayback> Playback;

	/** Keeps them loaded for as long as the actor has the weapon. Null when its asset refers to none. */
	TSharedPtr<FStreamableHandle> LoadedAssets;

	/** The mesh its Anim Layer is linked to while it's out. */
	TWeakObjectPtr<USkeletalMeshComponent> LayerMesh;

	/** It comes out as soon as all it needs is there. */
	bool bWaitsToComeOut = false;

	/** It comes out without its Draw, such as one that the actor starts with. */
	bool bSkipsDraw = false;

	/** On Weapon Drawn was sent, so On Weapon Put Away follows. */
	bool bCameOut = false;
};
