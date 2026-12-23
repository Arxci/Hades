#include "InventoryWeaponTestWorld.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "AbilitySystemComponent.h"
#include "Misc/AutomationTest.h"

#include "Data/InventoryEquipRules.h"
#include "Data/InventoryItemDefinition.h"
#include "Equipment/InventoryEquipmentComponent.h"
#include "InventoryRegistry.h"
#include "ModularWeapon.h"
#include "ModularWeaponDefinition.h"

BEGIN_DEFINE_SPEC(FInventoryWeaponSwitchingSpec, "ModularInventoryWeapons.Switching", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
	TUniquePtr<FInventoryWeaponTestWorld> World;

	// What the player of most tests has: the pistol is out, and the others wait in the bag.
	FInventoryItemHandle Pistol;
	FInventoryItemHandle Knife;
	FInventoryItemHandle Axe;

	/** A little more than a Draw or a Put Away takes. */
	static constexpr float OverSwitchTime = FInventoryWeaponTestWorld::SwitchTime + 0.1f;

	void GivePistolKnifeAndAxe()
	{
		Pistol = World->Give(World->Pistol);
		Knife = World->Give(World->Knife);
		Axe = World->Give(World->Axe);
		World->Hold(Pistol);
	}

	/** Holds an item in the left hand, next to what is in the right one. */
	void HoldInLeftHand(FInventoryItemHandle Item)
	{
		EInventoryError Error = EInventoryError::None;
		World->Equipment->EquipInPlace(Item, WeaponTest::LeftHand, Error);
		TestTrue(TEXT("Equipping an item in the left hand"), Error == EInventoryError::None);
		World->Run(1.0f);
		World->Component->TakeEvents();
	}

	/** Gives the player a cannon on the shoulder, which is an equipment slot, and waits until it's ready. */
	FInventoryItemHandle WearCannon()
	{
		const FInventoryItemHandle Cannon = World->Give(World->Cannon);
		World->Wear(Cannon);
		World->Run(1.0f);
		World->Component->TakeEvents();
		return Cannon;
	}

	/** Leaves room for nothing but the one item that is in the bag. */
	void FillInventory()
	{
		TestTrue(TEXT("The bag is full"), World->GetRegistry().SetCapacity(World->Inventory->GetContainer(WeaponTest::Bag), 1) == EInventoryError::None);
		TestTrue(TEXT("The list is full"), World->GetRegistry().SetCapacity(World->Inventory->GetContainer(WeaponTest::List), 0) == EInventoryError::None);
	}

	/** Unequips the pistol, and calls something while the Equipment Component tells about that. Then lets all of it end. */
	void CallAsPistolIsUnequipped(bool bHearsLast, TFunction<void()> Calls)
	{
		if (bHearsLast)
		{
			World->Component->ListenTo(*World->Equipment);
		}
		World->Component->ReactOnce(TEXT("Pistol item unequipped"), MoveTemp(Calls));
		World->Unequip(Pistol);
		World->Run(3.0f);
	}

	/** The weapon of the player that isn't an item. */
	UModularWeapon* FindClaws() const
	{
		for (UModularWeapon* Weapon : World->Component->GetWeapons())
		{
			if (!World->Component->GetItemForWeapon(Weapon).IsSet())
			{
				return Weapon;
			}
		}
		return nullptr;
	}

	/** How often an event is in a list of them. */
	static int32 CountEvents(const FString& Events, const TCHAR* Event)
	{
		TArray<FString> List;
		Events.ParseIntoArray(List, TEXT(", "));
		int32 Count = 0;
		for (const FString& Entry : List)
		{
			Count += Entry == Event ? 1 : 0;
		}
		return Count;
	}

	/** Calls Switch To Item for something it can't equip, and checks that nothing changes. */
	void TestRefused(FInventoryItemHandle Item, FGameplayTag Slot)
	{
		const FString OutBefore = World->DescribeOut();
		const FString EquippedBefore = World->DescribeEquipped();
		TestFalse(TEXT("Switch To Item says that it worked"), World->Component->SwitchToItem(Item, Slot));
		World->RunFrame();
		World->ExpectEvents(TEXT("After a refused call"), TEXT(""));
		World->ExpectOut(TEXT("After a refused call"), *OutBefore);
		World->ExpectEquipped(TEXT("After a refused call"), *EquippedBefore);
		TestFalse(TEXT("A switch is on its way after a refused call"), World->Component->GetItemSwitchingTo().IsSet());
	}

	/** What switching does however many hands there are, as long as only one of the three weapons fits in them at a time. */
	void DefineTable();
END_DEFINE_SPEC(FInventoryWeaponSwitchingSpec)

void FInventoryWeaponSwitchingSpec::DefineTable()
{
	Describe("Switch To Item", [this]()
	{
		It("tells which item is next before anything is put away", [this]()
		{
			bool bCame = false;
			World->Component->ReactOnce(TEXT("switches to Knife"), [this, &bCame]()
			{
				bCame = true;
				TestTrue(TEXT("Get Item Switching To gives the knife"), World->Component->GetItemSwitchingTo() == Knife);
				World->ExpectOut(TEXT("As On Switch Started comes"), TEXT("Pistol Ready"));
				World->ExpectEquipped(TEXT("As On Switch Started comes"), TEXT("Pistol"));
			});
			TestTrue(TEXT("Switch To Item"), World->SwitchTo(Knife));
			TestTrue(TEXT("On Switch Started came"), bCame);
			World->ExpectEvents(TEXT("As the call returns"), TEXT("switches to Knife"));
		});

		It("starts to put the old weapon away before the call returns", [this]()
		{
			World->SwitchTo(Knife);
			World->ExpectOut(TEXT("As the call returns"), TEXT("Pistol PuttingAway"));
			World->ExpectEquipped(TEXT("As the call returns"), TEXT("Pistol"));
			TestTrue(TEXT("Get Item Switching To gives the knife"), World->Component->GetItemSwitchingTo() == Knife);
		});

		It("waits until the Put Away is over", [this]()
		{
			World->SwitchTo(Knife);
			World->Run(FInventoryWeaponTestWorld::SwitchTime - 0.1f);
			World->ExpectOut(TEXT("Shortly before the end of the Put Away"), TEXT("Pistol PuttingAway"));
			World->ExpectEquipped(TEXT("Shortly before the end of the Put Away"), TEXT("Pistol"));
		});

		It("then equips the new item, which draws", [this]()
		{
			World->SwitchTo(Knife);
			World->Run(OverSwitchTime);
			World->ExpectEvents(TEXT("After the Put Away"), TEXT("switches to Knife, Pistol put away, Knife equipped, Knife drawn"));
			World->ExpectOut(TEXT("After the Put Away"), TEXT("Knife Drawing"));
			World->ExpectEquipped(TEXT("After the Put Away"), TEXT("Knife"));
			TestFalse(TEXT("A switch is still on its way"), World->Component->GetItemSwitchingTo().IsSet());

			World->Run(FInventoryWeaponTestWorld::SwitchTime);
			World->ExpectOut(TEXT("After the Draw"), TEXT("Knife Ready"));
		});

		It("goes to the last item when it's called again meanwhile, and only equips that one", [this]()
		{
			World->SwitchTo(Knife);
			World->Run(0.1f);
			World->SwitchTo(Axe);
			TestTrue(TEXT("Get Item Switching To gives the axe"), World->Component->GetItemSwitchingTo() == Axe);

			World->Run(2.0f);
			World->ExpectEvents(TEXT("Seconds later"), TEXT("switches to Knife, switches to Axe, Pistol put away, Axe equipped, Axe drawn"));
			World->ExpectOut(TEXT("Seconds later"), TEXT("Axe Ready"));
			World->ExpectEquipped(TEXT("Seconds later"), TEXT("Axe"));
		});

		It("puts the old weapon away in the time it takes when it's called again meanwhile", [this]()
		{
			World->SwitchTo(Knife);
			World->Run(0.3f);
			World->SwitchTo(Axe);
			World->Run(OverSwitchTime - 0.3f);
			World->ExpectOut(TEXT("After the time of one Put Away"), TEXT("Axe Drawing"));
		});

		It("brings back the one that's being put away when it's asked for again", [this]()
		{
			World->SwitchTo(Knife);
			World->Run(0.1f);
			TestTrue(TEXT("Switch To Item"), World->SwitchTo(Pistol));
			World->ExpectEquipped(TEXT("As the call returns"), TEXT("Pistol"));

			World->RunFrame();
			World->ExpectOut(TEXT("A frame later"), TEXT("Pistol Drawing"));
			TestTrue(TEXT("On Switch Started came for both"), World->Component->TakeEvents().StartsWith(TEXT("switches to Knife, switches to Pistol")));

			World->Run(OverSwitchTime);
			World->ExpectOut(TEXT("After the Draw"), TEXT("Pistol Ready"));
			World->ExpectEquipped(TEXT("After the Draw"), TEXT("Pistol"));
			TestNull(TEXT("The weapon of the knife, which was never equipped"), World->Component->GetWeaponForItem(Knife));
		});

		It("changes nothing when it's called twice for the same item", [this]()
		{
			World->SwitchTo(Knife);
			World->Run(0.3f);
			TestTrue(TEXT("The second call"), World->SwitchTo(Knife));
			World->ExpectEvents(TEXT("After the second call"), TEXT("switches to Knife"));

			World->Run(OverSwitchTime - 0.3f);
			World->ExpectOut(TEXT("After the time of one Put Away"), TEXT("Knife Drawing"));
		});

		It("does nothing for the item that is out already", [this]()
		{
			TestTrue(TEXT("Switch To Item"), World->SwitchTo(Pistol));
			World->ExpectOut(TEXT("As the call returns"), TEXT("Pistol Ready"));
			TestFalse(TEXT("A switch is on its way"), World->Component->GetItemSwitchingTo().IsSet());

			World->Run(1.0f);
			World->ExpectEvents(TEXT("A second later"), TEXT(""));
			World->ExpectOut(TEXT("A second later"), TEXT("Pistol Ready"));
		});

		It("leaves the hands empty when the item it goes to leaves the inventory", [this]()
		{
			World->SwitchTo(Knife);
			World->Run(0.1f);
			World->TakeAway(Knife);
			World->ExpectOut(TEXT("As the knife leaves"), TEXT("Pistol PuttingAway"));

			World->Run(1.0f);
			World->ExpectOut(TEXT("A second later"), TEXT(""));
			World->ExpectEquipped(TEXT("A second later"), TEXT(""));
			TestEqual(TEXT("How often On Switch Started came with nothing"), CountEvents(World->Component->TakeEvents(), TEXT("switches to nothing")), 1);
		});

		It("is done at once when the item that is being put away leaves the inventory", [this]()
		{
			World->SwitchTo(Knife);
			World->Run(0.1f);
			World->TakeAway(Pistol);
			World->ExpectEquipped(TEXT("As the pistol leaves"), TEXT("Knife"));
			World->ExpectOut(TEXT("As the pistol leaves"), TEXT("Knife Drawing"));
			TestFalse(TEXT("A switch is still on its way"), World->Component->GetItemSwitchingTo().IsSet());
		});

		It("is called off when something else equips another item there", [this]()
		{
			World->SwitchTo(Knife);
			World->Run(0.1f);
			World->Equip(Axe);
			World->ExpectEquipped(TEXT("As the axe is equipped"), TEXT("Axe"));
			TestFalse(TEXT("A switch is still on its way"), World->Component->GetItemSwitchingTo().IsSet());

			World->Run(2.0f);
			World->ExpectOut(TEXT("Seconds later"), TEXT("Axe Ready"));
			World->ExpectEquipped(TEXT("Seconds later"), TEXT("Axe"));
			TestEqual(TEXT("How often On Switch Started came with nothing"), CountEvents(World->Component->TakeEvents(), TEXT("switches to nothing")), 1);
		});
	});

	Describe("Switch To Item without a Put Away to play", [this]()
	{
		It("equips the new item before the call returns", [this]()
		{
			World->GetAsset(World->Pistol).PutAway.Time = 0.0f;
			World->SwitchTo(Knife);
			World->ExpectEquipped(TEXT("As the call returns"), TEXT("Knife"));
			World->ExpectOut(TEXT("As the call returns"), TEXT("Knife Drawing"));
			TestFalse(TEXT("A switch is still on its way"), World->Component->GetItemSwitchingTo().IsSet());
			World->ExpectEvents(TEXT("As the call returns"), TEXT("switches to Knife, Pistol put away, Knife equipped, Knife drawn"));
		});

		It("equips the new item before the call returns while nothing is out", [this]()
		{
			World->Unequip(Pistol);
			World->SwitchTo(Knife);
			World->ExpectEquipped(TEXT("As the call returns"), TEXT("Knife"));
			World->ExpectOut(TEXT("As the call returns"), TEXT("Knife Drawing"));
		});
	});

	Describe("Switch To Item while the game is paused", [this]()
	{
		It("switches before the call returns, and draws after the pause", [this]()
		{
			World->Pause(true);
			World->SwitchTo(Knife);
			World->ExpectEquipped(TEXT("As the call returns"), TEXT("Knife"));
			World->ExpectOut(TEXT("As the call returns"), TEXT("Knife Drawing"));

			World->Run(1.0f);
			World->ExpectOut(TEXT("Later in the pause"), TEXT("Knife Drawing"));

			World->Pause(false);
			World->Run(OverSwitchTime);
			World->ExpectOut(TEXT("After the pause"), TEXT("Knife Ready"));
		});

		It("goes on after the pause with a switch that was on its way", [this]()
		{
			World->SwitchTo(Knife);
			World->Run(0.1f);
			World->Pause(true);
			World->Run(1.0f);
			World->ExpectOut(TEXT("In the pause"), TEXT("Pistol PuttingAway"));
			World->ExpectEquipped(TEXT("In the pause"), TEXT("Pistol"));

			World->Pause(false);
			World->Run(OverSwitchTime);
			World->ExpectOut(TEXT("After the pause"), TEXT("Knife Drawing"));
			World->ExpectEquipped(TEXT("After the pause"), TEXT("Knife"));
		});

		It("ends a switch that was on its way when it's called again", [this]()
		{
			World->SwitchTo(Knife);
			World->Run(0.1f);
			World->Pause(true);
			World->SwitchTo(Knife);
			World->ExpectEquipped(TEXT("As the call returns"), TEXT("Knife"));
			World->ExpectOut(TEXT("As the call returns"), TEXT("Knife Drawing"));
		});

		It("ends a switch that was on its way when it's called for another item", [this]()
		{
			World->SwitchTo(Knife);
			World->Run(0.1f);
			World->Pause(true);
			World->SwitchTo(Axe);
			World->ExpectEquipped(TEXT("As the call returns"), TEXT("Axe"));
			World->ExpectOut(TEXT("As the call returns"), TEXT("Axe Drawing"));
		});
	});

	Describe("Put Away Item", [this]()
	{
		It("tells that nothing is next before anything is put away", [this]()
		{
			bool bCame = false;
			World->Component->ReactOnce(TEXT("switches to nothing"), [this, &bCame]()
			{
				bCame = true;
				TestFalse(TEXT("Get Item Switching To gives an item"), World->Component->GetItemSwitchingTo().IsSet());
				World->ExpectOut(TEXT("As On Switch Started comes"), TEXT("Pistol Ready"));
			});
			TestTrue(TEXT("Put Away Item"), World->Component->PutAwayItem(Pistol));
			TestTrue(TEXT("On Switch Started came"), bCame);
		});

		It("plays the Put Away, and then unequips the item", [this]()
		{
			World->Component->PutAwayItem(Pistol);
			World->ExpectOut(TEXT("As the call returns"), TEXT("Pistol PuttingAway"));
			World->ExpectEquipped(TEXT("As the call returns"), TEXT("Pistol"));

			World->Run(OverSwitchTime);
			World->ExpectOut(TEXT("After the Put Away"), TEXT(""));
			World->ExpectEquipped(TEXT("After the Put Away"), TEXT(""));
			World->ExpectEvents(TEXT("After the Put Away"), TEXT("switches to nothing, Pistol put away"));
		});

		It("unequips the item before the call returns while the game is paused", [this]()
		{
			World->Pause(true);
			World->Component->PutAwayItem(Pistol);
			World->ExpectOut(TEXT("As the call returns"), TEXT(""));
			World->ExpectEquipped(TEXT("As the call returns"), TEXT(""));
		});

		It("calls off the switch to an item, and leaves the hands empty", [this]()
		{
			World->SwitchTo(Knife);
			World->Run(0.1f);
			TestTrue(TEXT("Put Away Item"), World->Component->PutAwayItem(Knife));
			TestFalse(TEXT("A switch is still on its way"), World->Component->GetItemSwitchingTo().IsSet());

			World->Run(2.0f);
			World->ExpectOut(TEXT("Seconds later"), TEXT(""));
			World->ExpectEquipped(TEXT("Seconds later"), TEXT(""));
			World->ExpectEvents(TEXT("Seconds later"), TEXT("switches to Knife, switches to nothing, Pistol put away"));
		});

		It("calls off the switch to an item inside On Weapon Put Away too, just before that item is equipped", [this]()
		{
			World->Component->ReactOnce(TEXT("Pistol put away"), [this]() { World->Component->PutAwayItem(Knife); });
			World->SwitchTo(Knife);
			World->Run(2.0f);
			World->ExpectOut(TEXT("Seconds later"), TEXT(""));
			World->ExpectEquipped(TEXT("Seconds later"), TEXT(""));
		});

		It("does nothing for an item that isn't equipped", [this]()
		{
			TestFalse(TEXT("Put Away Item"), World->Component->PutAwayItem(Knife));
			TestFalse(TEXT("Put Away Item for nothing"), World->Component->PutAwayItem(FInventoryItemHandle()));
			World->RunFrame();
			World->ExpectEvents(TEXT("A frame later"), TEXT(""));
			World->ExpectOut(TEXT("A frame later"), TEXT("Pistol Ready"));
			World->ExpectEquipped(TEXT("A frame later"), TEXT("Pistol"));
		});

		It("lets the item come back out when it's asked for again meanwhile", [this]()
		{
			World->Component->PutAwayItem(Pistol);
			World->Run(0.1f);
			TestTrue(TEXT("Switch To Item"), World->SwitchTo(Pistol));
			World->RunFrame();
			World->ExpectOut(TEXT("A frame later"), TEXT("Pistol Drawing"));

			World->Run(OverSwitchTime);
			World->ExpectOut(TEXT("After the Draw"), TEXT("Pistol Ready"));
			World->ExpectEquipped(TEXT("After the Draw"), TEXT("Pistol"));
		});

		It("lets another item come out when that is asked for meanwhile", [this]()
		{
			World->Component->PutAwayItem(Pistol);
			World->Run(0.1f);
			World->SwitchTo(Knife);
			World->Run(2.0f);
			World->ExpectOut(TEXT("Seconds later"), TEXT("Knife Ready"));
			World->ExpectEquipped(TEXT("Seconds later"), TEXT("Knife"));
		});
	});

	Describe("Switch To Item inside an event", [this]()
	{
		struct FSwitchEvent
		{
			/** As a designer knows it. */
			const TCHAR* Name;

			/** As the tests write it down. */
			const TCHAR* Recorded;
		};

		// The events of a switch from the pistol to the knife.
		const FSwitchEvent SwitchEvents[] =
		{
			{ TEXT("On Switch Started"), TEXT("switches to Knife") },
			{ TEXT("On Weapon Put Away"), TEXT("Pistol put away") },
			{ TEXT("On Item Unequipped"), TEXT("Pistol item unequipped") },
			{ TEXT("On Weapon Drawn"), TEXT("Knife drawn") }
		};
		for (const FSwitchEvent& Event : SwitchEvents)
		{
			It(FString::Printf(TEXT("goes to another item in %s"), Event.Name), [this, Event]()
			{
				World->Component->ReactOnce(Event.Recorded, [this]() { World->SwitchTo(Axe); });
				World->SwitchTo(Knife);
				World->Run(3.0f);
				World->ExpectOut(TEXT("Seconds later"), TEXT("Axe Ready"));
				World->ExpectEquipped(TEXT("Seconds later"), TEXT("Axe"));
			});

			It(FString::Printf(TEXT("goes back to the old item in %s"), Event.Name), [this, Event]()
			{
				World->Component->ReactOnce(Event.Recorded, [this]() { World->SwitchTo(Pistol); });
				World->SwitchTo(Knife);
				World->Run(3.0f);
				World->ExpectOut(TEXT("Seconds later"), TEXT("Pistol Ready"));
				World->ExpectEquipped(TEXT("Seconds later"), TEXT("Pistol"));
			});
		}

		It("goes to another item in On Item Unequipped, for someone who hears that last", [this]()
		{
			World->Component->ListenTo(*World->Equipment);
			World->Component->ReactOnce(TEXT("Pistol item unequipped"), [this]() { World->SwitchTo(Axe); });
			World->SwitchTo(Knife);
			World->Run(3.0f);
			World->ExpectOut(TEXT("Seconds later"), TEXT("Axe Ready"));
			World->ExpectEquipped(TEXT("Seconds later"), TEXT("Axe"));
		});
	});
}

void FInventoryWeaponSwitchingSpec::Define()
{
	BeforeEach([this]()
	{
		World = MakeUnique<FInventoryWeaponTestWorld>(*this);
	});

	AfterEach([this]()
	{
		// However a test ended, what is out has to fit what is equipped once nothing moves anymore.
		World->TestAtRest();
		World.Reset();
	});

	Describe("One hand", [this]()
	{
		BeforeEach([this]()
		{
			World->AddPlayer();
			GivePistolKnifeAndAxe();
		});

		DefineTable();
	});

	Describe("Two hands whose items block each other", [this]()
	{
		BeforeEach([this]()
		{
			World->AddPlayer();
			World->UseBothHands();
			GivePistolKnifeAndAxe();
		});

		DefineTable();
	});

	Describe("The slot of Switch To Item", [this]()
	{
		BeforeEach([this]()
		{
			World->AddPlayer();
		});

		It("is the first one the equip rules allow when it's empty", [this]()
		{
			const FInventoryItemHandle Item = World->Give(World->Knife);
			TestTrue(TEXT("Switch To Item"), World->Component->SwitchToItem(Item, FGameplayTag()));
			World->RunFrame();
			TestTrue(TEXT("The knife is in the right hand"), World->Equipment->GetEquippedItem(WeaponTest::RightHand) == Item);
		});

		It("is the one that was asked for", [this]()
		{
			const FInventoryItemHandle Item = World->Give(World->Knife);
			TestTrue(TEXT("Switch To Item"), World->Component->SwitchToItem(Item, WeaponTest::LeftHand));
			World->RunFrame();
			TestTrue(TEXT("The knife is in the left hand"), World->Equipment->GetEquippedItem(WeaponTest::LeftHand) == Item);
		});
	});

	Describe("Two hands, each with a switch of its own", [this]()
	{
		BeforeEach([this]()
		{
			World->AddPlayer();
			GivePistolKnifeAndAxe();
		});

		It("both arrive when they have to wait for the same two-handed gun", [this]()
		{
			World->Hold(World->Give(World->Rifle));
			World->Component->SwitchToItem(Knife, WeaponTest::RightHand);
			World->Run(0.1f);
			World->Component->SwitchToItem(Axe, WeaponTest::LeftHand);
			World->ExpectEquipped(TEXT("As the second call returns"), TEXT("Rifle"));
			TestTrue(TEXT("The knife is on its way to the right hand"), World->Component->GetItemSwitchingTo(WeaponTest::RightHand) == Knife);
			TestTrue(TEXT("The axe is on its way to the left hand"), World->Component->GetItemSwitchingTo(WeaponTest::LeftHand) == Axe);
			TestTrue(TEXT("The axe started last"), World->Component->GetItemSwitchingTo() == Axe);

			World->Run(2.0f);
			World->ExpectOut(TEXT("Seconds later"), TEXT("Axe Ready, Knife Ready"));
			World->ExpectEquipped(TEXT("Seconds later"), TEXT("Axe, Knife"));
			TestTrue(TEXT("The knife is in the right hand"), World->Equipment->GetEquippedItem(WeaponTest::RightHand) == Knife);
		});

		It("only lose the one that is called off", [this]()
		{
			World->Hold(World->Give(World->Rifle));
			World->Component->SwitchToItem(Knife, WeaponTest::RightHand);
			World->Component->SwitchToItem(Axe, WeaponTest::LeftHand);
			TestTrue(TEXT("Put Away Item"), World->Component->PutAwayItem(Axe));
			World->ExpectEvents(TEXT("As the call returns"), TEXT("switches to Knife, switches to Axe, switches to Knife"));
			TestFalse(TEXT("Something is on its way to the left hand"), World->Component->GetItemSwitchingTo(WeaponTest::LeftHand).IsSet());

			World->Run(2.0f);
			World->ExpectOut(TEXT("Seconds later"), TEXT("Knife Ready"));
			World->ExpectEquipped(TEXT("Seconds later"), TEXT("Knife"));
		});

		It("lose both to the two-handed gun when that is asked for again", [this]()
		{
			const FInventoryItemHandle Rifle = World->Give(World->Rifle);
			World->Hold(Rifle);
			World->Component->SwitchToItem(Knife, WeaponTest::RightHand);
			World->Component->SwitchToItem(Axe, WeaponTest::LeftHand);
			World->Run(0.1f);
			World->SwitchTo(Rifle);
			World->Run(2.0f);
			World->ExpectOut(TEXT("Seconds later"), TEXT("Rifle Ready"));
			World->ExpectEquipped(TEXT("Seconds later"), TEXT("Rifle"));
		});

		It("let an item change hands on its way", [this]()
		{
			World->Component->SwitchToItem(Knife, WeaponTest::RightHand);
			World->Run(0.1f);
			World->Component->SwitchToItem(Knife, WeaponTest::LeftHand);
			World->Run(2.0f);
			TestTrue(TEXT("The knife is in the left hand"), World->Equipment->GetEquippedItem(WeaponTest::LeftHand) == Knife);
			TestFalse(TEXT("Something is in the right hand, whose gun was being put away"), World->Equipment->GetEquippedItem(WeaponTest::RightHand).IsSet());
		});

		It("can get a lantern while the other one waits for a gun", [this]()
		{
			const FInventoryItemHandle Lantern = World->Give(World->Lantern);
			World->Component->SwitchToItem(Knife, WeaponTest::RightHand);
			World->Run(0.1f);
			World->Component->SwitchToItem(Lantern, WeaponTest::LeftHand);
			World->ExpectEquipped(TEXT("As the call returns"), TEXT("Lantern, Pistol"));
			TestTrue(TEXT("The knife is still on its way"), World->Component->GetItemSwitchingTo() == Knife);

			World->Run(2.0f);
			World->ExpectOut(TEXT("Seconds later"), TEXT("Knife Ready"));
			World->ExpectEquipped(TEXT("Seconds later"), TEXT("Knife, Lantern"));
		});

		It("can lose a lantern while the other one waits for a gun, and On Switch Started still gives that", [this]()
		{
			const FInventoryItemHandle Lantern = World->Give(World->Lantern);
			World->Component->SwitchToItem(Lantern, WeaponTest::LeftHand);
			World->Component->SwitchToItem(Knife, WeaponTest::RightHand);
			World->Component->TakeEvents();
			World->Component->PutAwayItem(Lantern);
			World->ExpectEvents(TEXT("As the call returns"), TEXT("switches to Knife"));
			World->ExpectEquipped(TEXT("As the call returns"), TEXT("Pistol"));

			World->Run(2.0f);
			World->ExpectOut(TEXT("Seconds later"), TEXT("Knife Ready"));
		});
	});

	Describe("A switch that is on its way", [this]()
	{
		BeforeEach([this]()
		{
			World->AddPlayer();
			GivePistolKnifeAndAxe();
		});

		It("is called off when the player no longer meets the requirements of its item", [this]()
		{
			UAbilitySystemComponent* AbilitySystem = World->Player->FindComponentByClass<UAbilitySystemComponent>();
			World->Knife->EquipRules->OwnerRequirements.RequireTags.AddTag(WeaponTest::Strong);
			AbilitySystem->AddLooseGameplayTag(WeaponTest::Strong);
			World->SwitchTo(Knife);
			World->Run(0.1f);
			AbilitySystem->RemoveLooseGameplayTag(WeaponTest::Strong);
			World->RunFrame();
			TestFalse(TEXT("It's still on its way a frame later"), World->Component->GetItemSwitchingTo().IsSet());

			World->Run(2.0f);
			World->ExpectEvents(TEXT("Seconds later"), TEXT("switches to Knife, switches to nothing, Pistol put away"));
			World->ExpectEquipped(TEXT("Seconds later"), TEXT(""));
		});

		It("still arrives when the ability system is initialized again meanwhile", [this]()
		{
			World->SwitchTo(Knife);
			World->Run(0.1f);
			World->Component->UninitializeFromAbilitySystem();
			World->Component->InitializeWithAbilitySystem(World->Player->FindComponentByClass<UAbilitySystemComponent>());
			World->Run(2.0f);
			World->ExpectOut(TEXT("Seconds later"), TEXT("Knife Ready"));
			World->ExpectEquipped(TEXT("Seconds later"), TEXT("Knife"));
		});
	});

	// The Equipment Component does what it's asked for right after the change it tells about, so what comes of a call isn't there yet at the next one.
	for (const bool bHearsLast : { false, true })
	{
		Describe(FString::Printf(TEXT("The last of two calls in On Item Unequipped wins, for someone who hears that %s the component,"), bHearsLast ? TEXT("after") : TEXT("before")), [this, bHearsLast]()
		{
			BeforeEach([this]()
			{
				World->AddPlayer({ .StartingWeapons = { World->Claws } });
				World->RunFrame();
				GivePistolKnifeAndAxe();
			});

			It("with Put Away Item after Switch To Item", [this, bHearsLast]()
			{
				CallAsPistolIsUnequipped(bHearsLast, [this]()
				{
					World->SwitchTo(Axe);
					World->Component->PutAwayItem(Axe);
				});
				World->ExpectOut(TEXT("Seconds later"), TEXT(""));
				World->ExpectEquipped(TEXT("Seconds later"), TEXT(""));
			});

			It("with Put Away Weapon for everything after Switch To Item", [this, bHearsLast]()
			{
				CallAsPistolIsUnequipped(bHearsLast, [this]()
				{
					World->SwitchTo(Axe);
					World->Component->PutAwayWeapon();
				});
				World->ExpectOut(TEXT("Seconds later"), TEXT(""));
				World->ExpectEquipped(TEXT("Seconds later"), TEXT(""));
			});

			It("with Switch To Weapon for claws after Switch To Item", [this, bHearsLast]()
			{
				CallAsPistolIsUnequipped(bHearsLast, [this]()
				{
					World->SwitchTo(Axe);
					World->Component->SwitchToWeapon(FindClaws());
				});
				World->ExpectOut(TEXT("Seconds later"), TEXT("Claws Ready"));
				World->ExpectEquipped(TEXT("Seconds later"), TEXT(""));
			});

			It("with Switch To Item after Switch To Weapon for claws", [this, bHearsLast]()
			{
				CallAsPistolIsUnequipped(bHearsLast, [this]()
				{
					World->Component->SwitchToWeapon(FindClaws());
					World->SwitchTo(Axe);
				});
				World->ExpectOut(TEXT("Seconds later"), TEXT("Axe Ready"));
				World->ExpectEquipped(TEXT("Seconds later"), TEXT("Axe"));
			});

			It("with Switch To Item for another item after Switch To Item", [this, bHearsLast]()
			{
				CallAsPistolIsUnequipped(bHearsLast, [this]()
				{
					World->SwitchTo(Axe);
					World->SwitchTo(Knife);
				});
				World->ExpectOut(TEXT("Seconds later"), TEXT("Knife Ready"));
				World->ExpectEquipped(TEXT("Seconds later"), TEXT("Knife"));
			});

			It("with Switch To Item after Put Away Item, for a knife in the other hand", [this, bHearsLast]()
			{
				HoldInLeftHand(Knife);
				CallAsPistolIsUnequipped(bHearsLast, [this]()
				{
					World->Component->PutAwayItem(Knife);
					World->Component->SwitchToItem(Knife, WeaponTest::LeftHand);
				});
				World->ExpectOut(TEXT("Seconds later"), TEXT("Knife Ready"));
				World->ExpectEquipped(TEXT("Seconds later"), TEXT("Knife"));
			});

			It("with Switch To Item after Put Away Item, for a lantern in the other hand", [this, bHearsLast]()
			{
				const FInventoryItemHandle Lantern = World->Give(World->Lantern);
				HoldInLeftHand(Lantern);
				CallAsPistolIsUnequipped(bHearsLast, [this, Lantern]()
				{
					World->Component->PutAwayItem(Lantern);
					World->Component->SwitchToItem(Lantern, WeaponTest::LeftHand);
				});
				World->ExpectEquipped(TEXT("Seconds later"), TEXT("Lantern"));
			});
		});
	}

	Describe("Put Away Weapon for everything without room for one of the items", [this]()
	{
		for (const float Time : { 0.0f, FInventoryWeaponTestWorld::SwitchTime })
		{
			It(FString::Printf(TEXT("takes that one out again and puts away the rest, with a Put Away of %.1f seconds"), Time), [this, Time]()
			{
				AddExpectedMessage(TEXT("no room for it"), ELogVerbosity::Warning, EAutomationExpectedMessageFlags::Contains, 1);
				World->AddPlayer();
				World->GetAsset(World->Cannon).PutAway.Time = Time;
				World->GetAsset(World->Pistol).PutAway.Time = Time;
				WearCannon();
				World->Hold(World->Give(World->Pistol));
				FillInventory();

				World->Component->PutAwayWeapon();
				World->Run(2.0f);
				World->ExpectOut(TEXT("Seconds later"), TEXT("Cannon Ready"));
				World->ExpectEquipped(TEXT("Seconds later"), TEXT("Cannon"));
			});
		}
	});

	Describe("Switch To Item changes nothing", [this]()
	{
		BeforeEach([this]()
		{
			World->AddPlayer();
			GivePistolKnifeAndAxe();
		});

		It("for an item in someone else's inventory", [this]()
		{
			World->TakeAway(Knife);
			TestRefused(Knife, WeaponTest::RightHand);
		});

		It("for an item that is gone, and for none", [this]()
		{
			World->GetRegistry().RemoveItem(Knife);
			TestRefused(Knife, WeaponTest::RightHand);
			TestRefused(FInventoryItemHandle(), WeaponTest::RightHand);
		});

		It("for an item that sits in an equipment slot", [this]()
		{
			TestRefused(WearCannon(), WeaponTest::RightHand);
			World->ExpectOut(TEXT("With the cannon on the shoulder"), TEXT("Cannon Ready, Pistol Ready"));
		});

		It("for an item without equip rules", [this]()
		{
			TestRefused(World->Give(World->Stone), WeaponTest::RightHand);
			TestRefused(World->Give(World->Stone), FGameplayTag());
		});

		It("for a slot the item's equip rules don't allow", [this]()
		{
			TestRefused(World->Give(World->Rifle), WeaponTest::LeftHand);
		});

		It("for an item whose requirements the player doesn't meet", [this]()
		{
			World->Knife->EquipRules->OwnerRequirements.RequireTags.AddTag(WeaponTest::Strong);
			TestRefused(Knife, WeaponTest::RightHand);

			World->Player->FindComponentByClass<UAbilitySystemComponent>()->AddLooseGameplayTag(WeaponTest::Strong);
			TestTrue(TEXT("Switch To Item once they meet them"), World->SwitchTo(Knife));
		});

		It("while a switch is on its way, which goes on", [this]()
		{
			World->SwitchTo(Knife);
			World->Run(0.1f);
			TestFalse(TEXT("Switch To Item for a stone"), World->Component->SwitchToItem(World->Give(World->Stone), WeaponTest::RightHand));
			TestTrue(TEXT("Get Item Switching To still gives the knife"), World->Component->GetItemSwitchingTo() == Knife);
			World->Run(OverSwitchTime);
			World->ExpectEquipped(TEXT("After the Put Away"), TEXT("Knife"));
			World->ExpectEvents(TEXT("After the Put Away"), TEXT("switches to Knife, Pistol put away, Knife equipped, Knife drawn"));
		});
	});

	Describe("A weapon that is still drawing", [this]()
	{
		It("is put away for the next one", [this]()
		{
			World->AddPlayer();
			World->Equip(World->Give(World->Pistol));
			World->Run(0.2f);
			World->SwitchTo(World->Give(World->Knife));
			World->ExpectOut(TEXT("As the call returns"), TEXT("Pistol PuttingAway"));
			World->Run(2.0f);
			World->ExpectOut(TEXT("Seconds later"), TEXT("Knife Ready"));
		});
	});

	Describe("Put Away Item for an item in an equipment slot", [this]()
	{
		BeforeEach([this]()
		{
			World->AddPlayer();
		});

		It("moves it into the rest of the inventory after its Put Away", [this]()
		{
			const FInventoryItemHandle Cannon = WearCannon();
			TestTrue(TEXT("Put Away Item"), World->Component->PutAwayItem(Cannon));
			World->ExpectOut(TEXT("As the call returns"), TEXT("Cannon PuttingAway"));

			World->Run(OverSwitchTime);
			World->ExpectOut(TEXT("After the Put Away"), TEXT(""));
			World->ExpectEquipped(TEXT("After the Put Away"), TEXT(""));
			TestTrue(TEXT("The player still has the cannon"), World->Inventory->OwnsItem(Cannon));
		});

		It("does so too for one that was equipped in place before it was moved into its slot", [this]()
		{
			const FInventoryItemHandle Cannon = World->Give(World->Cannon);
			EInventoryError Error = EInventoryError::None;
			World->Equipment->EquipInPlace(Cannon, WeaponTest::RightHand, Error);
			World->Run(1.0f);
			World->Wear(Cannon);
			World->Run(1.0f);
			World->ExpectOut(TEXT("On the shoulder"), TEXT("Cannon Ready"));

			TestTrue(TEXT("Put Away Item"), World->Component->PutAwayItem(Cannon));
			World->Run(OverSwitchTime);
			World->ExpectOut(TEXT("After the Put Away"), TEXT(""));
			World->ExpectEquipped(TEXT("After the Put Away"), TEXT(""));
			TestTrue(TEXT("The player still has the cannon"), World->Inventory->OwnsItem(Cannon));
		});

		It("does nothing when there is no room for it there", [this]()
		{
			const FInventoryItemHandle Cannon = WearCannon();
			World->GetRegistry().SetCapacity(World->Inventory->GetContainer(WeaponTest::Bag), 0);
			World->GetRegistry().SetCapacity(World->Inventory->GetContainer(WeaponTest::List), 0);
			TestFalse(TEXT("Put Away Item"), World->Component->PutAwayItem(Cannon));

			World->Run(1.0f);
			World->ExpectEvents(TEXT("A second later"), TEXT(""));
			World->ExpectOut(TEXT("A second later"), TEXT("Cannon Ready"));
			World->ExpectEquipped(TEXT("A second later"), TEXT("Cannon"));
		});
	});

	Describe("A lantern, which isn't a weapon", [this]()
	{
		BeforeEach([this]()
		{
			World->AddPlayer();
			GivePistolKnifeAndAxe();
		});

		It("waits for the Put Away of the gun whose hand it needs", [this]()
		{
			const FInventoryItemHandle Lantern = World->Give(World->Lantern);
			TestTrue(TEXT("Switch To Item"), World->Component->SwitchToItem(Lantern, WeaponTest::RightHand));
			World->ExpectEquipped(TEXT("As the call returns"), TEXT("Pistol"));
			World->ExpectOut(TEXT("As the call returns"), TEXT("Pistol PuttingAway"));

			World->Run(OverSwitchTime);
			World->ExpectEquipped(TEXT("After the Put Away"), TEXT("Lantern"));
			World->ExpectOut(TEXT("After the Put Away"), TEXT(""));
			World->ExpectEvents(TEXT("After the Put Away"), TEXT("switches to Lantern, Pistol put away"));
			TestFalse(TEXT("A switch is still on its way"), World->Component->GetItemSwitchingTo().IsSet());
		});

		It("is there at once when its hand is free, next to the gun", [this]()
		{
			const FInventoryItemHandle Lantern = World->Give(World->Lantern);
			TestTrue(TEXT("Switch To Item"), World->Component->SwitchToItem(Lantern, WeaponTest::LeftHand));
			World->ExpectEquipped(TEXT("As the call returns"), TEXT("Lantern, Pistol"));
			World->ExpectOut(TEXT("As the call returns"), TEXT("Pistol Ready"));
			TestFalse(TEXT("A switch is still on its way"), World->Component->GetItemSwitchingTo().IsSet());
		});

		It("makes room for a gun at once, as it has no Put Away", [this]()
		{
			const FInventoryItemHandle Lantern = World->Give(World->Lantern);
			World->Equip(Lantern);
			World->Run(0.1f);
			World->SwitchTo(Knife);
			World->ExpectEquipped(TEXT("As the call returns"), TEXT("Knife"));
			World->ExpectOut(TEXT("As the call returns"), TEXT("Knife Drawing"));
		});

		It("is unequipped at once by Put Away Item", [this]()
		{
			const FInventoryItemHandle Lantern = World->Give(World->Lantern);
			World->Equip(Lantern);
			World->Run(0.1f);
			TestTrue(TEXT("Put Away Item"), World->Component->PutAwayItem(Lantern));
			World->ExpectEquipped(TEXT("As the call returns"), TEXT(""));
		});
	});

	Describe("Two hands with a weapon in each", [this]()
	{
		BeforeEach([this]()
		{
			World->AddPlayer();
			GivePistolKnifeAndAxe();
			HoldInLeftHand(Knife);
		});

		It("make room for a two-handed rifle one after the other, each as soon as it's done", [this]()
		{
			World->GetAsset(World->Pistol).PutAway.Time = 0.3f;
			World->GetAsset(World->Knife).PutAway.Time = 0.7f;
			World->SwitchTo(World->Give(World->Rifle));
			World->ExpectOut(TEXT("As the call returns"), TEXT("Knife PuttingAway, Pistol PuttingAway"));
			World->ExpectEquipped(TEXT("As the call returns"), TEXT("Knife, Pistol"));

			World->Run(0.4f);
			World->ExpectOut(TEXT("After the pistol's Put Away"), TEXT("Knife PuttingAway"));
			World->ExpectEquipped(TEXT("After the pistol's Put Away"), TEXT("Knife"));

			World->Run(0.4f);
			World->ExpectOut(TEXT("After the knife's Put Away"), TEXT("Rifle Drawing"));
			World->ExpectEquipped(TEXT("After the knife's Put Away"), TEXT("Rifle"));
		});

		It("only empty the hand that is needed", [this]()
		{
			World->Component->SwitchToItem(Axe, WeaponTest::RightHand);
			World->ExpectOut(TEXT("As the call returns"), TEXT("Knife Ready, Pistol PuttingAway"));
			World->Run(2.0f);
			World->ExpectOut(TEXT("Seconds later"), TEXT("Axe Ready, Knife Ready"));
			World->ExpectEquipped(TEXT("Seconds later"), TEXT("Axe, Knife"));
		});

		It("wait until both are empty when the item for them is asked for twice", [this]()
		{
			World->GetAsset(World->Pistol).PutAway.Time = 0.3f;
			World->GetAsset(World->Knife).PutAway.Time = 0.7f;
			const FInventoryItemHandle Rifle = World->Give(World->Rifle);
			World->SwitchTo(Rifle);
			World->Run(0.4f);
			World->SwitchTo(Rifle);
			World->ExpectEquipped(TEXT("After the pistol's Put Away"), TEXT("Knife"));
			World->Run(0.4f);
			World->ExpectEquipped(TEXT("After the knife's Put Away"), TEXT("Rifle"));
		});
	});

	Describe("Claws that aren't an item", [this]()
	{
		BeforeEach([this]()
		{
			World->AddPlayer({ .StartingWeapons = { World->Claws } });
			World->Run(0.1f);
			World->Component->TakeEvents();
		});

		It("are put away first for a gun, with their Put Away", [this]()
		{
			World->SwitchTo(World->Give(World->Pistol));
			World->ExpectOut(TEXT("As the call returns"), TEXT("Claws PuttingAway"));
			World->ExpectEquipped(TEXT("As the call returns"), TEXT(""));

			World->Run(OverSwitchTime);
			World->ExpectOut(TEXT("After the Put Away"), TEXT("Pistol Drawing"));
			World->ExpectEquipped(TEXT("After the Put Away"), TEXT("Pistol"));
			World->ExpectEvents(TEXT("After the Put Away"), TEXT("switches to Pistol, Claws put away, Pistol equipped, Pistol drawn"));
		});

		It("come out after the gun's Put Away with Switch To Weapon, which unequips the gun", [this]()
		{
			UModularWeapon* Claws = World->Component->GetDrawnWeapon();
			World->Hold(World->Give(World->Pistol));
			World->ExpectOut(TEXT("With the gun out"), TEXT("Pistol Ready"));

			World->Component->SwitchToWeapon(Claws);
			World->ExpectOut(TEXT("As the call returns"), TEXT("Pistol PuttingAway"));
			World->ExpectEquipped(TEXT("As the call returns"), TEXT("Pistol"));

			World->Run(OverSwitchTime);
			World->ExpectOut(TEXT("After the Put Away"), TEXT("Claws Drawing"));
			World->ExpectEquipped(TEXT("After the Put Away"), TEXT(""));

			World->Run(FInventoryWeaponTestWorld::SwitchTime);
			World->ExpectOut(TEXT("After the Draw"), TEXT("Claws Ready"));
		});

		It("stay away when the gun is asked for again meanwhile", [this]()
		{
			UModularWeapon* Claws = World->Component->GetDrawnWeapon();
			const FInventoryItemHandle Gun = World->Give(World->Pistol);
			World->Hold(Gun);
			World->Component->SwitchToWeapon(Claws);
			World->Run(0.1f);
			World->SwitchTo(Gun);
			World->Run(2.0f);
			World->ExpectOut(TEXT("Seconds later"), TEXT("Pistol Ready"));
			World->ExpectEquipped(TEXT("Seconds later"), TEXT("Pistol"));
		});

		It("come out in place of an item a switch was on its way to", [this]()
		{
			UModularWeapon* Claws = World->Component->GetDrawnWeapon();
			World->Hold(World->Give(World->Pistol));
			World->SwitchTo(World->Give(World->Knife));
			World->Run(0.1f);
			World->Component->SwitchToWeapon(Claws);
			World->Run(2.0f);
			World->ExpectOut(TEXT("Seconds later"), TEXT("Claws Ready"));
			World->ExpectEquipped(TEXT("Seconds later"), TEXT(""));
		});
	});

	Describe("Switch To Weapon", [this]()
	{
		It("equips the item of a weapon that is an item", [this]()
		{
			World->AddPlayer();
			GivePistolKnifeAndAxe();
			UModularWeapon& KnifeWeapon = World->Hold(Knife);
			World->Hold(Pistol);

			World->Component->SwitchToWeapon(&KnifeWeapon);
			World->ExpectOut(TEXT("As the call returns"), TEXT("Pistol PuttingAway"));
			World->Run(OverSwitchTime);
			World->ExpectEquipped(TEXT("After the Put Away"), TEXT("Knife"));
			World->ExpectOut(TEXT("After the Put Away"), TEXT("Knife Drawing"));
			TestTrue(TEXT("It's the same weapon"), World->Component->GetWeaponForItem(Knife) == &KnifeWeapon);
		});
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS
