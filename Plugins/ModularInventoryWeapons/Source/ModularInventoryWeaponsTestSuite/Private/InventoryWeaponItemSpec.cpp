#include "InventoryWeaponTestWorld.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"

#include "Actions/ModularWeaponAction.h"
#include "Data/InventoryItemDefinition.h"
#include "InventoryGameplayTags.h"
#include "InventoryRegistry.h"
#include "ModularWeapon.h"
#include "ModularWeaponDefinition.h"

BEGIN_DEFINE_SPEC(FInventoryWeaponItemSpec, "ModularInventoryWeapons.Item", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
	TUniquePtr<FInventoryWeaponTestWorld> World;

	/** Adds a stat to the Stats of an item's weapon asset. */
	static void ListStat(const UInventoryItemDefinition* Item, FGameplayTag Stat, float Number)
	{
		FModularWeaponStat& Listed = FInventoryWeaponTestWorld::GetAsset(Item).Stats.AddDefaulted_GetRef();
		Listed.Stat = Stat;
		Listed.Number = FScalableFloat(Number);
	}

	/** Puts an item in the bag, at a cell of its grid. */
	FInventoryItemHandle GiveAt(UInventoryItemDefinition* Definition, FIntPoint Cell)
	{
		const FInventoryItemHandle Item = World->Give(Definition);
		World->GetRegistry().MoveItem(Item, World->Inventory->GetContainer(WeaponTest::Bag), FInventoryPlacement::AtCell(Cell));
		return Item;
	}

	/** Takes an item in the player's hands, and asks its weapon for a stat. */
	float GetStatInHand(FInventoryItemHandle Item, FGameplayTag Stat)
	{
		return World->Component->GetStat(Stat, &World->Hold(Item));
	}

	/** Whether a line under the first one of Explain Stat has both a name and a number. */
	static bool HasLine(const FString& Explanation, const TCHAR* Name, const TCHAR* Number)
	{
		TArray<FString> Lines;
		Explanation.ParseIntoArrayLines(Lines);
		for (int32 Index = 1; Index < Lines.Num(); ++Index)
		{
			if (Lines[Index].Contains(Name) && Lines[Index].Contains(Number))
			{
				return true;
			}
		}
		return false;
	}
END_DEFINE_SPEC(FInventoryWeaponItemSpec)

void FInventoryWeaponItemSpec::Define()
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

	Describe("A stat", [this]()
	{
		It("comes from the item, and not from the Stats of the weapon asset", [this]()
		{
			ListStat(World->Pistol, WeaponTest::Damage, 99.0f);
			TestEqual(TEXT("Damage"), GetStatInHand(World->Give(World->Pistol), WeaponTest::Damage), 10.0f);
		});

		It("has what an attachment adds on top of the item's", [this]()
		{
			const FInventoryItemHandle Pistol = World->Give(World->Pistol);
			World->Attach(World->Give(World->Barrel), Pistol);
			TestEqual(TEXT("Damage"), GetStatInHand(Pistol, WeaponTest::Damage), 15.0f);
		});

		It("has what a socket adds on top of the item's", [this]()
		{
			const FInventoryItemHandle Pistol = GiveAt(World->Pistol, FIntPoint(3, 3));
			GiveAt(World->Whetstone, FIntPoint(3, 4));
			TestEqual(TEXT("Damage"), GetStatInHand(Pistol, WeaponTest::Damage), 13.0f);
		});

		It("changes at once when an attachment goes on or comes off the weapon that is out", [this]()
		{
			const FInventoryItemHandle Pistol = World->Give(World->Pistol);
			const FInventoryItemHandle Barrel = World->Give(World->Barrel);
			UModularWeapon& Weapon = World->Hold(Pistol);

			World->Attach(Barrel, Pistol);
			TestEqual(TEXT("Damage with the barrel"), World->Component->GetStat(WeaponTest::Damage, &Weapon), 15.0f);
			World->PutInBag(Barrel);
			TestEqual(TEXT("Damage without it"), World->Component->GetStat(WeaponTest::Damage, &Weapon), 10.0f);
		});

		It("comes from the Stats of the weapon asset when the item doesn't have it", [this]()
		{
			ListStat(World->Pistol, WeaponTest::Speed, 2.0f);
			TestEqual(TEXT("Speed"), GetStatInHand(World->Give(World->Pistol), WeaponTest::Speed), 2.0f);
		});

		It("has what an attachment and a socket add on top of the one in the weapon asset", [this]()
		{
			ListStat(World->Pistol, WeaponTest::Speed, 2.0f);
			World->Barrel->AttachmentValueModifiers.Emplace(WeaponTest::Speed, 0.5f);
			World->Whetstone->Sockets[0].ValueModifiers.Emplace(WeaponTest::Speed, 0.25f);

			const FInventoryItemHandle Pistol = GiveAt(World->Pistol, FIntPoint(3, 3));
			GiveAt(World->Whetstone, FIntPoint(3, 4));
			World->Attach(World->Give(World->Barrel), Pistol);
			TestEqual(TEXT("Speed"), GetStatInHand(Pistol, WeaponTest::Speed), 2.75f);
		});

		It("counts as 1 when nobody has it", [this]()
		{
			TestEqual(TEXT("Speed"), GetStatInHand(World->Give(World->Pistol), WeaponTest::Speed), 1.0f);
		});

		It("has what an attachment adds on top of that 1", [this]()
		{
			World->Barrel->AttachmentValueModifiers.Emplace(WeaponTest::Speed, 0.5f);
			const FInventoryItemHandle Pistol = World->Give(World->Pistol);
			World->Attach(World->Give(World->Barrel), Pistol);
			TestEqual(TEXT("Speed"), GetStatInHand(Pistol, WeaponTest::Speed), 1.5f);
		});
	});

	Describe("An item that was never equipped", [this]()
	{
		It("has the stats it has once it's equipped", [this]()
		{
			ListStat(World->Pistol, WeaponTest::Speed, 2.0f);
			const FInventoryItemHandle Pistol = World->Give(World->Pistol);
			World->Attach(World->Give(World->Barrel), Pistol);

			const float Damage = World->Component->GetItemStat(Pistol, WeaponTest::Damage);
			const float Speed = World->Component->GetItemStat(Pistol, WeaponTest::Speed);
			const float Durability = World->Component->GetItemStat(Pistol, WeaponTest::Durability);
			TestEqual(TEXT("Damage, from the item and its barrel"), Damage, 15.0f);
			TestEqual(TEXT("Speed, from the weapon asset"), Speed, 2.0f);
			TestEqual(TEXT("Durability, which nobody has"), Durability, 1.0f);

			const UModularWeapon& Weapon = World->Hold(Pistol);
			TestEqual(TEXT("Damage once it's equipped"), World->Component->GetStat(WeaponTest::Damage, &Weapon), Damage);
			TestEqual(TEXT("Speed once it's equipped"), World->Component->GetStat(WeaponTest::Speed, &Weapon), Speed);
			TestEqual(TEXT("Durability once it's equipped"), World->Component->GetStat(WeaponTest::Durability, &Weapon), Durability);
		});

		It("has the rounds and the room it has once it's equipped", [this]()
		{
			const FInventoryItemHandle Pistol = World->Give(World->Pistol);
			World->Attach(World->Give(World->Magazine), Pistol);
			World->GetRegistry().SetTagValue(Pistol, WeaponTest::Rounds, 5.0f);
			TestEqual(TEXT("Rounds"), World->Component->GetItemRounds(Pistol), 5);
			TestEqual(TEXT("Room"), World->Component->GetItemMagazineSize(Pistol), 17);

			const UModularWeapon& Weapon = World->Hold(Pistol);
			TestEqual(TEXT("Rounds once it's equipped"), World->Component->GetRounds(&Weapon), 5);
			TestEqual(TEXT("Room once it's equipped"), World->Component->GetMagazineSize(&Weapon), 17);
		});

		It("keeps saying the same once it's equipped", [this]()
		{
			const FInventoryItemHandle Pistol = World->Give(World->Pistol);
			World->Hold(Pistol);
			World->Attack();
			TestEqual(TEXT("Rounds"), World->Component->GetItemRounds(Pistol), 11);
			TestEqual(TEXT("Room"), World->Component->GetItemMagazineSize(Pistol), 12);
			TestEqual(TEXT("Damage"), World->Component->GetItemStat(Pistol, WeaponTest::Damage), 10.0f);
		});

		It("has no rounds and no room without a magazine", [this]()
		{
			const FInventoryItemHandle Knife = World->Give(World->Knife);
			TestEqual(TEXT("Rounds"), World->Component->GetItemRounds(Knife), 0);
			TestEqual(TEXT("Room"), World->Component->GetItemMagazineSize(Knife), 0);
		});
	});

	Describe("An item that isn't a weapon", [this]()
	{
		It("says so", [this]()
		{
			TestFalse(TEXT("The lantern is a weapon"), World->Component->IsWeaponItem(World->Give(World->Lantern)));
			TestTrue(TEXT("The pistol is a weapon"), World->Component->IsWeaponItem(World->Give(World->Pistol)));
			TestFalse(TEXT("No item is a weapon"), World->Component->IsWeaponItem(FInventoryItemHandle()));
		});

		It("has no stats, no rounds and no room, whatever its tag values are", [this]()
		{
			World->Lantern->TagValues.Emplace(WeaponTest::Damage, 3.0f);
			World->Lantern->TagValues.Emplace(WeaponTest::Capacity, 4.0f);
			World->Lantern->TagValues.Emplace(WeaponTest::Rounds, 2.0f);
			const FInventoryItemHandle Lantern = World->Give(World->Lantern);
			TestEqual(TEXT("Damage"), World->Component->GetItemStat(Lantern, WeaponTest::Damage), 0.0f);
			TestEqual(TEXT("Rounds"), World->Component->GetItemRounds(Lantern), 0);
			TestEqual(TEXT("Room"), World->Component->GetItemMagazineSize(Lantern), 0);
		});
	});

	Describe("The rounds of a gun", [this]()
	{
		It("are those its item has", [this]()
		{
			const FInventoryItemHandle Pistol = World->Give(World->Pistol);
			World->GetRegistry().SetTagValue(Pistol, WeaponTest::Rounds, 7.0f);
			TestEqual(TEXT("Rounds"), World->Component->GetRounds(&World->Hold(Pistol)), 7);
		});

		It("start with those in the Stats of its weapon asset", [this]()
		{
			ListStat(World->Pistol, WeaponTest::Rounds, 4.0f);
			const FInventoryItemHandle Pistol = World->Give(World->Pistol);
			TestEqual(TEXT("Rounds before it's equipped"), World->Component->GetItemRounds(Pistol), 4);
			TestEqual(TEXT("Rounds"), World->Component->GetRounds(&World->Hold(Pistol)), 4);
		});

		It("start full when neither has any", [this]()
		{
			const FInventoryItemHandle Pistol = World->Give(World->Pistol);
			TestEqual(TEXT("Rounds before it's equipped"), World->Component->GetItemRounds(Pistol), 12);
			TestEqual(TEXT("Rounds"), World->Component->GetRounds(&World->Hold(Pistol)), 12);
		});

		It("stay at 0 once the gun is empty", [this]()
		{
			ListStat(World->Pistol, WeaponTest::Rounds, 4.0f);
			const FInventoryItemHandle Pistol = World->Give(World->Pistol);
			World->GetRegistry().SetTagValue(Pistol, WeaponTest::Rounds, 0.0f);
			TestEqual(TEXT("Rounds before it's equipped"), World->Component->GetItemRounds(Pistol), 0);
			TestEqual(TEXT("Rounds"), World->Component->GetRounds(&World->Hold(Pistol)), 0);
		});

		It("start full with the room an attachment gave it before", [this]()
		{
			const FInventoryItemHandle Pistol = World->Give(World->Pistol);
			World->Attach(World->Give(World->Magazine), Pistol);
			TestEqual(TEXT("Rounds before it's equipped"), World->Component->GetItemRounds(Pistol), 17);
			TestEqual(TEXT("Rounds"), World->Component->GetRounds(&World->Hold(Pistol)), 17);
		});

		It("are written to its item the first time it's equipped", [this]()
		{
			const FInventoryItemHandle Pistol = World->Give(World->Pistol);
			TestFalse(TEXT("The item has rounds of its own before"), World->GetRegistry().HasTagValue(Pistol, WeaponTest::Rounds));
			World->Hold(Pistol);
			TestTrue(TEXT("The item has rounds of its own"), World->GetRegistry().HasTagValue(Pistol, WeaponTest::Rounds));
			TestEqual(TEXT("Its rounds"), World->GetRegistry().GetTagValue(Pistol, WeaponTest::Rounds), 12.0f);
		});

		It("aren't written to an item that stacks, so its stacks still go together", [this]()
		{
			World->LetStack(*World->Shotgun, 3);
			const FInventoryItemHandle Held = World->Give(World->Shotgun);
			World->Hold(Held);
			TestFalse(TEXT("The item has rounds of its own"), World->GetRegistry().HasTagValue(Held, WeaponTest::Rounds));

			World->Give(World->Shotgun);
			TestEqual(TEXT("Shotguns in the stack after another one was picked up"), World->GetCount(Held), 2);
		});

		It("go down on its item with each attack", [this]()
		{
			const FInventoryItemHandle Pistol = World->Give(World->Pistol);
			World->Hold(Pistol);
			World->Attack();
			World->Attack();
			TestEqual(TEXT("Rounds of the item"), World->GetRegistry().GetTagValue(Pistol, WeaponTest::Rounds), 10.0f);
			TestEqual(TEXT("Rounds"), World->Component->GetRounds(), 10);
		});

		It("follow its item at once when something else changes them", [this]()
		{
			const FInventoryItemHandle Pistol = World->Give(World->Pistol);
			World->Hold(Pistol);
			World->GetRegistry().SetTagValue(Pistol, WeaponTest::Rounds, 3.0f);
			TestEqual(TEXT("Rounds"), World->Component->GetRounds(), 3);
		});
	});

	Describe("An extended magazine", [this]()
	{
		It("gives a gun more room, but no rounds", [this]()
		{
			const FInventoryItemHandle Pistol = World->Give(World->Pistol);
			const FInventoryItemHandle Magazine = World->Give(World->Magazine);
			World->Hold(Pistol);
			TestEqual(TEXT("Room before"), World->Component->GetMagazineSize(), 12);

			World->Attach(Magazine, Pistol);
			TestEqual(TEXT("Room"), World->Component->GetMagazineSize(), 17);
			TestEqual(TEXT("Rounds"), World->Component->GetRounds(), 12);
		});

		It("leaves the rounds in the gun when it's taken off", [this]()
		{
			const FInventoryItemHandle Pistol = World->Give(World->Pistol);
			const FInventoryItemHandle Magazine = World->Give(World->Magazine);
			World->Attach(Magazine, Pistol);
			World->Hold(Pistol);
			TestEqual(TEXT("Rounds with it"), World->Component->GetRounds(), 17);

			World->PutInBag(Magazine);
			TestEqual(TEXT("Rounds without it"), World->Component->GetRounds(), 17);
			TestEqual(TEXT("Room without it"), World->Component->GetMagazineSize(), 12);
		});

		It("leaves nothing to reload when it's taken off a full gun", [this]()
		{
			const FInventoryItemHandle Pistol = World->Give(World->Pistol);
			const FInventoryItemHandle Magazine = World->Give(World->Magazine);
			World->Give(World->Bullets, 30);
			World->Attach(Magazine, Pistol);
			World->Hold(Pistol);
			World->PutInBag(Magazine);

			World->Reload();
			World->Run(1.5f * FInventoryWeaponTestWorld::ReloadTime);
			TestEqual(TEXT("Rounds"), World->Component->GetRounds(), 17);
			TestEqual(TEXT("Bullets left"), World->CountItems(World->Bullets), 30);
		});
	});

	Describe("An attachment that adds damage", [this]()
	{
		It("makes the hits of its weapon harder", [this]()
		{
			const FInventoryItemHandle Pistol = World->Give(World->Pistol);
			const FInventoryItemHandle Barrel = World->Give(World->Barrel);
			World->Hold(Pistol);
			World->Attack();
			TestEqual(TEXT("Damage without it"), World->Component->TakeDamageDone(), 10.0f);

			World->Attach(Barrel, Pistol);
			World->Attack();
			TestEqual(TEXT("Damage with it"), World->Component->TakeDamageDone(), 15.0f);
		});
	});

	Describe("The level of a weapon", [this]()
	{
		It("is that of its item", [this]()
		{
			const FInventoryItemHandle Pistol = World->Give(World->Pistol);
			World->GetRegistry().SetTagValue(Pistol, InventoryGameplayTags::Item_Level, 3.0f);
			TestEqual(TEXT("Level"), World->Hold(Pistol).GetLevel(), 3);
		});

		It("is 1 when its item has none", [this]()
		{
			TestEqual(TEXT("Level"), World->Hold(World->Give(World->Pistol)).GetLevel(), 1);
		});

		It("is at least 1", [this]()
		{
			const FInventoryItemHandle Pistol = World->Give(World->Pistol);
			World->GetRegistry().SetTagValue(Pistol, InventoryGameplayTags::Item_Level, -2.0f);
			TestEqual(TEXT("Level"), World->Hold(Pistol).GetLevel(), 1);
		});

		It("follows that of its item while it's out", [this]()
		{
			const FInventoryItemHandle Pistol = World->Give(World->Pistol);
			const UModularWeapon& Weapon = World->Hold(Pistol);
			World->GetRegistry().SetTagValue(Pistol, InventoryGameplayTags::Item_Level, 4.0f);
			World->RunFrame();
			TestEqual(TEXT("Level"), Weapon.GetLevel(), 4);
		});

		It("follows that of its item while it's put away", [this]()
		{
			const FInventoryItemHandle Pistol = World->Give(World->Pistol);
			World->Hold(Pistol);
			World->Unequip(Pistol);
			World->RunFrame();
			World->GetRegistry().SetTagValue(Pistol, InventoryGameplayTags::Item_Level, 5.0f);
			TestEqual(TEXT("Level once it's out again"), World->Hold(Pistol).GetLevel(), 5);
		});
	});

	Describe("The tags of a weapon", [this]()
	{
		It("are those of its asset and of its item", [this]()
		{
			const FGameplayTagContainer Tags = World->Hold(World->Give(World->Pistol)).GetWeaponTags();
			TestTrue(TEXT("It has the asset's"), Tags.HasTagExact(WeaponTest::Handgun));
			TestTrue(TEXT("It has the item's"), Tags.HasTagExact(WeaponTest::Rare));
			TestFalse(TEXT("It has those of an attachment it doesn't have"), Tags.HasTagExact(WeaponTest::Loud));
		});

		It("have those an attachment grants for as long as it's on", [this]()
		{
			const FInventoryItemHandle Pistol = World->Give(World->Pistol);
			const FInventoryItemHandle Barrel = World->Give(World->Barrel);
			const UModularWeapon& Weapon = World->Hold(Pistol);
			World->Attach(Barrel, Pistol);
			TestTrue(TEXT("It has the attachment's"), Weapon.GetWeaponTags().HasTagExact(WeaponTest::Loud));
			World->PutInBag(Barrel);
			TestFalse(TEXT("It still has them without it"), Weapon.GetWeaponTags().HasTagExact(WeaponTest::Loud));
		});
	});

	Describe("An item and its weapon", [this]()
	{
		It("are found by each other, also while the weapon is put away", [this]()
		{
			const FInventoryItemHandle Pistol = World->Give(World->Pistol);
			const FInventoryItemHandle Knife = World->Give(World->Knife);
			UModularWeapon& PistolWeapon = World->Hold(Pistol);
			UModularWeapon& KnifeWeapon = World->Hold(Knife);
			TestTrue(TEXT("The item of the pistol"), World->Component->GetItemForWeapon(&PistolWeapon) == Pistol);
			TestTrue(TEXT("The item of the knife"), World->Component->GetItemForWeapon(&KnifeWeapon) == Knife);
			TestTrue(TEXT("The weapon of the pistol"), World->Component->GetWeaponForItem(Pistol) == &PistolWeapon);
			TestTrue(TEXT("The weapon of the knife"), World->Component->GetWeaponForItem(Knife) == &KnifeWeapon);
		});

		It("are still found in On Weapon Unequipped, when the player no longer has the weapon", [this]()
		{
			const FInventoryItemHandle Pistol = World->Give(World->Pistol);
			const UModularWeapon* Weapon = &World->Hold(Pistol);
			bool bCame = false;
			World->Component->ReactOnce(TEXT("Pistol unequipped"), [this, Pistol, Weapon, &bCame]()
			{
				bCame = true;
				TestTrue(TEXT("The item of the pistol"), World->Component->GetItemForWeapon(Weapon) == Pistol);
			});
			World->TakeAway(Pistol);
			TestTrue(TEXT("On Weapon Unequipped came"), bCame);
		});

		It("don't exist for a weapon that isn't an item", [this]()
		{
			const UModularWeapon* Claws = World->Component->EquipWeapon(World->Claws);
			TestNotNull(TEXT("The claws"), Claws);
			TestFalse(TEXT("The claws have an item"), World->Component->GetItemForWeapon(Claws).IsSet());
			TestFalse(TEXT("No weapon has an item"), World->Component->GetItemForWeapon(nullptr).IsSet());
		});

		It("don't exist for an item that isn't a weapon", [this]()
		{
			const FInventoryItemHandle Lantern = World->Give(World->Lantern);
			World->Equip(Lantern);
			World->Run(1.0f);
			TestNull(TEXT("The weapon of the lantern"), World->Component->GetWeaponForItem(Lantern));
		});

		It("don't exist for an item that was never equipped", [this]()
		{
			TestNull(TEXT("The weapon of the pistol"), World->Component->GetWeaponForItem(World->Give(World->Pistol)));
			TestNull(TEXT("The weapon of no item"), World->Component->GetWeaponForItem(FInventoryItemHandle()));
		});
	});

	Describe("Explain Stat", [this]()
	{
		It("has a line for the item", [this]()
		{
			const FString Explanation = World->Component->ExplainStat(WeaponTest::Damage, &World->Hold(World->Give(World->Pistol)));
			TestTrue(FString::Printf(TEXT("A line names the pistol and its 10 in: %s"), *Explanation), HasLine(Explanation, TEXT("Pistol"), TEXT("10")));
		});

		It("has a line for an attachment", [this]()
		{
			const FInventoryItemHandle Pistol = World->Give(World->Pistol);
			World->Attach(World->Give(World->Barrel), Pistol);
			const FString Explanation = World->Component->ExplainStat(WeaponTest::Damage, &World->Hold(Pistol));
			TestTrue(FString::Printf(TEXT("A line names the pistol and its 10 in: %s"), *Explanation), HasLine(Explanation, TEXT("Pistol"), TEXT("10")));
			TestTrue(FString::Printf(TEXT("A line names the barrel and its +5 in: %s"), *Explanation), HasLine(Explanation, TEXT("Barrel"), TEXT("+5")));
		});

		It("has a line for a socket", [this]()
		{
			const FInventoryItemHandle Pistol = GiveAt(World->Pistol, FIntPoint(3, 3));
			GiveAt(World->Whetstone, FIntPoint(3, 4));
			const FString Explanation = World->Component->ExplainStat(WeaponTest::Damage, &World->Hold(Pistol));
			TestTrue(FString::Printf(TEXT("A line names the whetstone and its +3 in: %s"), *Explanation), HasLine(Explanation, TEXT("Whetstone"), TEXT("+3")));
		});
	});

	Describe("The meshes of a weapon", [this]()
	{
		It("are the pieces of its item, so a socket on one is found", [this]()
		{
			World->AddPiece(*World->Pistol).RelativeTransform = FTransform(FVector(0.0, 0.0, 100.0));
			const UModularWeapon& Weapon = World->Hold(World->Give(World->Pistol));
			TestNotNull(TEXT("The mesh with the muzzle"), Weapon.FindMeshWithSocket(TEXT("Muzzle")));
			TestEqual(TEXT("Where the muzzle is"), Weapon.GetWeaponSocketTransform(TEXT("Muzzle")).GetLocation(), FVector(60.0, 0.0, 100.0));
		});

		It("are moved by a Motion, and turned around their own origin", [this]()
		{
			FModularWeaponTimedPose Pose;
			Pose.Time = 0.2f;
			Pose.Move = FVector(-5.0, 0.0, 0.0);
			Pose.Turn = FRotator(90.0, 0.0, 0.0);
			CastChecked<UModularWeaponAction_Reload>(World->GetAsset(World->Pistol).Actions[1])->Animation.Motion.Poses = { Pose };
			World->AddPiece(*World->Pistol).RelativeTransform = FTransform(FVector(30.0, 10.0, -15.0));
			const FInventoryItemHandle Item = World->Give(World->Pistol);
			World->Give(World->Bullets, 5);
			const UModularWeapon& Weapon = World->Hold(Item);
			const auto GetMuzzle = [&Weapon]() { return Weapon.GetWeaponSocketTransform(TEXT("Muzzle")).GetLocation(); };

			World->Attack();
			TestTrue(TEXT("It reloads"), World->Reload());
			World->Run(0.5f);
			TestEqual(TEXT("Where the muzzle is during the reload"), GetMuzzle(), FVector(25.0, 10.0, 45.0), 0.01f);
			World->Run(1.0f);
			TestEqual(TEXT("Where it is after that"), GetMuzzle(), FVector(90.0, 10.0, -15.0), 0.01f);

			// Unequipped in the middle of it, nothing of it stays.
			World->Attack();
			World->Reload();
			World->Run(0.5f);
			World->Unequip(Item);
			World->Hold(Item);
			TestEqual(TEXT("Where it is when it's equipped again"), GetMuzzle(), FVector(90.0, 10.0, -15.0), 0.01f);
		});
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS
