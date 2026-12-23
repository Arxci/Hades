#include "Parts/ModularWeaponCost.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "AbilitySystemComponent.h"
#include "GameplayEffect.h"
#include "Misc/AutomationTest.h"

#include "Actions/ModularWeaponAction.h"
#include "ModularWeaponPartTestTypes.h"
#include "ModularWeaponTestWorld.h"
#include "ModularWeaponsTags.h"

BEGIN_DEFINE_SPEC(FModularWeaponCostSpec, "ModularWeapons.Costs", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
	TUniquePtr<FModularWeaponTestWorld> World;

	/** Gives a weapon asset an attack with this cost. */
	template <typename T>
	T& AddCost(UModularWeaponDefinition& Weapon)
	{
		UModularWeaponAction_Attack& Attack = World->AddAction<UModularWeaponAction_Attack>(Weapon);
		T& Cost = World->MakePart<T>(Attack);
		Attack.Costs.Add(&Cost);
		return Cost;
	}

	/** The first weapon's own cost. */
	template <typename T>
	T& GetCost(const UModularTestWeaponComponent& Weapons)
	{
		return *CastChecked<T>(CastChecked<UModularWeaponAction_Attack>(World->GetWeapon(Weapons).GetActions()[0])->Costs[0]);
	}

	/** Pays for this many attacks, as far as it can be paid. Returns how many that were. */
	static int32 Pay(UModularWeaponCost& Cost, int32 Attacks = 1);

	/** Gives someone Stamina, with the ability system they have. */
	void SetStamina(const UModularTestWeaponComponent& Weapons, float Stamina);
	float GetStamina(const UModularTestWeaponComponent& Weapons) const;
	float GetStaminaLoss(const UModularTestWeaponComponent& Weapons) const;
END_DEFINE_SPEC(FModularWeaponCostSpec)

int32 FModularWeaponCostSpec::Pay(UModularWeaponCost& Cost, int32 Attacks)
{
	int32 Paid = 0;
	while (Paid < Attacks && Cost.CanPay())
	{
		Cost.Pay();
		++Paid;
	}
	return Paid;
}

void FModularWeaponCostSpec::SetStamina(const UModularTestWeaponComponent& Weapons, float Stamina)
{
	Weapons.GetAbilitySystem()->AddSet<UModularTestStaminaSet>();
	Weapons.GetAbilitySystem()->SetNumericAttributeBase(UModularTestStaminaSet::GetStaminaAttribute(), Stamina);
}

float FModularWeaponCostSpec::GetStamina(const UModularTestWeaponComponent& Weapons) const
{
	return Weapons.GetAbilitySystem()->GetNumericAttribute(UModularTestStaminaSet::GetStaminaAttribute());
}

float FModularWeaponCostSpec::GetStaminaLoss(const UModularTestWeaponComponent& Weapons) const
{
	return Weapons.GetAbilitySystem()->GetNumericAttribute(UModularTestStaminaSet::GetStaminaLossAttribute());
}

void FModularWeaponCostSpec::Define()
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

	Describe("Ammo", [this]()
	{
		It("takes a round for each attack, for as long as there are any in the magazine", [this]()
		{
			UModularWeaponDefinition& Rifle = World->MakeGun(TEXT("Rifle"), 3.0f);
			AddCost<UModularWeaponCost_Ammo>(Rifle);
			UModularTestWeaponComponent& User = World->AddUser({ World->MakeStart(Rifle) });
			User.AmmoChanges.Reset();

			TestEqual(TEXT("Attacks out of three rounds"), Pay(GetCost<UModularWeaponCost_Ammo>(User), 10), 3);
			TestEqual(TEXT("The rounds that are left"), User.GetRounds(), 0);
			TestEqual(TEXT("On Ammo Changed"), User.AmmoChanges.Num(), 3);
		});

		It("takes as many as its Rounds, and can't be paid with fewer", [this]()
		{
			UModularWeaponDefinition& Shotgun = World->MakeGun(TEXT("Shotgun"), 5.0f);
			AddCost<UModularWeaponCost_Ammo>(Shotgun).Rounds = 2.0f;
			UModularTestWeaponComponent& User = World->AddUser({ World->MakeStart(Shotgun) });
			UModularWeaponCost_Ammo& Cost = GetCost<UModularWeaponCost_Ammo>(User);

			TestEqual(TEXT("Attacks out of five rounds"), Pay(Cost, 10), 2);
			TestEqual(TEXT("The round that is left"), User.GetRounds(), 1);

			Cost.Rounds = 0.0f;
			TestEqual(TEXT("Attacks that take none"), Pay(Cost, 10), 10);
			TestEqual(TEXT("It's still there"), User.GetRounds(), 1);
		});

		It("goes by the magazine it names", [this]()
		{
			UModularWeaponDefinition& Rifle = World->MakeGun(TEXT("Rifle"), 30.0f);
			World->AddMagazine(Rifle, Rounds_Shells, 2.0f, Ammo_Shell);
			AddCost<UModularWeaponCost_Ammo>(Rifle).Magazine = Rounds_Shells;
			UModularTestWeaponComponent& User = World->AddUser({ World->MakeStart(Rifle) });
			UModularWeaponCost_Ammo& Cost = GetCost<UModularWeaponCost_Ammo>(User);

			TestEqual(TEXT("Attacks out of two shells"), Pay(Cost, 10), 2);
			TestEqual(TEXT("The bullets"), World->GetWeapon(User).GetWeaponValue(Rounds), 30.0f);

			Cost.Magazine = Stat_Capacity;
			TestFalse(TEXT("A magazine the weapon doesn't have can't be paid from"), Cost.CanPay());
			Cost.Magazine = FGameplayTag();
			TestTrue(TEXT("Without a name it's the first one"), Cost.CanPay());
		});

		It("takes them straight from what the user carries", [this]()
		{
			UModularWeaponDefinition& Bow = World->MakeWeapon(TEXT("Bow"));
			UModularWeaponCost_Ammo& Arrows = AddCost<UModularWeaponCost_Ammo>(Bow);
			Arrows.From = EModularAmmoSource::SpareAmmo;
			Arrows.Ammo = Ammo_Bullet;
			UModularTestWeaponComponent& User = World->AddUser({ World->MakeStart(Bow) });
			UModularWeaponCost_Ammo& Cost = GetCost<UModularWeaponCost_Ammo>(User);
			User.SpareAmmo = { { Ammo_Bullet, 2 }, { Ammo_Shell, 9 } };

			TestEqual(TEXT("With Endless Spare Ammo"), Pay(Cost, 10), 10);
			TestEqual(TEXT("They are all still there"), User.SpareAmmo[Ammo_Bullet], 2);

			User.bEndlessSpareAmmo = false;
			User.AmmoChanges.Reset();
			TestEqual(TEXT("Out of two arrows"), Pay(Cost, 10), 2);
			TestEqual(TEXT("The other ammo"), User.SpareAmmo[Ammo_Shell], 9);
			TestEqual(TEXT("On Ammo Changed"), User.AmmoChanges.Num(), 2);
		});

		It("is free with the endless ammo cheat, also with an empty magazine", [this]()
		{
			UModularWeaponDefinition& Rifle = World->MakeGun(TEXT("Rifle"), 1.0f);
			AddCost<UModularWeaponCost_Ammo>(Rifle);
			UModularTestWeaponComponent& User = World->AddUser({ World->MakeStart(Rifle) });
			UModularWeaponCost_Ammo& Cost = GetCost<UModularWeaponCost_Ammo>(User);

			User.GetAbilitySystem()->AddLooseGameplayTag(ModularWeaponsTags::Cheat_EndlessAmmo);
			TestEqual(TEXT("With it"), Pay(Cost, 10), 10);
			TestEqual(TEXT("The round is still there"), User.GetRounds(), 1);

			World->GetWeapon(User).SetWeaponValue(Rounds, 0.0f);
			TestEqual(TEXT("With it and an empty magazine"), Pay(Cost, 10), 10);

			User.GetAbilitySystem()->RemoveLooseGameplayTag(ModularWeaponsTags::Cheat_EndlessAmmo);
			TestFalse(TEXT("Without it"), Cost.CanPay());
		});
	});

	Describe("Heat", [this]()
	{
		It("goes up with each attack, and overheats at 1", [this]()
		{
			UModularWeaponDefinition& Laser = World->MakeWeapon(TEXT("Laser"));
			AddCost<UModularWeaponCost_Heat>(Laser).HeatPerAttack = 0.25f;
			UModularTestWeaponComponent& User = World->AddUser({ World->MakeStart(Laser) });
			UModularWeaponCost_Heat& Cost = GetCost<UModularWeaponCost_Heat>(User);
			TestEqual(TEXT("Before"), Cost.GetHeat(), 0.0f);

			Pay(Cost, 3);
			TestEqual(TEXT("After three"), Cost.GetHeat(), 0.75f);
			TestEqual(TEXT("What a HUD gets"), User.GetHeat(), 0.75f);
			TestFalse(TEXT("It isn't overheated yet"), Cost.IsOverheated());

			TestEqual(TEXT("How many more it takes"), Pay(Cost, 10), 1);
			TestEqual(TEXT("After four"), Cost.GetHeat(), 1.0f);
			TestTrue(TEXT("It's overheated"), Cost.IsOverheated());
		});

		It("cools down once its delay is over, by the time that passes", [this]()
		{
			UModularWeaponDefinition& Laser = World->MakeWeapon(TEXT("Laser"));
			UModularWeaponCost_Heat& Heat = AddCost<UModularWeaponCost_Heat>(Laser);
			Heat.HeatPerAttack = 0.8f;
			Heat.CoolingDelay = 0.5f;
			Heat.CoolingPerSecond = 1.0f;
			UModularTestWeaponComponent& User = World->AddUser({ World->MakeStart(Laser) });
			UModularWeaponCost_Heat& Cost = GetCost<UModularWeaponCost_Heat>(User);

			Pay(Cost);
			World->TickFor(0.5, 0.05f);
			TestEqual(TEXT("After its delay"), Cost.GetHeat(), 0.8f, 0.01f);
			World->TickFor(0.3, 0.05f);
			TestEqual(TEXT("A little later"), Cost.GetHeat(), 0.5f, 0.01f);

			Pay(Cost);
			TestEqual(TEXT("The next attack adds to what's left"), Cost.GetHeat(), 1.0f);
			World->TickFor(5.0, 0.4f);
			TestEqual(TEXT("Much later"), Cost.GetHeat(), 0.0f);
		});

		It("can attack again once it's cool enough", [this]()
		{
			UModularWeaponDefinition& Laser = World->MakeWeapon(TEXT("Laser"));
			UModularWeaponCost_Heat& Heat = AddCost<UModularWeaponCost_Heat>(Laser);
			Heat.HeatPerAttack = 0.5f;
			Heat.CoolingDelay = 0.0f;
			Heat.CoolingPerSecond = 1.0f;
			Heat.CoolEnough = 0.3f;
			UModularTestWeaponComponent& User = World->AddUser({ World->MakeStart(Laser) });
			UModularWeaponCost_Heat& Cost = GetCost<UModularWeaponCost_Heat>(User);

			Pay(Cost);
			TestTrue(TEXT("Hotter than that, but never overheated"), Cost.CanPay());

			Pay(Cost);
			World->TickFor(0.6, 0.05f);
			TestFalse(TEXT("Overheated, though it's cooler by now than after the first one"), Cost.CanPay());
			World->TickFor(0.2, 0.05f);
			TestTrue(TEXT("Cool enough"), Cost.CanPay());

			World->TickFor(5.0, 0.4f);
			Pay(Cost);
			TestTrue(TEXT("It has to overheat anew before it stops again"), Cost.CanPay());
		});

		It("cools while the weapon is away", [this]()
		{
			UModularWeaponDefinition& Laser = World->MakeWeapon(TEXT("Laser"));
			AddCost<UModularWeaponCost_Heat>(Laser).HeatPerAttack = 1.0f;
			UModularTestWeaponComponent& User = World->AddUser({ World->MakeStart(Laser) });
			UModularWeaponCost_Heat& Cost = GetCost<UModularWeaponCost_Heat>(User);

			Pay(Cost);
			User.PutAwayWeapon();
			TestTrue(TEXT("Hot as it's put away"), Cost.IsOverheated());

			World->TickFor(3.0, 0.4f);
			User.SwitchToWeapon(&World->GetWeapon(User));
			TestEqual(TEXT("Cool as it comes back out"), Cost.GetHeat(), 0.0f);
			TestTrue(TEXT("It can attack"), Cost.CanPay());
		});
	});

	Describe("Weapon Value", [this]()
	{
		It("takes its Amount for each attack, and can't be paid with less left until there's more again", [this]()
		{
			UModularWeaponDefinition& Flamethrower = World->MakeWeapon(TEXT("Flamethrower"));
			World->AddStat(Flamethrower, Stat_Durability, 5.0f);
			UModularWeaponCost_WeaponValue& Fuel = AddCost<UModularWeaponCost_WeaponValue>(Flamethrower);
			Fuel.Value = Stat_Durability;
			Fuel.Amount = 2.0f;
			UModularTestWeaponComponent& User = World->AddUser({ World->MakeStart(Flamethrower) });
			UModularWeapon& Weapon = World->GetWeapon(User);
			UModularWeaponCost_WeaponValue& Cost = GetCost<UModularWeaponCost_WeaponValue>(User);

			TestEqual(TEXT("Attacks out of 5"), Pay(Cost, 10), 2);
			TestEqual(TEXT("What is left"), Weapon.GetWeaponValue(Stat_Durability), 1.0f);
			TestFalse(TEXT("The weapon stays"), Weapon.IsUsedUp());

			Weapon.SetWeaponValue(Stat_Durability, 2.0f);
			TestTrue(TEXT("With just enough again"), Cost.CanPay());
		});

		It("is paid for each target that was hit instead", [this]()
		{
			UModularWeaponDefinition& Knife = World->MakeWeapon(TEXT("Knife"));
			World->AddStat(Knife, Stat_Durability, 10.0f);
			AddCost<UModularWeaponCost_WeaponValue>(Knife).Value = Stat_Durability;
			UModularTestWeaponComponent& User = World->AddUser({ World->MakeStart(Knife) });
			const UModularWeapon& Weapon = World->GetWeapon(User);
			UModularWeaponCost_WeaponValue& Cost = GetCost<UModularWeaponCost_WeaponValue>(User);

			Pay(Cost);
			Cost.OnHit(FModularHit());
			TestEqual(TEXT("Each Attack: two targets and one attack"), Weapon.GetWeaponValue(Stat_Durability), 9.0f);

			Cost.PaidFor = EModularValueCostTime::EachHit;
			Pay(Cost);
			TestEqual(TEXT("Each Hit: a swing at nothing"), Weapon.GetWeaponValue(Stat_Durability), 9.0f);
			Cost.OnHit(FModularHit());
			Cost.OnHit(FModularHit());
			TestEqual(TEXT("Each Hit: two targets"), Weapon.GetWeaponValue(Stat_Durability), 7.0f);
		});

		It("breaks the weapon as the value reaches 0", [this]()
		{
			UModularWeaponDefinition& Knife = World->MakeWeapon(TEXT("Knife"));
			World->AddStat(Knife, Stat_Durability, 2.5f);
			UModularWeaponCost_WeaponValue& Durability = AddCost<UModularWeaponCost_WeaponValue>(Knife);
			Durability.Value = Stat_Durability;
			Durability.WhenEmpty = EModularValueCostEmpty::Breaks;
			UModularTestWeaponComponent& User = World->AddUser({ World->MakeStart(Knife) });
			const UModularWeapon& Weapon = World->GetWeapon(User);
			UModularWeaponCost_WeaponValue& Cost = GetCost<UModularWeaponCost_WeaponValue>(User);

			TestEqual(TEXT("Attacks"), Pay(Cost, 2), 2);
			TestFalse(TEXT("It holds with a little left"), Weapon.IsUsedUp());
			TestEqual(TEXT("That little is enough for one more"), Pay(Cost, 10), 1);
			TestEqual(TEXT("What is left"), Weapon.GetWeaponValue(Stat_Durability), 0.0f);
			TestTrue(TEXT("It's broken"), Weapon.IsUsedUp());
		});

		It("goes ten times for 0.1 out of 1, whatever Unreal rounds", [this]()
		{
			for (const EModularValueCostEmpty WhenEmpty : { EModularValueCostEmpty::CantAttack, EModularValueCostEmpty::Breaks })
			{
				UModularWeaponDefinition& Torch = World->MakeWeapon(TEXT("Torch"));
				World->AddStat(Torch, Stat_Durability, 1.0f);
				UModularWeaponCost_WeaponValue& Oil = AddCost<UModularWeaponCost_WeaponValue>(Torch);
				Oil.Value = Stat_Durability;
				Oil.Amount = 0.1f;
				Oil.WhenEmpty = WhenEmpty;
				UModularTestWeaponComponent& User = World->AddUser({ World->MakeStart(Torch) });

				TestEqual(TEXT("Attacks"), Pay(GetCost<UModularWeaponCost_WeaponValue>(User), 100), 10);
				TestEqual(TEXT("What is left"), World->GetWeapon(User).GetWeaponValue(Stat_Durability), 0.0f, 0.0f);
				TestEqual(TEXT("Whether it broke"), World->GetWeapon(User).IsUsedUp(), WhenEmpty == EModularValueCostEmpty::Breaks);
			}
		});

		It("uses up only one of the weapon, whoever else the last swing hits", [this]()
		{
			UModularWeaponDefinition& Knife = World->MakeWeapon(TEXT("Knife"));
			World->AddStat(Knife, Stat_Durability, 1.0f);
			UModularWeaponCost_WeaponValue& Durability = AddCost<UModularWeaponCost_WeaponValue>(Knife);
			Durability.Value = Stat_Durability;
			Durability.PaidFor = EModularValueCostTime::EachHit;
			Durability.WhenEmpty = EModularValueCostEmpty::Breaks;
			UModularTestWeaponComponent& User = World->AddUser();
			UModularTestWeapon_Stack* Stack = NewObject<UModularTestWeapon_Stack>(&User);
			User.AddWeapon(Stack, &Knife, 1, true);
			UModularWeaponCost_WeaponValue& Cost = GetCost<UModularWeaponCost_WeaponValue>(User);

			Cost.OnHit(FModularHit());
			Cost.OnHit(FModularHit());
			Cost.OnHit(FModularHit());
			TestEqual(TEXT("The knives that are left of three"), Stack->Count, 2);
		});
	});

	Describe("Effect", [this]()
	{
		It("takes what its effect takes, and can't be paid with less", [this]()
		{
			UModularWeaponDefinition& Sword = World->MakeWeapon(TEXT("Sword"));
			AddCost<UModularWeaponCost_Effect>(Sword).Effect = UModularTestEffect_Tire::StaticClass();
			UModularTestWeaponComponent& User = World->AddUser({ World->MakeStart(Sword) });
			SetStamina(User, 60.0f);
			UModularWeaponCost_Effect& Cost = GetCost<UModularWeaponCost_Effect>(User);

			TestEqual(TEXT("Swings out of 60"), Pay(Cost, 10), 3);
			TestEqual(TEXT("What is left"), GetStamina(User), 0.0f);

			SetStamina(User, 19.0f);
			TestFalse(TEXT("With a little too little"), Cost.CanPay());
			SetStamina(User, 19.99f);
			TestTrue(TEXT("With so little too little that it's only a matter of rounding"), Cost.CanPay());
		});

		It("goes by the attribute in Paid From, for an effect that changes another one", [this]()
		{
			UModularWeaponDefinition& Sword = World->MakeWeapon(TEXT("Sword"));
			AddCost<UModularWeaponCost_Effect>(Sword).Effect = UModularTestEffect_Exhaust::StaticClass();
			UModularTestWeaponComponent& User = World->AddUser({ World->MakeStart(Sword) });
			UModularWeaponCost_Effect& Cost = GetCost<UModularWeaponCost_Effect>(User);
			SetStamina(User, 19.0f);
			TestTrue(TEXT("Without Paid From, nothing it changes runs out"), Cost.CanPay());

			Cost.PaidFrom = UModularTestStaminaSet::GetStaminaAttribute();
			TestFalse(TEXT("With 19 of 20"), Cost.CanPay());

			SetStamina(User, 20.0f);
			TestEqual(TEXT("With 20"), Pay(Cost), 1);
			TestEqual(TEXT("What the effect did"), GetStaminaLoss(User), 20.0f);
		});

		It("can't be paid by someone without that attribute, and says so once", [this]()
		{
			AddExpectedMessagePlain(TEXT("has no Stamina attribute"), ELogVerbosity::Warning, EAutomationExpectedMessageFlags::Contains, 1);
			UModularWeaponDefinition& Sword = World->MakeWeapon(TEXT("Sword"));
			AddCost<UModularWeaponCost_Effect>(Sword).Effect = UModularTestEffect_Tire::StaticClass();
			UModularTestWeaponComponent& User = World->AddUser({ World->MakeStart(Sword) });
			UModularWeaponCost_Effect& Cost = GetCost<UModularWeaponCost_Effect>(User);
			TestFalse(TEXT("The one its effect changes"), Cost.CanPay());

			Cost.Effect = UModularTestEffect_Exhaust::StaticClass();
			TestTrue(TEXT("An effect that only adds takes nothing"), Cost.CanPay());
			Cost.PaidFrom = UModularTestStaminaSet::GetStaminaAttribute();
			TestFalse(TEXT("The one in Paid From"), Cost.CanPay());

			SetStamina(User, 100.0f);
			TestTrue(TEXT("Once they have it"), Cost.CanPay());
		});

		It("knows the weapon and its level", [this]()
		{
			UModularWeaponDefinition& Sword = World->MakeWeapon(TEXT("Sword"));
			AddCost<UModularWeaponCost_Effect>(Sword).Effect = UModularTestEffect_Tire::StaticClass();
			UModularTestWeaponComponent& Player = World->AddPlayerUser({ World->MakeStart(Sword, true, 3) });
			SetStamina(Player, 100.0f);

			FGameplayEffectSpec Applied;
			Player.GetAbilitySystem()->OnGameplayEffectAppliedDelegateToSelf.AddLambda([&Applied](UAbilitySystemComponent* Source, const FGameplayEffectSpec& Spec, FActiveGameplayEffectHandle Handle) { Applied = Spec; });
			Pay(GetCost<UModularWeaponCost_Effect>(Player));

			TestEqual(TEXT("The level"), Applied.GetLevel(), 3.0f);
			TestTrue(TEXT("The weapon it's for"), Applied.GetContext().GetSourceObject() == &World->GetWeapon(Player));
			TestTrue(TEXT("Who pays, with the ability system on another actor"), Applied.GetContext().GetEffectCauser() == Player.GetOwner());
		});

		It("is free without an effect", [this]()
		{
			UModularWeaponDefinition& Sword = World->MakeWeapon(TEXT("Sword"));
			AddCost<UModularWeaponCost_Effect>(Sword);
			TestEqual(TEXT("Swings"), Pay(GetCost<UModularWeaponCost_Effect>(World->AddUser({ World->MakeStart(Sword) })), 10), 10);
		});
	});

	Describe("Use Up Item", [this]()
	{
		It("takes the weapon itself, once", [this]()
		{
			UModularWeaponDefinition& Grenade = World->MakeWeapon(TEXT("Grenade"));
			AddCost<UModularWeaponCost_UseUp>(Grenade);
			UModularTestWeaponComponent& User = World->AddUser({ World->MakeStart(Grenade) });

			TestFalse(TEXT("Before"), World->GetWeapon(User).IsUsedUp());
			TestEqual(TEXT("Throws"), Pay(GetCost<UModularWeaponCost_UseUp>(User), 10), 1);
			TestTrue(TEXT("After"), World->GetWeapon(User).IsUsedUp());
		});

		It("takes one of a stack", [this]()
		{
			UModularWeaponDefinition& Grenade = World->MakeWeapon(TEXT("Grenade"));
			AddCost<UModularWeaponCost_UseUp>(Grenade);
			UModularTestWeaponComponent& User = World->AddUser();
			UModularTestWeapon_Stack* Stack = NewObject<UModularTestWeapon_Stack>(&User);
			User.AddWeapon(Stack, &Grenade, 1, true);
			UModularWeaponCost_UseUp& Cost = GetCost<UModularWeaponCost_UseUp>(User);

			Pay(Cost);
			TestEqual(TEXT("Those that are left of three"), Stack->Count, 2);
			TestFalse(TEXT("There are more"), Stack->IsUsedUp());
			TestEqual(TEXT("Throws after the first"), Pay(Cost, 10), 2);
			TestTrue(TEXT("The last one is gone"), Stack->IsUsedUp());
		});
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS
