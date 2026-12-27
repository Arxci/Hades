#pragma once

#include "CoreMinimal.h"

#include "Components/MeshComponent.h"
#include "GameFramework/Actor.h"
#include "GameplayTagContainer.h"
#include "UObject/SoftObjectPtr.h"
#include "UObject/WeakObjectPtrTemplates.h"

#include "Equipment/InventoryEquipmentPiece.h"
#include "InventoryComponent.h"
#include "InventoryTypes.h"
#include "InventoryWeaponComponent.h"
#include "ModularAttackTypes.h"
#include "ModularHitTypes.h"
#include "Parts/ModularWeaponDelivery.h"

#include "InventoryWeaponTestTypes.generated.h"

class UInventoryContainerLayout;
class UInventoryEquipmentComponent;
class UModularHitReceiverComponent;


/** Tags only these tests use. */
namespace WeaponTest
{
	// Equipment slots. No container has the hands, so items are equipped there in place.
	extern FGameplayTag RightHand;
	extern FGameplayTag LeftHand;
	extern FGameplayTag Shoulder;
	extern FGameplayTag MagazineSlot;
	extern FGameplayTag BarrelSlot;
	extern FGameplayTag UnderbarrelSlot;

	// Containers.
	extern FGameplayTag Bag;
	extern FGameplayTag List;
	extern FGameplayTag Worn;
	extern FGameplayTag Attachments;
	extern FGameplayTag PouchInside;

	// Stats.
	extern FGameplayTag Damage;
	extern FGameplayTag Speed;
	extern FGameplayTag Capacity;
	extern FGameplayTag Durability;

	// Rounds in a magazine, and the ammo they come from.
	extern FGameplayTag Rounds;
	extern FGameplayTag Bullet;
	extern FGameplayTag Bullet_Heavy;
	extern FGameplayTag Shell;
	extern FGameplayTag Arrow;

	// What someone or something is.
	extern FGameplayTag Strong;
	extern FGameplayTag Handgun;
	extern FGameplayTag Rare;
	extern FGameplayTag Loud;

	void AddTags();
}


/** An Inventory Weapon Component whose settings a test makes, as a designer does in the details panel. It remembers every event, in order. */
UCLASS(HideDropdown, NotBlueprintable)
class UInventoryTestWeaponComponent : public UInventoryWeaponComponent
{
	GENERATED_BODY()

public:
	using UModularWeaponComponent::StartingWeapons;
	using UModularWeaponComponent::bEndlessSpareAmmo;

	/**
	 * What happened since the last time it was asked, such as "switches to Knife, Rifle put away, Knife equipped, Knife drawn". A switch to
	 * empty hands is "switches to nothing".
	 */
	FString TakeEvents();

	/**
	 * Does something the first time an event comes, as a handler of the game does. Events are named as Take Events names them. The Equipment
	 * Component's count too, as "Rifle item equipped", "Rifle item shown" and "Rifle item unequipped", though Take Events leaves them out.
	 */
	void ReactOnce(const FString& Event, TFunction<void()> Reaction);

	/** Hears the events of an Equipment Component. Called again, it hears them after everyone who listens by now. */
	void ListenTo(UInventoryEquipmentComponent& EquipmentComponent);

	/** The weapons On Ammo Changed fired for since the last time it was asked, such as "Pistol, Shotgun". */
	FString TakeAmmoChanges();

	/** The weapons that attacked since the last time it was asked, such as "Pistol, Pistol". */
	FString TakeAttacks();

	/** The damage of the hits On Hit told since the last time it was asked. */
	float TakeDamageDone();

	/** The name of a weapon's asset, without the number Unreal adds. */
	static FString GetName(const UModularWeapon& Weapon);

protected:
	//~ Begin UActorComponent Interface
	virtual void OnRegister() override;
	//~ End UActorComponent Interface

private:
	struct FReaction
	{
		FString Event;
		TFunction<void()> Function;
	};

	/** The name of an item's asset, without the number Unreal adds, and "nothing" for an unset one. */
	FString GetItemName(FInventoryItemHandle Item) const;
	void AddEvent(const FString& Event);
	void React(const FString& Event);
	static FString Take(TArray<FString>& Names);

	UFUNCTION()
	void RecordEquipped(UModularWeaponComponent* Component, UModularWeapon* Weapon);

	UFUNCTION()
	void RecordDrawn(UModularWeaponComponent* Component, UModularWeapon* Weapon);

	UFUNCTION()
	void RecordPutAway(UModularWeaponComponent* Component, UModularWeapon* Weapon);

	UFUNCTION()
	void RecordUnequipped(UModularWeaponComponent* Component, UModularWeapon* Weapon);

	UFUNCTION()
	void RecordSwitch(UInventoryWeaponComponent* Component, FInventoryItemHandle Item);

	UFUNCTION()
	void RecordAttack(UModularWeaponComponent* Component, UModularWeapon* Weapon, const FModularAttack& Attack);

	UFUNCTION()
	void RecordHit(UModularWeaponComponent* Component, UModularWeapon* Weapon, const FModularHit& Hit);

	UFUNCTION()
	void RecordAmmoChanged(UModularWeaponComponent* Component, UModularWeapon* Weapon);

	UFUNCTION()
	void RecordItemEquipped(FInventoryItemHandle Item, FGameplayTag Slot);

	UFUNCTION()
	void RecordItemUnequipped(FInventoryItemHandle Item, FGameplayTag Slot);

	UFUNCTION()
	void RecordItemCosmeticsApplied(FInventoryItemHandle Item, FGameplayTag Slot);

	TArray<FString> Events;
	TArray<FString> AmmoChanges;
	TArray<FString> Attacks;
	TArray<FReaction> Reactions;
	float DamageDone = 0.0f;
};


/** An Inventory Component whose settings a test makes. */
UCLASS(HideDropdown, NotBlueprintable)
class UInventoryTestInventory : public UInventoryComponent
{
	GENERATED_BODY()

public:
	using UInventoryComponent::Containers;
	using UInventoryComponent::DroppedItemClass;
	using UInventoryComponent::StartingEquipment;

	/** How often On Inventory Changed fired since the last time it was asked. */
	int32 TakeChanges();

	/** Runs each time On Inventory Changed fires, such as to see what others see then. */
	TFunction<void()> AtChange;

protected:
	//~ Begin UActorComponent Interface
	virtual void OnRegister() override;
	//~ End UActorComponent Interface

private:
	UFUNCTION()
	void RecordChange(UInventoryComponent* Inventory);

	int32 Changes = 0;
};


/** Someone who carries weapons. Most of those hit their own user, as that needs nobody else. */
UCLASS(HideDropdown, NotBlueprintable)
class AInventoryTestPlayer : public AActor
{
	GENERATED_BODY()

public:
	AInventoryTestPlayer();

	/** What the game does in the actor's own Begin Play, such as equipping an item. */
	TFunction<void()> AtBeginPlay;

protected:
	//~ Begin AActor Interface
	virtual void BeginPlay() override;
	//~ End AActor Interface

private:
	/** Does nothing. Without someone who hears of it, a hit without an Effect logs that nothing happens. */
	UFUNCTION()
	void HearHit(UModularHitReceiverComponent* HitReceiver, const FModularHit& Hit) {}

	UPROPERTY()
	TObjectPtr<UModularHitReceiverComponent> Receiver;
};


/** Does something as it begins play, such as the Begin Play of a Blueprint, which comes after that of the components before it. */
UCLASS(HideDropdown, NotBlueprintable)
class UInventoryTestStarter : public UActorComponent
{
	GENERATED_BODY()

public:
	TFunction<void()> AtBeginPlay;

protected:
	//~ Begin UActorComponent Interface
	virtual void BeginPlay() override;
	//~ End UActorComponent Interface
};


/** A chest, or something that was dropped: an inventory that has room for anything. */
UCLASS(HideDropdown, NotBlueprintable)
class AInventoryTestChest : public AActor
{
	GENERATED_BODY()

public:
	AInventoryTestChest();

	UPROPERTY()
	TObjectPtr<UInventoryTestInventory> Inventory;

private:
	UPROPERTY()
	TObjectPtr<UInventoryContainerLayout> Layout;
};


/** Someone who can be hit, and who remembers how hard. */
UCLASS(HideDropdown, NotBlueprintable)
class AInventoryTestTarget : public AActor
{
	GENERATED_BODY()

public:
	AInventoryTestTarget();

	float DamageTaken = 0.0f;

private:
	UFUNCTION()
	void RecordHit(UModularHitReceiverComponent* HitReceiver, const FModularHit& Hit);

	UPROPERTY()
	TObjectPtr<UModularHitReceiverComponent> Receiver;
};


/** A grenade in the air. It keeps what its hit does, as the last one's item is gone by the time it goes off. */
UCLASS(HideDropdown, NotBlueprintable)
class AInventoryTestGrenade : public AActor
{
	GENERATED_BODY()

public:
	AInventoryTestGrenade();

	//~ Begin AActor Interface
	virtual void Tick(float DeltaSeconds) override;
	//~ End AActor Interface

	UPROPERTY()
	FModularHitSource Source;

	UPROPERTY()
	TArray<FModularHitEffect> HitEffects;

	UPROPERTY()
	TObjectPtr<AActor> Target;

	float TimeLeft = 0.5f;
};


/** Throws a grenade that lands on someone half a second later. */
UCLASS(HideDropdown, NotBlueprintable)
class UInventoryTestDelivery : public UModularWeaponDelivery
{
	GENERATED_BODY()

public:
	UPROPERTY()
	TWeakObjectPtr<AActor> Target;

	//~ Begin UModularWeaponDelivery Interface
	virtual void Deliver_Implementation(const FModularAttack& Attack) override;
	//~ End UModularWeaponDelivery Interface
};


/** A mesh whose sockets a test makes, as no asset of the engine has any. */
UCLASS(HideDropdown, NotBlueprintable)
class UInventoryTestMesh : public UMeshComponent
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


/** What an item looks like in someone's hands: a mesh with the socket Muzzle, 60 cm in front. */
UCLASS(HideDropdown, NotBlueprintable)
class UInventoryTestPiece : public UInventoryEquipmentPiece
{
	GENERATED_BODY()

public:
	/** What has to load before it's there. Without one it's there at once. */
	UPROPERTY()
	TSoftObjectPtr<UObject> Asset;

	//~ Begin UInventoryEquipmentPiece Interface
	virtual void GatherAssets(TArray<FSoftObjectPath>& OutAssets) const override;
	virtual UObject* Spawn(AActor* Owner, USceneComponent* Parent) const override;
	//~ End UInventoryEquipmentPiece Interface
};
