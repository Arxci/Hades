#include "Actions/ModularWeaponAction.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "AbilitySystemComponent.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Components/SkeletalMeshComponent.h"
#include "Misc/AutomationTest.h"
#include "Perception/AIPerceptionComponent.h"
#include "Perception/AISense_Hearing.h"
#include "Perception/AISenseConfig_Hearing.h"

#include "ModularWeapon.h"
#include "ModularWeaponActionTestTypes.h"
#include "ModularWeaponAnimationTestWorld.h"
#include "ModularWeaponAttackTestTypes.h"
#include "ModularWeaponDefinition.h"
#include "ModularWeaponPartTestTypes.h"
#include "ModularWeaponsTags.h"

BEGIN_DEFINE_SPEC(FModularWeaponAttackSpec, "ModularWeapons.Attack", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
	TUniquePtr<FModularWeaponAnimationTestWorld> World;

	/** Makes a weapon asset called Rifle, whose attack the input Fire starts. It goes off, and does nothing else. */
	template <typename T>
	UModularWeaponDefinition& MakeRifle(float TimeBetweenAttacks)
	{
		UModularWeaponDefinition& Rifle = World->MakeWeapon(TEXT("Rifle"));
		UModularWeaponAction_Attack& Attack = World->AddAction<UModularWeaponAction_Attack>(Rifle);
		Attack.InputTag = ModularWeaponTestTags::Input_Fire;
		Attack.Trigger = &World->MakePart<T>(Attack);
		Attack.Trigger->TimeBetweenAttacks = TimeBetweenAttacks;
		return Rifle;
	}

	/** The attack of a weapon asset, to set it up. */
	static UModularWeaponAction_Attack& AttackOf(UModularWeaponDefinition& Weapon);

	template <typename T>
	static T& TriggerOf(UModularWeaponDefinition& Weapon)
	{
		return *CastChecked<T>(AttackOf(Weapon).Trigger);
	}

	/** Gives an attack a cost, or whatever else it has several of. */
	template <typename T>
	static T& AddCost(UModularWeaponAction_Attack& Attack)
	{
		T& Cost = FModularWeaponAnimationTestWorld::MakePart<T>(Attack);
		Attack.Costs.Add(&Cost);
		return Cost;
	}

	/** Gives a weapon asset a magazine, and its attack the cost of a round. */
	static void AddRounds(UModularWeaponDefinition& Weapon, float MagazineSize);

	/** The attack someone has with their first weapon. */
	UModularWeaponAction_Attack& GetAttack(const UModularWeaponComponent& User);

	/** The rounds in someone's first weapon. */
	float CountRounds(const UModularWeaponComponent& User);

	/** Presses the input Fire and lets go of it at once. */
	static void Tap(const UModularWeaponComponent& User);

	/** Adds someone at a place who hears everything, however far away. */
	UAIPerceptionComponent& AddEars(const FVector& Place);

	/** The tag of the noise they heard of someone since the last time they were asked, or None. */
	FName TakeNoise(UAIPerceptionComponent& Ears, const AActor& Noisy);
END_DEFINE_SPEC(FModularWeaponAttackSpec)

UModularWeaponAction_Attack& FModularWeaponAttackSpec::AttackOf(UModularWeaponDefinition& Weapon)
{
	return *CastChecked<UModularWeaponAction_Attack>(Weapon.Actions[0]);
}

void FModularWeaponAttackSpec::AddRounds(UModularWeaponDefinition& Weapon, float MagazineSize)
{
	FModularWeaponAnimationTestWorld::AddMagazine(Weapon, ModularWeaponTestTags::Rounds, MagazineSize, ModularWeaponTestTags::Ammo_Bullet);
	AddCost<UModularWeaponCost_Ammo>(AttackOf(Weapon));
}

UModularWeaponAction_Attack& FModularWeaponAttackSpec::GetAttack(const UModularWeaponComponent& User)
{
	return *CastChecked<UModularWeaponAction_Attack>(World->GetWeapon(User).GetActions()[0]);
}

float FModularWeaponAttackSpec::CountRounds(const UModularWeaponComponent& User)
{
	return World->GetWeapon(User).GetWeaponValue(ModularWeaponTestTags::Rounds);
}

void FModularWeaponAttackSpec::Tap(const UModularWeaponComponent& User)
{
	ModularWeaponTestInput::Press(User, ModularWeaponTestTags::Input_Fire);
	ModularWeaponTestInput::Release(User, ModularWeaponTestTags::Input_Fire);
}

UAIPerceptionComponent& FModularWeaponAttackSpec::AddEars(const FVector& Place)
{
	AActor& Listener = *World->AddUser({}, Place).GetOwner();
	if (!Listener.GetWorld()->GetAISystem())
	{
		// Unreal only gives one to the worlds of real maps.
		Listener.GetWorld()->CreateAISystem();
	}
	UAIPerceptionComponent& Ears = *NewObject<UAIPerceptionComponent>(&Listener);
	UAISenseConfig_Hearing& Hearing = *NewObject<UAISenseConfig_Hearing>(&Ears);
	Hearing.HearingRange = 100000.0f;
	Hearing.DetectionByAffiliation = FAISenseAffiliationFilter(true, true, true);
	Ears.ConfigureSense(Hearing);
	Ears.RegisterComponent();
	return Ears;
}

FName FModularWeaponAttackSpec::TakeNoise(UAIPerceptionComponent& Ears, const AActor& Noisy)
{
	// Unreal passes a noise on in one of the next frames.
	World->TickFor(0.1);
	const FActorPerceptionInfo* Heard = Ears.GetActorInfo(Noisy);
	const FName Tag = Heard ? Heard->LastSensedStimuli[UAISense::GetSenseID<UAISense_Hearing>()].Tag : NAME_None;
	Ears.ForgetAll();
	return Tag;
}

void FModularWeaponAttackSpec::Define()
{
	using namespace ModularWeaponsTags;
	using namespace ModularWeaponTestTags;
	using namespace ModularWeaponTestInput;

	BeforeEach([this]()
	{
		World = MakeUnique<FModularWeaponAnimationTestWorld>(*this);
	});

	AfterEach([this]()
	{
		World.Reset();
	});

	Describe("An attack", [this]()
	{
		It("goes off at once, and is over when the next one is possible", [this]()
		{
			UModularTestWeaponComponent& Hero = World->AddUser({ World->MakeStart(MakeRifle<UModularWeaponTrigger_Press>(0.5f)) });
			Hero.TakeEvents();

			TestTrue(TEXT("It started"), Hero.StartAction(Weapon_Action_Attack));
			TestEqual(TEXT("At once"), Hero.TakeEvents(), TEXT("Rifle Attack started, Rifle attacks"));
			World->TickFor(0.45);
			TestTrue(TEXT("Shortly before the next one is possible, it runs"), GetAttack(Hero).IsRunning());
			World->TickFor(0.1);
			TestEqual(TEXT("After that"), Hero.TakeEvents(), TEXT("Rifle Attack ended"));
		});

		It("goes off at the Weapon Moment of its montage, or at once when that has none, and lasts as long as it plays", [this]()
		{
			for (const bool bHasMoment : { true, false })
			{
				UModularWeaponDefinition& Rifle = MakeRifle<UModularWeaponTrigger_Press>(0.1f);
				AttackOf(Rifle).Animation.UserMontage = &World->MakeMontage(1.0f, bHasMoment ? TArray<float>({ 0.5f }) : TArray<float>());
				UModularTestWeaponComponent& Hero = World->AddAnimatedUser({ World->MakeStart(Rifle) });
				const FString Who = bHasMoment ? TEXT("With one") : TEXT("Without one");
				Hero.TakeEvents();

				Tap(Hero);
				World->TickFor(0.45);
				TestEqual(Who + TEXT(", before it"), Hero.TakeEvents(), bHasMoment ? TEXT("Rifle Attack started") : TEXT("Rifle Attack started, Rifle attacks"));
				World->TickFor(0.1);
				TestEqual(Who + TEXT(", after it"), Hero.TakeEvents(), bHasMoment ? TEXT("Rifle attacks") : TEXT(""));
				World->TickFor(0.6);
				TestEqual(Who + TEXT(", once the montage has ended"), Hero.TakeEvents(), TEXT("Rifle Attack ended"));
			}
		});

		It("plays its Animation faster with Attack Speed", [this]()
		{
			UModularWeaponDefinition& Rifle = MakeRifle<UModularWeaponTrigger_Press>(0.1f);
			World->AddStat(Rifle, Stat_Speed, 2.0f);
			AttackOf(Rifle).Trigger->AttackSpeed = World->MakeNumber(1.0f, Stat_Speed);
			AttackOf(Rifle).Animation.UserMontage = &World->MakeMontage(1.0f, { 0.5f });
			UModularTestWeaponComponent& Hero = World->AddAnimatedUser({ World->MakeStart(Rifle) });
			Hero.TakeEvents();

			Tap(Hero);
			World->TickFor(0.2);
			TestEqual(TEXT("Before the half of its Weapon Moment"), Hero.TakeEvents(), TEXT("Rifle Attack started"));
			World->TickFor(0.1);
			TestEqual(TEXT("After it"), Hero.TakeEvents(), TEXT("Rifle attacks"));
			World->TickFor(0.3);
			TestEqual(TEXT("After the half of its length"), Hero.TakeEvents(), TEXT("Rifle Attack ended"));
		});

		It("costs a round only when it goes off, and doesn't when it's cut short before its Weapon Moment", [this]()
		{
			for (const bool bBefore : { true, false })
			{
				UModularWeaponDefinition& Rifle = MakeRifle<UModularWeaponTrigger_Press>(0.1f);
				AddRounds(Rifle, 5.0f);
				AttackOf(Rifle).Animation.UserMontage = &World->MakeMontage(1.0f, { 0.5f });
				UModularTestWeaponComponent& Hero = World->AddAnimatedUser({ World->MakeStart(Rifle) });
				const FString Who = bBefore ? TEXT("Cut short before it") : TEXT("Cut short after it");

				Tap(Hero);
				World->TickFor(bBefore ? 0.4 : 0.6);
				TestTrue(Who + TEXT(", it was running"), Hero.CancelAction(Weapon_Action_Attack));
				World->TickFor(1.0);

				TestEqual(Who + TEXT(", attacks"), Hero.Attacks.Num(), bBefore ? 0 : 1);
				TestEqual(Who + TEXT(", rounds left"), CountRounds(Hero), bBefore ? 5.0f : 4.0f);
			}
		});

		It("doesn't go off either when something else plays on the user before its Weapon Moment", [this]()
		{
			UModularWeaponDefinition& Rifle = MakeRifle<UModularWeaponTrigger_Press>(0.1f);
			AttackOf(Rifle).Animation.UserMontage = &World->MakeMontage(1.0f, { 0.5f });
			UModularTestWeaponComponent& Hero = World->AddAnimatedUser({ World->MakeStart(Rifle) });
			Hero.TakeEvents();

			Tap(Hero);
			World->TickFor(0.2);
			Hero.FindUserMesh()->GetAnimInstance()->Montage_Play(&World->MakeMontage(1.0f));
			World->TickFor(1.0);

			TestEqual(TEXT("What happened"), Hero.TakeEvents(), TEXT("Rifle Attack started, Rifle Attack ended"));
			Tap(Hero);
			World->TickFor(0.6);
			TestEqual(TEXT("Attacks after another press"), Hero.Attacks.Num(), 1);
		});

		It("goes off on time when an attack with the user's other weapon plays instead, such as with a pistol in each hand", [this]()
		{
			UModularWeaponDefinition& Pistol = MakeRifle<UModularWeaponTrigger_Press>(0.1f);
			AttackOf(Pistol).Animation.UserMontage = &World->MakeMontage(1.0f, { 0.5f });
			UModularTestWeaponComponent& Hero = World->AddAnimatedUser({ World->MakeStart(Pistol), World->MakeStart(Pistol) });
			Hero.TakeEvents();

			Hero.StartAction(Weapon_Action_Attack, &World->GetWeapon(Hero, 0));
			World->TickFor(0.2);
			Hero.StartAction(Weapon_Action_Attack, &World->GetWeapon(Hero, 1));
			World->TickFor(0.25);
			TestEqual(TEXT("Attacks before the first Weapon Moment"), Hero.Attacks.Num(), 0);
			World->TickFor(0.1);
			TestEqual(TEXT("Attacks after it"), Hero.Attacks.Num(), 1);
			World->TickFor(0.2);
			TestEqual(TEXT("Attacks after the second one"), Hero.Attacks.Num(), 2);
			World->TickFor(0.6);
			TestEqual(TEXT("What happened"), Hero.TakeEvents(),
				TEXT("Rifle Attack started, Rifle Attack started, Rifle attacks, Rifle attacks, Rifle Attack ended, Rifle Attack ended"));
		});

		It("starts only after the last one went off", [this]()
		{
			// The time between two attacks is over long before the hand opens.
			UModularWeaponDefinition& Rifle = MakeRifle<UModularWeaponTrigger_Hold>(0.1f);
			AttackOf(Rifle).Animation.UserMontage = &World->MakeMontage(1.0f, { 0.3f });
			UModularTestWeaponComponent& Hero = World->AddAnimatedUser({ World->MakeStart(Rifle) });

			Press(Hero, Input_Fire);
			World->TickFor(0.25);
			TestEqual(TEXT("Attacks before the first Weapon Moment"), Hero.Attacks.Num(), 0);
			World->TickFor(0.3);
			TestEqual(TEXT("Attacks before the second one"), Hero.Attacks.Num(), 1);
			World->TickFor(0.15);
			TestEqual(TEXT("Attacks after the second one"), Hero.Attacks.Num(), 2);
		});

		It("has to be allowed anew for each press, also while its animation still plays", [this]()
		{
			for (const bool bByTag : { true, false })
			{
				UModularWeaponDefinition& Rifle = MakeRifle<UModularWeaponTrigger_Press>(0.1f);
				AttackOf(Rifle).Animation.UserMontage = &World->MakeMontage(1.0f);
				AttackOf(Rifle).UserRequirements.IgnoreTags.AddTag(State_Crouching);
				UModularTestWeaponComponent& Hero = World->AddAnimatedUser({ World->MakeStart(Rifle) });
				UAbilitySystemComponent& AbilitySystem = *Hero.GetAbilitySystem();
				const FGameplayTagContainer Blocked(Weapon_Action);
				const FString Who = bByTag ? TEXT("With its User Requirements") : TEXT("With an ability that blocks it");

				Tap(Hero);
				World->TickFor(0.3);
				if (bByTag)
				{
					AbilitySystem.AddLooseGameplayTag(State_Crouching);
				}
				else
				{
					AbilitySystem.BlockAbilitiesWithTags(Blocked);
				}
				TestFalse(Who + TEXT(", while it isn't allowed, it can or does"), Hero.CanStartAction(Weapon_Action_Attack) || Hero.StartAction(Weapon_Action_Attack));
				TestTrue(Who + TEXT(", the last one runs on"), GetAttack(Hero).IsRunning());

				// Early Press Time is 0.15 seconds.
				World->TickFor(0.2);
				TestEqual(Who + TEXT(", attacks until then"), Hero.Attacks.Num(), 1);

				if (bByTag)
				{
					AbilitySystem.RemoveLooseGameplayTag(State_Crouching);
				}
				else
				{
					AbilitySystem.UnBlockAbilitiesWithTags(Blocked);
				}
				TestTrue(Who + TEXT(", once it's allowed, it can and does"), Hero.CanStartAction(Weapon_Action_Attack) && Hero.StartAction(Weapon_Action_Attack));
				TestEqual(Who + TEXT(", attacks after that"), Hero.Attacks.Num(), 2);
			}
		});

		It("isn't started for whoever asks when a press only waits for the user's tags, and goes off when they come in time", [this]()
		{
			UModularWeaponDefinition& Rifle = MakeRifle<UModularWeaponTrigger_Press>(0.1f);
			AttackOf(Rifle).UserRequirements.RequireTags.AddTag(State_Crouching);
			UModularTestWeaponComponent& Hero = World->AddUser({ World->MakeStart(Rifle) });

			// Early Press Time is 0.15 seconds.
			TestFalse(TEXT("Start Action without the tag"), Hero.StartAction(Weapon_Action_Attack));
			World->TickFor(0.1);
			Hero.GetAbilitySystem()->AddLooseGameplayTag(State_Crouching);
			World->TickFor(0.1);
			TestEqual(TEXT("Attacks once the tag is there"), Hero.Attacks.Num(), 1);
		});

		It("doesn't count the tags it gives the user itself among its User Requirements", [this]()
		{
			UModularWeaponDefinition& Rifle = MakeRifle<UModularWeaponTrigger_Hold>(0.1f);
			AttackOf(Rifle).UserRequirements.IgnoreTags.AddTag(Weapon_Action);
			UModularTestWeaponComponent& Hero = World->AddUser({ World->MakeStart(Rifle) });

			Press(Hero, Input_Fire);
			World->TickFor(0.25);
			TestEqual(TEXT("While nothing else is done with a weapon"), Hero.Attacks.Num(), 3);

			// Something else brings the same tag along, such as the attack of another weapon.
			Hero.GetAbilitySystem()->AddLooseGameplayTag(Weapon_Action_Attack);
			World->TickFor(0.5);
			TestEqual(TEXT("Once something is"), Hero.Attacks.Num(), 3);
		});

		It("tells what it is, where it's aimed and how far it strays", [this]()
		{
			UModularWeaponDefinition& Rifle = MakeRifle<UModularWeaponTrigger_Press>(0.1f);
			AttackOf(Rifle).Spread.Angle = 2.0f;
			AttackOf(Rifle).Spread.AddedPerAttack = 1.0f;
			AttackOf(Rifle).Spread.MaxAdded = 5.0f;
			UModularTestWeaponComponent& Hero = World->AddUser({ World->MakeStart(Rifle) });
			FVector AimStart;
			FVector AimDirection;
			Hero.FindAim(AimStart, AimDirection);

			Tap(Hero);

			if (!TestEqual(TEXT("Attacks"), Hero.Attacks.Num(), 1))
			{
				return;
			}
			const FModularAttack& Attack = Hero.Attacks[0];
			TestTrue(TEXT("It's this weapon's, and this attack"), Attack.Weapon == &World->GetWeapon(Hero) && Attack.Action == &GetAttack(Hero));
			TestEqual(TEXT("Its strength"), Attack.Strength, 1.0f);
			TestEqual(TEXT("Where it was aimed from"), Attack.AimStart, AimStart);
			TestEqual(TEXT("Which way it was aimed"), Attack.AimDirection, AimDirection);
			TestEqual(TEXT("Its spread, without what it adds itself"), Attack.Spread, 2.0f);
			TestEqual(TEXT("The spread after it"), GetAttack(Hero).GetSpread(), 3.0f);
		});

		It("tells its Delivery to stop once, before the next one goes off or as it ends", [this]()
		{
			UModularWeaponDefinition& Rifle = MakeRifle<UModularWeaponTrigger_Hold>(0.2f);
			AttackOf(Rifle).Delivery = &World->MakePart<UModularTestDelivery_Lasting>(AttackOf(Rifle));
			UModularTestWeaponComponent& Hero = World->AddUser({ World->MakeStart(Rifle) });
			UModularTestDelivery_Lasting& Delivery = *CastChecked<UModularTestDelivery_Lasting>(GetAttack(Hero).Delivery);

			World->TickFor(0.1);
			TestEqual(TEXT("Its frames before"), Delivery.Ticks, 0);
			Press(Hero, Input_Fire);
			World->TickFor(0.1);
			TestEqual(TEXT("What it heard of the first attack"), Delivery.TakeCalls(), TEXT("deliver"));
			TestTrue(TEXT("It has its frames"), Delivery.Ticks > 0);
			World->TickFor(0.15);
			TestEqual(TEXT("What it heard of the second one"), Delivery.TakeCalls(), TEXT("stop, deliver"));
			Release(Hero, Input_Fire);
			World->TickFor(0.3);
			TestEqual(TEXT("What it heard of the end"), Delivery.TakeCalls(), TEXT("stop"));
			Delivery.Ticks = 0;
			World->TickFor(0.1);
			TestEqual(TEXT("Its frames after"), Delivery.Ticks, 0);
		});

		It("goes by a trigger, a delivery and a recoil of the game's own", [this]()
		{
			UModularWeaponDefinition& Rifle = MakeRifle<UModularTestTrigger_SecondPress>(0.1f);
			AttackOf(Rifle).Delivery = &World->MakePart<UModularTestDelivery_Lasting>(AttackOf(Rifle));
			AttackOf(Rifle).Recoil = &World->MakePart<UModularTestRecoil_Shake>(AttackOf(Rifle));
			UModularTestWeaponComponent& Hero = World->AddUser({ World->MakeStart(Rifle) });
			const UModularTestRecoil_Shake& Recoil = *CastChecked<UModularTestRecoil_Shake>(GetAttack(Hero).Recoil);
			Hero.TakeEvents();

			Tap(Hero);
			World->TickFor(0.1);
			TestEqual(TEXT("After the first press"), Hero.TakeEvents(), TEXT("Rifle Attack started, Rifle Attack ended"));
			Tap(Hero);
			World->TickFor(0.2);
			TestEqual(TEXT("After the second one"), Hero.TakeEvents(), TEXT("Rifle Attack started, Rifle attacks, Rifle Attack ended"));
			TestEqual(TEXT("How strong it was"), Hero.Attacks.IsEmpty() ? 0.0f : Hero.Attacks[0].Strength, 2.0f);
			TestEqual(TEXT("What the delivery heard"), CastChecked<UModularTestDelivery_Lasting>(GetAttack(Hero).Delivery)->TakeCalls(), TEXT("deliver, stop"));
			TestEqual(TEXT("Its kicks"), Recoil.Kicks, 1);

			const int32 Ticks = Recoil.Ticks;
			TestTrue(TEXT("The recoil has the frames while the weapon is out"), Ticks > 0);
			Hero.PutAwayWeapon();
			World->TickFor(0.1);
			TestEqual(TEXT("Its frames once the weapon is away"), Recoil.Ticks, Ticks);
		});

		It("needs a trigger", [this]()
		{
			UModularWeaponDefinition& Rifle = MakeRifle<UModularWeaponTrigger_Press>(0.1f);
			AttackOf(Rifle).Trigger = nullptr;
			UModularTestWeaponComponent& Hero = World->AddUser({ World->MakeStart(Rifle) });
			Hero.TakeEvents();

			TestFalse(TEXT("It can start, or starts"), Hero.CanStartAction(Weapon_Action_Attack) || Hero.StartAction(Weapon_Action_Attack));
			World->TickFor(0.1);
			TestEqual(TEXT("What happened"), Hero.TakeEvents(), FString());
		});
	});

	Describe("The fire rate", [this]()
	{
		It("is 800 rounds a minute at any frame rate while it's held", [this]()
		{
			for (const float FramesPerSecond : { 20.0f, 30.0f, 60.0f, 144.0f })
			{
				UModularTestWeaponComponent& Hero = World->AddUser({ World->MakeStart(MakeRifle<UModularWeaponTrigger_Hold>(0.075f)) });

				// Almost a minute, as the next one goes off right at its end.
				Press(Hero, Input_Fire);
				World->TickFor(59.95, 1.0f / FramesPerSecond);
				Release(Hero, Input_Fire);

				TestEqual(FString::Printf(TEXT("At %.0f frames a second"), FramesPerSecond), Hero.Attacks.Num(), 800);
			}
		});

		It("goes by the user's own Custom Time Dilation, and stays the same with a Tick Interval", [this]()
		{
			UModularTestWeaponComponent& Slowed = World->AddUser({ World->MakeStart(MakeRifle<UModularWeaponTrigger_Hold>(0.075f)) });
			Slowed.GetOwner()->CustomTimeDilation = 0.5f;
			UModularTestWeaponComponent& Enemy = World->AddUser({ World->MakeStart(MakeRifle<UModularWeaponTrigger_Hold>(0.075f)) });
			Enemy.SetComponentTickInterval(0.1f);

			Press(Slowed, Input_Fire);
			Press(Enemy, Input_Fire);
			World->TickFor(59.95);
			TestEqual(TEXT("Attacks of someone at half their pace"), Slowed.Attacks.Num(), 400);

			// The last interval can end a moment before the last attack is due.
			TestEqual(TEXT("Attacks of someone with a Tick Interval"), static_cast<float>(Enemy.Attacks.Num()), 800.0f, 1.0f);
		});

		It("is the same at any frame rate for bursts", [this]()
		{
			for (const float FramesPerSecond : { 20.0f, 30.0f, 60.0f, 144.0f })
			{
				UModularWeaponDefinition& Rifle = MakeRifle<UModularWeaponTrigger_Burst>(0.05f);
				TriggerOf<UModularWeaponTrigger_Burst>(Rifle).TimeBetweenBursts = 0.3f;
				TriggerOf<UModularWeaponTrigger_Burst>(Rifle).bRepeatWhileHeld = true;
				UModularTestWeaponComponent& Hero = World->AddUser({ World->MakeStart(Rifle) });

				// A burst begins every 0.4 seconds, and the 26th one at 10.
				Press(Hero, Input_Fire);
				World->TickFor(9.95, 1.0f / FramesPerSecond);
				Release(Hero, Input_Fire);

				TestEqual(FString::Printf(TEXT("At %.0f frames a second"), FramesPerSecond), Hero.Attacks.Num(), 75);
			}
		});

		It("goes up with an Attack Speed from a stat, also between two bursts", [this]()
		{
			for (const float Speed : { 1.0f, 2.0f })
			{
				UModularWeaponDefinition& Rifle = MakeRifle<UModularWeaponTrigger_Hold>(0.1f);
				UModularWeaponDefinition& Carbine = MakeRifle<UModularWeaponTrigger_Burst>(0.1f);
				TriggerOf<UModularWeaponTrigger_Burst>(Carbine).TimeBetweenBursts = 0.6f;
				TriggerOf<UModularWeaponTrigger_Burst>(Carbine).bRepeatWhileHeld = true;
				for (UModularWeaponDefinition* Weapon : { &Rifle, &Carbine })
				{
					World->AddStat(*Weapon, Stat_Speed, Speed);
					AttackOf(*Weapon).Trigger->AttackSpeed = World->MakeNumber(1.0f, Stat_Speed);
				}
				UModularTestWeaponComponent& Hero = World->AddUser({ World->MakeStart(Rifle) });
				UModularTestWeaponComponent& Enemy = World->AddUser({ World->MakeStart(Carbine) });

				Hero.StartAction(Weapon_Action_Attack);
				Enemy.StartAction(Weapon_Action_Attack);
				World->TickFor(0.975);

				TestEqual(FString::Printf(TEXT("Held, at a speed of %.0f"), Speed), Hero.Attacks.Num(), Speed > 1.0f ? 20 : 10);
				TestEqual(FString::Printf(TEXT("In bursts, at a speed of %.0f"), Speed), Enemy.Attacks.Num(), Speed > 1.0f ? 9 : 5);
			}
		});

		It("doesn't miss any in a long frame, and is once a frame without a time in between", [this]()
		{
			UModularTestWeaponComponent& Hero = World->AddUser({ World->MakeStart(MakeRifle<UModularWeaponTrigger_Hold>(0.1f)) });
			UModularTestWeaponComponent& Enemy = World->AddUser({ World->MakeStart(MakeRifle<UModularWeaponTrigger_Hold>(0.0f)) });

			Hero.StartAction(Weapon_Action_Attack);
			Enemy.StartAction(Weapon_Action_Attack);
			TestEqual(TEXT("At once"), Hero.Attacks.Num(), 1);
			World->Tick(0.35f);
			TestEqual(TEXT("After a frame of 0.35 seconds"), Hero.Attacks.Num(), 4);
			TestEqual(TEXT("Without a time in between"), Enemy.Attacks.Num(), 2);
			World->Tick(0.1f);
			TestEqual(TEXT("After another frame, at 0.45 seconds"), Hero.Attacks.Num(), 5);
			World->TickFor(0.1, 0.01f);
			TestEqual(TEXT("Without a time in between, ten frames later"), Enemy.Attacks.Num(), 13);
		});
	});

	Describe("The trigger Press", [this]()
	{
		It("attacks once for each press, however long it's held", [this]()
		{
			UModularTestWeaponComponent& Hero = World->AddUser({ World->MakeStart(MakeRifle<UModularWeaponTrigger_Press>(0.1f)) });

			Press(Hero, Input_Fire);
			World->TickFor(0.5);
			TestEqual(TEXT("Held"), Hero.Attacks.Num(), 1);
			Release(Hero, Input_Fire);
			Press(Hero, Input_Fire);
			TestEqual(TEXT("Pressed again"), Hero.Attacks.Num(), 2);
		});

		It("still counts a press that came up to Early Press Time too early", [this]()
		{
			for (const double PressTime : { 0.38, 0.4, 0.45 })
			{
				UModularWeaponDefinition& Rifle = MakeRifle<UModularWeaponTrigger_Press>(0.5f);
				TriggerOf<UModularWeaponTrigger_Press>(Rifle).EarlyPressTime = 0.1f;
				UModularTestWeaponComponent& Hero = World->AddUser({ World->MakeStart(Rifle) });
				const FString Who = FString::Printf(TEXT("%.2f seconds before it's possible"), 0.5 - PressTime);

				Tap(Hero);
				World->TickFor(PressTime, 0.01f);
				Tap(Hero);
				TestEqual(Who + TEXT(", at once"), Hero.Attacks.Num(), 1);
				World->TickFor(0.5, 0.01f);
				TestEqual(Who + TEXT(", half a second later"), Hero.Attacks.Num(), PressTime < 0.39 ? 1 : 2);
			}
		});

		It("counts a press shortly before the weapon is ready as well", [this]()
		{
			for (const double PressTime : { 0.3, 0.4 })
			{
				UModularWeaponDefinition& Rifle = MakeRifle<UModularWeaponTrigger_Press>(0.1f);
				Rifle.Draw.Time = 0.5f;
				UModularTestWeaponComponent& Hero = World->AddUser({ World->MakeStart(Rifle, false) });
				Hero.TakeEvents();

				Hero.SwitchToWeapon(&World->GetWeapon(Hero));
				World->TickFor(PressTime);
				Tap(Hero);
				World->TickFor(0.3);

				// Early Press Time is 0.15 seconds.
				TestEqual(FString::Printf(TEXT("%.1f seconds before that"), 0.5 - PressTime), Hero.TakeEvents(), PressTime < 0.35 ? TEXT("Rifle drawn") : TEXT("Rifle drawn, Rifle Attack started, Rifle attacks, Rifle Attack ended"));
			}
		});

		It("counts a press shortly before the next attack also when the last one was cut short", [this]()
		{
			for (const double PressTime : { 0.1, 0.4 })
			{
				UModularTestWeaponComponent& Hero = World->AddUser({ World->MakeStart(MakeRifle<UModularWeaponTrigger_Press>(0.5f)) });
				const FString Who = FString::Printf(TEXT("Pressed after %.1f seconds"), PressTime);

				Tap(Hero);
				World->TickFor(PressTime);
				Hero.CancelAction(Weapon_Action_Attack);
				Tap(Hero);
				TestEqual(Who + TEXT(", at once"), Hero.Attacks.Num(), 1);
				World->TickFor(0.6);
				TestEqual(Who + TEXT(", later"), Hero.Attacks.Num(), PressTime < 0.35 ? 1 : 2);
			}
		});

		It("waits for the attack's User Requirements as long, also while the last attack still plays its animation", [this]()
		{
			for (const bool bLastOnePlays : { false, true })
			{
				for (const double Seconds : { 0.1, 0.2 })
				{
					UModularWeaponDefinition& Rifle = MakeRifle<UModularWeaponTrigger_Press>(0.1f);
					AttackOf(Rifle).Animation.UserMontage = &World->MakeMontage(1.0f);
					AttackOf(Rifle).UserRequirements.RequireTags.AddTag(State_Crouching);
					UModularTestWeaponComponent& Hero = World->AddAnimatedUser({ World->MakeStart(Rifle) });
					UAbilitySystemComponent& AbilitySystem = *Hero.GetAbilitySystem();
					const FString Who = FString::Printf(TEXT("Pressed %.1f seconds before that, %s"), Seconds, bLastOnePlays ? TEXT("while the last one plays") : TEXT("as the first one"));
					if (bLastOnePlays)
					{
						AbilitySystem.AddLooseGameplayTag(State_Crouching);
						Tap(Hero);
						World->TickFor(0.3);
						AbilitySystem.RemoveLooseGameplayTag(State_Crouching);
					}
					Hero.Attacks.Reset();

					TestFalse(Who + TEXT(", an AI hears that it can attack now"), Hero.CanStartAction(Weapon_Action_Attack));
					Tap(Hero);
					World->TickFor(Seconds);
					TestEqual(Who + TEXT(", until then"), Hero.Attacks.Num(), 0);
					AbilitySystem.AddLooseGameplayTag(State_Crouching);
					World->TickFor(0.1);

					// Early Press Time is 0.15 seconds.
					TestEqual(Who + TEXT(", after it"), Hero.Attacks.Num(), Seconds < 0.15 ? 1 : 0);
				}
			}
		});

		It("needs the User Requirements when it goes off, and not only when it's pressed", [this]()
		{
			UModularWeaponDefinition& Rifle = MakeRifle<UModularWeaponTrigger_Press>(0.5f);
			AttackOf(Rifle).UserRequirements.IgnoreTags.AddTag(State_Crouching);
			UModularTestWeaponComponent& Hero = World->AddUser({ World->MakeStart(Rifle) });

			Tap(Hero);
			World->TickFor(0.4);
			Tap(Hero);
			Hero.GetAbilitySystem()->AddLooseGameplayTag(State_Crouching);
			World->TickFor(0.5);
			TestEqual(TEXT("Pressed early, and not allowed anymore by then"), Hero.Attacks.Num(), 1);
			TestFalse(TEXT("It runs after that"), GetAttack(Hero).IsRunning());
		});
	});

	Describe("The trigger Hold", [this]()
	{
		It("attacks until it's let go, and once for a tap", [this]()
		{
			UModularTestWeaponComponent& Hero = World->AddUser({ World->MakeStart(MakeRifle<UModularWeaponTrigger_Hold>(0.1f)) });

			Press(Hero, Input_Fire);
			World->TickFor(0.35);
			Release(Hero, Input_Fire);
			World->TickFor(0.5);
			TestEqual(TEXT("Held for 0.35 seconds"), Hero.Attacks.Num(), 4);
			TestFalse(TEXT("It runs after that"), GetAttack(Hero).IsRunning());
			Tap(Hero);
			World->TickFor(0.5);
			TestEqual(TEXT("After a tap"), Hero.Attacks.Num(), 5);
		});

		It("starts by itself once the weapon is ready", [this]()
		{
			UModularWeaponDefinition& Rifle = MakeRifle<UModularWeaponTrigger_Hold>(0.1f);
			Rifle.Draw.Time = 0.5f;
			UModularTestWeaponComponent& Hero = World->AddUser({ World->MakeStart(Rifle, false) });

			Hero.SwitchToWeapon(&World->GetWeapon(Hero));
			Press(Hero, Input_Fire);
			World->TickFor(0.45);
			TestEqual(TEXT("Before the end of its Draw"), Hero.Attacks.Num(), 0);
			World->TickFor(0.1);
			TestEqual(TEXT("After it"), Hero.Attacks.Num(), 1);
		});

		It("ends without the attack's User Requirements, and goes on by itself once they're met again", [this]()
		{
			UModularWeaponDefinition& Rifle = MakeRifle<UModularWeaponTrigger_Hold>(0.1f);
			AttackOf(Rifle).UserRequirements.RequireTags.AddTag(State_Crouching);
			UModularTestWeaponComponent& Hero = World->AddUser({ World->MakeStart(Rifle) });
			UAbilitySystemComponent& AbilitySystem = *Hero.GetAbilitySystem();
			AbilitySystem.AddLooseGameplayTag(State_Crouching);
			Hero.TakeEvents();

			Press(Hero, Input_Fire);
			World->TickFor(0.15);
			AbilitySystem.RemoveLooseGameplayTag(State_Crouching);
			World->TickFor(0.5);
			TestEqual(TEXT("Until it isn't allowed anymore, and after that"), Hero.TakeEvents(), TEXT("Rifle Attack started, Rifle attacks, Rifle attacks, Rifle Attack ended"));
			AbilitySystem.AddLooseGameplayTag(State_Crouching);
			World->TickFor(0.05);
			TestEqual(TEXT("Once it is again"), Hero.TakeEvents(), TEXT("Rifle Attack started, Rifle attacks"));
		});
	});

	Describe("The trigger Burst", [this]()
	{
		It("finishes what it began when it's let go, and takes a press for the next burst", [this]()
		{
			UModularTestWeaponComponent& Hero = World->AddUser({ World->MakeStart(MakeRifle<UModularWeaponTrigger_Burst>(0.1f)) });
			Hero.TakeEvents();

			Tap(Hero);
			TestEqual(TEXT("At once"), Hero.Attacks.Num(), 1);
			World->TickFor(0.15);
			TestEqual(TEXT("After 0.15 seconds"), Hero.Attacks.Num(), 2);
			World->TickFor(1.0);
			TestEqual(TEXT("In the end"), Hero.TakeEvents(), TEXT("Rifle Attack started, Rifle attacks, Rifle attacks, Rifle attacks, Rifle Attack ended"));
			Tap(Hero);
			World->TickFor(1.0);
			TestEqual(TEXT("After another press"), Hero.Attacks.Num(), 6);
		});

		It("goes on with the next burst while it's held, if it should", [this]()
		{
			for (const bool bRepeats : { true, false })
			{
				UModularWeaponDefinition& Rifle = MakeRifle<UModularWeaponTrigger_Burst>(0.1f);
				TriggerOf<UModularWeaponTrigger_Burst>(Rifle).TimeBetweenBursts = 0.3f;
				TriggerOf<UModularWeaponTrigger_Burst>(Rifle).bRepeatWhileHeld = bRepeats;
				UModularTestWeaponComponent& Hero = World->AddUser({ World->MakeStart(Rifle) });
				const FString Who = bRepeats ? TEXT("With Repeat While Held") : TEXT("Without it");

				Press(Hero, Input_Fire);
				World->TickFor(0.45);
				TestEqual(Who + TEXT(", before the time between bursts is over"), Hero.Attacks.Num(), 3);
				World->TickFor(0.1);
				TestEqual(Who + TEXT(", after it"), Hero.Attacks.Num(), bRepeats ? 4 : 3);
				Release(Hero, Input_Fire);
				World->TickFor(1.0);
				TestEqual(Who + TEXT(", let go"), Hero.Attacks.Num(), bRepeats ? 6 : 3);
			}
		});

		It("counts a press during a burst that's still held at its end, once", [this]()
		{
			for (const bool bHeldOn : { true, false })
			{
				UModularTestWeaponComponent& Hero = World->AddUser({ World->MakeStart(MakeRifle<UModularWeaponTrigger_Burst>(0.1f)) });

				Tap(Hero);
				World->TickFor(0.05);
				Press(Hero, Input_Fire);
				if (!bHeldOn)
				{
					Release(Hero, Input_Fire);
				}
				World->TickFor(3.0);

				TestEqual(bHeldOn ? TEXT("Held on") : TEXT("Let go"), Hero.Attacks.Num(), bHeldOn ? 6 : 3);
			}
		});

		It("doesn't get out of step in a long frame", [this]()
		{
			UModularWeaponDefinition& Rifle = MakeRifle<UModularWeaponTrigger_Burst>(0.1f);
			TriggerOf<UModularWeaponTrigger_Burst>(Rifle).TimeBetweenBursts = 0.3f;
			TriggerOf<UModularWeaponTrigger_Burst>(Rifle).bRepeatWhileHeld = true;
			UModularTestWeaponComponent& Hero = World->AddUser({ World->MakeStart(Rifle) });

			Press(Hero, Input_Fire);
			World->Tick(0.39f);
			TestEqual(TEXT("At 0.39 seconds"), Hero.Attacks.Num(), 3);
			World->Tick(0.26f);
			TestEqual(TEXT("At 0.65 seconds, in the middle of the second burst"), Hero.Attacks.Num(), 5);
			World->Tick(0.4f);
			TestEqual(TEXT("At 1.05 seconds, in the middle of the third one"), Hero.Attacks.Num(), 7);
		});

		It("finishes a burst without the attack's User Requirements, and begins none", [this]()
		{
			UModularWeaponDefinition& Rifle = MakeRifle<UModularWeaponTrigger_Burst>(0.1f);
			TriggerOf<UModularWeaponTrigger_Burst>(Rifle).TimeBetweenBursts = 0.3f;
			TriggerOf<UModularWeaponTrigger_Burst>(Rifle).bRepeatWhileHeld = true;
			AttackOf(Rifle).UserRequirements.IgnoreTags.AddTag(State_Crouching);
			UModularTestWeaponComponent& Hero = World->AddUser({ World->MakeStart(Rifle) });
			UAbilitySystemComponent& AbilitySystem = *Hero.GetAbilitySystem();

			Press(Hero, Input_Fire);
			World->TickFor(0.05);
			AbilitySystem.AddLooseGameplayTag(State_Crouching);
			World->TickFor(1.0);
			TestEqual(TEXT("Not allowed anymore after the first attack"), Hero.Attacks.Num(), 3);
			TestFalse(TEXT("It runs after the burst"), GetAttack(Hero).IsRunning());
			AbilitySystem.RemoveLooseGameplayTag(State_Crouching);
			World->TickFor(0.25);
			TestEqual(TEXT("Allowed again, and still held"), Hero.Attacks.Num(), 6);
		});

		It("begins anew after it was cut short", [this]()
		{
			UModularTestWeaponComponent& Hero = World->AddUser({ World->MakeStart(MakeRifle<UModularWeaponTrigger_Burst>(0.1f)) });

			Tap(Hero);
			World->TickFor(0.15);
			Hero.CancelAction(Weapon_Action_Attack);
			World->TickFor(1.0);
			TestEqual(TEXT("Cut short after the second attack"), Hero.Attacks.Num(), 2);
			Tap(Hero);
			World->TickFor(1.0);
			TestEqual(TEXT("After another press"), Hero.Attacks.Num(), 5);
		});
	});

	Describe("The trigger Charge", [this]()
	{
		It("attacks when it's let go, as strong as it charged", [this]()
		{
			struct FCase
			{
				double Seconds;
				float Charge;
				float Strength;
			};
			for (const FCase& Case : { FCase{ 0.0, 0.0f, 0.2f }, FCase{ 0.5, 0.5f, 0.6f }, FCase{ 1.5, 1.0f, 1.0f } })
			{
				UModularTestWeaponComponent& Hero = World->AddUser({ World->MakeStart(MakeRifle<UModularWeaponTrigger_Charge>(0.1f)) });
				const FString Who = FString::Printf(TEXT("Held for %.1f seconds"), Case.Seconds);

				Press(Hero, Input_Fire);
				World->TickFor(Case.Seconds, 0.01f);
				TestEqual(Who + TEXT(", its charge"), Hero.GetCharge(), Case.Charge, 0.015f);
				TestEqual(Who + TEXT(", attacks before it's let go"), Hero.Attacks.Num(), 0);
				Release(Hero, Input_Fire);
				TestEqual(Who + TEXT(", its strength"), Hero.Attacks.IsEmpty() ? -1.0f : Hero.Attacks[0].Strength, Case.Strength, 0.015f);
				TestEqual(Who + TEXT(", its charge after that"), Hero.GetCharge(), 0.0f);
				World->TickFor(0.5);
				TestEqual(Who + TEXT(", attacks in the end"), Hero.Attacks.Num(), 1);
			}
		});

		It("does nothing below Min Charge, and pays nothing", [this]()
		{
			for (const double Seconds : { 0.4, 0.5 })
			{
				UModularWeaponDefinition& Rifle = MakeRifle<UModularWeaponTrigger_Charge>(0.1f);
				TriggerOf<UModularWeaponTrigger_Charge>(Rifle).MinCharge = 0.5f;
				AddRounds(Rifle, 5.0f);
				UModularTestWeaponComponent& Hero = World->AddUser({ World->MakeStart(Rifle) });
				const bool bEnough = Seconds > 0.45;
				Hero.TakeEvents();

				Press(Hero, Input_Fire);
				World->TickFor(Seconds, 0.01f);
				Release(Hero, Input_Fire);
				World->TickFor(0.5);

				TestEqual(FString::Printf(TEXT("Let go at %.1f"), Seconds), Hero.TakeEvents(), bEnough ? TEXT("Rifle Attack started, Rifle attacks, Rifle Attack ended") : TEXT("Rifle Attack started, Rifle Attack ended"));
				TestEqual(FString::Printf(TEXT("Rounds after %.1f"), Seconds), CountRounds(Hero), bEnough ? 4.0f : 5.0f);
			}
		});

		It("waits at its full charge, or attacks by itself there", [this]()
		{
			for (const bool bByItself : { true, false })
			{
				UModularWeaponDefinition& Rifle = MakeRifle<UModularWeaponTrigger_Charge>(0.5f);
				TriggerOf<UModularWeaponTrigger_Charge>(Rifle).ChargeTime = 0.5f;
				TriggerOf<UModularWeaponTrigger_Charge>(Rifle).bAttackAtFullCharge = bByItself;
				UModularTestWeaponComponent& Hero = World->AddUser({ World->MakeStart(Rifle) });
				const FString Who = bByItself ? TEXT("With Attack At Full Charge") : TEXT("Without it");

				Press(Hero, Input_Fire);
				World->TickFor(0.45);
				TestEqual(Who + TEXT(", before that"), Hero.Attacks.Num(), 0);
				World->TickFor(0.15);
				TestEqual(Who + TEXT(", after it"), Hero.Attacks.Num(), bByItself ? 1 : 0);
				Release(Hero, Input_Fire);
				World->TickFor(1.0);
				TestEqual(Who + TEXT(", let go"), Hero.Attacks.Num(), 1);
			}
		});

		It("attacks by itself as often at any frame rate", [this]()
		{
			for (const float FramesPerSecond : { 20.0f, 30.0f, 60.0f, 144.0f })
			{
				UModularWeaponDefinition& Rifle = MakeRifle<UModularWeaponTrigger_Charge>(0.1f);
				TriggerOf<UModularWeaponTrigger_Charge>(Rifle).ChargeTime = 0.2f;
				TriggerOf<UModularWeaponTrigger_Charge>(Rifle).bAttackAtFullCharge = true;
				UModularTestWeaponComponent& Hero = World->AddUser({ World->MakeStart(Rifle) });

				// At 0.2 seconds, and every 0.3 seconds after that.
				Press(Hero, Input_Fire);
				World->TickFor(5.95, 1.0f / FramesPerSecond);

				TestEqual(FString::Printf(TEXT("At %.0f frames a second"), FramesPerSecond), Hero.Attacks.Num(), 20);
			}
		});

		It("keeps its charge right in a long frame", [this]()
		{
			UModularTestWeaponComponent& Hero = World->AddUser({ World->MakeStart(MakeRifle<UModularWeaponTrigger_Charge>(0.1f)) });

			Press(Hero, Input_Fire);
			World->Tick(0.4f);
			TestEqual(TEXT("Its charge after a frame of 0.4 seconds"), Hero.GetCharge(), 0.4f, 0.001f);
			Release(Hero, Input_Fire);
			TestEqual(TEXT("The strength of its attack"), Hero.Attacks.IsEmpty() ? -1.0f : Hero.Attacks[0].Strength, 0.52f, 0.001f);
		});

		It("is called off when it's cut short, or its input is taken away", [this]()
		{
			for (const bool bCanceled : { true, false })
			{
				UModularTestWeaponComponent& Hero = World->AddUser({ World->MakeStart(MakeRifle<UModularWeaponTrigger_Charge>(0.1f)) });
				Hero.TakeEvents();

				Press(Hero, Input_Fire);
				World->TickFor(0.5);
				if (bCanceled)
				{
					Hero.CancelAction(Weapon_Action_Attack);
				}
				else
				{
					Forget(Hero);
				}
				World->TickFor(0.5);

				TestEqual(bCanceled ? TEXT("Canceled") : TEXT("Without its input"), Hero.TakeEvents(), TEXT("Rifle Attack started, Rifle Attack interrupted"));
				TestEqual(TEXT("Its charge"), Hero.GetCharge(), 0.0f);
			}
		});

		It("loses its charge without the attack's User Requirements, also when it's let go in the same moment", [this]()
		{
			for (const bool bSameMoment : { true, false })
			{
				UModularWeaponDefinition& Rifle = MakeRifle<UModularWeaponTrigger_Charge>(0.1f);
				AttackOf(Rifle).UserRequirements.IgnoreTags.AddTag(State_Crouching);
				UModularTestWeaponComponent& Hero = World->AddUser({ World->MakeStart(Rifle) });
				const FString Who = bSameMoment ? TEXT("Let go in the same moment") : TEXT("Held on");

				Press(Hero, Input_Fire);
				World->TickFor(0.5);
				Hero.GetAbilitySystem()->AddLooseGameplayTag(State_Crouching);
				if (!bSameMoment)
				{
					World->TickFor(0.1);
					TestEqual(Who + TEXT(", its charge"), Hero.GetCharge(), 0.0f);
				}
				Release(Hero, Input_Fire);
				World->TickFor(0.5);

				TestEqual(Who + TEXT(", attacks"), Hero.Attacks.Num(), 0);
				TestFalse(Who + TEXT(", it runs in the end"), GetAttack(Hero).IsRunning());
			}
		});

		It("clicks instead of charging when it can't be paid", [this]()
		{
			UModularWeaponDefinition& Rifle = MakeRifle<UModularWeaponTrigger_Charge>(0.1f);
			AddRounds(Rifle, 1.0f);
			UModularTestWeaponComponent& Hero = World->AddUser({ World->MakeStart(Rifle) });
			World->GetWeapon(Hero).SetWeaponValue(Rounds, 0.0f);
			Hero.TakeEvents();

			Press(Hero, Input_Fire);
			World->TickFor(0.5);
			TestEqual(TEXT("Its charge"), Hero.GetCharge(), 0.0f);
			Release(Hero, Input_Fire);
			World->TickFor(0.5);
			TestEqual(TEXT("What happened"), Hero.TakeEvents(), TEXT("Rifle Attack started, Rifle empty, Rifle Attack ended"));
		});
	});

	Describe("What it costs", [this]()
	{
		It("can be paid while there's enough of everything, and nothing keeps it from going off", [this]()
		{
			UModularWeaponDefinition& Rifle = MakeRifle<UModularWeaponTrigger_Press>(0.1f);
			TestTrue(TEXT("Without a cost"), GetAttack(World->AddUser({ World->MakeStart(Rifle) })).CanPayCosts());

			AddRounds(Rifle, 5.0f);
			AddCost<UModularTestCost_Jam>(AttackOf(Rifle));
			UModularTestWeaponComponent& Hero = World->AddUser({ World->MakeStart(Rifle) });
			UModularWeaponAction_Attack& Attack = GetAttack(Hero);
			TestTrue(TEXT("With rounds, and without a jam"), Attack.CanPayCosts());
			CastChecked<UModularTestCost_Jam>(Attack.Costs[1])->bJams = true;
			TestFalse(TEXT("With a jam"), Attack.CanPayCosts());
			CastChecked<UModularTestCost_Jam>(Attack.Costs[1])->bJams = false;
			World->GetWeapon(Hero).SetWeaponValue(Rounds, 0.0f);
			TestFalse(TEXT("Without a round"), Attack.CanPayCosts());
			TestFalse(TEXT("In the asset, where nobody has it"), AttackOf(Rifle).CanPayCosts());
		});

		It("is paid once for each attack, if all of it can be", [this]()
		{
			UModularWeaponDefinition& Rifle = MakeRifle<UModularWeaponTrigger_Press>(0.1f);
			AddRounds(Rifle, 5.0f);
			AddCost<UModularTestCost_Jam>(AttackOf(Rifle));
			UModularTestWeaponComponent& Hero = World->AddUser({ World->MakeStart(Rifle) });
			UModularTestCost_Jam& Jam = *CastChecked<UModularTestCost_Jam>(GetAttack(Hero).Costs[1]);
			Hero.TakeEvents();

			Jam.bJams = true;
			TestFalse(TEXT("While the second one can't, all of them can"), GetAttack(Hero).CanPayCosts());
			TestFalse(TEXT("While the second one can't, it can start"), Hero.CanStartAction(Weapon_Action_Attack));
			TestFalse(TEXT("While the second one can't, it started"), Hero.StartAction(Weapon_Action_Attack));
			World->TickFor(0.2);
			TestEqual(TEXT("What happened then"), Hero.TakeEvents(), TEXT("Rifle Attack started, Rifle empty, Rifle Attack ended"));
			TestEqual(TEXT("Rounds after that"), CountRounds(Hero), 5.0f);
			TestEqual(TEXT("Times the second one was paid"), Jam.TimesPaid, 0);

			Jam.bJams = false;
			TestTrue(TEXT("While both can"), GetAttack(Hero).CanPayCosts());
			TestTrue(TEXT("While both can, it starts"), Hero.CanStartAction(Weapon_Action_Attack) && Hero.StartAction(Weapon_Action_Attack));
			World->TickFor(0.2);
			TestEqual(TEXT("Attacks"), Hero.Attacks.Num(), 1);
			TestEqual(TEXT("Rounds after the attack"), CountRounds(Hero), 4.0f);
			TestEqual(TEXT("Times the second one was paid after the attack"), Jam.TimesPaid, 1);
		});

		It("clicks once for each press when it can't be paid", [this]()
		{
			UModularWeaponDefinition& Rifle = MakeRifle<UModularWeaponTrigger_Press>(0.1f);
			AddRounds(Rifle, 1.0f);
			UModularTestWeaponComponent& Hero = World->AddUser({ World->MakeStart(Rifle) });
			Hero.TakeEvents();

			Tap(Hero);
			World->TickFor(0.2);
			TestEqual(TEXT("With the last round"), Hero.TakeEvents(), TEXT("Rifle Attack started, Rifle attacks, Rifle Attack ended"));
			for (int32 Time = 0; Time < 2; ++Time)
			{
				Press(Hero, Input_Fire);
				World->TickFor(0.5);
				Release(Hero, Input_Fire);
				TestEqual(TEXT("Without one"), Hero.TakeEvents(), TEXT("Rifle Attack started, Rifle empty, Rifle Attack ended"));
			}
		});

		It("ends an attack that's held when it runs dry, with one click, and lets it go on once it can be paid again", [this]()
		{
			UModularWeaponDefinition& Rifle = MakeRifle<UModularWeaponTrigger_Hold>(0.1f);
			AddRounds(Rifle, 3.0f);
			UModularTestWeaponComponent& Hero = World->AddUser({ World->MakeStart(Rifle) });
			Hero.TakeEvents();

			Press(Hero, Input_Fire);
			World->TickFor(1.0);
			TestEqual(TEXT("Until it runs dry"), Hero.TakeEvents(), TEXT("Rifle Attack started, Rifle attacks, Rifle attacks, Rifle attacks, Rifle empty, Rifle Attack ended"));
			World->GetWeapon(Hero).SetWeaponValue(Rounds, 1.0f);
			World->TickFor(0.5);
			TestEqual(TEXT("With another round, for the same press"), Hero.TakeEvents(), TEXT("Rifle Attack started, Rifle attacks, Rifle Attack ended"));
			Release(Hero, Input_Fire);
			World->Tick();
			Press(Hero, Input_Fire);
			World->TickFor(0.5);
			TestEqual(TEXT("Pressed again"), Hero.TakeEvents(), TEXT("Rifle Attack started, Rifle empty, Rifle Attack ended"));
		});

		It("ends a burst that runs dry", [this]()
		{
			UModularWeaponDefinition& Rifle = MakeRifle<UModularWeaponTrigger_Burst>(0.1f);
			AddRounds(Rifle, 5.0f);
			UModularTestWeaponComponent& Hero = World->AddUser({ World->MakeStart(Rifle) });

			Tap(Hero);
			World->TickFor(1.0);
			Hero.TakeEvents();
			Tap(Hero);
			World->TickFor(1.0);
			TestEqual(TEXT("With two rounds left"), Hero.TakeEvents(), TEXT("Rifle Attack started, Rifle attacks, Rifle attacks, Rifle empty, Rifle Attack ended"));
			World->GetWeapon(Hero).SetWeaponValue(Rounds, 5.0f);
			Tap(Hero);
			World->TickFor(1.0);
			TestEqual(TEXT("The next burst with enough rounds"), Hero.Attacks.Num(), 8);
		});

		It("is looked at again at the Weapon Moment", [this]()
		{
			UModularWeaponDefinition& Rifle = MakeRifle<UModularWeaponTrigger_Press>(0.1f);
			AddRounds(Rifle, 1.0f);
			AttackOf(Rifle).Animation.UserMontage = &World->MakeMontage(1.0f, { 0.5f });
			UModularTestWeaponComponent& Hero = World->AddAnimatedUser({ World->MakeStart(Rifle) });
			Hero.TakeEvents();

			Tap(Hero);
			World->TickFor(0.3);
			World->GetWeapon(Hero).SetWeaponValue(Rounds, 0.0f);
			World->TickFor(1.0);
			TestEqual(TEXT("When its round is gone by then"), Hero.TakeEvents(), TEXT("Rifle Attack started, Rifle empty, Rifle Attack ended"));
		});

		It("takes a weapon that broke away once its attack has ended, without a click", [this]()
		{
			for (const bool bHeld : { true, false })
			{
				UModularWeaponDefinition& Rifle = bHeld ? MakeRifle<UModularWeaponTrigger_Hold>(0.1f) : MakeRifle<UModularWeaponTrigger_Press>(0.1f);
				World->AddStat(Rifle, Stat_Durability, bHeld ? 2.0f : 1.0f);
				UModularWeaponCost_WeaponValue& Wear = AddCost<UModularWeaponCost_WeaponValue>(AttackOf(Rifle));
				Wear.Value = Stat_Durability;
				Wear.WhenEmpty = EModularValueCostEmpty::Breaks;
				AttackOf(Rifle).Animation.Time = 0.5f;
				UModularTestWeaponComponent& Hero = World->AddUser({ World->MakeStart(Rifle) });
				const FString Who = bHeld ? TEXT("Held") : TEXT("Pressed");
				Hero.TakeEvents();

				Press(Hero, Input_Fire);
				World->TickFor(0.4);
				TestEqual(Who + TEXT(", during its last attack"), Hero.TakeEvents(), bHeld ? TEXT("Rifle Attack started, Rifle attacks, Rifle attacks") : TEXT("Rifle Attack started, Rifle attacks"));
				World->TickFor(0.3);
				TestEqual(Who + TEXT(", after it"), Hero.TakeEvents(), TEXT("Rifle Attack ended, Rifle unequipped"));
			}
		});

		It("takes the last of a stack away in the same way", [this]()
		{
			UModularWeaponDefinition& Rifle = MakeRifle<UModularWeaponTrigger_Press>(0.1f);
			AddCost<UModularWeaponCost_UseUp>(AttackOf(Rifle));
			UModularTestWeaponComponent& Hero = World->AddUser();
			UModularTestWeapon_Stack& Stack = *NewObject<UModularTestWeapon_Stack>(&Hero);
			Stack.Count = 2;
			Hero.AddWeapon(&Stack, &Rifle, 1, true);
			World->Tick();
			Hero.TakeEvents();

			Tap(Hero);
			World->TickFor(0.2);
			TestEqual(TEXT("One of two"), Hero.TakeEvents(), TEXT("Rifle Attack started, Rifle attacks, Rifle Attack ended"));
			Tap(Hero);
			World->TickFor(0.2);
			TestEqual(TEXT("The last one"), Hero.TakeEvents(), TEXT("Rifle Attack started, Rifle attacks, Rifle Attack ended, Rifle unequipped"));
		});

		It("lets a weapon that's too hot go on by itself once it has cooled, while it's held", [this]()
		{
			UModularWeaponDefinition& Rifle = MakeRifle<UModularWeaponTrigger_Hold>(0.1f);
			UModularWeaponCost_Heat& Heat = AddCost<UModularWeaponCost_Heat>(AttackOf(Rifle));
			Heat.HeatPerAttack = 0.5f;
			Heat.CoolingPerSecond = 1.0f;
			Heat.CoolingDelay = 0.2f;
			Heat.CoolEnough = 0.5f;
			UModularTestWeaponComponent& Hero = World->AddUser({ World->MakeStart(Rifle) });
			Hero.TakeEvents();

			// Too hot at 0.1 seconds, cooling from 0.3 seconds, and cool enough at 0.8.
			Press(Hero, Input_Fire);
			World->TickFor(0.75);
			TestEqual(TEXT("Until it's cool enough"), Hero.TakeEvents(), TEXT("Rifle Attack started, Rifle attacks, Rifle attacks, Rifle empty, Rifle Attack ended"));
			World->TickFor(0.1);
			TestEqual(TEXT("After that"), Hero.TakeEvents(), TEXT("Rifle Attack started, Rifle attacks"));
		});
	});

	Describe("Its spread", [this]()
	{
		It("is its Angle times what the user's tags make of it, and never below 0", [this]()
		{
			UModularWeaponDefinition& Rifle = MakeRifle<UModularWeaponTrigger_Press>(0.1f);
			World->AddStat(Rifle, Stat_Speed, 1.5f);
			FModularTagMultiplier Crouching;
			Crouching.Tag = State_Crouching;
			Crouching.Multiplier = 0.5f;
			AttackOf(Rifle).Spread.Multipliers = { Crouching };
			AttackOf(Rifle).Spread.Angle = World->MakeNumber(2.0f, Stat_Speed);
			UModularTestWeaponComponent& Hero = World->AddUser({ World->MakeStart(Rifle) });

			TestEqual(TEXT("Standing"), GetAttack(Hero).GetSpread(), 3.0f);
			Hero.GetAbilitySystem()->AddLooseGameplayTag(State_Crouching);
			TestEqual(TEXT("Crouching"), GetAttack(Hero).GetSpread(), 1.5f);

			AttackOf(Rifle).Spread.Angle = -1.0f;
			UModularTestWeaponComponent& Enemy = World->AddUser({ World->MakeStart(Rifle) });
			TestEqual(TEXT("Below 0"), GetAttack(Enemy).GetSpread(), 0.0f);
		});

		It("grows with each attack up to its most, and recovers the same at any frame rate", [this]()
		{
			for (const float FramesPerSecond : { 30.0f, 144.0f })
			{
				UModularWeaponDefinition& Rifle = MakeRifle<UModularWeaponTrigger_Hold>(0.1f);
				FModularWeaponSpread& Spread = AttackOf(Rifle).Spread;
				Spread.Angle = 1.0f;
				Spread.AddedPerAttack = 0.5f;
				Spread.MaxAdded = 2.0f;
				Spread.RecoveryPerSecond = 2.0f;
				Spread.RecoveryDelay = 0.2f;
				UModularTestWeaponComponent& Hero = World->AddUser({ World->MakeStart(Rifle) });
				const FString Who = FString::Printf(TEXT("At %.0f frames a second"), FramesPerSecond);

				const double Start = World->GetTime();
				Press(Hero, Input_Fire);
				World->TickFor(9.95, 1.0f / FramesPerSecond);
				Release(Hero, Input_Fire);
				if (!TestEqual(Who + TEXT(", attacks"), Hero.Attacks.Num(), 100))
				{
					continue;
				}
				TestEqual(Who + TEXT(", for the first attack"), Hero.Attacks[0].Spread, 1.0f);
				TestEqual(Who + TEXT(", for the second one"), Hero.Attacks[1].Spread, 1.5f, 0.001f);
				TestEqual(Who + TEXT(", for the fifth one"), Hero.Attacks[4].Spread, 3.0f, 0.001f);
				TestEqual(Who + TEXT(", for the hundredth one"), Hero.Attacks[99].Spread, 3.0f, 0.001f);

				// The last one was due at 9.9 seconds. After the delay, 2 degrees go away each second.
				World->TickFor(0.6, 1.0f / FramesPerSecond);
				const double SecondsRecovered = World->GetTime() - Start - 9.9 - 0.2;
				TestEqual(Who + TEXT(", while it recovers"), GetAttack(Hero).GetSpread(), static_cast<float>(3.0 - 2.0 * SecondsRecovered), 0.01f);
				World->TickFor(1.0, 1.0f / FramesPerSecond);
				TestEqual(Who + TEXT(", in the end"), GetAttack(Hero).GetSpread(), 1.0f);
			}
		});

		It("only recovers while its tags allow it, and grows until then, the same at any frame rate", [this]()
		{
			for (const float FramesPerSecond : { 30.0f, 144.0f })
			{
				UModularWeaponDefinition& Rifle = MakeRifle<UModularWeaponTrigger_Press>(0.1f);
				FModularWeaponSpread& Spread = AttackOf(Rifle).Spread;
				Spread.Angle = 1.0f;
				Spread.MaxAdded = 2.0f;
				Spread.RecoveryPerSecond = 1.0f;
				Spread.RecoversWhile.RequireTags.AddTag(State_Crouching);
				Spread.RecoversWhile.IgnoreTags.AddTag(State_Walking);
				Spread.GrowthPerSecond = 4.0f;
				UModularTestWeaponComponent& Hero = World->AddUser({ World->MakeStart(Rifle) });
				UAbilitySystemComponent& AbilitySystem = *Hero.GetAbilitySystem();
				const float FrameTime = 1.0f / FramesPerSecond;
				const FString Who = FString::Printf(TEXT("At %.0f frames a second"), FramesPerSecond);

				// What the tags change counts from the next frame on.
				World->Tick(FrameTime);
				double Start = World->GetTime();
				World->TickFor(0.25, FrameTime);
				TestEqual(Who + TEXT(", a moment after it came out"), Hero.GetSpread(), static_cast<float>(1.0 + 4.0 * (World->GetTime() - Start)), 0.001f);
				World->TickFor(0.5, FrameTime);
				TestEqual(Who + TEXT(", at its most"), Hero.GetSpread(), 3.0f);
				TestEqual(Who + TEXT(", its focus then"), Hero.GetFocus(), 0.0f);

				AbilitySystem.AddLooseGameplayTag(State_Crouching);
				World->Tick(FrameTime);
				Start = World->GetTime();
				World->TickFor(1.0, FrameTime);
				const float Left = static_cast<float>(2.0 - (World->GetTime() - Start));
				TestEqual(Who + TEXT(", while it recovers"), Hero.GetSpread(), 1.0f + Left, 0.001f);
				TestEqual(Who + TEXT(", its focus while it recovers"), Hero.GetFocus(), 1.0f - Left / 2.0f, 0.001f);
				World->TickFor(1.1, FrameTime);
				TestEqual(Who + TEXT(", once it recovered"), Hero.GetSpread(), 1.0f);
				TestEqual(Who + TEXT(", its focus once it recovered"), Hero.GetFocus(), 1.0f, 0.0f);

				AbilitySystem.AddLooseGameplayTag(State_Walking);
				World->TickFor(1.0, FrameTime);
				TestEqual(Who + TEXT(", with a tag it can't be with"), Hero.GetSpread(), 3.0f);
			}
		});

		It("starts to recover its Recovery Delay after the attack, however late its tags allow it", [this]()
		{
			for (const double WaitTime : { 0.2, 0.8 })
			{
				UModularWeaponDefinition& Rifle = MakeRifle<UModularWeaponTrigger_Press>(0.1f);
				FModularWeaponSpread& Spread = AttackOf(Rifle).Spread;
				Spread.AddedPerAttack = 2.0f;
				Spread.MaxAdded = 2.0f;
				Spread.RecoveryPerSecond = 2.0f;
				Spread.RecoveryDelay = 0.5f;
				Spread.RecoversWhile.RequireTags.AddTag(State_Crouching);
				UModularTestWeaponComponent& Hero = World->AddUser({ World->MakeStart(Rifle) });
				const FString Who = FString::Printf(TEXT("Allowed after %.1f seconds"), WaitTime);

				const double AttackTime = World->GetTime();
				Tap(Hero);
				World->TickFor(WaitTime);
				TestEqual(Who + TEXT(", before that"), Hero.GetSpread(), 2.0f);
				Hero.GetAbilitySystem()->AddLooseGameplayTag(State_Crouching);
				World->Tick();
				const double RecoveryStart = FMath::Max(World->GetTime(), AttackTime + 0.5);
				World->TickFor(0.6);
				TestEqual(Who + TEXT(", 0.6 seconds later"), Hero.GetSpread(), static_cast<float>(2.0 - 2.0 * (World->GetTime() - RecoveryStart)), 0.001f);
			}
		});

		It("recovers faster with its Recovery Multipliers, from where it is by then", [this]()
		{
			UModularWeaponDefinition& Rifle = MakeRifle<UModularWeaponTrigger_Press>(0.1f);
			FModularWeaponSpread& Spread = AttackOf(Rifle).Spread;
			Spread.AddedPerAttack = 4.0f;
			Spread.MaxAdded = 4.0f;
			Spread.RecoveryPerSecond = 1.0f;
			FModularTagMultiplier Crouching;
			Crouching.Tag = State_Crouching;
			Crouching.Multiplier = 3.0f;
			Spread.RecoveryMultipliers = { Crouching };
			UModularTestWeaponComponent& Hero = World->AddUser({ World->MakeStart(Rifle) });

			Tap(Hero);
			World->TickFor(1.0);
			const float Standing = Hero.GetSpread();
			TestEqual(TEXT("After a second"), Standing, 3.0f, 0.02f);
			Hero.GetAbilitySystem()->AddLooseGameplayTag(State_Crouching);
			TestEqual(TEXT("As it changes"), Hero.GetSpread(), Standing);
			World->TickFor(0.5);
			TestEqual(TEXT("Half a second after that"), Hero.GetSpread(), 1.5f, 0.05f);
		});

		It("leaves the aim steady without anything that adds to it, and with empty hands there's none", [this]()
		{
			UModularWeaponDefinition& Rifle = MakeRifle<UModularWeaponTrigger_Press>(0.1f);
			AttackOf(Rifle).Spread.Angle = 2.0f;
			UModularTestWeaponComponent& Hero = World->AddUser({ World->MakeStart(Rifle) });

			Tap(Hero);
			TestEqual(TEXT("After an attack"), Hero.GetFocus(), 1.0f, 0.0f);
			Hero.PutAwayWeapon();
			TestEqual(TEXT("With empty hands"), Hero.GetFocus(), 0.0f);
			TestEqual(TEXT("The one that's put away"), Hero.GetFocus(&World->GetWeapon(Hero)), 1.0f, 0.0f);
		});
	});

	Describe("Its noise", [this]()
	{
		It("reaches as far as Range times Loudness, with the action's tag", [this]()
		{
			struct FCase
			{
				float Loudness;
				float Range;
				bool bIsHeard;
			};
			UAIPerceptionComponent& Ears = AddEars(FVector(1000.0, 0.0, 0.0));
			for (const FCase& Case : { FCase{ 1.0f, 1100.0f, true }, FCase{ 1.0f, 900.0f, false }, FCase{ 0.5f, 2200.0f, true }, FCase{ 0.5f, 1800.0f, false }, FCase{ 1.0f, 0.0f, true }, FCase{ 0.0f, 0.0f, false } })
			{
				UModularWeaponDefinition& Rifle = MakeRifle<UModularWeaponTrigger_Press>(0.1f);
				AttackOf(Rifle).Noise.Loudness = Case.Loudness;
				AttackOf(Rifle).Noise.Range = Case.Range;
				UModularTestWeaponComponent& Hero = World->AddUser({ World->MakeStart(Rifle) });
				AActor& User = *Hero.GetOwner();

				// Whoever doesn't hear this one wouldn't hear the attack either.
				UAISense_Hearing::ReportNoiseEvent(&User, User.GetActorLocation(), 1.0f, &User, 0.0f, TEXT("Steps"));
				TestEqual(TEXT("A noise of the game's own"), TakeNoise(Ears, User), FName(TEXT("Steps")));

				Tap(Hero);
				TestEqual(FString::Printf(TEXT("With a Loudness of %.1f and a Range of %.0f"), Case.Loudness, Case.Range), TakeNoise(Ears, User), Case.bIsHeard ? Weapon_Action_Attack.GetTag().GetTagName() : FName());
			}
		});
	});

	Describe("Whoever hears of it", [this]()
	{
		It("can take the weapon away as it goes off, and the attack still counts", [this]()
		{
			UModularWeaponDefinition& Rifle = MakeRifle<UModularWeaponTrigger_Hold>(0.1f);
			AddRounds(Rifle, 5.0f);
			AttackOf(Rifle).Delivery = &World->MakePart<UModularTestDelivery_Lasting>(AttackOf(Rifle));
			UModularTestWeaponComponent& Hero = World->AddUser({ World->MakeStart(Rifle) });
			UModularWeapon& Weapon = World->GetWeapon(Hero);
			UModularTestDelivery_Lasting& Delivery = *CastChecked<UModularTestDelivery_Lasting>(GetAttack(Hero).Delivery);
			Hero.TakeEvents();
			Hero.React = [&Hero](const FString& Event, UModularWeapon& Told)
			{
				if (Event == TEXT("Rifle attacks"))
				{
					Hero.UnequipWeapon(&Told);
				}
			};

			Press(Hero, Input_Fire);
			World->TickFor(0.5);

			TestEqual(TEXT("What happened"), Hero.TakeEvents(), TEXT("Rifle Attack started, Rifle attacks, Rifle Attack interrupted, Rifle unequipped"));
			TestEqual(TEXT("What the delivery heard"), Delivery.TakeCalls(), TEXT("deliver, stop"));
			TestEqual(TEXT("Rounds left"), Weapon.GetWeaponValue(Rounds), 4.0f);
		});

		It("can take the weapon away as its Delivery does its work, which stops once", [this]()
		{
			UModularWeaponDefinition& Rifle = MakeRifle<UModularWeaponTrigger_Hold>(0.1f);
			AttackOf(Rifle).Delivery = &World->MakePart<UModularTestDelivery_Lasting>(AttackOf(Rifle));
			UModularTestWeaponComponent& Hero = World->AddUser({ World->MakeStart(Rifle) });
			UModularTestDelivery_Lasting& Delivery = *CastChecked<UModularTestDelivery_Lasting>(GetAttack(Hero).Delivery);
			Delivery.React = [&Hero](const FString& Call)
			{
				if (!Hero.GetWeapons().IsEmpty())
				{
					Hero.UnequipWeapon(Hero.GetWeapons()[0]);
				}
			};

			Press(Hero, Input_Fire);
			World->TickFor(0.5);

			TestEqual(TEXT("What the delivery heard"), Delivery.TakeCalls(), TEXT("deliver, stop"));
			TestEqual(TEXT("Attacks"), Hero.Attacks.Num(), 1);
		});

		It("can take the user away as it goes off, and it reaches nobody then", [this]()
		{
			// The first attack goes off as it's pressed, and the second one in a frame after that.
			for (const int32 Last : { 2, 1 })
			{
				UModularWeaponDefinition& Rifle = MakeRifle<UModularWeaponTrigger_Hold>(0.1f);
				AttackOf(Rifle).Delivery = &World->MakePart<UModularTestDelivery_Lasting>(AttackOf(Rifle));
				UModularTestWeaponComponent& Hero = World->AddUser({ World->MakeStart(Rifle) });
				const TStrongObjectPtr<UModularTestDelivery_Lasting> Delivery(CastChecked<UModularTestDelivery_Lasting>(GetAttack(Hero).Delivery));
				const TWeakObjectPtr<AActor> User = Hero.GetOwner();
				const FString Who = FString::Printf(TEXT("With attack %d"), Last);
				Hero.React = [&Hero, User, Last](const FString& Event, UModularWeapon& Told)
				{
					if (Event == TEXT("Rifle attacks") && Hero.Attacks.Num() == Last && User.IsValid())
					{
						User->Destroy();
					}
				};

				Press(Hero, Input_Fire);
				World->TickFor(0.5);

				TestFalse(Who + TEXT(", the user is there"), User.IsValid());
				TestEqual(Who + TEXT(", attacks"), Hero.Attacks.Num(), Last);
				TestEqual(Who + TEXT(", what the delivery heard"), Delivery->TakeCalls(), Last == 1 ? TEXT("") : TEXT("deliver, stop"));
			}
		});

		It("can press it again as it goes off, which counts as a press that came early", [this]()
		{
			UModularTestWeaponComponent& Hero = World->AddUser({ World->MakeStart(MakeRifle<UModularWeaponTrigger_Press>(0.1f)) });
			Hero.React = [&Hero](const FString& Event, UModularWeapon& Weapon)
			{
				if (Event == TEXT("Rifle attacks"))
				{
					Hero.StartAction(Weapon_Action_Attack);
				}
			};

			Hero.StartAction(Weapon_Action_Attack);
			World->TickFor(0.35);

			TestEqual(TEXT("Attacks after 0.35 seconds"), Hero.Attacks.Num(), 4);
		});

		It("can press it again as it clicks or as it ends, without an end to it", [this]()
		{
			for (const TCHAR* Event : { TEXT("Rifle empty"), TEXT("Rifle Attack ended") })
			{
				UModularWeaponDefinition& Rifle = MakeRifle<UModularWeaponTrigger_Press>(0.1f);
				AddRounds(Rifle, 1.0f);
				UModularTestWeaponComponent& Hero = World->AddUser({ World->MakeStart(Rifle) });
				World->GetWeapon(Hero).SetWeaponValue(Rounds, 0.0f);
				Hero.TakeEvents();
				const bool bAtItsEnd = FCString::Strcmp(Event, TEXT("Rifle Attack ended")) == 0;
				Hero.React = [&Hero, Pressing = FString(Event)](const FString& Told, UModularWeapon& Weapon)
				{
					if (Told == Pressing)
					{
						Hero.StartAction(Weapon_Action_Attack);
					}
				};

				Hero.StartAction(Weapon_Action_Attack);
				World->Tick();

				// Pressed as it ends, it starts again and clicks again: once a frame.
				TestEqual(FString(Event), Hero.TakeEvents(), bAtItsEnd ? TEXT("Rifle Attack started, Rifle empty, Rifle Attack ended, Rifle Attack started, Rifle empty") : TEXT("Rifle Attack started, Rifle empty, Rifle Attack ended"));
			}
		});

		It("can stop a burst in the middle and begin another one", [this]()
		{
			UModularTestWeaponComponent& Hero = World->AddUser({ World->MakeStart(MakeRifle<UModularWeaponTrigger_Burst>(0.1f)) });
			Hero.React = [&Hero](const FString& Event, UModularWeapon& Weapon)
			{
				if (Event == TEXT("Rifle attacks") && Hero.Attacks.Num() == 2)
				{
					Hero.CancelAction(Weapon_Action_Attack);
					Hero.StartAction(Weapon_Action_Attack);
				}
			};

			// The second burst can't begin before the next attack is due, and nothing about it is early enough to wait.
			Tap(Hero);
			World->TickFor(1.0);
			TestEqual(TEXT("Attacks of the first burst"), Hero.Attacks.Num(), 2);
			Hero.React = nullptr;
			Tap(Hero);
			World->TickFor(1.0);
			TestEqual(TEXT("Attacks after another press"), Hero.Attacks.Num(), 5);
		});
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS
