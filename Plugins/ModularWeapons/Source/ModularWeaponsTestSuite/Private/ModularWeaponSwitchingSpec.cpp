#include "ModularWeaponComponent.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Animation/AnimMontage.h"
#include "Components/SkeletalMeshComponent.h"
#include "Misc/AutomationTest.h"
#include "UObject/UObjectGlobals.h"

#include "Actions/ModularWeaponAction.h"
#include "ModularWeapon.h"
#include "ModularWeaponAnimationTestWorld.h"
#include "ModularWeaponDefinition.h"

BEGIN_DEFINE_SPEC(FModularWeaponSwitchingSpec, "ModularWeapons.Switching", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
	TUniquePtr<FModularWeaponAnimationTestWorld> World;

	/** Makes a weapon asset whose Draw and Put Away take half a second each, by a montage or by their Time. */
	UModularWeaponDefinition& MakeWeapon(FName Name, bool bWithMontages);

	/** Makes a weapon asset that refers to an asset that isn't in memory. */
	UModularWeaponDefinition& MakeWeaponThatLoads(FName Name);

	/** The table of what a switch does, which is the same with montages and without. */
	void DefineSwitches(bool bWithMontages);
END_DEFINE_SPEC(FModularWeaponSwitchingSpec)

UModularWeaponDefinition& FModularWeaponSwitchingSpec::MakeWeapon(FName Name, bool bWithMontages)
{
	UModularWeaponDefinition& Weapon = World->MakeWeapon(Name);
	for (FModularWeaponAnimation* Animation : { &Weapon.Draw, &Weapon.PutAway })
	{
		if (bWithMontages)
		{
			Animation->UserMontage = &World->MakeMontage(0.5f);
		}
		else
		{
			Animation->Time = 0.5f;
		}
	}
	return Weapon;
}

UModularWeaponDefinition& FModularWeaponSwitchingSpec::MakeWeaponThatLoads(FName Name)
{
	UModularWeaponDefinition& Weapon = World->MakeWeapon(Name);
	UModularWeaponAction_Attack& Attack = World->AddAction<UModularWeaponAction_Attack>(Weapon);
	UModularTestDelivery& Delivery = World->MakePart<UModularTestDelivery>(Attack);
	Delivery.Asset = World->GetUnloadedAsset();
	Attack.Delivery = &Delivery;
	return Weapon;
}

void FModularWeaponSwitchingSpec::DefineSwitches(bool bWithMontages)
{
	It("puts away what is out, and then takes out the other", [this, bWithMontages]()
	{
		UModularTestWeaponComponent& Hero = World->AddAnimatedUser({ World->MakeStart(MakeWeapon(TEXT("Rifle"), bWithMontages)), World->MakeStart(MakeWeapon(TEXT("Knife"), bWithMontages), false) });
		Hero.TakeEvents();

		Hero.SwitchToWeapon(&World->GetWeapon(Hero, 1));
		World->TickFor(0.45);
		TestEqual(TEXT("While the rifle is put away"), World->DescribeWeapons(Hero), TEXT("Rifle PuttingAway, Knife PutAway"));
		TestEqual(TEXT("What happened until then"), Hero.TakeEvents(), FString());
		World->TickFor(0.1);
		TestEqual(TEXT("Once it's away"), World->DescribeWeapons(Hero), TEXT("Rifle PutAway, Knife Drawing"));
		TestEqual(TEXT("What happened then"), Hero.TakeEvents(), TEXT("Rifle put away, Knife drawn"));
		World->TickFor(0.55);
		TestEqual(TEXT("At last"), World->DescribeWeapons(Hero), TEXT("Rifle PutAway, Knife Ready"));
	});

	It("goes to the one that was asked for last", [this, bWithMontages]()
	{
		UModularTestWeaponComponent& Hero = World->AddAnimatedUser({ World->MakeStart(MakeWeapon(TEXT("Rifle"), bWithMontages)), World->MakeStart(MakeWeapon(TEXT("Knife"), bWithMontages), false),
			World->MakeStart(MakeWeapon(TEXT("Pistol"), bWithMontages), false) });
		Hero.TakeEvents();

		Hero.SwitchToWeapon(&World->GetWeapon(Hero, 1));
		World->TickFor(0.2);
		Hero.SwitchToWeapon(&World->GetWeapon(Hero, 2));
		World->TickFor(0.35);

		TestEqual(TEXT("Once the rifle is away, half a second after the first call"), World->DescribeWeapons(Hero), TEXT("Rifle PutAway, Knife PutAway, Pistol Drawing"));
		TestEqual(TEXT("What happened"), Hero.TakeEvents(), TEXT("Rifle put away, Pistol drawn"));
	});

	It("takes the weapon out again that is being put away, when that's the one", [this, bWithMontages]()
	{
		UModularTestWeaponComponent& Hero = World->AddAnimatedUser({ World->MakeStart(MakeWeapon(TEXT("Rifle"), bWithMontages)), World->MakeStart(MakeWeapon(TEXT("Knife"), bWithMontages), false) });
		Hero.TakeEvents();

		Hero.SwitchToWeapon(&World->GetWeapon(Hero, 1));
		World->TickFor(0.4);
		Hero.SwitchToWeapon(&World->GetWeapon(Hero, 0));
		TestEqual(TEXT("At once"), World->DescribeWeapons(Hero), TEXT("Rifle Drawing, Knife PutAway"));
		World->TickFor(0.45);
		TestEqual(TEXT("Its Draw takes its time, whatever the Put Away had left"), World->DescribeWeapons(Hero), TEXT("Rifle Drawing, Knife PutAway"));
		World->TickFor(0.1);

		TestEqual(TEXT("At last"), World->DescribeWeapons(Hero), TEXT("Rifle Ready, Knife PutAway"));
		TestEqual(TEXT("What happened"), Hero.TakeEvents(), TEXT("Rifle drawn"));
	});

	It("happens at once while the game is paused, and the Draw plays after that", [this, bWithMontages]()
	{
		UModularTestWeaponComponent& Hero = World->AddAnimatedUser({ World->MakeStart(MakeWeapon(TEXT("Rifle"), bWithMontages)), World->MakeStart(MakeWeapon(TEXT("Knife"), bWithMontages), false) });
		Hero.TakeEvents();

		World->SetPaused(true);
		Hero.SwitchToWeapon(&World->GetWeapon(Hero, 1));
		TestEqual(TEXT("At once"), World->DescribeWeapons(Hero), TEXT("Rifle PutAway, Knife Drawing"));
		TestEqual(TEXT("What happened"), Hero.TakeEvents(), TEXT("Rifle put away, Knife drawn"));
		World->TickFor(1.0);
		TestEqual(TEXT("However long the pause is"), World->DescribeWeapons(Hero), TEXT("Rifle PutAway, Knife Drawing"));

		World->SetPaused(false);
		World->TickFor(0.45);
		TestEqual(TEXT("While the Draw plays"), World->DescribeWeapons(Hero), TEXT("Rifle PutAway, Knife Drawing"));
		World->TickFor(0.1);
		TestEqual(TEXT("After it"), World->DescribeWeapons(Hero), TEXT("Rifle PutAway, Knife Ready"));
	});

	It("happens at once in a pause that comes in the middle of it", [this, bWithMontages]()
	{
		UModularTestWeaponComponent& Hero = World->AddAnimatedUser({ World->MakeStart(MakeWeapon(TEXT("Rifle"), bWithMontages)), World->MakeStart(MakeWeapon(TEXT("Knife"), bWithMontages), false),
			World->MakeStart(MakeWeapon(TEXT("Pistol"), bWithMontages), false) });

		Hero.SwitchToWeapon(&World->GetWeapon(Hero, 1));
		World->TickFor(0.2);
		World->SetPaused(true);
		TestEqual(TEXT("Before the next call"), World->DescribeWeapons(Hero), TEXT("Rifle PuttingAway, Knife PutAway, Pistol PutAway"));
		Hero.SwitchToWeapon(&World->GetWeapon(Hero, 2));
		TestEqual(TEXT("After it"), World->DescribeWeapons(Hero), TEXT("Rifle PutAway, Knife PutAway, Pistol Drawing"));

		// The rest of the rifle's Put Away doesn't end the pistol's Draw after the pause.
		World->SetPaused(false);
		World->TickFor(0.45);
		TestEqual(TEXT("While the Draw plays"), World->DescribeWeapons(Hero), TEXT("Rifle PutAway, Knife PutAway, Pistol Drawing"));
	});

	It("goes on at once when the weapon that is being put away is taken away", [this, bWithMontages]()
	{
		UModularTestWeaponComponent& Hero = World->AddAnimatedUser({ World->MakeStart(MakeWeapon(TEXT("Rifle"), bWithMontages)), World->MakeStart(MakeWeapon(TEXT("Knife"), bWithMontages), false) });
		Hero.TakeEvents();

		Hero.SwitchToWeapon(&World->GetWeapon(Hero, 1));
		World->TickFor(0.2);
		Hero.UnequipWeapon(&World->GetWeapon(Hero, 0));

		TestEqual(TEXT("At once"), World->DescribeWeapons(Hero), TEXT("Knife Drawing"));
		TestEqual(TEXT("What happened"), Hero.TakeEvents(), TEXT("Rifle unequipped, Knife drawn"));
		World->TickFor(0.55);
		TestEqual(TEXT("At last"), World->DescribeWeapons(Hero), TEXT("Knife Ready"));
	});

	It("takes no time for a weapon without a Put Away", [this, bWithMontages]()
	{
		UModularTestWeaponComponent& Hero = World->AddAnimatedUser({ World->MakeStart(World->MakeWeapon(TEXT("Claws"))), World->MakeStart(MakeWeapon(TEXT("Knife"), bWithMontages), false) });

		Hero.SwitchToWeapon(&World->GetWeapon(Hero, 1));

		TestEqual(TEXT("At once"), World->DescribeWeapons(Hero), TEXT("Claws PutAway, Knife Drawing"));
	});

	It("puts a weapon away that is still being drawn", [this, bWithMontages]()
	{
		UModularTestWeaponComponent& Hero = World->AddAnimatedUser({ World->MakeStart(MakeWeapon(TEXT("Rifle"), bWithMontages), false), World->MakeStart(MakeWeapon(TEXT("Knife"), bWithMontages), false) });
		Hero.TakeEvents();

		Hero.SwitchToWeapon(&World->GetWeapon(Hero, 0));
		World->TickFor(0.2);
		Hero.SwitchToWeapon(&World->GetWeapon(Hero, 1));
		World->TickFor(0.45);
		TestEqual(TEXT("While the rifle is put away"), World->DescribeWeapons(Hero), TEXT("Rifle PuttingAway, Knife PutAway"));
		World->TickFor(0.1);
		TestEqual(TEXT("Once it's away"), World->DescribeWeapons(Hero), TEXT("Rifle PutAway, Knife Drawing"));
		TestEqual(TEXT("What happened"), Hero.TakeEvents(), TEXT("Rifle drawn, Rifle put away, Knife drawn"));
	});

	It("waits until both are away when two are out, such as the guns of a tank", [this, bWithMontages]()
	{
		UModularWeaponDefinition& Slow = MakeWeapon(TEXT("Cannon"), false);
		Slow.PutAway.Time = 0.8f;
		UModularTestWeaponComponent& Tank = World->AddAnimatedUser({ World->MakeStart(MakeWeapon(TEXT("Turret"), bWithMontages)), World->MakeStart(Slow), World->MakeStart(MakeWeapon(TEXT("Flamethrower"), bWithMontages), false) });
		Tank.TakeEvents();

		Tank.SwitchToWeapon(&World->GetWeapon(Tank, 2));
		World->TickFor(0.6);
		TestEqual(TEXT("Once the first is away"), World->DescribeWeapons(Tank), TEXT("Turret PutAway, Cannon PuttingAway, Flamethrower PutAway"));
		World->TickFor(0.25);
		TestEqual(TEXT("Once both are"), World->DescribeWeapons(Tank), TEXT("Turret PutAway, Cannon PutAway, Flamethrower Drawing"));
		TestEqual(TEXT("What happened"), Tank.TakeEvents(), TEXT("Turret put away, Cannon put away, Flamethrower drawn"));
	});

	It("leaves empty hands with Put Away Weapon, also when another one was asked for before", [this, bWithMontages]()
	{
		UModularTestWeaponComponent& Hero = World->AddAnimatedUser({ World->MakeStart(MakeWeapon(TEXT("Rifle"), bWithMontages)), World->MakeStart(MakeWeapon(TEXT("Knife"), bWithMontages), false) });
		Hero.TakeEvents();

		Hero.SwitchToWeapon(&World->GetWeapon(Hero, 1));
		World->TickFor(0.2);
		Hero.PutAwayWeapon();
		TestEqual(TEXT("At first"), World->DescribeWeapons(Hero), TEXT("Rifle PuttingAway, Knife PutAway"));
		World->TickFor(1.0);

		TestEqual(TEXT("At last"), World->DescribeWeapons(Hero), TEXT("Rifle PutAway, Knife PutAway"));
		TestEqual(TEXT("What happened"), Hero.TakeEvents(), TEXT("Rifle put away"));
	});

	It("is safe from whoever hears of it, whatever they do then", [this, bWithMontages]()
	{
		struct FReaction
		{
			FString Event;
			FString Name;
			TFunction<void(UModularTestWeaponComponent&)> Do;
			FString Expected;
		};
		const auto UnequipKnife = [](UModularTestWeaponComponent& Hero) { Hero.UnequipWeapon(Hero.GetWeapons().Last()); };
		const auto TakeRifle = [](UModularTestWeaponComponent& Hero) { Hero.SwitchToWeapon(Hero.GetWeapons()[0]); };
		const auto PutAway = [](UModularTestWeaponComponent& Hero) { Hero.PutAwayWeapon(); };
		const auto UnequipAll = [](UModularTestWeaponComponent& Hero) { Hero.UninitializeFromAbilitySystem(); };
		for (const TCHAR* Event : { TEXT("Rifle put away"), TEXT("Knife drawn") })
		{
			for (const FReaction& Reaction : { FReaction{ Event, TEXT("unequips the knife"), UnequipKnife, TEXT("Rifle PutAway") }, FReaction{ Event, TEXT("takes the rifle again"), TakeRifle, TEXT("Rifle Ready, Knife PutAway") },
				FReaction{ Event, TEXT("puts everything away"), PutAway, TEXT("Rifle PutAway, Knife PutAway") }, FReaction{ Event, TEXT("takes every weapon away"), UnequipAll, FString() } })
			{
				UModularTestWeaponComponent& Hero = World->AddAnimatedUser({ World->MakeStart(MakeWeapon(TEXT("Rifle"), bWithMontages)), World->MakeStart(MakeWeapon(TEXT("Knife"), bWithMontages), false) });
				bool bReacted = false;
				Hero.React = [&Hero, &Reaction, &bReacted](const FString& Heard, UModularWeapon& Weapon)
				{
					if (Heard == Reaction.Event && !bReacted)
					{
						bReacted = true;
						Reaction.Do(Hero);
					}
				};

				Hero.SwitchToWeapon(&World->GetWeapon(Hero, 1));
				World->TickFor(2.5);

				TestTrue(FString::Printf(TEXT("\"%s\" came"), Event), bReacted);
				TestEqual(FString::Printf(TEXT("After someone %s at \"%s\""), *Reaction.Name, Event), World->DescribeWeapons(Hero), Reaction.Expected);
				Hero.React = nullptr;
			}
		}
	});

	It("comes to nothing when it's asked for as the user loses everything, and that's no mistake", [this, bWithMontages]()
	{
		UModularTestWeaponComponent& Hero = World->AddAnimatedUser({ World->MakeStart(MakeWeapon(TEXT("Rifle"), bWithMontages)), World->MakeStart(MakeWeapon(TEXT("Knife"), bWithMontages), false) });
		Hero.TakeEvents();

		// Such as a game that takes the last weapon out again, or the next one, whenever it hears that one is gone.
		Hero.React = [&Hero](const FString& Event, UModularWeapon& Weapon)
		{
			if (Event == TEXT("Rifle unequipped"))
			{
				Hero.SwitchToWeapon(&Weapon);
				Hero.SwitchToWeapon(Hero.GetWeapons()[0]);
			}
		};
		Hero.UninitializeFromAbilitySystem();

		TestEqual(TEXT("What happened"), Hero.TakeEvents(), TEXT("Rifle unequipped, Knife unequipped"));
	});
}

void FModularWeaponSwitchingSpec::Define()
{
	BeforeEach([this]()
	{
		World = MakeUnique<FModularWeaponAnimationTestWorld>(*this);
	});

	AfterEach([this]()
	{
		World.Reset();
	});

	Describe("A switch with montages", [this]()
	{
		DefineSwitches(true);

		It("goes on at once when something cuts a montage short, such as a stagger", [this]()
		{
			UModularTestWeaponComponent& Hero = World->AddAnimatedUser({ World->MakeStart(MakeWeapon(TEXT("Rifle"), true)), World->MakeStart(MakeWeapon(TEXT("Knife"), true), false) });
			UAnimInstance* AnimInstance = Hero.GetOwner()->FindComponentByClass<USkeletalMeshComponent>()->GetAnimInstance();
			UAnimMontage& Stagger = World->MakeMontage(1.0f);

			Hero.SwitchToWeapon(&World->GetWeapon(Hero, 1));
			World->TickFor(0.2);
			AnimInstance->Montage_Play(&Stagger);
			World->Tick();
			TestEqual(TEXT("Once the Put Away was cut short"), World->DescribeWeapons(Hero), TEXT("Rifle PutAway, Knife Drawing"));
			AnimInstance->Montage_Play(&Stagger);
			World->Tick();
			TestEqual(TEXT("Once the Draw was cut short too"), World->DescribeWeapons(Hero), TEXT("Rifle PutAway, Knife Ready"));
		});

		It("puts a weapon away at its Weapon Moment, and the rest of the montage plays on", [this]()
		{
			UAnimMontage& Montage = World->MakeMontage(1.0f, { 0.2f });
			UModularWeaponDefinition& Rifle = World->MakeWeapon(TEXT("Rifle"));
			Rifle.PutAway.UserMontage = &Montage;
			UModularTestWeaponComponent& Hero = World->AddAnimatedUser({ World->MakeStart(Rifle), World->MakeStart(World->MakeWeapon(TEXT("Knife")), false) });

			Hero.SwitchToWeapon(&World->GetWeapon(Hero, 1));
			World->TickFor(0.25);
			TestEqual(TEXT("After the moment"), World->DescribeWeapons(Hero), TEXT("Rifle PutAway, Knife Ready"));
			TestTrue(TEXT("The montage plays on"), World->IsPlaying(Hero, Montage));

			// As an inventory does once the weapon is away.
			Hero.UnequipWeapon(&World->GetWeapon(Hero, 0));
			TestTrue(TEXT("Also once the weapon is gone"), World->IsPlaying(Hero, Montage));
			World->TickFor(1.0);
			TestFalse(TEXT("Until its end"), World->IsPlaying(Hero, Montage));
			TestEqual(TEXT("What the hero has then"), World->DescribeWeapons(Hero), TEXT("Knife Ready"));
		});

		It("leaves no montage of a weapon behind that was taken away", [this]()
		{
			UModularWeaponDefinition& Rifle = MakeWeapon(TEXT("Rifle"), true);
			UModularTestWeaponComponent& Hero = World->AddAnimatedUser();

			UModularWeapon* Weapon = Hero.EquipWeapon(&Rifle);
			World->TickFor(0.2);
			TestTrue(TEXT("Its Draw plays before that"), World->IsPlaying(Hero, *Rifle.Draw.UserMontage.Get()));
			Hero.UnequipWeapon(Weapon);

			TestFalse(TEXT("Its Draw plays after it"), World->IsPlaying(Hero, *Rifle.Draw.UserMontage.Get()));
			World->TickFor(0.5);
			TestEqual(TEXT("What the hero has"), World->DescribeWeapons(Hero), FString());
		});
	});

	Describe("A switch without montages", [this]()
	{
		DefineSwitches(false);
	});

	Describe("A weapon that comes out", [this]()
	{
		It("waits until all it needs is loaded", [this]()
		{
			UModularTestWeaponComponent& Hero = World->AddUser();
			UModularWeaponDefinition& Rifle = MakeWeaponThatLoads(TEXT("Rifle"));

			Hero.EquipWeapon(&Rifle);
			TestEqual(TEXT("While it loads"), World->DescribeWeapons(Hero), TEXT("Rifle Drawing"));
			TestEqual(TEXT("What happened until then"), Hero.TakeEvents(), TEXT("Rifle equipped"));
			FlushAsyncLoading();
			World->Tick();
			TestEqual(TEXT("Once it's loaded"), World->DescribeWeapons(Hero), TEXT("Rifle Ready"));
			TestEqual(TEXT("What happened then"), Hero.TakeEvents(), TEXT("Rifle drawn"));

			Hero.EquipWeapon(&Rifle);
			TestEqual(TEXT("Another one of it comes out at once"), World->DescribeWeapons(Hero), TEXT("Rifle PutAway, Rifle Ready"));
		});

		It("keeps what it needs in memory for as long as someone has it", [this]()
		{
			UModularTestWeaponComponent& Hero = World->AddUser();
			UModularWeaponDefinition& Rifle = MakeWeaponThatLoads(TEXT("Rifle"));
			UModularWeapon* Weapon = Hero.EquipWeapon(&Rifle, false);
			FlushAsyncLoading();
			World->Tick();

			TArray<FSoftObjectPath> Assets;
			Rifle.GatherAssets(Assets);
			UObject* Asset = Assets.IsEmpty() ? nullptr : Assets[0].ResolveObject();
			if (TestNotNull(TEXT("What it loaded"), Asset))
			{
				// The editor keeps every asset that was loaded, and a game only those that something uses.
				Asset->ClearFlags(RF_Standalone);
				CollectGarbage(GARBAGE_COLLECTION_KEEPFLAGS);
				TestNotNull(TEXT("While they have the weapon, though it isn't out"), Assets[0].ResolveObject());
				Hero.UnequipWeapon(Weapon);
				CollectGarbage(GARBAGE_COLLECTION_KEEPFLAGS);
				TestNull(TEXT("Once they don't"), Assets[0].ResolveObject());
			}
		});

		It("can be put away or taken away before it was ever seen, and nobody hears that it came out", [this]()
		{
			UModularTestWeaponComponent& Hero = World->AddUser({ World->MakeStart(World->MakeWeapon(TEXT("Knife")), false) });
			Hero.TakeEvents();

			Hero.EquipWeapon(&MakeWeaponThatLoads(TEXT("Rifle")));
			Hero.SwitchToWeapon(&World->GetWeapon(Hero, 0));
			TestEqual(TEXT("After a switch"), World->DescribeWeapons(Hero), TEXT("Knife Ready, Rifle PutAway"));
			TestEqual(TEXT("What happened"), Hero.TakeEvents(), TEXT("Rifle equipped, Knife drawn"));

			Hero.SwitchToWeapon(&World->GetWeapon(Hero, 1));
			Hero.UnequipWeapon(&World->GetWeapon(Hero, 1));
			FlushAsyncLoading();
			World->Tick();
			TestEqual(TEXT("After it was taken away"), World->DescribeWeapons(Hero), TEXT("Knife PutAway"));
			TestEqual(TEXT("What happened then"), Hero.TakeEvents(), TEXT("Knife put away, Rifle unequipped"));
		});

		It("doesn't wait when the user starts with it", [this]()
		{
			const UModularTestWeaponComponent& Enemy = World->AddUser({ World->MakeStart(MakeWeaponThatLoads(TEXT("Rifle"))) });

			TestEqual(TEXT("At once"), World->DescribeWeapons(Enemy), TEXT("Rifle Ready"));
		});

		It("doesn't wait forever for an asset that is gone", [this]()
		{
			UModularWeaponDefinition& Rifle = World->MakeWeapon(TEXT("Rifle"));
			Rifle.Draw.UserMontage = FSoftObjectPath(TEXT("/Engine/NothingIsHere.NothingIsHere"));
			UModularTestWeaponComponent& Hero = World->AddAnimatedUser();

			Hero.EquipWeapon(&Rifle);
			FlushAsyncLoading();
			World->Tick();

			TestEqual(TEXT("The weapon"), World->DescribeWeapons(Hero), TEXT("Rifle Ready"));
		});
	});

	Describe("An attached weapon", [this]()
	{
		It("comes out and goes away with its parent, whose animations are the only ones that play", [this]()
		{
			UModularTestWeaponComponent& Hero = World->AddAnimatedUser({ World->MakeStart(MakeWeapon(TEXT("Rifle"), true), false) });
			UModularWeaponDefinition& Launcher = World->MakeWeapon(TEXT("Launcher"));
			Launcher.Draw.Time = 2.0f;
			Launcher.PutAway.Time = 2.0f;
			Hero.AddWeapon(NewObject<UModularWeapon>(&Hero), &Launcher, 1, true, &World->GetWeapon(Hero));
			TestEqual(TEXT("On a weapon that's away"), World->DescribeWeapons(Hero), TEXT("Rifle PutAway, Launcher PutAway"));
			Hero.TakeEvents();

			// As with any weapon that is attached, it goes for the one it's attached to.
			Hero.SwitchToWeapon(&World->GetWeapon(Hero, 1));
			World->TickFor(0.2);
			TestEqual(TEXT("While the rifle's Draw plays"), World->DescribeWeapons(Hero), TEXT("Rifle Drawing, Launcher Drawing"));
			World->TickFor(0.35);
			TestEqual(TEXT("After it"), World->DescribeWeapons(Hero), TEXT("Rifle Ready, Launcher Ready"));

			Hero.PutAwayWeapon(&World->GetWeapon(Hero, 1));
			TestEqual(TEXT("While the rifle's Put Away plays"), World->DescribeWeapons(Hero), TEXT("Rifle PuttingAway, Launcher PuttingAway"));
			World->TickFor(0.55);
			TestEqual(TEXT("After that"), World->DescribeWeapons(Hero), TEXT("Rifle PutAway, Launcher PutAway"));
			TestEqual(TEXT("What happened, which is told of the rifle only"), Hero.TakeEvents(), TEXT("Rifle drawn, Rifle put away"));
		});

		It("makes its parent wait until its own assets are loaded too", [this]()
		{
			UModularTestWeaponComponent& Hero = World->AddUser({ World->MakeStart(World->MakeWeapon(TEXT("Rifle")), false) });
			Hero.AddWeapon(NewObject<UModularWeapon>(&Hero), &MakeWeaponThatLoads(TEXT("Launcher")), 1, true, &World->GetWeapon(Hero));

			Hero.SwitchToWeapon(&World->GetWeapon(Hero, 0));
			TestEqual(TEXT("While it loads"), World->DescribeWeapons(Hero), TEXT("Rifle Drawing, Launcher Drawing"));
			FlushAsyncLoading();
			World->Tick();
			TestEqual(TEXT("Once it's loaded"), World->DescribeWeapons(Hero), TEXT("Rifle Ready, Launcher Ready"));
		});

		It("comes out as soon as it's loaded, when it's attached to one that is out already", [this]()
		{
			UModularTestWeaponComponent& Hero = World->AddUser({ World->MakeStart(World->MakeWeapon(TEXT("Rifle"))) });
			Hero.AddWeapon(NewObject<UModularWeapon>(&Hero), &MakeWeaponThatLoads(TEXT("Launcher")), 1, true, &World->GetWeapon(Hero));

			TestEqual(TEXT("While it loads"), World->DescribeWeapons(Hero), TEXT("Rifle Ready, Launcher PutAway"));
			FlushAsyncLoading();
			World->Tick();
			TestEqual(TEXT("Once it's loaded"), World->DescribeWeapons(Hero), TEXT("Rifle Ready, Launcher Ready"));
		});
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS
