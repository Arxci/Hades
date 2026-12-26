#pragma once

#include "CoreMinimal.h"

#include "Animation/AnimInstance.h"
#include "Components/MeshComponent.h"
#include "GameFramework/Actor.h"
#include "GameplayTagContainer.h"
#include "UObject/SoftObjectPtr.h"

#include "Actions/ModularWeaponAction.h"
#include "ModularAttackTypes.h"
#include "ModularHitTypes.h"
#include "ModularWeaponComponent.h"
#include "ModularWeaponTypes.h"
#include "Parts/ModularWeaponCost.h"
#include "Parts/ModularWeaponDelivery.h"

#include "ModularWeaponTestTypes.generated.h"

class USkeletalMeshComponent;

/** Tags only the tests of weapons use. The editor lists them among the others, so each has Test in its name: a finished game doesn't have them. */
namespace ModularWeaponTestTags
{
	extern FGameplayTag Stat_Damage;
	extern FGameplayTag Stat_Speed;
	extern FGameplayTag Stat_Capacity;
	extern FGameplayTag Stat_Durability;
	extern FGameplayTag Rounds;
	extern FGameplayTag Rounds_Shells;
	extern FGameplayTag Ammo_Bullet;
	extern FGameplayTag Ammo_Shell;
	extern FGameplayTag Input_Fire;
	extern FGameplayTag Input_Reload;
	extern FGameplayTag Input_Aim;
	extern FGameplayTag Action_Heavy;
	extern FGameplayTag Action_Inspect;
	extern FGameplayTag State_Crouching;
	extern FGameplayTag State_Walking;

	void AddTags();
}


/** A Weapon Component whose settings a test makes, as a designer does in the details panel. It remembers every event, in order. */
UCLASS(HideDropdown, NotBlueprintable)
class UModularTestWeaponComponent : public UModularWeaponComponent
{
	GENERATED_BODY()

public:
	using UModularWeaponComponent::StartingWeapons;
	using UModularWeaponComponent::UserMesh;
	using UModularWeaponComponent::bToggleAim;
	using UModularWeaponComponent::bEndlessSpareAmmo;
	using UModularWeaponComponent::SpareAmmo;
	using UModularWeaponComponent::AddWeapon;

	/** What happened since the last time it was asked, such as "Rifle equipped, Rifle drawn". */
	FString TakeEvents();

	/** What a handler of the game does on an event, such as unequipping the weapon. It gets the event as Take Events tells it. */
	TFunction<void(const FString& Event, UModularWeapon& Weapon)> React;

	/** What the Look of a weapon does on its Begin Play. */
	TFunction<void()> ReactToLook;

	/** The weapons On Ammo Changed fired for, in order. It isn't among the events, as it fires all the time. */
	TArray<UModularWeapon*> AmmoChanges;

	TArray<FModularAttack> Attacks;
	TArray<FModularHit> Hits;

	/** Those hits in words, such as "Goblin 10". Written as each one happens: its target can be gone by the time a test asks. */
	TArray<FString> HitTexts;

protected:
	//~ Begin UActorComponent Interface
	virtual void OnRegister() override;
	//~ End UActorComponent Interface

private:
	void AddEvent(UModularWeapon* Weapon, const FString& What);

	UFUNCTION()
	void HandleEquipped(UModularWeaponComponent* Component, UModularWeapon* Weapon);

	UFUNCTION()
	void HandleDrawn(UModularWeaponComponent* Component, UModularWeapon* Weapon);

	UFUNCTION()
	void HandlePutAway(UModularWeaponComponent* Component, UModularWeapon* Weapon);

	UFUNCTION()
	void HandleUnequipped(UModularWeaponComponent* Component, UModularWeapon* Weapon);

	UFUNCTION()
	void HandleActionStarted(UModularWeaponComponent* Component, UModularWeapon* Weapon, FGameplayTag Action);

	UFUNCTION()
	void HandleActionEnded(UModularWeaponComponent* Component, UModularWeapon* Weapon, FGameplayTag Action, bool bInterrupted);

	UFUNCTION()
	void HandleAttack(UModularWeaponComponent* Component, UModularWeapon* Weapon, const FModularAttack& Attack);

	UFUNCTION()
	void HandleHit(UModularWeaponComponent* Component, UModularWeapon* Weapon, const FModularHit& Hit);

	UFUNCTION()
	void HandleAmmoChanged(UModularWeaponComponent* Component, UModularWeapon* Weapon);

	UFUNCTION()
	void HandleEmpty(UModularWeaponComponent* Component, UModularWeapon* Weapon, FGameplayTag Action);

	TArray<FString> Events;
};


/** A delivery as a designer makes one in Blueprint, with settings of its own that refer to an asset and to a stat. */
UCLASS(HideDropdown, NotBlueprintable)
class UModularTestDelivery : public UModularWeaponDelivery
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, Category = "Delivery")
	TSoftObjectPtr<UObject> Asset;

	UPROPERTY(EditAnywhere, Category = "Delivery")
	FModularNumber Width;
};


/**
 * Stands in for the Anim Class of a character. It has the default slot, so animations inside a montage tell their notifies too, and it
 * remembers the layers that are linked to it.
 */
UCLASS(HideDropdown, NotBlueprintable)
class UModularTestAnimInstance : public UAnimInstance
{
	GENERATED_BODY()

public:
	/** In the order they were linked. */
	TArray<TSubclassOf<UAnimInstance>> Layers;

	//~ Begin UAnimInstance Interface
	virtual void LinkAnimClassLayers(TSubclassOf<UAnimInstance> InClass) override;
	virtual void UnlinkAnimClassLayers(TSubclassOf<UAnimInstance> InClass) override;

protected:
	virtual FAnimInstanceProxy* CreateAnimInstanceProxy() override;
	//~ End UAnimInstance Interface
};


/** How someone stands with a weapon, such as with a rifle. */
UCLASS(HideDropdown, NotBlueprintable)
class UModularTestAnimLayer : public UAnimInstance
{
	GENERATED_BODY()
};


/** How someone stands with another weapon, such as with a knife. */
UCLASS(HideDropdown, NotBlueprintable)
class UModularTestAnimLayer_Other : public UAnimInstance
{
	GENERATED_BODY()
};


/** A mesh whose sockets a test makes, as no asset of the engine has any. */
UCLASS(HideDropdown, NotBlueprintable)
class UModularTestMesh : public UMeshComponent
{
	GENERATED_BODY()

public:
	/** Where each of them is, seen from the mesh. */
	TMap<FName, FTransform> Sockets;

	//~ Begin USceneComponent Interface
	virtual bool HasAnySockets() const override;
	virtual bool DoesSocketExist(FName SocketName) const override;
	virtual FTransform GetSocketTransform(FName SocketName, ERelativeTransformSpace TransformSpace = RTS_World) const override;
	//~ End USceneComponent Interface
};


/** The Look of a weapon: a body with the socket Muzzle, and a skeletal mesh for what moves, such as a slide. */
UCLASS(HideDropdown, NotBlueprintable)
class AModularTestLook : public AActor
{
	GENERATED_BODY()

public:
	AModularTestLook();

	UPROPERTY()
	TObjectPtr<UModularTestMesh> Body;

	UPROPERTY()
	TObjectPtr<USkeletalMeshComponent> Slide;

protected:
	//~ Begin AActor Interface
	virtual void PreInitializeComponents() override;
	virtual void BeginPlay() override;
	//~ End AActor Interface

	/** What plays montages on the skeletal mesh. Without one, it takes plain animations. */
	UPROPERTY()
	TSubclassOf<UAnimInstance> SlideAnimClass;
};


/** A Look whose skeletal mesh has an Anim Class. */
UCLASS(HideDropdown, NotBlueprintable)
class AModularTestLook_Animated : public AModularTestLook
{
	GENERATED_BODY()

public:
	AModularTestLook_Animated();
};


/** A Look that a designer made of a single static part, with nothing to animate. */
UCLASS(HideDropdown, NotBlueprintable)
class AModularTestLook_Plain : public AActor
{
	GENERATED_BODY()

public:
	AModularTestLook_Plain();
};
