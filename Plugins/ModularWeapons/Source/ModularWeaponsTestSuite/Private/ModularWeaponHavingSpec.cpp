#include "ModularWeaponComponent.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "AbilitySystemComponent.h"
#include "Engine/CurveTable.h"
#include "GameFramework/PlayerState.h"
#include "Misc/AutomationTest.h"
#include "UObject/UObjectIterator.h"

#include "Actions/ModularWeaponAction.h"
#include "ModularWeapon.h"
#include "ModularWeaponDefinition.h"
#include "ModularWeaponTestWorld.h"
#include "ModularWeaponsTags.h"
#include "Parts/ModularWeaponCost.h"
#include "Parts/ModularWeaponTrigger.h"

BEGIN_DEFINE_SPEC(FModularWeaponHavingSpec, "ModularWeapons.Having", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
	TUniquePtr<FModularWeaponTestWorld> World;

	/** Tests what an actor has: each weapon by its asset's name and its state, in order. */
	void TestWeapons(const FString& What, const UModularWeaponComponent& Component, const FString& Expected);
END_DEFINE_SPEC(FModularWeaponHavingSpec)

void FModularWeaponHavingSpec::TestWeapons(const FString& What, const UModularWeaponComponent& Component, const FString& Expected)
{
	TArray<FString> Names;
	for (const UModularWeapon* Weapon : Component.GetWeapons())
	{
		Names.Add(Weapon->GetDefinition()->GetFName().GetPlainNameString() + TEXT(" ") + StaticEnum<EModularWeaponState>()->GetNameStringByValue(static_cast<int64>(Weapon->GetState())));
	}
	TestEqual(What, FString::Join(Names, TEXT(", ")), Expected);
}

void FModularWeaponHavingSpec::Define()
{
	using namespace ModularWeaponTestTags;

	BeforeEach([this]()
	{
		World = MakeUnique<FModularWeaponTestWorld>(*this);
	});

	AfterEach([this]()
	{
		World.Reset();
	});

	Describe("Someone with Starting Weapons", [this]()
	{
		It("has them from the start, and those that start out are ready at once", [this]()
		{
			UModularWeaponDefinition& Rifle = World->MakeGun(TEXT("Rifle"), 30.0f);
			UModularWeaponDefinition& Knife = World->MakeWeapon(TEXT("Knife"));
			UModularTestWeaponComponent& Enemy = World->AddUser({ World->MakeStart(Rifle), World->MakeStart(Knife, false) });

			TestWeapons(TEXT("What they have"), Enemy, TEXT("Rifle Ready, Knife PutAway"));
			TestEqual(TEXT("What happened"), Enemy.TakeEvents(), TEXT("Rifle equipped, Knife equipped, Rifle drawn"));
			TestTrue(TEXT("The rifle is the one that's out"), Enemy.GetDrawnWeapon() == &World->GetWeapon(Enemy, 0));
		});

		It("can have two out at once, such as the guns of a tank", [this]()
		{
			UModularWeaponDefinition& Cannon = World->MakeGun(TEXT("Cannon"), 1.0f);
			UModularTestWeaponComponent& Tank = World->AddUser({ World->MakeStart(Cannon), World->MakeStart(Cannon) });

			TestWeapons(TEXT("What it has"), Tank, TEXT("Cannon Ready, Cannon Ready"));
			TestTrue(TEXT("The first is the one that counts as out"), Tank.GetDrawnWeapon() == &World->GetWeapon(Tank, 0));
		});

		It("leaves out an empty entry, and says so", [this]()
		{
			AddExpectedMessagePlain(TEXT("has an empty entry in Starting Weapons"), ELogVerbosity::Warning, EAutomationExpectedMessageFlags::Contains, 1);
			UModularTestWeaponComponent& Enemy = World->AddUser({ FModularStartingWeapon(), World->MakeStart(World->MakeWeapon(TEXT("Knife"))) });

			TestWeapons(TEXT("What they have"), Enemy, TEXT("Knife Ready"));
		});
	});

	Describe("Equip Weapon", [this]()
	{
		It("gives a weapon, and takes it out in place of what is out", [this]()
		{
			UModularTestWeaponComponent& Hero = World->AddUser({ World->MakeStart(World->MakeGun(TEXT("Rifle"), 30.0f)) });
			UModularWeaponDefinition& Knife = World->MakeWeapon(TEXT("Knife"));
			Hero.TakeEvents();

			const UModularWeapon* Weapon = Hero.EquipWeapon(&Knife, true, 3);

			if (TestNotNull(TEXT("The knife"), Weapon))
			{
				TestTrue(TEXT("It's a weapon of its asset"), Weapon->GetDefinition() == &Knife);
				TestTrue(TEXT("It knows who has it"), Weapon->GetUser() == Hero.GetOwner() && Weapon->GetWeaponComponent() == &Hero);
				TestTrue(TEXT("It's in a world"), Weapon->GetWorld() == Hero.GetWorld());
				TestEqual(TEXT("Its level"), Weapon->GetLevel(), 3);
			}
			TestWeapons(TEXT("What the hero has"), Hero, TEXT("Rifle PutAway, Knife Ready"));
			TestEqual(TEXT("What happened"), Hero.TakeEvents(), TEXT("Knife equipped, Rifle put away, Knife drawn"));
		});

		It("leaves what is out alone when the new one isn't drawn", [this]()
		{
			UModularTestWeaponComponent& Hero = World->AddUser({ World->MakeStart(World->MakeGun(TEXT("Rifle"), 30.0f)) });
			Hero.TakeEvents();

			Hero.EquipWeapon(&World->MakeWeapon(TEXT("Knife")), false);

			TestWeapons(TEXT("What the hero has"), Hero, TEXT("Rifle Ready, Knife PutAway"));
			TestEqual(TEXT("What happened"), Hero.TakeEvents(), TEXT("Knife equipped"));
		});

		It("gives nothing without a weapon asset, and says so", [this]()
		{
			AddExpectedMessagePlain(TEXT("was given no weapon to equip"), ELogVerbosity::Warning, EAutomationExpectedMessageFlags::Contains, 1);
			UModularTestWeaponComponent& Hero = World->AddUser();

			TestNull(TEXT("What it gives"), Hero.EquipWeapon(nullptr));
			TestWeapons(TEXT("What the hero has"), Hero, FString());
		});
	});

	Describe("Unequip Weapon", [this]()
	{
		It("takes a weapon away for good", [this]()
		{
			UModularTestWeaponComponent& Hero = World->AddUser({ World->MakeStart(World->MakeGun(TEXT("Rifle"), 30.0f)), World->MakeStart(World->MakeWeapon(TEXT("Knife")), false) });
			Hero.TakeEvents();

			Hero.UnequipWeapon(Hero.GetDrawnWeapon());

			TestWeapons(TEXT("What the hero has"), Hero, TEXT("Knife PutAway"));
			TestEqual(TEXT("What happened"), Hero.TakeEvents(), TEXT("Rifle unequipped"));
			TestNull(TEXT("What is out"), Hero.GetDrawnWeapon());
		});

		It("does nothing with empty hands, or for a weapon someone else has", [this]()
		{
			UModularTestWeaponComponent& Hero = World->AddUser();
			UModularTestWeaponComponent& Enemy = World->AddUser({ World->MakeStart(World->MakeWeapon(TEXT("Claws"))) });
			Enemy.TakeEvents();

			Hero.UnequipWeapon(Hero.GetDrawnWeapon());
			Hero.UnequipWeapon(Enemy.GetDrawnWeapon());

			TestWeapons(TEXT("What the enemy has"), Enemy, TEXT("Claws Ready"));
			TestEqual(TEXT("What happened to the hero"), Hero.TakeEvents(), FString());
			TestEqual(TEXT("What happened to the enemy"), Enemy.TakeEvents(), FString());
		});

		It("is safe while the weapon is only just coming", [this]()
		{
			for (const FString& Moment : { TEXT("Knife equipped"), TEXT("Rifle put away"), TEXT("Knife drawn") })
			{
				UModularTestWeaponComponent& Hero = World->AddUser({ World->MakeStart(World->MakeGun(TEXT("Rifle"), 30.0f)) });
				Hero.React = [&Hero, Moment](const FString& Event, UModularWeapon& Weapon)
				{
					if (Event == Moment)
					{
						Hero.UnequipWeapon(Hero.GetWeapons().Last());
					}
				};

				TestNull(TEXT("What Equip Weapon gives, unequipped at ") + Moment, Hero.EquipWeapon(&World->MakeWeapon(TEXT("Knife"))));
				TestEqual(TEXT("How many weapons are left, unequipped at ") + Moment, Hero.GetWeapons().Num(), 1);
			}
		});

		It("takes what's attached to the weapon with it", [this]()
		{
			UModularTestWeaponComponent& Hero = World->AddUser({ World->MakeStart(World->MakeGun(TEXT("Rifle"), 30.0f)) });
			UModularWeapon* Rifle = Hero.GetDrawnWeapon();
			UModularWeaponDefinition& Launcher = World->MakeGun(TEXT("Launcher"), 1.0f);
			Hero.AddWeapon(NewObject<UModularWeapon>(&Hero), &Launcher, 1, true, Rifle);

			TestWeapons(TEXT("It's out along with the rifle"), Hero, TEXT("Rifle Ready, Launcher Ready"));
			TestTrue(TEXT("It knows what it's attached to"), World->GetWeapon(Hero, 1).GetParentWeapon() == Rifle);
			TestTrue(TEXT("The rifle is still the one that's out"), Hero.GetDrawnWeapon() == Rifle);
			Hero.TakeEvents();

			Hero.UnequipWeapon(Rifle);

			TestWeapons(TEXT("What the hero has"), Hero, FString());
			TestEqual(TEXT("What happened"), Hero.TakeEvents(), TEXT("Rifle unequipped, Launcher unequipped"));
		});
	});

	Describe("A number of a weapon", [this]()
	{
		It("is Value on its own, or Value times a stat", [this]()
		{
			UModularWeaponDefinition& Rifle = World->MakeWeapon(TEXT("Rifle"));
			World->AddStat(Rifle, Stat_Damage, 25.0f);
			World->AddStat(Rifle, Stat_Speed, 0.0f);
			const UModularWeapon& Weapon = World->GetWeapon(World->AddUser({ World->MakeStart(Rifle) }));

			TestEqual(TEXT("Without a stat"), Weapon.GetNumber(40.0f), 40.0f);
			TestEqual(TEXT("With one"), Weapon.GetNumber(World->MakeNumber(2.2f, Stat_Damage)), 55.0f);
			TestEqual(TEXT("With one that's 0"), Weapon.GetNumber(World->MakeNumber(2.2f, Stat_Speed)), 0.0f);
			TestEqual(TEXT("With one found nowhere, which counts as 1"), Weapon.GetNumber(World->MakeNumber(2.2f, Stat_Capacity)), 2.2f);
			TestEqual(TEXT("That isn't a number"), Weapon.GetNumber(std::numeric_limits<float>::quiet_NaN()), 0.0f);
		});

		It("follows a curve by the weapon's level", [this]()
		{
			UCurveTable* Table = NewObject<UCurveTable>();
			FRichCurve& Curve = Table->AddRichCurve(TEXT("Damage"));
			Curve.AddKey(1.0f, 1.0f);
			Curve.AddKey(5.0f, 3.0f);
			UModularWeaponDefinition& Rifle = World->MakeWeapon(TEXT("Rifle"));
			World->AddStat(Rifle, Stat_Damage, 10.0f);
			Rifle.Stats[0].Number.Curve.CurveTable = Table;
			Rifle.Stats[0].Number.Curve.RowName = TEXT("Damage");
			const UModularTestWeaponComponent& Hero = World->AddUser({ World->MakeStart(Rifle), World->MakeStart(Rifle, true, 5) });

			TestEqual(TEXT("At level 1"), World->GetWeapon(Hero, 0).GetNumber(World->MakeNumber(1.0f, Stat_Damage)), 10.0f);
			TestEqual(TEXT("At level 5"), World->GetWeapon(Hero, 1).GetNumber(World->MakeNumber(1.0f, Stat_Damage)), 30.0f);
		});
	});

	Describe("Get Stat", [this]()
	{
		It("tells a stat of the weapon that is out, or of any other", [this]()
		{
			UModularWeaponDefinition& Rifle = World->MakeWeapon(TEXT("Rifle"));
			World->AddStat(Rifle, Stat_Damage, 25.0f);
			UModularWeaponDefinition& Knife = World->MakeWeapon(TEXT("Knife"));
			World->AddStat(Knife, Stat_Damage, 60.0f);
			UModularTestWeaponComponent& Hero = World->AddUser({ World->MakeStart(Rifle), World->MakeStart(Knife, false) });

			TestEqual(TEXT("Of the one that is out"), Hero.GetStat(Stat_Damage), 25.0f);
			TestEqual(TEXT("Of another"), Hero.GetStat(Stat_Damage, &World->GetWeapon(Hero, 1)), 60.0f);
			TestEqual(TEXT("One it doesn't have"), Hero.GetStat(Stat_Speed), 1.0f);
			Hero.PutAwayWeapon();
			TestEqual(TEXT("With empty hands"), Hero.GetStat(Stat_Damage), 0.0f);
		});

		It("is explained line by line by Explain Stat", [this]()
		{
			UModularWeaponDefinition& Rifle = World->MakeWeapon(TEXT("Rifle"));
			World->AddStat(Rifle, Stat_Damage, 25.0f);
			UModularTestWeaponComponent& Hero = World->AddUser({ World->MakeStart(Rifle, true, 2) });

			const FString Found = Hero.ExplainStat(Stat_Damage);
			TestTrue(TEXT("It names the stat, the weapon and the result: ") + Found, Found.Contains(Stat_Damage.ToString()) && Found.Contains(TEXT("Rifle")) && Found.Contains(TEXT("25")));
			TestTrue(TEXT("It says where the number comes from: ") + Found, Found.Contains(TEXT("Stats")) && Found.Contains(TEXT("level 2")));
			const FString Missing = Hero.ExplainStat(Stat_Speed);
			TestTrue(TEXT("It says when a stat is found nowhere: ") + Missing, Missing.Contains(TEXT("found nowhere")));
			Hero.PutAwayWeapon();
			TestTrue(TEXT("It says when no weapon is out"), Hero.ExplainStat(Stat_Damage).Contains(TEXT("no weapon out")));
		});
	});

	Describe("A magazine", [this]()
	{
		It("starts full, or with the rounds in Stats", [this]()
		{
			UModularWeaponDefinition& Rifle = World->MakeWeapon(TEXT("Rifle"));
			World->AddStat(Rifle, Stat_Capacity, 15.0f);
			World->AddMagazine(Rifle, Rounds, World->MakeNumber(2.0f, Stat_Capacity), Ammo_Bullet);
			UModularWeaponDefinition& Used = World->MakeGun(TEXT("Used"), 30.0f);
			World->AddStat(Used, Rounds, 12.0f);
			UModularTestWeaponComponent& Hero = World->AddUser({ World->MakeStart(Rifle), World->MakeStart(Used, false) });

			TestEqual(TEXT("The rounds of the rifle"), Hero.GetRounds(), 30);
			TestEqual(TEXT("How many fit"), Hero.GetMagazineSize(), 30);
			TestEqual(TEXT("The rounds of the used one"), Hero.GetRounds(&World->GetWeapon(Hero, 1)), 12);
		});

		It("gets no free rounds when it gets larger, and keeps those it has when it gets smaller", [this]()
		{
			UModularWeaponDefinition& Rifle = World->MakeWeapon(TEXT("Rifle"));
			World->AddStat(Rifle, Stat_Capacity, 20.0f);
			World->AddMagazine(Rifle, Rounds, World->MakeNumber(1.0f, Stat_Capacity), Ammo_Bullet);
			UModularTestWeaponComponent& Hero = World->AddUser({ World->MakeStart(Rifle) });

			Rifle.Stats[0].Number = 40.0f;
			TestEqual(TEXT("How many fit in a larger one"), Hero.GetMagazineSize(), 40);
			TestEqual(TEXT("The rounds in it"), Hero.GetRounds(), 20);

			Rifle.Stats[0].Number = 5.0f;
			TestEqual(TEXT("How many fit in a smaller one"), Hero.GetMagazineSize(), 5);
			TestEqual(TEXT("The rounds that stay"), Hero.GetRounds(), 20);
		});

		It("is nothing with empty hands, and for a weapon without one", [this]()
		{
			UModularTestWeaponComponent& Hero = World->AddUser({ World->MakeStart(World->MakeWeapon(TEXT("Knife"))) });
			TestEqual(TEXT("The rounds of a knife"), Hero.GetRounds(), 0);
			TestEqual(TEXT("How many fit in a knife"), Hero.GetMagazineSize(), 0);
			TestEqual(TEXT("What's left to load a knife with"), Hero.GetSpareRounds(), 0);

			Hero.EquipWeapon(&World->MakeGun(TEXT("Rifle"), 30.0f));
			Hero.PutAwayWeapon();
			TestEqual(TEXT("The rounds in empty hands"), Hero.GetRounds(), 0);
			TestEqual(TEXT("How many fit in empty hands"), Hero.GetMagazineSize(), 0);
			TestEqual(TEXT("What's left to load empty hands with"), Hero.GetSpareRounds(), 0);
		});
	});

	Describe("What a weapon keeps", [this]()
	{
		It("starts as the one in Stats, and never goes below 0", [this]()
		{
			UModularWeaponDefinition& Knife = World->MakeWeapon(TEXT("Knife"));
			World->AddStat(Knife, Stat_Durability, 80.0f);
			UModularWeapon& Weapon = World->GetWeapon(World->AddUser({ World->MakeStart(Knife) }));

			TestEqual(TEXT("At the start"), Weapon.GetWeaponValue(Stat_Durability), 80.0f);
			TestEqual(TEXT("One that's nowhere"), Weapon.GetWeaponValue(Stat_Speed), 0.0f);
			Weapon.SetWeaponValue(Stat_Durability, 12.5f);
			TestEqual(TEXT("After a change"), Weapon.GetWeaponValue(Stat_Durability), 12.5f);
			Weapon.SetWeaponValue(Stat_Durability, -4.0f);
			TestEqual(TEXT("Below 0"), Weapon.GetWeaponValue(Stat_Durability), 0.0f);
			Weapon.SetWeaponValue(Stat_Durability, std::numeric_limits<float>::quiet_NaN());
			TestEqual(TEXT("Not a number"), Weapon.GetWeaponValue(Stat_Durability), 0.0f);
		});

		It("tells when the rounds in a magazine change, and nothing else", [this]()
		{
			UModularTestWeaponComponent& Hero = World->AddUser({ World->MakeStart(World->MakeGun(TEXT("Rifle"), 30.0f)) });
			UModularWeapon& Weapon = World->GetWeapon(Hero);
			Hero.AmmoChanges.Reset();

			Weapon.SetWeaponValue(Rounds, 30.0f);
			Weapon.SetWeaponValue(Stat_Durability, 5.0f);
			TestEqual(TEXT("On Ammo Changed without a change"), Hero.AmmoChanges.Num(), 0);
			Weapon.SetWeaponValue(Rounds, 29.0f);
			TestEqual(TEXT("On Ammo Changed after a shot"), Hero.AmmoChanges.Num(), 1);
		});
	});

	Describe("Spare ammo", [this]()
	{
		It("never runs out while Endless Spare Ammo is on", [this]()
		{
			UModularTestWeaponComponent& Enemy = World->AddUser({ World->MakeStart(World->MakeGun(TEXT("Rifle"), 30.0f)) });
			const UModularWeapon& Weapon = World->GetWeapon(Enemy);

			TestEqual(TEXT("What's left"), Enemy.GetSpareRounds(), -1);
			TestEqual(TEXT("What a reload can take"), Weapon.TakeSpareAmmo(Ammo_Bullet, 12), 12);
			TestEqual(TEXT("What's left after it"), Enemy.GetSpareRounds(), -1);
		});

		It("is counted by its ammo, and goes down as it's taken", [this]()
		{
			UModularTestWeaponComponent& Hero = World->AddUser({ World->MakeStart(World->MakeGun(TEXT("Rifle"), 30.0f)) });
			Hero.bEndlessSpareAmmo = false;
			const UModularWeapon& Weapon = World->GetWeapon(Hero);

			TestEqual(TEXT("What's left at first"), Hero.GetSpareRounds(), 0);
			Hero.AddSpareAmmo(Ammo_Bullet, 20);
			Hero.AddSpareAmmo(Ammo_Shell, 5);
			TestEqual(TEXT("What's left with 20 more"), Hero.GetSpareRounds(), 20);
			TestEqual(TEXT("What a reload can take"), Weapon.TakeSpareAmmo(Ammo_Bullet, 12), 12);
			TestEqual(TEXT("What's left after it"), Hero.GetSpareRounds(), 8);
			TestEqual(TEXT("What the next one can take"), Weapon.TakeSpareAmmo(Ammo_Bullet, 12), 8);
			TestEqual(TEXT("What's left after that"), Hero.GetSpareRounds(), 0);
			Hero.AddSpareAmmo(Ammo_Bullet, -3);
			TestEqual(TEXT("It doesn't go below 0"), Hero.GetSpareRounds(), 0);
		});

		It("is what a weapon without a magazine shoots, such as a bow", [this]()
		{
			UModularWeaponDefinition& Bow = World->MakeWeapon(TEXT("Bow"));
			UModularWeaponAction_Attack& Attack = World->AddAction<UModularWeaponAction_Attack>(Bow);
			UModularWeaponCost_Ammo& Cost = World->MakePart<UModularWeaponCost_Ammo>(Attack);
			Cost.From = EModularAmmoSource::SpareAmmo;
			Cost.Ammo = Ammo_Shell;
			Attack.Costs = { &Cost };
			UModularTestWeaponComponent& Hero = World->AddUser({ World->MakeStart(Bow) });
			Hero.bEndlessSpareAmmo = false;
			Hero.SpareAmmo = { { Ammo_Shell, 7 } };

			TestEqual(TEXT("What's left to shoot"), Hero.GetSpareRounds(), 7);
		});

		It("tells each weapon that uses it when it changes, and no other", [this]()
		{
			UModularTestWeaponComponent& Hero = World->AddUser({ World->MakeStart(World->MakeGun(TEXT("Rifle"), 30.0f)), World->MakeStart(World->MakeGun(TEXT("Pistol"), 8.0f), false),
				World->MakeStart(World->MakeWeapon(TEXT("Knife")), false) });
			Hero.bEndlessSpareAmmo = false;
			Hero.AmmoChanges.Reset();

			Hero.AddSpareAmmo(Ammo_Shell, 5);
			TestEqual(TEXT("On Ammo Changed for ammo nobody uses"), Hero.AmmoChanges.Num(), 0);
			Hero.AddSpareAmmo(Ammo_Bullet, 5);
			TestTrue(TEXT("The rifle and the pistol hear of bullets"), Hero.AmmoChanges == TArray<UModularWeapon*>({ &World->GetWeapon(Hero, 0), &World->GetWeapon(Hero, 1) }));
		});
	});

	Describe("Two enemies with one weapon asset", [this]()
	{
		It("share nothing, and leave the asset as it is", [this]()
		{
			UModularWeaponDefinition& Rifle = World->MakeGun(TEXT("Rifle"), 30.0f);
			UModularWeaponAction_Attack& Attack = World->AddAction<UModularWeaponAction_Attack>(Rifle);
			Attack.Tag = ModularWeaponsTags::Weapon_Action_Attack;
			Attack.Costs = { &World->MakePart<UModularWeaponCost_Heat>(Attack) };
			Attack.Trigger = &World->MakePart<UModularWeaponTrigger_Hold>(Attack);
			UModularWeapon& First = World->GetWeapon(World->AddUser({ World->MakeStart(Rifle) }));
			UModularWeapon& Second = World->GetWeapon(World->AddUser({ World->MakeStart(Rifle) }));

			First.SetWeaponValue(Rounds, 3.0f);
			TestEqual(TEXT("The rounds of the first"), First.GetWeaponValue(Rounds), 3.0f);
			TestEqual(TEXT("The rounds of the second"), Second.GetWeaponValue(Rounds), 30.0f);

			UModularWeaponAction_Attack* FirstAttack = Cast<UModularWeaponAction_Attack>(First.FindAction(ModularWeaponsTags::Weapon_Action_Attack));
			UModularWeaponAction_Attack* SecondAttack = Cast<UModularWeaponAction_Attack>(Second.FindAction(ModularWeaponsTags::Weapon_Action_Attack));
			if (TestNotNull(TEXT("The attack of the first"), FirstAttack) && TestNotNull(TEXT("The attack of the second"), SecondAttack))
			{
				TestTrue(TEXT("Each has an attack of its own"), FirstAttack != SecondAttack && FirstAttack != &Attack);
				TestTrue(TEXT("With a trigger of its own"), FirstAttack->Trigger != SecondAttack->Trigger && FirstAttack->Trigger != Attack.Trigger);
				TestTrue(TEXT("With costs of its own"), FirstAttack->Costs[0] != SecondAttack->Costs[0] && FirstAttack->Costs[0] != Attack.Costs[0]);
				TestTrue(TEXT("A part knows its weapon"), FirstAttack->Trigger->GetWeapon() == &First && FirstAttack->Costs[0]->GetWeapon() == &First);
				TestTrue(TEXT("A part knows its action"), FirstAttack->Trigger->GetAction() == FirstAttack && FirstAttack->GetAction() == FirstAttack);
				TestTrue(TEXT("A part knows its user"), FirstAttack->Trigger->GetUser() == First.GetUser() && FirstAttack->Trigger->GetWeaponComponent() == First.GetWeaponComponent());
				TestEqual(TEXT("A part counts with the weapon's numbers"), FirstAttack->Trigger->GetNumber(3.0f), 3.0f);
			}
		});
	});

	Describe("An actor without an ability system", [this]()
	{
		It("is told once what to add, and its weapons wait for it", [this]()
		{
			AddExpectedMessagePlain(TEXT("has a Weapon Component but no ability system"), ELogVerbosity::Warning, EAutomationExpectedMessageFlags::Contains, 1);
			AActor& Turret = World->AddActor();
			UModularTestWeaponComponent& Component = World->AddWeaponComponent(Turret, { World->MakeStart(World->MakeWeapon(TEXT("Cannon"))) });
			TestWeapons(TEXT("What it has without one"), Component, FString());
			World->TickFor(0.5);

			World->AddAbilitySystem(Turret);
			Component.InitializeWithAbilitySystem(&World->GetAbilitySystem(Turret));
			TestWeapons(TEXT("What it has with one"), Component, TEXT("Cannon Ready"));
		});

		It("can be given a weapon already, which is ready once it has one, and isn't told anything when that comes in time for the first frame", [this]()
		{
			AActor& Turret = World->AddActor();
			UModularTestWeaponComponent& Component = World->AddWeaponComponent(Turret);
			UModularWeaponDefinition& Cannon = World->MakeWeapon(TEXT("Cannon"));
			World->AddAction<UModularWeaponAction_Attack>(Cannon).InputTag = Input_Fire;
			Component.EquipWeapon(&Cannon);
			TestWeapons(TEXT("What it has"), Component, TEXT("Cannon Ready"));

			World->AddAbilitySystem(Turret);
			UAbilitySystemComponent& AbilitySystem = World->GetAbilitySystem(Turret);
			Component.InitializeWithAbilitySystem(&AbilitySystem);
			TestTrue(TEXT("Its attack is an ability with its input"), AbilitySystem.GetActivatableAbilities().Num() == 1
				&& AbilitySystem.GetActivatableAbilities()[0].GetDynamicSpecSourceTags().HasTagExact(Input_Fire));
		});
	});

	Describe("Initialize With Ability System", [this]()
	{
		It("works with one on the player state, and the pawn is the user", [this]()
		{
			UModularTestWeaponComponent& Player = World->AddPlayerUser({ World->MakeStart(World->MakeGun(TEXT("Rifle"), 30.0f)) });

			TestWeapons(TEXT("What the player has"), Player, TEXT("Rifle Ready"));
			if (UModularWeapon* Weapon = Player.GetDrawnWeapon())
			{
				const FModularHitSource Source = Weapon->MakeHitSource();
				TestTrue(TEXT("The pawn is who a hit comes from"), Source.User == Player.GetOwner() && Source.Causer == Player.GetOwner());
			}
		});

		It("says so when another body still has a weapon out with the same one, such as the one a player left behind", [this]()
		{
			AddExpectedMessagePlain(TEXT("so each press uses the weapons of both"), ELogVerbosity::Warning, EAutomationExpectedMessageFlags::Contains, 1);
			UModularWeaponDefinition& Rifle = World->MakeGun(TEXT("Rifle"), 30.0f);
			UModularTestWeaponComponent& OldBody = World->AddPlayerUser({ World->MakeStart(Rifle) });
			UAbilitySystemComponent* AbilitySystem = OldBody.GetAbilitySystem();
			UModularTestWeaponComponent& NewBody = World->AddWeaponComponent(World->AddActor(), { World->MakeStart(Rifle) });

			NewBody.InitializeWithAbilitySystem(AbilitySystem);
			TestWeapons(TEXT("What the new one has"), NewBody, TEXT("Rifle Ready"));
			TestWeapons(TEXT("What the old one still has"), OldBody, TEXT("Rifle Ready"));

			// Nothing is said when the old one goes first.
			NewBody.UninitializeFromAbilitySystem();
			OldBody.UninitializeFromAbilitySystem();
			NewBody.InitializeWithAbilitySystem(AbilitySystem);
			TestWeapons(TEXT("What the new one has when the old one goes first"), NewBody, TEXT("Rifle Ready"));
		});

		It("says so when it already started, or is given none", [this]()
		{
			AddExpectedMessagePlain(TEXT("has already started with"), ELogVerbosity::Warning, EAutomationExpectedMessageFlags::Contains, 1);
			AddExpectedMessagePlain(TEXT("was given no ability system to start with"), ELogVerbosity::Warning, EAutomationExpectedMessageFlags::Contains, 1);
			UModularTestWeaponComponent& Hero = World->AddUser();
			Hero.InitializeWithAbilitySystem(&World->GetAbilitySystem(*Hero.GetOwner()));
			Hero.UninitializeFromAbilitySystem();
			Hero.InitializeWithAbilitySystem(nullptr);
		});

		It("gives the Starting Weapons again after Uninitialize, which takes every weapon away", [this]()
		{
			UModularWeaponDefinition& Rifle = World->MakeWeapon(TEXT("Rifle"));
			World->AddAction<UModularWeaponAction_Attack>(Rifle);
			UModularTestWeaponComponent& Hero = World->AddUser({ World->MakeStart(Rifle) });
			Hero.EquipWeapon(&World->MakeWeapon(TEXT("Knife")), false);
			UAbilitySystemComponent& AbilitySystem = World->GetAbilitySystem(*Hero.GetOwner());
			TestEqual(TEXT("The abilities the weapons gave"), AbilitySystem.GetActivatableAbilities().Num(), 1);
			Hero.TakeEvents();

			Hero.UninitializeFromAbilitySystem();
			TestWeapons(TEXT("What the hero has after it"), Hero, FString());
			TestEqual(TEXT("What happened"), Hero.TakeEvents(), TEXT("Rifle unequipped, Knife unequipped"));
			TestEqual(TEXT("The abilities that are left"), AbilitySystem.GetActivatableAbilities().Num(), 0);

			Hero.InitializeWithAbilitySystem(&AbilitySystem);
			TestWeapons(TEXT("What the hero has once it starts again"), Hero, TEXT("Rifle Ready"));
		});

		It("ends well when the user is destroyed, or their ability system goes first", [this]()
		{
			UModularWeaponDefinition& Rifle = World->MakeWeapon(TEXT("Rifle"));
			World->AddAction<UModularWeaponAction_Attack>(Rifle);
			UModularTestWeaponComponent& Hero = World->AddUser({ World->MakeStart(Rifle) });
			UModularTestWeaponComponent& Player = World->AddPlayerUser({ World->MakeStart(Rifle) });
			Hero.TakeEvents();
			Player.TakeEvents();

			Hero.GetOwner()->Destroy();
			TestEqual(TEXT("What happened to the hero's weapon"), Hero.TakeEvents(), TEXT("Rifle unequipped"));

			CastChecked<APawn>(Player.GetOwner())->GetPlayerState()->Destroy();
			World->Tick();
			Player.GetOwner()->Destroy();
			TestEqual(TEXT("What happened to the player's weapon"), Player.TakeEvents(), TEXT("Rifle unequipped"));
		});
	});

	Describe("A snapshot", [this]()
	{
		It("gives back every weapon as it was, and the spare ammo", [this]()
		{
			UModularWeaponDefinition& Rifle = World->MakeGun(TEXT("Rifle"), 30.0f);
			UModularWeaponDefinition& Knife = World->MakeWeapon(TEXT("Knife"));
			World->AddStat(Knife, Stat_Durability, 80.0f);
			UModularTestWeaponComponent& Hero = World->AddUser({ World->MakeStart(Rifle, true, 4), World->MakeStart(Knife, false) });
			Hero.bEndlessSpareAmmo = false;
			Hero.AddSpareAmmo(Ammo_Bullet, 42);
			World->GetWeapon(Hero, 0).SetWeaponValue(Rounds, 11.0f);
			World->GetWeapon(Hero, 1).SetWeaponValue(Stat_Durability, 33.0f);
			const FModularWeaponsSnapshot Snapshot = Hero.GetSnapshot();

			UModularTestWeaponComponent& Loaded = World->AddUser({ World->MakeStart(World->MakeWeapon(TEXT("Claws"))) });
			Loaded.bEndlessSpareAmmo = false;
			Loaded.AddSpareAmmo(Ammo_Shell, 9);
			Loaded.TakeEvents();
			Loaded.ApplySnapshot(Snapshot);

			TestWeapons(TEXT("What they have"), Loaded, TEXT("Rifle Ready, Knife PutAway"));
			TestEqual(TEXT("What happened"), Loaded.TakeEvents(), TEXT("Claws unequipped, Rifle equipped, Knife equipped, Rifle drawn"));
			TestEqual(TEXT("The rounds"), Loaded.GetRounds(), 11);
			TestEqual(TEXT("The spare rounds"), Loaded.GetSpareRounds(), 42);
			TestFalse(TEXT("Spare ammo that isn't in it is gone"), Loaded.SpareAmmo.Contains(Ammo_Shell));
			if (Loaded.GetWeapons().Num() == 2)
			{
				TestEqual(TEXT("The level"), World->GetWeapon(Loaded, 0).GetLevel(), 4);
				TestEqual(TEXT("The durability"), World->GetWeapon(Loaded, 1).GetWeaponValue(Stat_Durability), 33.0f);
			}
		});

		It("takes the place of the Starting Weapons when it comes before the ability system", [this]()
		{
			const FModularWeaponsSnapshot Snapshot = World->AddUser({ World->MakeStart(World->MakeWeapon(TEXT("Knife"))) }).GetSnapshot();
			AActor& Pawn = World->AddActor();
			UModularTestWeaponComponent& Hero = World->AddWeaponComponent(Pawn, { World->MakeStart(World->MakeWeapon(TEXT("Rifle"))) });

			Hero.ApplySnapshot(Snapshot);
			World->AddAbilitySystem(Pawn);
			Hero.InitializeWithAbilitySystem(&World->GetAbilitySystem(Pawn));

			TestWeapons(TEXT("What they have"), Hero, TEXT("Knife Ready"));
		});

		It("leaves out a weapon whose asset is gone, and says so", [this]()
		{
			AddExpectedMessagePlain(TEXT("is gone, so"), ELogVerbosity::Warning, EAutomationExpectedMessageFlags::Contains, 1);
			FModularWeaponsSnapshot Snapshot = World->AddUser({ World->MakeStart(World->MakeWeapon(TEXT("Knife"))) }).GetSnapshot();
			Snapshot.Weapons.AddDefaulted_GetRef().Weapon = FSoftObjectPath(TEXT("/Engine/Transient.WeaponThatIsGone"));
			UModularTestWeaponComponent& Hero = World->AddUser();

			Hero.ApplySnapshot(Snapshot);

			TestWeapons(TEXT("What they have"), Hero, TEXT("Knife Ready"));
		});

		It("leaves out what's attached to a weapon, as that comes with it", [this]()
		{
			UModularTestWeaponComponent& Hero = World->AddUser({ World->MakeStart(World->MakeWeapon(TEXT("Rifle"))) });
			Hero.AddWeapon(NewObject<UModularWeapon>(&Hero), &World->MakeWeapon(TEXT("Launcher")), 1, true, Hero.GetDrawnWeapon());

			TestEqual(TEXT("The weapons in it"), Hero.GetSnapshot().Weapons.Num(), 1);
		});
	});

	Describe("A weapon asset", [this]()
	{
		It("finds every stat and every asset in it, those of a part made for one game too", [this]()
		{
			UModularWeaponDefinition& Rifle = World->MakeWeapon(TEXT("Rifle"));
			World->AddMagazine(Rifle, Rounds, World->MakeNumber(1.0f, Stat_Capacity), Ammo_Bullet);
			Rifle.Draw.Speed = World->MakeNumber(1.0f, Stat_Speed);
			Rifle.Draw.UserMontage = FSoftObjectPath(TEXT("/Game/Draw.Draw"));
			Rifle.Look.Actor = FSoftObjectPath(TEXT("/Game/Look.Look_C"));
			UModularWeaponAction_Attack& Attack = World->AddAction<UModularWeaponAction_Attack>(Rifle);
			Attack.HitEffects.AddDefaulted_GetRef().AmountStat = Stat_Damage;
			Attack.HitEffects.AddDefaulted_GetRef().ChanceStat = Stat_Durability;
			UModularTestDelivery& Delivery = World->MakePart<UModularTestDelivery>(Attack);
			Delivery.Asset = FSoftObjectPath(TEXT("/Game/Sound.Sound"));
			Delivery.Width = World->MakeNumber(1.0f, Rounds_Shells);
			Attack.Delivery = &Delivery;

			FGameplayTagContainer Stats;
			Rifle.GatherStats(Stats);
			TestTrue(TEXT("Its stats: ") + Stats.ToStringSimple(), Stats == FGameplayTagContainer::CreateFromArray(
				TArray<FGameplayTag>({ Stat_Capacity, Stat_Speed, Stat_Damage, Stat_Durability, Rounds_Shells })));

			TArray<FSoftObjectPath> Assets;
			Rifle.GatherAssets(Assets);
			TestEqual(TEXT("How many assets it refers to"), Assets.Num(), 3);
			TestTrue(TEXT("Its Draw's montage"), Assets.Contains(FSoftObjectPath(TEXT("/Game/Draw.Draw"))));
			TestTrue(TEXT("Its Look"), Assets.Contains(FSoftObjectPath(TEXT("/Game/Look.Look_C"))));
			TestTrue(TEXT("What a part of the game's own refers to"), Assets.Contains(FSoftObjectPath(TEXT("/Game/Sound.Sound"))));
		});

		It("gives its weapon its tags and its actions", [this]()
		{
			UModularWeaponDefinition& Rifle = World->MakeWeapon(TEXT("Rifle"));
			Rifle.Tags.AddTag(ModularDamageTestTags::Weapon_Rifle);
			World->AddAction<UModularWeaponAction_Attack>(Rifle).Tag = ModularWeaponsTags::Weapon_Action_Attack;
			World->AddAction<UModularWeaponAction_Attack>(Rifle).Tag = Action_Heavy;
			Rifle.Actions.Add(nullptr);
			const UModularWeapon& Weapon = World->GetWeapon(World->AddUser({ World->MakeStart(Rifle) }));

			TestTrue(TEXT("Its tags"), Weapon.GetWeaponTags() == Rifle.Tags);
			TestEqual(TEXT("How many actions it has, without the empty one"), Weapon.GetActions().Num(), 2);
			TestTrue(TEXT("Its heavy attack"), Weapon.GetActions().IsValidIndex(1) && Weapon.FindAction(Action_Heavy) == Weapon.GetActions()[1]);
			TestNull(TEXT("One it doesn't have"), Weapon.FindAction(Action_Inspect));
			TestNull(TEXT("One without a name"), Weapon.FindAction(FGameplayTag()));
		});
	});

	Describe("A hit effect of a weapon", [this]()
	{
		It("counts its Amount Stat and its Chance Stat", [this]()
		{
			UModularWeaponDefinition& Rifle = World->MakeWeapon(TEXT("Rifle"));
			Rifle.Tags.AddTag(ModularDamageTestTags::Weapon_Rifle);
			World->AddStat(Rifle, Stat_Damage, 25.0f);
			World->AddStat(Rifle, Stat_Speed, 0.5f);
			World->AddStat(Rifle, Stat_Durability, 0.0f);
			UModularTestWeaponComponent& Hero = World->AddUser({ World->MakeStart(Rifle, true, 3) });
			const UModularWeapon& Weapon = World->GetWeapon(Hero);

			FModularWeaponHitEffect Heavy;
			Heavy.Amount = 2.0f;
			Heavy.AmountStat = Stat_Damage;
			Heavy.Chance = 0.5f;
			Heavy.ChanceStat = Stat_Speed;
			Heavy.Who = EModularHitWho::Enemies;
			const FModularHitEffect Counted = Weapon.GetHitEffect(Heavy);
			TestEqual(TEXT("Its amount"), Counted.Amount, 50.0f);
			TestEqual(TEXT("Its chance"), Counted.Chance, 0.25f);
			TestTrue(TEXT("The rest stays as it is"), Counted.Who == EModularHitWho::Enemies);

			FModularWeaponHitEffect Fire;
			Fire.Amount = 1.0f;
			Fire.AmountStat = Stat_Durability;
			FModularWeaponHitEffect Stun;
			TestEqual(TEXT("How many are left without the one whose stat is 0"), Weapon.GetHitEffects({ Heavy, Fire, Stun }).Num(), 2);

			const FModularHitSource Source = Weapon.MakeHitSource(0.6f);
			TestTrue(TEXT("The hit comes from the hero, through the weapon"), Source.User == Hero.GetOwner() && Source.Causer == Hero.GetOwner() && Source.SourceObject == &Weapon);
			TestTrue(TEXT("With the weapon's tags"), Source.Tags == Rifle.Tags);
			TestEqual(TEXT("With its level"), Source.Level, 3.0f);
			TestEqual(TEXT("With its strength"), Source.Strength, 0.6f);
		});
	});

	Describe("An event to override in Blueprint", [this]()
	{
		It("starts with the parent's answer connected when it returns something", [this]()
		{
			// Unreal connects a call to the parent only when Blueprint can call it. Without one, a new override answers false or 0.
			int32 Found = 0;
			for (TObjectIterator<UFunction> It; It; ++It)
			{
				const UFunction* Function = *It;
				if (Function->GetOutermost()->GetName() != TEXT("/Script/ModularWeapons") || !Function->HasAllFunctionFlags(FUNC_BlueprintEvent | FUNC_Native))
				{
					continue;
				}

				bool bReturnsSomething = false;
				for (TFieldIterator<FProperty> Parameter(Function); Parameter; ++Parameter)
				{
					bReturnsSomething |= Parameter->HasAnyPropertyFlags(CPF_OutParm) && !Parameter->HasAnyPropertyFlags(CPF_ConstParm);
				}
				if (bReturnsSomething)
				{
					++Found;
					TestTrue(Function->GetPathName() + TEXT(" can be called"), Function->HasAnyFunctionFlags(FUNC_BlueprintCallable));
				}
			}
			TestEqual(TEXT("How many there are: Can Start, Can Pay, Get Charge and Get Aim"), Found, 4);
		});
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS
