#pragma once

#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "GameplayTagContainer.h"
#include "Tests/AutomationCommon.h"
#include "UObject/Package.h"
#include "UObject/SoftObjectPtr.h"
#include "UObject/StrongObjectPtr.h"

#include "InventoryTypes.h"
#include "InventoryWeaponTestTypes.h"
#include "ModularWeaponTypes.h"

class APlayerState;
class UAbilitySystemComponent;
class UInventoryContainerLayout;
class UInventoryEquipmentComponent;
class UInventoryItemDefinition;
class UModularWeapon;
class UModularWeaponAction_Attack;
class UModularWeaponAction_Reload;
class UModularWeaponDefinition;
struct FInventoryRegistry;


/** What the player of a test starts with. */
struct FInventoryTestPlayerSettings
{
	/** The order the components begin play in: I is the Inventory, E the Equipment and W the Weapon Component. */
	FString Order = TEXT("IEW");

	/** What is worn on the shoulder when play begins. */
	UInventoryItemDefinition* Worn = nullptr;

	/** Weapons that aren't items, and that are out when play begins. */
	TArray<UModularWeaponDefinition*> StartingWeapons;

	/** What the game does in the actor's own Begin Play. The player of the world is there by then. */
	TFunction<void()> AtBeginPlay;

	/** What the last component does as it begins play, which is when a Blueprint's Begin Play comes too. */
	TFunction<void()> AtLastBeginPlay;

	/** Off for a player whose ability system comes later. */
	bool bHasAbilitySystem = true;
};


/**
 * A small world with a player whose weapons are items, and the items to give them. Every Draw and Put Away takes half a second, and every
 * reload a second, until a test changes that. A test that leaves a warning of ours behind fails, unless it said that one comes.
 */
class FInventoryWeaponTestWorld
{
public:
	explicit FInventoryWeaponTestWorld(FAutomationTestBase& InTest);
	~FInventoryWeaponTestWorld();
	UE_NONCOPYABLE(FInventoryWeaponTestWorld);

	/** Seconds the Draw and the Put Away of each weapon take. */
	static constexpr float SwitchTime = 0.5f;

	/** Seconds a reload takes, or one round of the shotgun. */
	static constexpr float ReloadTime = 1.0f;

	// The player, once Add Player made them.
	AInventoryTestPlayer* Player = nullptr;
	UInventoryTestInventory* Inventory = nullptr;
	UInventoryEquipmentComponent* Equipment = nullptr;
	UInventoryTestWeaponComponent* Component = nullptr;

	// Weapon items. Those for one hand fit in either, and their attacks hit the player themselves, so a test needs nobody to aim at.
	/** A gun for one hand: 10 damage, 12 rounds that take bullets, and room for attachments. Its asset is a Handgun, and the item is Rare. */
	UInventoryItemDefinition* Pistol = nullptr;

	/** For one hand, with 4 damage and no magazine. */
	UInventoryItemDefinition* Knife = nullptr;

	/** For one hand, with 8 damage and no magazine. */
	UInventoryItemDefinition* Axe = nullptr;

	/** A gun for two hands: 20 damage, 30 rounds that take bullets, and room for attachments. It's in the right hand, and blocks the left. */
	UInventoryItemDefinition* Rifle = nullptr;

	/** 35 damage. It's worn on the shoulder, where it's out as long as it sits there, or held in the right hand. */
	UInventoryItemDefinition* Cannon = nullptr;

	/** A gun for one hand with 6 rounds that take shells, loaded one at a time. */
	UInventoryItemDefinition* Shotgun = nullptr;

	/** For one hand, up to 5 in a stack. Each throw uses one up, and does its 40 damage to the Target of the world half a second later. */
	UInventoryItemDefinition* Grenade = nullptr;

	/** For one hand. It has no magazine: each attack takes an arrow out of the inventory. */
	UInventoryItemDefinition* Bow = nullptr;

	/** An attachment that goes under a barrel, and that is a weapon of its own: 50 damage, and one round that takes shells. */
	UInventoryItemDefinition* Launcher = nullptr;

	// Attachments that aren't weapons.
	/** 5 more rounds of room in a magazine. */
	UInventoryItemDefinition* Magazine = nullptr;

	/** 5 more damage. It makes a gun Loud. */
	UInventoryItemDefinition* Barrel = nullptr;

	// Ammo.
	/** Up to 30 in a stack. */
	UInventoryItemDefinition* Bullets = nullptr;

	/** Up to 30 in a stack. Their tag is one under that of the bullets. */
	UInventoryItemDefinition* HeavyBullets = nullptr;

	/** Up to 10 in a stack. */
	UInventoryItemDefinition* Shells = nullptr;

	/** Up to 20 in a stack. */
	UInventoryItemDefinition* Arrows = nullptr;

	// What else there is.
	/** For one hand, and not a weapon. */
	UInventoryItemDefinition* Lantern = nullptr;

	/** Gives 3 more damage to what lies right above it in a grid. */
	UInventoryItemDefinition* Whetstone = nullptr;

	/** Has room for other items. */
	UInventoryItemDefinition* Pouch = nullptr;

	UInventoryItemDefinition* Stone = nullptr;

	/** A weapon that isn't an item. */
	UModularWeaponDefinition* Claws = nullptr;

	/** Whom grenades land on. */
	AInventoryTestTarget* Target = nullptr;

	// Making things.
	/** Adds the player, with a bag, which is a grid, a list, and a shoulder that weapons can be worn on. */
	void AddPlayer(const FInventoryTestPlayerSettings& Settings = {});

	/** Gives the player an ability system, for one who started without. */
	UAbilitySystemComponent& AddAbilitySystem();

	/** The weapon asset of a weapon item, for a test to change. */
	static UModularWeaponDefinition& GetAsset(const UInventoryItemDefinition* Item);

	/** The attack of a weapon asset, for a test to change. */
	static UModularWeaponAction_Attack& GetAttack(const UModularWeaponDefinition& Weapon);

	static void LetStack(UInventoryItemDefinition& Item, int32 MaxStackSize);

	/** Gives an item a mesh with the socket Muzzle. */
	UInventoryTestPiece& AddPiece(UInventoryItemDefinition& Item);

	/** An asset of the engine that nobody has loaded yet. */
	TSoftObjectPtr<UObject> FindUnloadedAsset();

	/** Keeps the pistol and the axe in the right hand and the knife in the left one, each only while the other hand is empty. */
	void UseBothHands();

	// What the player does.
	/** Adds items to the bag, or to another container. Returns the last stack they went to. */
	FInventoryItemHandle Give(UInventoryItemDefinition* Definition, int32 Count = 1, FGameplayTag Container = WeaponTest::Bag);

	/** Equips an item in place in the first slot its rules allow, without waiting for anything. */
	void Equip(FInventoryItemHandle Item);

	/** Unequips an item through the Equipment Component, without waiting for anything. */
	void Unequip(FInventoryItemHandle Item);

	/** Equips an item in place, waits until its weapon is ready, and forgets the events so far. */
	UModularWeapon& Hold(FInventoryItemHandle Item);

	/** Wears an item on the shoulder, which moves it there. */
	void Wear(FInventoryItemHandle Item);

	/** Puts an attachment on an item, which moves it there. */
	void Attach(FInventoryItemHandle Attachment, FInventoryItemHandle Item);

	/** Moves an item back into the bag, such as an attachment that is taken off. */
	void PutInBag(FInventoryItemHandle Item);

	/** Moves an item out of the inventory, into a chest. */
	void TakeAway(FInventoryItemHandle Item);

	/** Moves an item from the chest back into the inventory. */
	void TakeBack(FInventoryItemHandle Item);

	/** Calls Switch To Item with the first slot an item's rules allow. */
	bool SwitchTo(FInventoryItemHandle Item);

	/** Attacks once, and waits until that is over. Without a weapon, with the one that is out. */
	void Attack(UModularWeapon* Weapon = nullptr);

	/** Starts a reload, without waiting for it. Without a weapon, of the one that is out. */
	bool Reload(UModularWeapon* Weapon = nullptr);

	// Time.
	/** Lets time pass, in steps as short as the frames of a game. */
	void Run(float Seconds);
	void RunFrame();

	/** Loads what is still loading, and tells whoever waits for it. */
	static void FinishLoading();

	void Pause(bool bPaused);

	// Looking at it.
	UWorld& GetWorld() const { return *Wrapper.GetTestWorld(); }
	FInventoryRegistry& GetRegistry() const;

	/** The weapon of an item. When it has none the test fails, and gets an empty weapon to go on with. */
	UModularWeapon& GetWeapon(FInventoryItemHandle Item);

	/** The first slot an item's equip rules allow. */
	FGameplayTag GetHand(FInventoryItemHandle Item) const;

	/** How many are in a stack. 0 for one that is gone. */
	int32 GetCount(FInventoryItemHandle Item) const;

	/** How many items of an asset the player carries. */
	int32 CountItems(UInventoryItemDefinition* Definition) const;

	static bool IsRunning(const UModularWeapon& Weapon, FGameplayTag Action);

	/** The weapons that aren't put away, by name, such as "Knife Ready, Pistol PuttingAway". */
	FString DescribeOut() const;

	/** The items that are equipped, by name, such as "Knife, Pistol". */
	FString DescribeEquipped() const;

	// Comparing it. When says what happened just before, for whoever reads that a test failed.
	void ExpectOut(const TCHAR* When, const TCHAR* Expected) const;
	void ExpectEquipped(const TCHAR* When, const TCHAR* Expected) const;

	/** Compares the events since the last time they were asked for. */
	void ExpectEvents(const TCHAR* When, const TCHAR* Expected) const;

	/**
	 * Lets what is going on end, and then checks what is true for every player at rest: the weapon of every equipped item is out, every other
	 * weapon is put away, and weapons that are items aren't out next to weapons that aren't.
	 */
	void TestAtRest();

private:
	template <typename T>
	T* Make(const TCHAR* Name)
	{
		T* Object = NewObject<T>(GetTransientPackage(), MakeUniqueObjectName(GetTransientPackage(), T::StaticClass(), Name));
		KeepAlive.Emplace(Object);
		return Object;
	}

	void MakeLayouts();
	void MakeWeapons();
	void MakeOtherItems();

	UInventoryContainerLayout* MakeSlots(const TCHAR* Name, const TArray<FGameplayTag>& Slots);

	/** Makes an item that can be equipped in the slots. */
	UInventoryItemDefinition* MakeItem(const TCHAR* Name, const TArray<FGameplayTag>& Slots = {});

	UInventoryItemDefinition* MakeStack(const TCHAR* Name, int32 MaxStackSize, FGameplayTag Tag);

	/** Makes a weapon asset with a Draw, a Put Away and an attack that hits whoever uses it. */
	UModularWeaponDefinition* MakeWeapon(const TCHAR* Name);

	/** Makes an item and its weapon asset, with the same name. */
	UInventoryItemDefinition* MakeWeaponItem(const TCHAR* Name, float Damage, const TArray<FGameplayTag>& Slots);

	/** Gives a weapon item a magazine, a reload, and an attack that uses up its rounds. */
	UModularWeaponAction_Reload& AddMagazine(UInventoryItemDefinition& Item, float Size, FGameplayTag Ammo);

	/** Gives an item slots for attachments. */
	void AddAttachmentSlots(UInventoryItemDefinition& Item);

	void AddInventory(const FInventoryTestPlayerSettings& Settings);
	void AddEquipment();
	void AddWeaponComponent(const FInventoryTestPlayerSettings& Settings);
	const UInventoryItemDefinition* GetDefinition(FInventoryItemHandle Item) const;
	void TestNoError(const TCHAR* What, EInventoryError Error) const;

	FAutomationTestBase& Test;
	FTestWorldWrapper Wrapper;
	TArray<TStrongObjectPtr<UObject>> KeepAlive;

	UInventoryContainerLayout* BagLayout = nullptr;
	UInventoryContainerLayout* ListLayout = nullptr;
	UInventoryContainerLayout* WornLayout = nullptr;
	UInventoryContainerLayout* AttachmentsLayout = nullptr;
	AInventoryTestChest* Chest = nullptr;
	APlayerState* Pauser = nullptr;
};

#endif // WITH_DEV_AUTOMATION_TESTS
