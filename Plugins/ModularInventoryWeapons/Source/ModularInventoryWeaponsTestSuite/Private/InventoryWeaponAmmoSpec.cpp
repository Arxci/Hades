#include "InventoryWeaponTestWorld.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"

#include "Data/InventoryItemDefinition.h"
#include "Equipment/InventoryEquipmentComponent.h"
#include "InventoryRegistry.h"
#include "ModularWeapon.h"

BEGIN_DEFINE_SPEC(FInventoryWeaponAmmoSpec, "ModularInventoryWeapons.Ammo", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
	TUniquePtr<FInventoryWeaponTestWorld> World;

	/** Gives the player a gun with some rounds, without equipping it. */
	FInventoryItemHandle GiveGun(UInventoryItemDefinition* Gun, int32 Rounds)
	{
		const FInventoryItemHandle Item = World->Give(Gun);
		World->GetRegistry().SetTagValue(Item, WeaponTest::Rounds, static_cast<float>(Rounds));
		return Item;
	}

	/** Gives the player a gun with some rounds, and takes it in their hands. */
	FInventoryItemHandle HoldGun(UInventoryItemDefinition* Gun, int32 Rounds)
	{
		const FInventoryItemHandle Item = GiveGun(Gun, Rounds);
		World->Hold(Item);
		return Item;
	}

	/** Reloads the weapon that is out, and waits until that is over. */
	void ReloadAndWait()
	{
		World->Reload();
		World->Run(1.5f * FInventoryWeaponTestWorld::ReloadTime);
	}
END_DEFINE_SPEC(FInventoryWeaponAmmoSpec)

void FInventoryWeaponAmmoSpec::Define()
{
	BeforeEach([this]()
	{
		World = MakeUnique<FInventoryWeaponTestWorld>(*this);
		World->AddPlayer();
	});

	AfterEach([this]()
	{
		World.Reset();
	});

	Describe("Spare rounds", [this]()
	{
		It("are in every stack of the magazine's ammo, wherever it is in the inventory", [this]()
		{
			World->Give(World->Bullets, 40);
			World->Give(World->Bullets, 5, WeaponTest::List);
			const FInventoryItemHandle Pouch = World->Give(World->Pouch);
			World->GetRegistry().AddItem(FInventoryItemSpec(World->Bullets, 7), World->GetRegistry().FindItemContainer(Pouch, WeaponTest::PouchInside));

			HoldGun(World->Pistol, 12);
			TestEqual(TEXT("Spare rounds"), World->Component->GetSpareRounds(), 52);
		});

		It("are in stacks whose tag is one under the magazine's too", [this]()
		{
			World->Give(World->Bullets, 10);
			World->Give(World->HeavyBullets, 8);
			HoldGun(World->Pistol, 12);
			TestEqual(TEXT("Spare rounds"), World->Component->GetSpareRounds(), 18);
		});

		It("aren't in stacks of other ammo", [this]()
		{
			World->Give(World->Shells, 10);
			World->Give(World->Stone);
			HoldGun(World->Pistol, 12);
			TestEqual(TEXT("Spare rounds"), World->Component->GetSpareRounds(), 0);
		});

		It("aren't in weapons that have the tag of their ammo", [this]()
		{
			World->Axe->Tags.AddTag(WeaponTest::Bullet);
			World->Give(World->Axe);
			HoldGun(World->Pistol, 12);
			TestEqual(TEXT("Spare rounds"), World->Component->GetSpareRounds(), 0);
		});

		It("aren't in the inventory of someone else", [this]()
		{
			World->TakeAway(World->Give(World->Bullets, 20));
			HoldGun(World->Pistol, 12);
			TestEqual(TEXT("Spare rounds"), World->Component->GetSpareRounds(), 0);
		});

		It("are -1 when they never run out", [this]()
		{
			World->Component->bEndlessSpareAmmo = true;
			HoldGun(World->Pistol, 12);
			TestEqual(TEXT("Spare rounds"), World->Component->GetSpareRounds(), -1);
		});
	});

	Describe("A reload", [this]()
	{
		It("takes the rounds out of the inventory", [this]()
		{
			World->Give(World->Bullets, 30);
			HoldGun(World->Pistol, 2);
			ReloadAndWait();
			TestEqual(TEXT("Rounds"), World->Component->GetRounds(), 12);
			TestEqual(TEXT("Bullets left"), World->CountItems(World->Bullets), 20);
		});

		It("empties the first stack before it takes from the next", [this]()
		{
			const FInventoryItemHandle First = World->Give(World->Bullets, 5);
			const FInventoryItemHandle Second = World->Give(World->Bullets, 30, WeaponTest::List);
			HoldGun(World->Pistol, 0);
			ReloadAndWait();
			TestEqual(TEXT("Rounds"), World->Component->GetRounds(), 12);
			TestEqual(TEXT("Bullets left in the first stack"), World->GetCount(First), 0);
			TestEqual(TEXT("Bullets left in the second stack"), World->GetCount(Second), 23);
		});

		It("loads what there is when the stacks run empty", [this]()
		{
			World->Give(World->Bullets, 5);
			World->Give(World->Bullets, 3, WeaponTest::List);
			HoldGun(World->Pistol, 0);
			ReloadAndWait();
			TestEqual(TEXT("Rounds"), World->Component->GetRounds(), 8);
			TestEqual(TEXT("Bullets left"), World->CountItems(World->Bullets), 0);
		});

		It("takes all of it in one change of the inventory", [this]()
		{
			World->Give(World->Bullets, 5);
			World->Give(World->Bullets, 30, WeaponTest::List);
			HoldGun(World->Pistol, 0);

			TArray<int32> SpareRoundsSeen;
			World->Inventory->AtChange = [this, &SpareRoundsSeen]()
			{
				SpareRoundsSeen.AddUnique(World->CountItems(World->Bullets));
			};
			ReloadAndWait();
			World->Inventory->AtChange = nullptr;
			TestEqual(TEXT("Numbers of bullets others saw in the inventory"), SpareRoundsSeen.Num(), 1);
			TestTrue(TEXT("They saw what is left in the end"), SpareRoundsSeen.Contains(23));
		});

		It("has the rounds in the gun by the time the inventory tells that they left it", [this]()
		{
			World->Give(World->Bullets, 30);
			const FInventoryItemHandle Pistol = HoldGun(World->Pistol, 2);

			// All the player carries is what's in the bag and what's in the gun, and a reload only moves it.
			TArray<int32> BulletsSeen;
			World->Inventory->AtChange = [this, Pistol, &BulletsSeen]()
			{
				BulletsSeen.AddUnique(World->CountItems(World->Bullets) + World->Component->GetItemRounds(Pistol));
			};
			ReloadAndWait();
			World->Inventory->AtChange = nullptr;
			TestTrue(TEXT("Others saw the same 32 bullets all along"), BulletsSeen == TArray<int32>({ 32 }));
		});

		It("never eats a weapon that has the tag of its ammo", [this]()
		{
			World->Axe->Tags.AddTag(WeaponTest::Bullet);
			const FInventoryItemHandle Axe = World->Give(World->Axe);
			World->Give(World->Bullets, 5);
			HoldGun(World->Pistol, 0);
			ReloadAndWait();
			TestEqual(TEXT("Rounds"), World->Component->GetRounds(), 5);
			TestTrue(TEXT("The axe is still there"), World->Inventory->OwnsItem(Axe));
		});

		It("takes nothing out of the inventory when they never run out", [this]()
		{
			World->Component->bEndlessSpareAmmo = true;
			World->Give(World->Bullets, 5);
			HoldGun(World->Pistol, 0);
			ReloadAndWait();
			TestEqual(TEXT("Rounds"), World->Component->GetRounds(), 12);
			TestEqual(TEXT("Bullets left"), World->CountItems(World->Bullets), 5);
		});

		It("takes one after another for a gun that is loaded one at a time", [this]()
		{
			World->Give(World->Shells, 10);
			HoldGun(World->Shotgun, 3);
			World->Reload();
			World->Run(FInventoryWeaponTestWorld::ReloadTime + 0.1f);
			TestEqual(TEXT("Rounds after the time for one"), World->Component->GetRounds(), 4);
			TestEqual(TEXT("Shells left after the time for one"), World->CountItems(World->Shells), 9);

			World->Run(FInventoryWeaponTestWorld::ReloadTime);
			TestEqual(TEXT("Rounds after the time for two"), World->Component->GetRounds(), 5);
			TestEqual(TEXT("Shells left after the time for two"), World->CountItems(World->Shells), 8);

			World->Run(3.0f * FInventoryWeaponTestWorld::ReloadTime);
			TestEqual(TEXT("Rounds in the end"), World->Component->GetRounds(), 6);
			TestEqual(TEXT("Shells left in the end"), World->CountItems(World->Shells), 7);
		});
	});

	Describe("Load Weapon From Stack", [this]()
	{
		It("fills a gun at once, and leaves the rest in the stack", [this]()
		{
			const FInventoryItemHandle Pistol = HoldGun(World->Pistol, 10);
			const FInventoryItemHandle Stack = World->Give(World->Bullets, 30);
			TestEqual(TEXT("Rounds that went in"), World->Component->LoadWeaponFromStack(Pistol, Stack), 2);
			TestEqual(TEXT("Rounds"), World->Component->GetRounds(), 12);
			TestEqual(TEXT("Bullets left in the stack"), World->GetCount(Stack), 28);
		});

		It("takes only from that stack", [this]()
		{
			const FInventoryItemHandle Pistol = HoldGun(World->Pistol, 0);
			const FInventoryItemHandle First = World->Give(World->Bullets, 30);
			const FInventoryItemHandle Second = World->Give(World->Bullets, 5, WeaponTest::List);
			TestEqual(TEXT("Rounds that went in"), World->Component->LoadWeaponFromStack(Pistol, Second), 5);
			TestEqual(TEXT("Rounds"), World->Component->GetRounds(), 5);
			TestEqual(TEXT("Bullets left in the other stack"), World->GetCount(First), 30);
			TestEqual(TEXT("Bullets left in the stack"), World->GetCount(Second), 0);
		});

		It("is one change of the inventory", [this]()
		{
			const FInventoryItemHandle Pistol = HoldGun(World->Pistol, 0);
			const FInventoryItemHandle Stack = World->Give(World->Bullets, 30);
			World->Inventory->TakeChanges();
			World->Component->LoadWeaponFromStack(Pistol, Stack);
			TestEqual(TEXT("Changes"), World->Inventory->TakeChanges(), 1);
		});

		It("loads a gun that was never equipped", [this]()
		{
			const FInventoryItemHandle Pistol = GiveGun(World->Pistol, 3);
			const FInventoryItemHandle Stack = World->Give(World->Bullets, 30);
			TestEqual(TEXT("Rounds that went in"), World->Component->LoadWeaponFromStack(Pistol, Stack), 9);
			TestEqual(TEXT("Rounds"), World->Component->GetItemRounds(Pistol), 12);
			TestEqual(TEXT("Rounds of the item"), World->GetRegistry().GetTagValue(Pistol, WeaponTest::Rounds), 12.0f);
		});

		It("counts the room an attachment gives", [this]()
		{
			const FInventoryItemHandle Pistol = GiveGun(World->Pistol, 3);
			World->Attach(World->Give(World->Magazine), Pistol);
			const FInventoryItemHandle Stack = World->Give(World->Bullets, 30);
			TestEqual(TEXT("Rounds that went in"), World->Component->LoadWeaponFromStack(Pistol, Stack), 14);
		});

		It("loads nothing from a stack that doesn't fit", [this]()
		{
			const FInventoryItemHandle Pistol = GiveGun(World->Pistol, 3);
			const FInventoryItemHandle Shells = World->Give(World->Shells, 10);
			World->Inventory->TakeChanges();
			TestEqual(TEXT("Rounds that went in"), World->Component->LoadWeaponFromStack(Pistol, Shells), 0);
			TestEqual(TEXT("Shells left"), World->GetCount(Shells), 10);
			TestEqual(TEXT("Changes"), World->Inventory->TakeChanges(), 0);
		});

		It("loads nothing into a full gun", [this]()
		{
			const FInventoryItemHandle Pistol = GiveGun(World->Pistol, 12);
			const FInventoryItemHandle Stack = World->Give(World->Bullets, 30);
			World->Inventory->TakeChanges();
			TestEqual(TEXT("Rounds that went in"), World->Component->LoadWeaponFromStack(Pistol, Stack), 0);
			TestEqual(TEXT("Bullets left"), World->GetCount(Stack), 30);
			TestEqual(TEXT("Changes"), World->Inventory->TakeChanges(), 0);
		});

		It("loads nothing into something that isn't a weapon, or has no magazine", [this]()
		{
			const FInventoryItemHandle Stack = World->Give(World->Bullets, 30);
			TestEqual(TEXT("Rounds that went into a lantern"), World->Component->LoadWeaponFromStack(World->Give(World->Lantern), Stack), 0);
			TestEqual(TEXT("Rounds that went into a knife"), World->Component->LoadWeaponFromStack(World->Give(World->Knife), Stack), 0);
			TestEqual(TEXT("Rounds that went into nothing"), World->Component->LoadWeaponFromStack(FInventoryItemHandle(), Stack), 0);
			TestEqual(TEXT("Bullets left"), World->GetCount(Stack), 30);
		});

		It("sees what the call before it did in the same transaction", [this]()
		{
			const FInventoryItemHandle Pistol = HoldGun(World->Pistol, 0);
			const FInventoryItemHandle First = World->Give(World->Bullets, 5);
			const FInventoryItemHandle Second = World->Give(World->Bullets, 30, WeaponTest::List);
			World->Inventory->TakeChanges();

			int32 FromFirst = 0;
			int32 FromSecond = 0;
			World->GetRegistry().RunTransaction([&]()
			{
				FromFirst = World->Component->LoadWeaponFromStack(Pistol, First);
				FromSecond = World->Component->LoadWeaponFromStack(Pistol, Second);
				return EInventoryError::None;
			});
			TestEqual(TEXT("Rounds from the first stack"), FromFirst, 5);
			TestEqual(TEXT("Rounds from the second stack"), FromSecond, 7);
			TestEqual(TEXT("Rounds"), World->Component->GetRounds(), 12);
			TestEqual(TEXT("Bullets left"), World->CountItems(World->Bullets), 23);
			TestEqual(TEXT("Changes"), World->Inventory->TakeChanges(), 1);
		});

		It("is undone with the transaction it's called in", [this]()
		{
			const FInventoryItemHandle Pistol = HoldGun(World->Pistol, 0);
			const FInventoryItemHandle First = World->Give(World->Bullets, 5);
			const FInventoryItemHandle Second = World->Give(World->Bullets, 30, WeaponTest::List);
			World->GetRegistry().RunTransaction([&]()
			{
				World->Component->LoadWeaponFromStack(Pistol, First);
				World->Component->LoadWeaponFromStack(Pistol, Second);
				return EInventoryError::Rejected;
			});
			TestEqual(TEXT("Rounds"), World->Component->GetRounds(), 0);
			TestEqual(TEXT("Bullets in the first stack"), World->GetCount(First), 5);
			TestEqual(TEXT("Bullets in the second stack"), World->GetCount(Second), 30);
		});
	});

	Describe("An item's ammo", [this]()
	{
		It("is what its magazine takes, and nothing else", [this]()
		{
			const FInventoryItemHandle Pistol = World->Give(World->Pistol);
			TestTrue(TEXT("Bullets load a pistol"), World->Component->IsAmmoForItem(Pistol, World->Give(World->Bullets)));
			TestTrue(TEXT("Heavy bullets load a pistol"), World->Component->IsAmmoForItem(Pistol, World->Give(World->HeavyBullets)));
			TestFalse(TEXT("Shells load a pistol"), World->Component->IsAmmoForItem(Pistol, World->Give(World->Shells)));
			TestFalse(TEXT("A stone loads a pistol"), World->Component->IsAmmoForItem(Pistol, World->Give(World->Stone)));
			TestFalse(TEXT("A pistol loads itself"), World->Component->IsAmmoForItem(Pistol, Pistol));
			TestFalse(TEXT("Nothing loads a pistol"), World->Component->IsAmmoForItem(Pistol, FInventoryItemHandle()));
		});

		It("doesn't exist for an item without a magazine", [this]()
		{
			const FInventoryItemHandle Bullets = World->Give(World->Bullets);
			TestFalse(TEXT("Bullets load a knife"), World->Component->IsAmmoForItem(World->Give(World->Knife), Bullets));
			TestFalse(TEXT("Bullets load a lantern"), World->Component->IsAmmoForItem(World->Give(World->Lantern), Bullets));
		});

		It("isn't another weapon that has its tag", [this]()
		{
			World->Axe->Tags.AddTag(WeaponTest::Bullet);
			TestFalse(TEXT("An axe loads a pistol"), World->Component->IsAmmoForItem(World->Give(World->Pistol), World->Give(World->Axe)));
		});

		It("is counted for one that was never equipped", [this]()
		{
			World->Give(World->Bullets, 40);
			World->Give(World->Shells, 6);
			TestEqual(TEXT("Rounds for a pistol"), World->Component->GetItemSpareRounds(World->Give(World->Pistol)), 40);
			TestEqual(TEXT("Rounds for a shotgun"), World->Component->GetItemSpareRounds(World->Give(World->Shotgun)), 6);
			TestEqual(TEXT("Rounds for a knife"), World->Component->GetItemSpareRounds(World->Give(World->Knife)), 0);
			TestEqual(TEXT("Rounds for a lantern"), World->Component->GetItemSpareRounds(World->Give(World->Lantern)), 0);
		});

		It("is -1 when it never runs out", [this]()
		{
			World->Component->bEndlessSpareAmmo = true;
			TestEqual(TEXT("Rounds for a pistol"), World->Component->GetItemSpareRounds(World->Give(World->Pistol)), -1);
		});
	});

	Describe("On Ammo Changed", [this]()
	{
		BeforeEach([this]()
		{
			// Two guns whose weapons the player has, with the pistol out.
			World->Hold(World->Give(World->Shotgun));
			World->Hold(World->Give(World->Pistol));
		});

		It("comes once when ammo is picked up, only for the weapon that uses it", [this]()
		{
			World->Give(World->Bullets, 10);
			World->RunFrame();
			TestEqual(TEXT("Weapons it came for"), World->Component->TakeAmmoChanges(), FString(TEXT("Pistol")));
		});

		It("comes for a weapon that is put away too", [this]()
		{
			World->Give(World->Shells, 10);
			World->RunFrame();
			TestEqual(TEXT("Weapons it came for"), World->Component->TakeAmmoChanges(), FString(TEXT("Shotgun")));
		});

		It("comes for ammo whose tag is one under the magazine's", [this]()
		{
			World->Give(World->HeavyBullets, 10);
			World->RunFrame();
			TestEqual(TEXT("Weapons it came for"), World->Component->TakeAmmoChanges(), FString(TEXT("Pistol")));
		});

		It("comes once when ammo is dropped", [this]()
		{
			const FInventoryItemHandle Bullets = World->Give(World->Bullets, 10);
			World->RunFrame();
			World->Component->TakeAmmoChanges();

			World->Inventory->DropItem(Bullets, 4);
			World->RunFrame();
			TestEqual(TEXT("Weapons it came for"), World->Component->TakeAmmoChanges(), FString(TEXT("Pistol")));
		});

		It("comes once for a reload, also for each other gun that uses the same ammo", [this]()
		{
			const FInventoryItemHandle Pistol = World->Equipment->GetEquippedItem(WeaponTest::RightHand);
			World->Hold(World->Give(World->Rifle));
			World->Hold(Pistol);
			World->Give(World->Bullets, 30);
			World->GetRegistry().SetTagValue(Pistol, WeaponTest::Rounds, 2.0f);
			World->RunFrame();
			World->Component->TakeAmmoChanges();

			ReloadAndWait();
			TestEqual(TEXT("Rounds"), World->Component->GetRounds(), 12);
			TestEqual(TEXT("Weapons it came for"), World->Component->TakeAmmoChanges(), FString(TEXT("Pistol, Rifle")));
		});

		It("comes once when something else changes the rounds of an item", [this]()
		{
			World->GetRegistry().SetTagValue(World->Equipment->GetEquippedItem(WeaponTest::RightHand), WeaponTest::Rounds, 3.0f);
			World->RunFrame();
			TestEqual(TEXT("Weapons it came for"), World->Component->TakeAmmoChanges(), FString(TEXT("Pistol")));
		});

		It("doesn't come when anything else in the inventory changes", [this]()
		{
			const FInventoryItemHandle Stone = World->Give(World->Stone);
			World->Give(World->Arrows, 5);
			World->GetRegistry().SetTagValue(Stone, WeaponTest::Damage, 3.0f);
			World->GetRegistry().RemoveItem(Stone);
			World->RunFrame();
			TestEqual(TEXT("Weapons it came for"), World->Component->TakeAmmoChanges(), FString());
		});

		It("doesn't come when ammo only moves within the inventory", [this]()
		{
			const FInventoryItemHandle Bullets = World->Give(World->Bullets, 10);
			World->RunFrame();
			World->Component->TakeAmmoChanges();

			World->GetRegistry().MoveItem(Bullets, World->Inventory->GetContainer(WeaponTest::List));
			World->RunFrame();
			TestEqual(TEXT("Weapons it came for"), World->Component->TakeAmmoChanges(), FString());
		});
	});

	Describe("A bow without a magazine", [this]()
	{
		It("uses up arrows from the inventory", [this]()
		{
			World->Give(World->Arrows, 2);
			World->Hold(World->Give(World->Bow));
			World->Attack();
			TestEqual(TEXT("Arrows left after an attack"), World->CountItems(World->Arrows), 1);
			World->Attack();
			TestEqual(TEXT("Arrows left after two attacks"), World->CountItems(World->Arrows), 0);
			TestEqual(TEXT("Attacks"), World->Component->TakeAttacks(), FString(TEXT("Bow, Bow")));
		});

		It("can't attack without arrows", [this]()
		{
			World->Give(World->Bullets, 5);
			World->Hold(World->Give(World->Bow));
			World->Attack();
			TestEqual(TEXT("Attacks"), World->Component->TakeAttacks(), FString());
			TestEqual(TEXT("Bullets left"), World->CountItems(World->Bullets), 5);
		});
	});

	Describe("Add Spare Ammo", [this]()
	{
		It("does nothing, and says in a warning where ammo belongs", [this]()
		{
			AddExpectedMessage(TEXT("[Aa]mmo"), ELogVerbosity::Warning, EAutomationExpectedMessageFlags::Contains, 1);
			HoldGun(World->Pistol, 0);
			World->Inventory->TakeChanges();
			World->Component->AddSpareAmmo(WeaponTest::Bullet, 10);
			TestEqual(TEXT("Spare rounds"), World->Component->GetSpareRounds(), 0);
			TestEqual(TEXT("Changes of the inventory"), World->Inventory->TakeChanges(), 0);
		});
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS
