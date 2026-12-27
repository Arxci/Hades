#include "InventoryWeaponTestWorld.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "AbilitySystemComponent.h"
#include "Misc/AutomationTest.h"

#include "Actions/ModularWeaponAction.h"
#include "Data/InventoryEquipRules.h"
#include "Data/InventoryItemDefinition.h"
#include "Equipment/InventoryEquipmentComponent.h"
#include "InventoryRegistry.h"
#include "ModularWeapon.h"
#include "ModularWeaponDefinition.h"
#include "ModularWeaponsTags.h"
#include "Parts/ModularWeaponCost.h"
#include "Parts/ModularWeaponTrigger.h"

BEGIN_DEFINE_SPEC(FInventoryWeaponEquippingSpec, "ModularInventoryWeapons.Equipping", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
	TUniquePtr<FInventoryWeaponTestWorld> World;

	/** Every order the Inventory, the Equipment and the Weapon Component can begin play in. */
	static TArray<FString> GetOrders()
	{
		return { TEXT("IEW"), TEXT("IWE"), TEXT("EIW"), TEXT("EWI"), TEXT("WIE"), TEXT("WEI") };
	}

	/** Puts a launcher under the barrel of a new rifle, and takes that in the player's hands. */
	void HoldRifleWithLauncher(FInventoryItemHandle& OutRifle, FInventoryItemHandle& OutLauncher)
	{
		OutRifle = World->Give(World->Rifle);
		OutLauncher = World->Give(World->Launcher);
		World->Attach(OutLauncher, OutRifle);
		World->Hold(OutRifle);
	}

	/** Lets time pass, and checks in each frame that the claws and a weapon item aren't out next to each other. */
	void TestNeverBothOut(float Seconds)
	{
		int32 FramesWithBoth = 0;
		for (float Time = 0.0f; Time < Seconds; Time += 0.02f)
		{
			const FString Out = World->DescribeOut();
			FramesWithBoth += Out.Contains(TEXT("Claws")) && Out.Contains(TEXT(",")) ? 1 : 0;
			World->RunFrame();
		}
		TestEqual(TEXT("Frames in which the claws are out next to a weapon item"), FramesWithBoth, 0);
	}

	/** Lets an attack of a knife use up its durability, which starts at 2, and break it at 0. */
	void LetKnivesBreak()
	{
		World->Knife->TagValues.Emplace(WeaponTest::Durability, 2.0f);
		UModularWeaponAction_Attack& Attack = World->GetAttack(World->GetAsset(World->Knife));
		UModularWeaponCost_WeaponValue* Wear = NewObject<UModularWeaponCost_WeaponValue>(&Attack);
		Wear->Value = WeaponTest::Durability;
		Wear->WhenEmpty = EModularValueCostEmpty::Breaks;
		Attack.Costs.Add(Wear);
	}
END_DEFINE_SPEC(FInventoryWeaponEquippingSpec)

void FInventoryWeaponEquippingSpec::Define()
{
	BeforeEach([this]()
	{
		World = MakeUnique<FInventoryWeaponTestWorld>(*this);
	});

	AfterEach([this]()
	{
		World.Reset();
	});

	Describe("A weapon item that is equipped", [this]()
	{
		BeforeEach([this]()
		{
			World->AddPlayer();

			// What is equipped before the first frame counts as equipped when play begins, and has no Draw.
			World->RunFrame();
		});

		It("takes its weapon out, which is ready after its Draw", [this]()
		{
			World->Equip(World->Give(World->Pistol));
			World->Run(0.1f);
			World->ExpectEvents(TEXT("As it's equipped"), TEXT("Pistol equipped, Pistol drawn"));
			World->ExpectOut(TEXT("During the Draw"), TEXT("Pistol Drawing"));

			World->Run(FInventoryWeaponTestWorld::SwitchTime);
			World->ExpectOut(TEXT("After the Draw"), TEXT("Pistol Ready"));
			World->ExpectEvents(TEXT("After the Draw"), TEXT(""));
		});

		It("takes its weapon out when it's moved into an equipment slot too", [this]()
		{
			World->Wear(World->Give(World->Cannon));
			World->Run(0.1f);
			World->ExpectEvents(TEXT("As it's worn"), TEXT("Cannon equipped, Cannon drawn"));
			World->ExpectOut(TEXT("During the Draw"), TEXT("Cannon Drawing"));

			World->Run(FInventoryWeaponTestWorld::SwitchTime);
			World->ExpectOut(TEXT("After the Draw"), TEXT("Cannon Ready"));
		});

		It("has its weapon out next to the one in another slot", [this]()
		{
			World->Wear(World->Give(World->Cannon));
			World->Hold(World->Give(World->Pistol));
			World->ExpectOut(TEXT("With both equipped"), TEXT("Cannon Ready, Pistol Ready"));
		});

		It("waits with the Draw until the pieces of the item are there", [this]()
		{
			World->AddPiece(*World->Pistol).Asset = World->FindUnloadedAsset();
			const FInventoryItemHandle Pistol = World->Give(World->Pistol);
			int32 NumPiecesAtDraw = INDEX_NONE;
			World->Component->ReactOnce(TEXT("Pistol drawn"), [this, Pistol, &NumPiecesAtDraw]()
			{
				NumPiecesAtDraw = World->Equipment->GetSpawnedPieces(Pistol).Num();
			});

			World->Equip(Pistol);
			World->Run(0.2f);
			TestEqual(TEXT("Pieces while they load"), World->Equipment->GetSpawnedPieces(Pistol).Num(), 0);
			TestFalse(TEXT("The Draw starts while the pieces load"), World->Component->TakeEvents().Contains(TEXT("Pistol drawn")));

			World->FinishLoading();
			World->Run(0.2f);
			TestEqual(TEXT("Pieces as the Draw starts"), NumPiecesAtDraw, 1);
			World->ExpectOut(TEXT("Once the pieces are there"), TEXT("Pistol Drawing"));
		});

		It("tells when its pieces are there: as it's equipped, or once they have loaded", [this]()
		{
			TArray<FString> Heard;
			const auto Hear = [this, &Heard](const TCHAR* Event) { World->Component->ReactOnce(Event, [&Heard, Event]() { Heard.Add(Event); }); };
			World->AddPiece(*World->Knife);
			Hear(TEXT("Knife item shown"));
			Hear(TEXT("Knife item equipped"));
			World->Equip(World->Give(World->Knife));
			World->RunFrame();
			TestEqual(TEXT("One that doesn't have to load"), FString::Join(Heard, TEXT(", ")), TEXT("Knife item equipped, Knife item shown"));

			Heard.Reset();
			World->AddPiece(*World->Rifle).Asset = World->FindUnloadedAsset();
			Hear(TEXT("Rifle item shown"));
			Hear(TEXT("Rifle item equipped"));
			World->Equip(World->Give(World->Rifle));
			World->Run(0.2f);
			TestEqual(TEXT("One that still loads"), FString::Join(Heard, TEXT(", ")), TEXT("Rifle item equipped"));
			World->FinishLoading();
			TestEqual(TEXT("Once it has loaded"), FString::Join(Heard, TEXT(", ")), TEXT("Rifle item equipped, Rifle item shown"));
		});

		It("is where its Draw begins as soon as its pieces are there, and never in its own place first", [this]()
		{
			FModularWeaponTimedPose Below;
			Below.Move.Z = -50.0;
			World->GetAsset(World->Pistol).Draw.Motion.Poses = { Below };
			World->AddPiece(*World->Pistol).Asset = World->FindUnloadedAsset();
			const FInventoryItemHandle Pistol = World->Give(World->Pistol);
			World->Equip(Pistol);
			World->Run(0.2f);

			World->FinishLoading();
			World->ExpectOut(TEXT("Before the next frame"), TEXT("Pistol Drawing"));
			TestEqual(TEXT("Where its muzzle is then"), World->GetWeapon(Pistol).GetWeaponSocketTransform(TEXT("Muzzle")).GetLocation(), FVector(60.0, 0.0, -50.0), 0.01f);
		});

		It("waits where its Draw begins when its pieces are there before the rest of it has loaded", [this]()
		{
			FModularWeaponTimedPose Below;
			Below.Move.Z = -50.0;
			UModularWeaponDefinition& Asset = World->GetAsset(World->Pistol);
			Asset.Draw.Motion.Poses = { Below };
			World->GetAttack(Asset).Animation.WeaponAnimation = World->FindUnloadedAsset().ToSoftObjectPath();
			World->AddPiece(*World->Pistol);
			const FInventoryItemHandle Pistol = World->Give(World->Pistol);
			World->Equip(Pistol);
			World->RunFrame();

			TestEqual(TEXT("Pieces while the rest loads"), World->Equipment->GetSpawnedPieces(Pistol).Num(), 1);
			TestFalse(TEXT("The Draw starts while the rest loads"), World->Component->TakeEvents().Contains(TEXT("Pistol drawn")));
			TestEqual(TEXT("Where its muzzle is then"), World->GetWeapon(Pistol).GetWeaponSocketTransform(TEXT("Muzzle")).GetLocation(), FVector(60.0, 0.0, -50.0), 0.01f);
		});

		It("is out when it's equipped, unequipped and equipped again in one frame", [this]()
		{
			const FInventoryItemHandle Pistol = World->Give(World->Pistol);
			World->Equip(Pistol);
			World->Unequip(Pistol);
			World->Equip(Pistol);
			World->Run(1.0f);
			World->ExpectOut(TEXT("A second later"), TEXT("Pistol Ready"));
			World->ExpectEquipped(TEXT("A second later"), TEXT("Pistol"));
		});

		It("has rounds of its own next to another one of the same asset", [this]()
		{
			const FInventoryItemHandle First = World->Give(World->Pistol);
			const FInventoryItemHandle Second = World->Give(World->Pistol);
			World->Hold(First);
			World->Attack();
			TestEqual(TEXT("Rounds of the first after an attack"), World->Component->GetRounds(), 11);

			World->Hold(Second);
			TestEqual(TEXT("Rounds of the second"), World->Component->GetRounds(), 12);

			World->Hold(First);
			TestEqual(TEXT("Rounds of the first when it's out again"), World->Component->GetRounds(), 11);
		});
	});

	Describe("A weapon item that is unequipped", [this]()
	{
		BeforeEach([this]()
		{
			World->AddPlayer();
		});

		It("has its weapon away at once, without its Put Away", [this]()
		{
			const FInventoryItemHandle Pistol = World->Give(World->Pistol);
			World->Hold(Pistol);
			World->Unequip(Pistol);
			World->ExpectOut(TEXT("As the call returns"), TEXT(""));
			World->ExpectEvents(TEXT("As the call returns"), TEXT("Pistol put away"));
		});

		It("has its weapon away at once in the middle of the Draw too", [this]()
		{
			const FInventoryItemHandle Pistol = World->Give(World->Pistol);
			World->Equip(Pistol);
			World->Run(0.1f);
			World->Unequip(Pistol);
			World->ExpectOut(TEXT("As the call returns"), TEXT(""));

			World->Run(1.0f);
			World->ExpectOut(TEXT("A second later"), TEXT(""));
		});

		It("has its weapon away once it's moved out of its equipment slot", [this]()
		{
			const FInventoryItemHandle Cannon = World->Give(World->Cannon);
			World->Wear(Cannon);
			World->Run(1.0f);
			World->PutInBag(Cannon);
			World->ExpectOut(TEXT("As the call returns"), TEXT(""));
		});

		It("keeps its weapon, whose heat goes on until it's equipped again", [this]()
		{
			UModularWeaponAction_Attack& Attack = World->GetAttack(World->GetAsset(World->Axe));
			UModularWeaponCost_Heat* Heat = NewObject<UModularWeaponCost_Heat>(&Attack);
			Heat->HeatPerAttack = 0.5f;
			Heat->CoolingPerSecond = 0.1f;
			Heat->CoolingDelay = 0.0f;
			Attack.Costs.Add(Heat);

			const FInventoryItemHandle Axe = World->Give(World->Axe);
			const UModularWeapon* Weapon = &World->Hold(Axe);
			World->Attack();
			const float HeatBefore = World->Component->GetHeat(Weapon);
			TestTrue(TEXT("The axe is hot after an attack"), HeatBefore > 0.4f);

			World->Unequip(Axe);
			World->Run(1.0f);
			World->Equip(Axe);
			TestTrue(TEXT("It's the same weapon"), World->Component->GetWeaponForItem(Axe) == Weapon);
			TestEqual(TEXT("Heat a second later"), World->Component->GetHeat(Weapon), HeatBefore - 0.1f, 0.01f);
		});
	});

	Describe("A weapon item that leaves the inventory", [this]()
	{
		BeforeEach([this]()
		{
			World->AddPlayer();
		});

		It("takes its weapon with it while that is out", [this]()
		{
			const FInventoryItemHandle Pistol = World->Give(World->Pistol);
			World->Hold(Pistol);
			World->TakeAway(Pistol);
			World->ExpectEvents(TEXT("As the call returns"), TEXT("Pistol unequipped"));
			World->ExpectOut(TEXT("As the call returns"), TEXT(""));
			TestEqual(TEXT("Weapons the player has"), World->Component->GetWeapons().Num(), 0);
		});

		It("takes its weapon with it while that is put away", [this]()
		{
			const FInventoryItemHandle Pistol = World->Give(World->Pistol);
			World->Hold(Pistol);
			World->Unequip(Pistol);
			World->Component->TakeEvents();

			World->TakeAway(Pistol);
			World->ExpectEvents(TEXT("As the call returns"), TEXT("Pistol unequipped"));
			TestEqual(TEXT("Weapons the player has"), World->Component->GetWeapons().Num(), 0);
		});

		It("takes its weapon with it when it's dropped", [this]()
		{
			const FInventoryItemHandle Pistol = World->Give(World->Pistol);
			World->Hold(Pistol);
			TestTrue(TEXT("The pistol is dropped"), World->Inventory->DropItem(Pistol));
			World->ExpectEvents(TEXT("As the call returns"), TEXT("Pistol unequipped"));
			TestEqual(TEXT("Weapons the player has"), World->Component->GetWeapons().Num(), 0);
		});

		It("takes its weapon with it when it's destroyed", [this]()
		{
			const FInventoryItemHandle Pistol = World->Give(World->Pistol);
			World->Hold(Pistol);
			World->GetRegistry().RemoveItem(Pistol);
			World->ExpectEvents(TEXT("As the call returns"), TEXT("Pistol unequipped"));
			TestEqual(TEXT("Weapons the player has"), World->Component->GetWeapons().Num(), 0);
		});

		It("has the rounds it had once it's picked up again", [this]()
		{
			const FInventoryItemHandle Pistol = World->Give(World->Pistol);
			World->Hold(Pistol);
			World->Attack();
			World->Inventory->DropItem(Pistol);
			World->Run(0.5f);

			World->TakeBack(Pistol);
			World->Hold(Pistol);
			TestEqual(TEXT("Rounds"), World->Component->GetRounds(), 11);
		});

		It("leaves the weapons of the other items alone", [this]()
		{
			const FInventoryItemHandle Pistol = World->Give(World->Pistol);
			const FInventoryItemHandle Knife = World->Give(World->Knife);
			World->Hold(Pistol);
			World->Hold(Knife);
			World->TakeAway(Pistol);
			World->ExpectOut(TEXT("As the call returns"), TEXT("Knife Ready"));
			TestNotNull(TEXT("The weapon of the knife"), World->Component->GetWeaponForItem(Knife));
		});
	});

	Describe("A stack of weapon items", [this]()
	{
		It("keeps its weapon out when some of it is split off", [this]()
		{
			World->AddPlayer();
			const FInventoryItemHandle Grenades = World->Give(World->Grenade, 5);
			const UModularWeapon* Weapon = &World->Hold(Grenades);
			TestTrue(TEXT("Two are split off"), World->GetRegistry().SplitStack(Grenades, 2) == EInventoryError::None);
			World->Run(0.1f);
			TestEqual(TEXT("Grenades left in the stack"), World->GetCount(Grenades), 3);
			TestTrue(TEXT("It's the same weapon"), World->Component->GetWeaponForItem(Grenades) == Weapon);
			World->ExpectOut(TEXT("After that"), TEXT("Grenade Ready"));
			World->ExpectEvents(TEXT("After that"), TEXT(""));
		});
	});

	Describe("A player who is destroyed by someone who hears of a switch", [this]()
	{
		// What comes after an event has to find that the components are gone.
		for (const TCHAR* Event : { TEXT("switches to Knife"), TEXT("Pistol put away"), TEXT("Pistol item unequipped"), TEXT("Knife item equipped"), TEXT("Knife equipped"), TEXT("Knife drawn"), TEXT("Knife item shown") })
		{
			It(FString::Printf(TEXT("is gone after \"%s\", and nothing goes on"), Event), [this, Event]()
			{
				World->AddPlayer();
				World->Hold(World->Give(World->Pistol));
				const TWeakObjectPtr<AActor> Player = World->Player;
				World->Component->ReactOnce(Event, [Player]() { Player->Destroy(); });
				World->SwitchTo(World->Give(World->Knife));
				World->Run(1.5f);
				TestFalse(TEXT("The player is still there"), Player.IsValid());
			});
		}

		It("is gone in the tick of the component too, which calls off the switch", [this]()
		{
			World->AddPlayer();
			World->Hold(World->Give(World->Pistol));
			UAbilitySystemComponent* AbilitySystem = World->Player->FindComponentByClass<UAbilitySystemComponent>();
			World->Knife->EquipRules->OwnerRequirements.RequireTags.AddTag(WeaponTest::Strong);
			AbilitySystem->AddLooseGameplayTag(WeaponTest::Strong);
			World->SwitchTo(World->Give(World->Knife));
			World->Run(0.1f);

			const TWeakObjectPtr<AActor> Player = World->Player;
			World->Component->ReactOnce(TEXT("switches to nothing"), [Player]() { Player->Destroy(); });
			AbilitySystem->RemoveLooseGameplayTag(WeaponTest::Strong);
			World->Run(0.5f);
			TestFalse(TEXT("The player is still there"), Player.IsValid());
		});
	});

	Describe("What is equipped when play begins", [this]()
	{
		for (const FString& Order : GetOrders())
		{
			It(FString::Printf(TEXT("is out and ready without a Draw when the components begin play in the order %s"), *Order), [this, Order]()
			{
				World->AddPlayer({ .Order = Order, .Worn = World->Cannon });
				World->RunFrame();
				World->ExpectOut(TEXT("A frame after play began"), TEXT("Cannon Ready"));
				World->ExpectEvents(TEXT("A frame after play began"), TEXT("Cannon equipped, Cannon drawn"));
			});
		}

		It("can be equipped by the actor in its own Begin Play", [this]()
		{
			World->AddPlayer({ .AtBeginPlay = [this]() { World->Equip(World->Give(World->Pistol)); } });
			World->RunFrame();
			World->ExpectOut(TEXT("A frame after play began"), TEXT("Pistol Ready"));
		});

		It("can be equipped by a component that begins play last, or by a Blueprint", [this]()
		{
			World->AddPlayer({ .AtLastBeginPlay = [this]() { World->Equip(World->Give(World->Pistol)); } });
			World->RunFrame();
			World->ExpectOut(TEXT("A frame after play began"), TEXT("Pistol Ready"));
		});

		It("can be equipped by whoever spawned the actor, right after that", [this]()
		{
			World->AddPlayer();
			World->Equip(World->Give(World->Pistol));
			World->ExpectOut(TEXT("As the call returns"), TEXT("Pistol Ready"));
		});

		It("is followed by items that have their Draw", [this]()
		{
			World->AddPlayer({ .Worn = World->Cannon });
			World->Run(0.1f);
			World->Equip(World->Give(World->Pistol));
			World->Run(0.1f);
			World->ExpectOut(TEXT("As the next one is equipped"), TEXT("Cannon Ready, Pistol Drawing"));
		});
	});

	Describe("An ability system", [this]()
	{
		It("that is initialized a second time brings back what's equipped, ready", [this]()
		{
			World->AddPlayer();
			World->Hold(World->Give(World->Pistol));

			UAbilitySystemComponent* AbilitySystem = World->Player->FindComponentByClass<UAbilitySystemComponent>();
			World->Component->UninitializeFromAbilitySystem();
			World->ExpectOut(TEXT("Without the ability system"), TEXT(""));

			World->Component->InitializeWithAbilitySystem(AbilitySystem);
			World->RunFrame();
			World->ExpectOut(TEXT("A frame after it's back"), TEXT("Pistol Ready"));

			World->Attack();
			TestEqual(TEXT("Attacks"), World->Component->TakeAttacks(), FString(TEXT("Pistol")));
		});

		It("that is initialized a second time leaves the rounds as they were", [this]()
		{
			World->AddPlayer();
			World->Hold(World->Give(World->Pistol));
			World->Attack();

			UAbilitySystemComponent* AbilitySystem = World->Player->FindComponentByClass<UAbilitySystemComponent>();
			World->Component->UninitializeFromAbilitySystem();
			World->Component->InitializeWithAbilitySystem(AbilitySystem);
			World->RunFrame();
			TestEqual(TEXT("Rounds"), World->Component->GetRounds(), 11);
		});

		It("that comes later finds what's equipped, ready to attack", [this]()
		{
			AddExpectedMessage(TEXT("no ability system"), ELogVerbosity::Warning, EAutomationExpectedMessageFlags::Contains, 1);
			World->AddPlayer({ .Worn = World->Cannon, .bHasAbilitySystem = false });
			World->Run(0.1f);

			World->Component->InitializeWithAbilitySystem(&World->AddAbilitySystem());
			World->RunFrame();
			World->ExpectOut(TEXT("A frame after it came"), TEXT("Cannon Ready"));

			World->Attack();
			TestEqual(TEXT("Attacks"), World->Component->TakeAttacks(), FString(TEXT("Cannon")));
		});
	});

	Describe("A weapon that isn't an item", [this]()
	{
		for (const FString& Order : GetOrders())
		{
			It(FString::Printf(TEXT("isn't out next to a weapon item when play begins in the order %s"), *Order), [this, Order]()
			{
				World->AddPlayer({ .Order = Order, .Worn = World->Cannon, .StartingWeapons = { World->Claws } });
				World->RunFrame();
				World->ExpectOut(TEXT("A frame after play began"), TEXT("Cannon Ready"));

				World->Run(1.0f);
				World->ExpectOut(TEXT("A second later"), TEXT("Cannon Ready"));
				TestEqual(TEXT("Weapons the player has"), World->Component->GetWeapons().Num(), 2);
			});
		}

		It("is out when play begins without a weapon item", [this]()
		{
			World->AddPlayer({ .StartingWeapons = { World->Claws } });
			World->RunFrame();
			World->ExpectOut(TEXT("A frame after play began"), TEXT("Claws Ready"));
		});

		It("goes away for an item that is equipped, and is never out next to it", [this]()
		{
			World->AddPlayer({ .StartingWeapons = { World->Claws } });
			World->Run(0.1f);
			World->Equip(World->Give(World->Pistol));
			TestNeverBothOut(1.5f);
			World->ExpectOut(TEXT("Seconds later"), TEXT("Pistol Ready"));
		});

		It("stays away while a weapon item is out when it's given to the player for later", [this]()
		{
			World->AddPlayer();
			World->Hold(World->Give(World->Pistol));
			World->Component->EquipWeapon(World->Claws, false);
			World->Run(1.0f);
			World->ExpectOut(TEXT("A second later"), TEXT("Pistol Ready"));
			World->ExpectEquipped(TEXT("A second later"), TEXT("Pistol"));
		});

		It("takes the place of a weapon item that is out when it's given to the player drawn, and is never out next to it", [this]()
		{
			World->AddPlayer();
			World->Hold(World->Give(World->Pistol));
			World->Component->EquipWeapon(World->Claws);
			TestNeverBothOut(2.0f);
			World->ExpectOut(TEXT("Seconds later"), TEXT("Claws Ready"));
			World->ExpectEquipped(TEXT("Seconds later"), TEXT(""));
		});

		It("doesn't come out next to a weapon item with a snapshot from before that was out", [this]()
		{
			World->AddPlayer({ .StartingWeapons = { World->Claws } });
			World->Run(0.1f);
			const FModularWeaponsSnapshot Snapshot = World->Component->GetSnapshot();
			World->Hold(World->Give(World->Pistol));
			World->Component->ApplySnapshot(Snapshot);
			World->RunFrame();
			World->ExpectOut(TEXT("A frame later"), TEXT("Pistol Ready"));
			TestEqual(TEXT("Weapons the player has"), World->Component->GetWeapons().Num(), 2);
		});

		It("stays out next to an item that isn't a weapon", [this]()
		{
			World->AddPlayer({ .StartingWeapons = { World->Claws } });
			World->Run(0.1f);
			World->Equip(World->Give(World->Lantern));
			World->Run(1.0f);
			World->ExpectOut(TEXT("With the lantern in a hand"), TEXT("Claws Ready"));
		});
	});

	Describe("An attachment that is a weapon", [this]()
	{
		BeforeEach([this]()
		{
			World->AddPlayer();
		});

		It("is out together with the weapon it's on, and belongs to it", [this]()
		{
			FInventoryItemHandle Rifle;
			FInventoryItemHandle Launcher;
			HoldRifleWithLauncher(Rifle, Launcher);
			World->ExpectOut(TEXT("With both equipped"), TEXT("Launcher Ready, Rifle Ready"));
			TestTrue(TEXT("The rifle is the parent of the launcher"), World->GetWeapon(Launcher).GetParentWeapon() == &World->GetWeapon(Rifle));
			TestNull(TEXT("The parent of the rifle"), World->GetWeapon(Rifle).GetParentWeapon());
		});

		It("goes away together with the weapon it's on", [this]()
		{
			FInventoryItemHandle Rifle;
			FInventoryItemHandle Launcher;
			HoldRifleWithLauncher(Rifle, Launcher);
			const FInventoryItemHandle Knife = World->Give(World->Knife);

			World->SwitchTo(Knife);
			World->ExpectOut(TEXT("As a switch starts"), TEXT("Launcher PuttingAway, Rifle PuttingAway"));
			World->Run(1.5f);
			World->ExpectOut(TEXT("After the switch"), TEXT("Knife Ready"));

			World->Hold(Rifle);
			World->ExpectOut(TEXT("Once the rifle is back"), TEXT("Launcher Ready, Rifle Ready"));
			World->Unequip(Rifle);
			World->ExpectOut(TEXT("As the rifle is unequipped"), TEXT(""));
		});

		It("attacks by itself, with its own rounds", [this]()
		{
			FInventoryItemHandle Rifle;
			FInventoryItemHandle Launcher;
			HoldRifleWithLauncher(Rifle, Launcher);
			World->Attack(&World->GetWeapon(Launcher));
			TestEqual(TEXT("Attacks"), World->Component->TakeAttacks(), FString(TEXT("Launcher")));
			TestEqual(TEXT("Damage"), World->Component->TakeDamageDone(), 50.0f);
			TestEqual(TEXT("Rounds of the launcher"), World->Component->GetItemRounds(Launcher), 0);
			TestEqual(TEXT("Rounds of the rifle"), World->Component->GetItemRounds(Rifle), 30);
		});

		It("doesn't reload while the weapon it's on does", [this]()
		{
			FInventoryItemHandle Rifle;
			FInventoryItemHandle Launcher;
			HoldRifleWithLauncher(Rifle, Launcher);
			World->Give(World->Bullets, 30);
			World->Give(World->Shells, 5);
			World->GetRegistry().SetTagValue(Rifle, WeaponTest::Rounds, 10.0f);
			World->GetRegistry().SetTagValue(Launcher, WeaponTest::Rounds, 0.0f);

			World->Reload(&World->GetWeapon(Rifle));
			World->RunFrame();
			World->Reload(&World->GetWeapon(Launcher));
			World->RunFrame();
			TestTrue(TEXT("The rifle reloads"), World->IsRunning(World->GetWeapon(Rifle), ModularWeaponsTags::Weapon_Action_Reload));
			TestFalse(TEXT("The launcher reloads too"), World->IsRunning(World->GetWeapon(Launcher), ModularWeaponsTags::Weapon_Action_Reload));

			World->Run(1.5f * FInventoryWeaponTestWorld::ReloadTime);
			World->Reload(&World->GetWeapon(Launcher));
			World->Run(1.5f * FInventoryWeaponTestWorld::ReloadTime);
			TestEqual(TEXT("Rounds of the rifle in the end"), World->Component->GetItemRounds(Rifle), 30);
			TestEqual(TEXT("Rounds of the launcher in the end"), World->Component->GetItemRounds(Launcher), 1);
		});

		It("is out within a frame when it's put on a weapon that is out", [this]()
		{
			const FInventoryItemHandle Rifle = World->Give(World->Rifle);
			const FInventoryItemHandle Launcher = World->Give(World->Launcher);
			World->Hold(Rifle);
			World->Attach(Launcher, Rifle);
			World->RunFrame();
			TestTrue(TEXT("The launcher is out a frame later"), World->DescribeOut().Contains(TEXT("Launcher")));
			TestTrue(TEXT("The rifle is its parent"), World->GetWeapon(Launcher).GetParentWeapon() == &World->GetWeapon(Rifle));

			World->Run(1.0f);
			World->ExpectOut(TEXT("A second later"), TEXT("Launcher Ready, Rifle Ready"));
		});

		It("is gone once it's taken off, and the weapon it was on is still ready", [this]()
		{
			FInventoryItemHandle Rifle;
			FInventoryItemHandle Launcher;
			HoldRifleWithLauncher(Rifle, Launcher);
			World->PutInBag(Launcher);
			World->RunFrame();
			World->ExpectOut(TEXT("A frame later"), TEXT("Rifle Ready"));
			World->ExpectEvents(TEXT("A frame later"), TEXT("Launcher unequipped"));
			TestNull(TEXT("The weapon of the launcher"), World->Component->GetWeaponForItem(Launcher));
		});

		It("is gone once it's taken off in the middle of its attack", [this]()
		{
			UModularWeaponAction_Attack& Attack = World->GetAttack(World->GetAsset(World->Launcher));
			Attack.Trigger = NewObject<UModularWeaponTrigger_Hold>(&Attack);
			Attack.Costs.Reset();
			FInventoryItemHandle Rifle;
			FInventoryItemHandle Launcher;
			HoldRifleWithLauncher(Rifle, Launcher);
			World->Component->StartAction(ModularWeaponsTags::Weapon_Action_Attack, &World->GetWeapon(Launcher));
			World->Run(0.5f);
			TestTrue(TEXT("The launcher attacks"), World->IsRunning(World->GetWeapon(Launcher), ModularWeaponsTags::Weapon_Action_Attack));

			World->PutInBag(Launcher);
			World->Component->TakeAttacks();
			World->Run(0.5f);
			TestNull(TEXT("The weapon of the launcher"), World->Component->GetWeaponForItem(Launcher));
			TestEqual(TEXT("Attacks once it's off"), World->Component->TakeAttacks(), FString());
			World->ExpectOut(TEXT("Once it's off"), TEXT("Rifle Ready"));

			World->Attack();
			TestEqual(TEXT("Attacks of the rifle"), World->Component->TakeAttacks(), FString(TEXT("Rifle")));
		});

		It("can be taken off without stopping what the weapon it was on does", [this]()
		{
			FInventoryItemHandle Rifle;
			FInventoryItemHandle Launcher;
			HoldRifleWithLauncher(Rifle, Launcher);
			World->Give(World->Bullets, 30);
			World->GetRegistry().SetTagValue(Rifle, WeaponTest::Rounds, 10.0f);
			World->Reload(&World->GetWeapon(Rifle));
			World->Run(0.5f * FInventoryWeaponTestWorld::ReloadTime);

			World->PutInBag(Launcher);
			World->RunFrame();
			TestTrue(TEXT("The rifle still reloads"), World->IsRunning(World->GetWeapon(Rifle), ModularWeaponsTags::Weapon_Action_Reload));
			World->Run(FInventoryWeaponTestWorld::ReloadTime);
			TestEqual(TEXT("Rounds of the rifle"), World->Component->GetItemRounds(Rifle), 30);
		});
	});

	Describe("Unequip Weapon", [this]()
	{
		It("unequips the item of a weapon at once, and the player keeps the item", [this]()
		{
			World->AddPlayer();
			const FInventoryItemHandle Pistol = World->Give(World->Pistol);
			World->Component->UnequipWeapon(&World->Hold(Pistol));
			World->ExpectOut(TEXT("As the call returns"), TEXT(""));
			World->ExpectEquipped(TEXT("As the call returns"), TEXT(""));
			TestTrue(TEXT("The player still has the pistol"), World->Inventory->OwnsItem(Pistol));
		});

		It("takes a weapon that isn't an item from the player", [this]()
		{
			World->AddPlayer({ .StartingWeapons = { World->Claws } });
			World->RunFrame();
			World->Component->TakeEvents();
			World->Component->UnequipWeapon(World->Component->GetDrawnWeapon());
			World->ExpectEvents(TEXT("As the call returns"), TEXT("Claws unequipped"));
			TestEqual(TEXT("Weapons the player has"), World->Component->GetWeapons().Num(), 0);
		});
	});

	Describe("Put Away Weapon", [this]()
	{
		It("unequips the item of a weapon once its Put Away is over", [this]()
		{
			World->AddPlayer();
			const FInventoryItemHandle Pistol = World->Give(World->Pistol);
			World->Component->PutAwayWeapon(&World->Hold(Pistol));
			World->ExpectOut(TEXT("As the call returns"), TEXT("Pistol PuttingAway"));
			World->ExpectEquipped(TEXT("As the call returns"), TEXT("Pistol"));

			World->Run(FInventoryWeaponTestWorld::SwitchTime + 0.1f);
			World->ExpectOut(TEXT("After the Put Away"), TEXT(""));
			World->ExpectEquipped(TEXT("After the Put Away"), TEXT(""));
			TestTrue(TEXT("The player still has the pistol"), World->Inventory->OwnsItem(Pistol));
		});

		It("does so for every weapon that is out when it gets none", [this]()
		{
			World->AddPlayer();
			World->Wear(World->Give(World->Cannon));
			World->Hold(World->Give(World->Pistol));
			World->Component->PutAwayWeapon();
			World->ExpectOut(TEXT("As the call returns"), TEXT("Cannon PuttingAway, Pistol PuttingAway"));

			World->Run(1.0f);
			World->ExpectOut(TEXT("After the Put Away"), TEXT(""));
			World->ExpectEquipped(TEXT("After the Put Away"), TEXT(""));
		});

		It("only puts away a weapon that isn't an item", [this]()
		{
			World->AddPlayer({ .StartingWeapons = { World->Claws } });
			World->RunFrame();
			UModularWeapon* Claws = World->Component->GetDrawnWeapon();
			World->Component->PutAwayWeapon(Claws);
			World->ExpectOut(TEXT("As the call returns"), TEXT("Claws PuttingAway"));

			World->Run(1.0f);
			World->ExpectOut(TEXT("After the Put Away"), TEXT(""));
			TestTrue(TEXT("The player still has the claws"), World->Component->GetWeapons().Contains(Claws));
		});
	});

	Describe("A weapon that uses itself up", [this]()
	{
		BeforeEach([this]()
		{
			World->AddPlayer();
		});

		It("takes the last item as it's thrown, and stays until the attack ended", [this]()
		{
			World->GetAttack(World->GetAsset(World->Grenade)).Animation.Time = 0.5f;
			const FInventoryItemHandle Grenade = World->Give(World->Grenade);
			UModularWeapon& Weapon = World->Hold(Grenade);
			World->Component->StartAction(ModularWeaponsTags::Weapon_Action_Attack);
			World->Component->StopAction(ModularWeaponsTags::Weapon_Action_Attack);
			TestFalse(TEXT("The grenade is still in the inventory as it's thrown"), World->GetRegistry().IsValid(Grenade));

			World->Run(0.3f);
			TestTrue(TEXT("The weapon is still there during the attack"), World->Component->GetWeapons().Contains(&Weapon));
			TestTrue(TEXT("The attack goes on"), World->IsRunning(Weapon, ModularWeaponsTags::Weapon_Action_Attack));

			World->Run(0.7f);
			TestEqual(TEXT("Weapons the player has once the attack ended"), World->Component->GetWeapons().Num(), 0);
			TestTrue(TEXT("The grenade was unequipped"), World->Component->TakeEvents().Contains(TEXT("Grenade unequipped")));
		});

		It("still does the damage of its last item, half a second after the throw", [this]()
		{
			World->Hold(World->Give(World->Grenade));
			World->Attack();
			TestEqual(TEXT("Damage before it goes off"), World->Target->DamageTaken, 0.0f);
			World->Run(0.5f);
			TestEqual(TEXT("Damage"), World->Target->DamageTaken, 40.0f);
		});

		It("stays when there are more in the stack, and can throw the next one", [this]()
		{
			const FInventoryItemHandle Grenade = World->Give(World->Grenade, 2);
			const UModularWeapon* Weapon = &World->Hold(Grenade);
			World->Attack();
			World->Run(1.0f);
			TestEqual(TEXT("Grenades left"), World->GetCount(Grenade), 1);
			World->ExpectOut(TEXT("After the first throw"), TEXT("Grenade Ready"));
			TestTrue(TEXT("It's the same weapon"), World->Component->GetWeaponForItem(Grenade) == Weapon);

			World->Attack();
			World->Run(1.0f);
			TestEqual(TEXT("Attacks"), World->Component->TakeAttacks(), FString(TEXT("Grenade, Grenade")));
			TestEqual(TEXT("Damage"), World->Target->DamageTaken, 80.0f);
			TestEqual(TEXT("Weapons the player has after the last throw"), World->Component->GetWeapons().Num(), 0);
		});

		It("breaks, and the next one in the stack is new and can attack", [this]()
		{
			LetKnivesBreak();
			World->LetStack(*World->Knife, 2);
			const FInventoryItemHandle Knife = World->Give(World->Knife, 2);
			World->Hold(Knife);
			World->Attack();
			TestEqual(TEXT("Durability after an attack"), World->GetWeapon(Knife).GetWeaponValue(WeaponTest::Durability), 1.0f);

			World->Attack();
			World->Run(1.5f);
			TestEqual(TEXT("Knives left"), World->GetCount(Knife), 1);
			TestEqual(TEXT("Durability of the next one"), World->GetWeapon(Knife).GetWeaponValue(WeaponTest::Durability), 2.0f);
			World->ExpectOut(TEXT("After the first one broke"), TEXT("Knife Ready"));

			World->Component->TakeAttacks();
			World->Attack();
			TestEqual(TEXT("Attacks of the next one"), World->Component->TakeAttacks(), FString(TEXT("Knife")));
			TestEqual(TEXT("Durability of the next one after an attack"), World->GetWeapon(Knife).GetWeaponValue(WeaponTest::Durability), 1.0f);
		});

		It("is gone with its item when the last one breaks", [this]()
		{
			LetKnivesBreak();
			const FInventoryItemHandle Knife = World->Give(World->Knife);
			World->Hold(Knife);
			World->Attack();
			World->Attack();
			World->Run(1.0f);
			TestFalse(TEXT("The knife is still in the inventory"), World->GetRegistry().IsValid(Knife));
			TestEqual(TEXT("Weapons the player has"), World->Component->GetWeapons().Num(), 0);
		});
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS
