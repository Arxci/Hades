#include "Parts/ModularWeaponDelivery.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "AbilitySystemComponent.h"
#include "Components/BoxComponent.h"
#include "Misc/AutomationTest.h"

#include "Actions/ModularWeaponAction.h"
#include "ModularSwingTestTypes.h"
#include "ModularSwingTestWorld.h"
#include "ModularWeapon.h"
#include "ModularWeaponDefinition.h"
#include "ModularWeaponsTags.h"
#include "Parts/ModularWeaponCost.h"
#include "Parts/ModularWeaponTrigger.h"

BEGIN_DEFINE_SPEC(FModularWeaponSwingSpec, "ModularWeapons.Swing", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
	TUniquePtr<FModularSwingTestWorld> World;

	/** A new world, for the next case of a test that has several. */
	void MakeWorld();

	/** How the attack of someone's first weapon swings. */
	UModularWeaponDelivery_Swing& DeliveryOf(const UModularWeaponComponent& Weapons) const;

	/** Lets someone's attack start with its blade at an angle. */
	void StartSwing(UModularTestWeaponComponent& Weapons, double Angle);

	/** Adds a knife that wears down with each target it hits, and breaks at 0. */
	UModularTestWeaponComponent& AddWearingKnife(float Durability);

	/** Adds someone with a weapon whose attack is an ability of the game's own, with the Weapon Swing task. */
	UModularTestWeaponComponent& AddAbilityUser();
	UModularTestAbility_Swing& AbilityOf(const UModularWeaponComponent& Weapons) const;
END_DEFINE_SPEC(FModularWeaponSwingSpec)

void FModularWeaponSwingSpec::MakeWorld()
{
	World.Reset();
	World = MakeUnique<FModularSwingTestWorld>(*this);
}

UModularWeaponDelivery_Swing& FModularWeaponSwingSpec::DeliveryOf(const UModularWeaponComponent& Weapons) const
{
	return World->GetDelivery<UModularWeaponDelivery_Swing>(Weapons);
}

void FModularWeaponSwingSpec::StartSwing(UModularTestWeaponComponent& Weapons, double Angle)
{
	World->Point(World->GetBlade(Weapons), Angle);
	TestTrue(TEXT("The attack starts"), Weapons.StartAction(ModularWeaponsTags::Weapon_Action_Attack));
}

UModularTestWeaponComponent& FModularWeaponSwingSpec::AddWearingKnife(float Durability)
{
	// Any name does for what wears down.
	UModularWeaponDefinition& Knife = World->MakeKnife();
	World->AddStat(Knife, ModularWeaponTestTags::Rounds, Durability);
	UModularWeaponAction_Attack& Attack = *CastChecked<UModularWeaponAction_Attack>(Knife.Actions[0]);
	UModularWeaponCost_WeaponValue& Wear = World->MakePart<UModularWeaponCost_WeaponValue>(Attack);
	Wear.Value = ModularWeaponTestTags::Rounds;
	Wear.PaidFor = EModularValueCostTime::EachHit;
	Wear.WhenEmpty = EModularValueCostEmpty::Breaks;
	Attack.Costs.Add(&Wear);
	return World->AddSwinger(Knife);
}

UModularTestWeaponComponent& FModularWeaponSwingSpec::AddAbilityUser()
{
	UModularWeaponDefinition& Knife = World->MakeWeapon(TEXT("Knife"));
	UModularWeaponAction_CustomAbility& Action = World->AddAction<UModularWeaponAction_CustomAbility>(Knife);
	Action.Tag = ModularWeaponsTags::Weapon_Action_Attack;
	Action.Ability = UModularTestAbility_Swing::StaticClass();
	return World->AddSwinger(Knife);
}

UModularTestAbility_Swing& FModularWeaponSwingSpec::AbilityOf(const UModularWeaponComponent& Weapons) const
{
	for (const FGameplayAbilitySpec& Spec : World->GetAbilitySystem(*Weapons.GetOwner()).GetActivatableAbilities())
	{
		if (UModularTestAbility_Swing* Ability = Cast<UModularTestAbility_Swing>(Spec.GetPrimaryInstance()))
		{
			return *Ability;
		}
	}
	checkf(false, TEXT("They don't have the ability."));
	return *NewObject<UModularTestAbility_Swing>();
}

void FModularWeaponSwingSpec::Define()
{
	using namespace ModularTargetTestTags;

	BeforeEach([this]()
	{
		MakeWorld();
	});

	AfterEach([this]()
	{
		World.Reset();
	});

	Describe("A blade", [this]()
	{
		It("hits everyone it passes, in that order, at any frame rate", [this]()
		{
			for (const double FrameRate : FModularSwingTestWorld::FrameRates)
			{
				MakeWorld();
				UModularTestWeaponComponent& Hero = World->AddSwinger();
				World->AddTarget(TEXT("Near"), World->At(-60.0, 55.0), FVector(4.0, 4.0, 20.0));
				World->AddTarget(TEXT("Goblin"), World->At(-30.0, 120.0), FVector(15.0));
				World->AddTarget(TEXT("Troll"), World->At(45.0, 120.0), FVector(15.0));
				World->AddTarget(TEXT("Ogre"), World->At(80.0, 120.0), FVector(15.0));

				// At 20 frames a second the blade is never seen pointing at this one, and only its tip comes there, on its way around.
				World->AddTarget(TEXT("Rat"), FVector(156.0, 0.0, 0.0), FVector(5.0, 3.0, 20.0));
				World->AddTarget(TEXT("Bystander"), World->At(60.0, 170.0), FVector(5.0, 5.0, 20.0));
				TestEqual(FString::Printf(TEXT("Its hits at %g frames a second"), FrameRate), World->Swing(Hero, -90.0, 90.0, 0.15, FrameRate), TEXT("Near 10, Goblin 10, Rat 10, Troll 10, Ogre 10"));
			}
		});

		It("hits each of them once in a swing, and again in the next one", [this]()
		{
			UModularTestWeaponComponent& Hero = World->AddSwinger();
			UModularTestMesh& Blade = World->GetBlade(Hero);
			World->AddTarget(TEXT("Goblin"), World->At(0.0, 100.0), FVector(15.0));
			for (const TCHAR* Swing : { TEXT("first"), TEXT("second") })
			{
				StartSwing(Hero, -90.0);
				World->Turn(Blade, -90.0, 90.0, 0.1);
				World->Turn(Blade, 90.0, 0.0, 0.1);
				World->TickFor(0.4);
				TestEqual(FString::Printf(TEXT("The hits of the %s swing"), Swing), World->TakeHits(Hero), TEXT("Goblin 10"));
			}
		});

		It("hits a wall once, which On Hit doesn't tell, and goes on", [this]()
		{
			UModularTestWeaponComponent& Hero = World->AddSwinger();
			World->GetAttack(Hero).Cues.Hit = Cue_Hit;
			World->AddWall(TEXT("Post"), World->At(-45.0, 100.0), FVector(10.0));
			World->AddTarget(TEXT("Goblin"), World->At(45.0, 100.0), FVector(10.0));
			TestEqual(TEXT("Its hits"), World->Swing(Hero), TEXT("Goblin 10"));

			const TArray<FModularTestCue>& Cues = World->GetShooter(Hero).Cues;
			if (TestEqual(TEXT("How many cues played"), Cues.Num(), 2))
			{
				TestTrue(TEXT("The first one is at the post"), Cues[0].Tag == Cue_Hit && Cues[0].Parameters.Location.Y < -50.0);
				TestTrue(TEXT("The second one is at the goblin"), Cues[1].Tag == Cue_Hit && Cues[1].Parameters.Location.Y > 50.0);
			}
		});

		It("hits as many as Max Targets says, and doesn't count walls", [this]()
		{
			for (const int32 MaxTargets : { 0, 1, 2 })
			{
				MakeWorld();
				UModularTestWeaponComponent& Hero = World->AddSwinger();
				DeliveryOf(Hero).MaxTargets = static_cast<float>(MaxTargets);
				World->AddTarget(TEXT("Goblin"), World->At(-60.0, 110.0), FVector(10.0));
				World->AddWall(TEXT("Post"), World->At(-20.0, 110.0), FVector(10.0));
				World->AddTarget(TEXT("Troll"), World->At(20.0, 110.0), FVector(10.0));
				World->AddTarget(TEXT("Ogre"), World->At(60.0, 110.0), FVector(10.0));
				TestEqual(FString::Printf(TEXT("Its hits with a Max Targets of %d"), MaxTargets), World->Swing(Hero),
					MaxTargets == 1 ? TEXT("Goblin 10") : MaxTargets == 2 ? TEXT("Goblin 10, Troll 10") : TEXT("Goblin 10, Troll 10, Ogre 10"));
			}
		});

		It("hits at least one when a stat makes its Max Targets smaller", [this]()
		{
			// Only a Max Targets of 0 itself is everyone.
			for (const float Stat : { 0.0f, 0.4f, 2.0f })
			{
				MakeWorld();
				UModularWeaponDefinition& Knife = World->MakeKnife();
				World->AddStat(Knife, ModularWeaponTestTags::Stat_Damage, Stat);
				UModularTestWeaponComponent& Hero = World->AddSwinger(Knife);
				DeliveryOf(Hero).MaxTargets = World->MakeNumber(1.0f, ModularWeaponTestTags::Stat_Damage);
				World->AddTarget(TEXT("Goblin"), World->At(-60.0, 110.0), FVector(10.0));
				World->AddTarget(TEXT("Troll"), World->At(0.0, 110.0), FVector(10.0));
				World->AddTarget(TEXT("Ogre"), World->At(60.0, 110.0), FVector(10.0));
				TestEqual(FString::Printf(TEXT("Its hits with a stat of %g"), Stat), World->Swing(Hero), Stat < 1.0f ? TEXT("Goblin 10") : TEXT("Goblin 10, Troll 10"));
			}
		});

		It("hits the nearest first of those it's in at the same moment", [this]()
		{
			UModularTestWeaponComponent& Hero = World->AddSwinger();
			DeliveryOf(Hero).MaxTargets = 1.0f;
			World->AddTarget(TEXT("Far"), World->At(0.0, 130.0), FVector(10.0));
			World->AddTarget(TEXT("Near"), World->At(0.0, 80.0), FVector(10.0));
			TestEqual(TEXT("Its hits"), World->Swing(Hero, 0.0, 0.0), TEXT("Near 10"));
		});

		It("goes through a friend when Who is Enemies, without a cue", [this]()
		{
			UModularTestWeaponComponent& Hero = World->AddSwinger();
			World->GetAttack(Hero).HitEffects[0].Who = EModularHitWho::Enemies;
			World->GetAttack(Hero).Cues.Hit = Cue_Hit;
			World->SetTeam(World->GetShooter(Hero), 1);
			World->AddFighter(TEXT("Friend"), World->At(-45.0, 120.0), 1);
			World->AddFighter(TEXT("Enemy"), World->At(45.0, 120.0), 2);
			TestEqual(TEXT("Its hits"), World->Swing(Hero), TEXT("Enemy 10"));
			TestEqual(TEXT("How many cues played"), World->GetShooter(Hero).Cues.Num(), 1);
		});

		It("never hits its user or what they carry", [this]()
		{
			UModularTestWeaponComponent& Hero = World->AddSwinger();
			AModularTestShooter& User = World->GetShooter(Hero);
			World->GetAttack(Hero).Cues.Hit = Cue_Hit;
			World->GetBlade(Hero).Sockets.Add(TEXT("BladeStart"), FTransform::Identity);
			World->Attach(World->AddWall(TEXT("Shield"), World->At(-45.0, 100.0), FVector(10.0)), User);
			World->Attach(World->AddTarget(TEXT("Parrot"), World->At(45.0, 100.0), FVector(10.0)), User);
			World->AddTarget(TEXT("Goblin"), World->At(80.0, 100.0), FVector(10.0));
			TestEqual(TEXT("Its hits"), World->Swing(Hero), TEXT("Goblin 10"));
			TestEqual(TEXT("How many cues played"), User.Cues.Num(), 1);
		});

		It("hits someone it's in from the start", [this]()
		{
			UModularTestWeaponComponent& Hero = World->AddSwinger();
			World->AddTarget(TEXT("Goblin"), World->At(0.0, 100.0), FVector(15.0));
			TestEqual(TEXT("Its hits"), World->Swing(Hero, 0.0, 0.0), TEXT("Goblin 10"));
		});

		It("hits someone who walks into it while it's held still", [this]()
		{
			UModularTestWeaponComponent& Hero = World->AddSwinger();
			AActor& Goblin = World->AddTarget(TEXT("Goblin"), FVector(100.0, 200.0, 0.0), FVector(15.0));
			StartSwing(Hero, 0.0);
			World->Play(0.2, 60.0, [&Goblin](double Time) { Goblin.SetActorLocation(FVector(100.0, 200.0 - 1000.0 * Time, 0.0)); });
			World->TickFor(0.3);
			TestEqual(TEXT("Its hits"), World->TakeHits(Hero), TEXT("Goblin 10"));
		});

		It("hits someone it only just touches, and nobody a centimeter further", [this]()
		{
			// The tip is 150 away, and the blade 5 thick to each side.
			for (const double Gap : { -1.0, 1.0 })
			{
				MakeWorld();
				UModularTestWeaponComponent& Hero = World->AddSwinger();
				World->AddTarget(TEXT("Goblin"), FVector(155.0 + Gap + 20.0, 0.0, 0.0), FVector(20.0));
				TestEqual(FString::Printf(TEXT("Its hits with a gap of %g"), Gap), World->Swing(Hero, 0.0, 0.0), Gap < 0.0 ? TEXT("Goblin 10") : TEXT(""));
			}
		});

		It("can be a single point, such as a fist, which goes around as well at any frame rate", [this]()
		{
			for (const double FrameRate : FModularSwingTestWorld::FrameRates)
			{
				MakeWorld();
				UModularTestWeaponComponent& Hero = World->AddSwinger();
				DeliveryOf(Hero).StartSocket = DeliveryOf(Hero).EndSocket;
				World->AddTarget(TEXT("Near"), World->At(0.0, 100.0), FVector(10.0));

				// At 20 frames a second it's never seen here, and a straight line from frame to frame would pass 16 centimeters in front of this one.
				World->AddTarget(TEXT("Goblin"), FVector(156.0, 0.0, 0.0), FVector(5.0, 3.0, 20.0));
				TestEqual(FString::Printf(TEXT("Its hits at %g frames a second"), FrameRate), World->Swing(Hero, -90.0, 90.0, 0.15, FrameRate), TEXT("Goblin 10"));
			}
		});

		It("hits the same when it's held still and its user turns", [this]()
		{
			for (const double FrameRate : FModularSwingTestWorld::FrameRates)
			{
				MakeWorld();
				UModularTestWeaponComponent& Hero = World->AddSwinger();
				AActor& User = *Hero.GetOwner();
				World->AddTarget(TEXT("Goblin"), World->At(-30.0, 120.0), FVector(15.0));
				World->AddTarget(TEXT("Rat"), FVector(156.0, 0.0, 0.0), FVector(5.0, 3.0, 20.0));
				World->AddTarget(TEXT("Troll"), World->At(45.0, 120.0), FVector(15.0));
				User.SetActorRotation(FRotator(0.0, -90.0, 0.0));
				StartSwing(Hero, 0.0);
				World->Play(0.15, FrameRate, [&User](double Time) { User.SetActorRotation(FRotator(0.0, FMath::Lerp(-90.0, 90.0, Time / 0.15), 0.0)); });
				TestEqual(FString::Printf(TEXT("Its hits at %g frames a second"), FrameRate), World->TakeHits(Hero), TEXT("Goblin 10, Rat 10, Troll 10"));
			}
		});

		It("reaches as far as it gets when it grows, such as a whip", [this]()
		{
			UModularTestWeaponComponent& Hero = World->AddSwinger();
			UModularTestMesh& Blade = World->GetBlade(Hero);
			World->AddTarget(TEXT("Goblin"), FVector(240.0, 0.0, 0.0), FVector(5.0));
			World->AddTarget(TEXT("Troll"), FVector(270.0, 0.0, 0.0), FVector(5.0));

			// It's 10 long, and 200 in the next frame.
			Blade.Sockets.Add(TEXT("BladeEnd"), FTransform(FVector(60.0, 0.0, 0.0)));
			StartSwing(Hero, 0.0);
			Blade.Sockets.Add(TEXT("BladeEnd"), FTransform(FVector(250.0, 0.0, 0.0)));
			World->Tick();
			TestEqual(TEXT("Its hits"), World->TakeHits(Hero), TEXT("Goblin 10"));
		});

		It("reaches further with a larger Radius, and still hits with one of 0", [this]()
		{
			for (const float Radius : { 0.0f, 5.0f, 20.0f })
			{
				MakeWorld();
				UModularTestWeaponComponent& Hero = World->AddSwinger();
				DeliveryOf(Hero).Radius = Radius;
				World->AddTarget(TEXT("Goblin"), World->At(-45.0, 100.0), FVector(10.0));
				World->AddTarget(TEXT("Troll"), FVector(167.0, 0.0, 0.0), FVector(5.0));
				TestEqual(FString::Printf(TEXT("Its hits with a Radius of %g"), Radius), World->Swing(Hero), Radius == 20.0f ? TEXT("Goblin 10, Troll 10") : TEXT("Goblin 10"));
			}
		});

		It("counts a hit zone, such as a head", [this]()
		{
			UModularTestWeaponComponent& Hero = World->AddSwinger();
			AActor& Ogre = World->AddWall(TEXT("Ogre"), World->At(0.0, 100.0, -100.0), FVector(20.0, 20.0, 50.0));
			World->AddPart(Ogre, TEXT("Head"), FVector(0.0, 0.0, 100.0), FVector(10.0));
			World->AddReceiver(Ogre, { World->MakeZone(Zone_Head, 2.0f, {}, { TEXT("Head") }) });
			TestEqual(TEXT("Its hits"), World->Swing(Hero), TEXT("Ogre 20"));
		});

		It("does as much By Distance as the place is away from the user's eyes, and plays its Hit cue there", [this]()
		{
			UModularTestWeaponComponent& Hero = World->AddSwinger();
			UModularWeaponAction_Attack& Attack = World->GetAttack(Hero);
			Attack.Cues.Hit = Cue_Hit;
			Attack.HitEffects[0].Amount = 1000.0f;
			Attack.HitEffects[0].ByDistance = World->MakeFading();
			UModularTestHitReceiver& Goblin = World->AddReceiver(World->AddWall(TEXT("Goblin"), World->At(0.0, 100.0), FVector(10.0)));
			World->Swing(Hero);

			const TArray<FModularTestCue>& Cues = World->GetShooter(Hero).Cues;
			if (TestEqual(TEXT("How often the goblin was hit"), Goblin.Received.Num(), 1) && TestEqual(TEXT("How many cues played"), Cues.Num(), 1))
			{
				const FVector Place = Goblin.Received[0].HitResult.ImpactPoint;
				const FVector FromMiddle = Place - World->At(0.0, 100.0);
				TestEqual(FString::Printf(TEXT("How far %s is from the goblin's middle"), *Place.ToString()), FromMiddle.GetAbsMax(), 10.0, 0.5);
				TestEqual(TEXT("Its damage"), Goblin.Received[0].GetTotal(EModularHitType::Damage), static_cast<float>(1000.0 - FVector::Dist(Place, FVector(0.0, 0.0, 64.0))), 1.0f);
				TestEqual(TEXT("Where the cue plays"), FVector(Cues[0].Parameters.Location), Place, 0.1f);
			}
		});

		It("doesn't mix up two users of the same weapon asset, who can hit each other", [this]()
		{
			const UModularWeaponDefinition& Knife = World->MakeKnife();
			UModularTestWeaponComponent& Hero = World->AddSwinger(Knife);
			UModularTestWeaponComponent& Rival = World->AddSwinger(Knife, TEXT("Rival"), FVector(150.0, 0.0, 0.0));
			World->AddTarget(TEXT("Goblin"), World->At(-60.0, 100.0), FVector(10.0));
			World->AddTarget(TEXT("Troll"), FVector(150.0, 0.0, 0.0) + World->At(100.0, 140.0), FVector(10.0));

			StartSwing(Hero, -90.0);
			StartSwing(Rival, 90.0);
			World->Play(0.2, 60.0, [this, &Hero, &Rival](double Time)
			{
				World->Point(World->GetBlade(Hero), FMath::Lerp(-90.0, 30.0, Time / 0.2));
				World->Point(World->GetBlade(Rival), FMath::Lerp(90.0, 210.0, Time / 0.2));
			});
			World->TickFor(0.3);
			TestEqual(TEXT("The hits of the one"), World->TakeHits(Hero), TEXT("Goblin 10, Rival 10"));
			TestEqual(TEXT("The hits of the other"), World->TakeHits(Rival), TEXT("Troll 10, Hero 10"));
		});

		It("hits someone once, also when a rounding error puts it a moment before its start", [this]()
		{
			// Its user stands still in the first frame, such as in a hit stop. How their clock rounds depends on the time, so there are several.
			for (int32 Clock = 0; Clock < 12; ++Clock)
			{
				MakeWorld();
				UModularTestWeaponComponent& Hero = World->AddSwinger();
				AActor& User = *Hero.GetOwner();
				World->AddTarget(TEXT("Goblin"), World->At(0.0, 100.0), FVector(15.0));
				User.CustomTimeDilation = 0.9f + 0.007f * Clock;
				World->TickFor(1.8, 0.1f);
				World->Tick(1.0f / 144.0f);
				User.CustomTimeDilation = 0.0f;
				StartSwing(Hero, 0.0);
				World->Tick();
				User.CustomTimeDilation = 1.0f;
				World->TickFor(0.5);
				TestEqual(FString::Printf(TEXT("Its hits by clock %d"), Clock), World->TakeHits(Hero), TEXT("Goblin 10"));
			}
		});

		It("hits nobody with an empty socket, and says so once", [this]()
		{
			AddExpectedMessagePlain(TEXT("an empty Start Socket or End Socket"), ELogVerbosity::Warning, EAutomationExpectedMessageFlags::Contains, 1);
			UModularTestWeaponComponent& Hero = World->AddSwinger();
			DeliveryOf(Hero).StartSocket = NAME_None;
			DeliveryOf(Hero).EndSocket = NAME_None;
			World->AddTarget(TEXT("Goblin"), World->At(0.0, 100.0), FVector(15.0));
			TestEqual(TEXT("The hits of the first swing"), World->Swing(Hero), TEXT(""));
			TestEqual(TEXT("The hits of the second swing"), World->Swing(Hero), TEXT(""));
		});

		It("hits nobody when nothing has its socket, and says so once", [this]()
		{
			AddExpectedMessagePlain(TEXT("TipOfTheBlade"), ELogVerbosity::Warning, EAutomationExpectedMessageFlags::Contains, 1);
			UModularTestWeaponComponent& Hero = World->AddSwinger();
			DeliveryOf(Hero).EndSocket = TEXT("TipOfTheBlade");
			World->AddTarget(TEXT("Goblin"), World->At(0.0, 100.0), FVector(15.0));
			TestEqual(TEXT("The hits of the first swing"), World->Swing(Hero), TEXT(""));
			TestEqual(TEXT("The hits of the second swing"), World->Swing(Hero), TEXT(""));
		});
	});

	Describe("A wall", [this]()
	{
		It("protects someone behind it, though the blade reaches through", [this]()
		{
			for (const double FrameRate : FModularSwingTestWorld::FrameRates)
			{
				MakeWorld();
				UModularTestWeaponComponent& Hero = World->AddSwinger();

				// The blade's middle is in front of the wall, and only its tip gets behind it.
				World->AddWall(TEXT("Wall"), FVector(120.0, 0.0, 64.0), FVector(2.0, 60.0, 100.0));
				World->AddTarget(TEXT("Goblin"), FVector(145.0, 0.0, 0.0), FVector(20.0, 20.0, 50.0));
				World->AddTarget(TEXT("Troll"), World->At(70.0, 120.0), FVector(10.0));
				TestEqual(FString::Printf(TEXT("Its hits at %g frames a second"), FrameRate), World->Swing(Hero, -90.0, 90.0, 0.2, FrameRate), TEXT("Troll 10"));
				TestEqual(FString::Printf(TEXT("Its hits at %g frames a second when it's in them from the start"), FrameRate), World->Swing(Hero, 0.0, 0.0, 0.2, FrameRate), TEXT(""));
			}
		});

		It("protects them only until the blade touches them past its edge", [this]()
		{
			for (const double FrameRate : FModularSwingTestWorld::FrameRates)
			{
				// The wall ends straight ahead, and they stand half behind it. The blade comes from its side.
				MakeWorld();
				UModularTestWeaponComponent& Hero = World->AddSwinger();
				World->GetAttack(Hero).Cues.Hit = Cue_Hit;
				World->AddWall(TEXT("Wall"), FVector(100.0, -50.0, 64.0), FVector(2.0, 50.0, 100.0));
				World->AddTarget(TEXT("Goblin"), FVector(130.0, 0.0, 0.0), FVector(10.0, 40.0, 50.0));
				TestEqual(FString::Printf(TEXT("Its hits at %g frames a second"), FrameRate), World->Swing(Hero, -90.0, 90.0, 0.2, FrameRate), TEXT("Goblin 10"));

				const TArray<FModularTestCue>& Cues = World->GetShooter(Hero).Cues;
				if (TestEqual(TEXT("How many cues played, the wall's and theirs"), Cues.Num(), 2))
				{
					TestTrue(FString::Printf(TEXT("It hits them at %s, which their eyes see"), *Cues[1].Parameters.Location.ToString()), Cues[1].Parameters.Location.Y > -1.0);
				}
			}
		});

		It("is the only thing that protects, and not someone else in front of them", [this]()
		{
			UModularTestWeaponComponent& Hero = World->AddSwinger();
			World->AddTarget(TEXT("Troll"), FVector(100.0, 0.0, 0.0), FVector(10.0, 20.0, 90.0));
			World->AddTarget(TEXT("Goblin"), FVector(130.0, 0.0, 0.0), FVector(10.0, 20.0, 50.0));
			TestEqual(TEXT("Its hits"), World->Swing(Hero), TEXT("Troll 10, Goblin 10"));
		});

		It("only protects from a trap when it's between them and the blade as that comes to them", [this]()
		{
			// A blade across the way slides ahead by 2 meters in a frame. A trap has no eyes, so its blade is what sees.
			UModularTestWeaponComponent& Trap = World->AddUser({ World->MakeStart(World->MakeKnife()) });
			UModularTestMesh& Blade = World->AddBlade(*Trap.GetOwner());
			const auto Slide = [&Blade](double Ahead)
			{
				Blade.Sockets.Add(TEXT("BladeStart"), FTransform(FVector(Ahead, -50.0, 0.0)));
				Blade.Sockets.Add(TEXT("BladeEnd"), FTransform(FVector(Ahead, 50.0, 0.0)));
			};

			// It comes to the goblin first and to the fence after that. The rail is between its Start Socket and the rat all the way.
			World->AddTarget(TEXT("Goblin"), FVector(100.0, 0.0, 0.0), FVector(10.0));
			World->AddWall(TEXT("Fence"), FVector(180.0, -40.0, 0.0), FVector(2.0, 30.0, 50.0));
			World->AddWall(TEXT("Rail"), FVector(150.0, 20.0, 0.0), FVector(100.0, 2.0, 50.0));
			World->AddTarget(TEXT("Rat"), FVector(200.0, 40.0, 0.0), FVector(5.0));
			Slide(60.0);
			TestTrue(TEXT("The attack starts"), Trap.StartAction(ModularWeaponsTags::Weapon_Action_Attack));
			Slide(260.0);
			World->Tick();
			TestEqual(TEXT("Its hits"), World->TakeHits(Trap), TEXT("Goblin 10"));
		});
	});

	Describe("In the middle of a swing", [this]()
	{
		It("a change of the damage counts from then on", [this]()
		{
			UModularTestWeaponComponent& Hero = World->AddSwinger();
			UModularTestMesh& Blade = World->GetBlade(Hero);
			World->AddTarget(TEXT("Goblin"), World->At(-45.0, 100.0), FVector(10.0));
			World->AddTarget(TEXT("Troll"), World->At(45.0, 100.0), FVector(10.0));
			StartSwing(Hero, -90.0);
			World->Turn(Blade, -90.0, 0.0, 0.1);
			World->GetAttack(Hero).HitEffects[0].Amount = 25.0f;
			World->Turn(Blade, 0.0, 90.0, 0.1);
			TestEqual(TEXT("Its hits"), World->TakeHits(Hero), TEXT("Goblin 10, Troll 25"));
		});

		It("a change of its Radius counts from then on", [this]()
		{
			UModularWeaponDefinition& Knife = World->MakeKnife();
			World->AddStat(Knife, ModularWeaponTestTags::Stat_Damage, 5.0f);
			UModularTestWeaponComponent& Hero = World->AddSwinger(Knife);
			UModularTestMesh& Blade = World->GetBlade(Hero);
			DeliveryOf(Hero).Radius = World->MakeNumber(1.0f, ModularWeaponTestTags::Stat_Damage);
			World->AddTarget(TEXT("Goblin"), World->At(-45.0, 170.0), FVector(5.0));
			World->AddTarget(TEXT("Troll"), World->At(45.0, 170.0), FVector(5.0));
			StartSwing(Hero, -90.0);
			World->Turn(Blade, -90.0, 0.0, 0.1);
			Knife.Stats[0].Number = 20.0f;
			World->Turn(Blade, 0.0, 90.0, 0.1);
			TestEqual(TEXT("Its hits"), World->TakeHits(Hero), TEXT("Troll 10"));
		});

		It("a user who is slowed down swings that much longer, such as for a moment with each hit", [this]()
		{
			for (const bool bTooLate : { false, true })
			{
				MakeWorld();
				UModularTestWeaponComponent& Hero = World->AddSwinger();
				AActor& User = *Hero.GetOwner();
				AActor& Goblin = World->AddTarget(TEXT("Goblin"), FVector(1000.0, 0.0, 0.0), FVector(15.0));

				// For them, half a second is only 0.05. So of the 0.4 seconds that it can hit, 0.25 are left.
				StartSwing(Hero, 0.0);
				World->TickFor(0.1);
				User.CustomTimeDilation = 0.1f;
				World->TickFor(0.5);
				User.CustomTimeDilation = 1.0f;
				World->TickFor(bTooLate ? 0.3 : 0.2);
				Goblin.SetActorLocation(World->At(0.0, 100.0));
				World->TickFor(0.2);
				TestEqual(bTooLate ? TEXT("Its hits after it's over") : TEXT("Its hits just before it's over"), World->TakeHits(Hero), bTooLate ? TEXT("") : TEXT("Goblin 10"));
			}
		});

		It("letting go of its input doesn't cut it short", [this]()
		{
			UModularTestWeaponComponent& Hero = World->AddSwinger();
			World->AddTarget(TEXT("Goblin"), World->At(0.0, 100.0), FVector(10.0));
			StartSwing(Hero, -90.0);
			Hero.StopAction(ModularWeaponsTags::Weapon_Action_Attack);
			World->Turn(World->GetBlade(Hero), -90.0, 90.0, 0.2);
			TestEqual(TEXT("Its hits"), World->TakeHits(Hero), TEXT("Goblin 10"));
		});

		It("whatever cuts it short, it hits nobody any more, also from inside a hit", [this]()
		{
			struct FWay
			{
				const TCHAR* Name;
				void (*Cut)(UModularTestWeaponComponent& Hero);
			};
			const FWay Ways[] =
			{
				{ TEXT("Cancel Action"), [](UModularTestWeaponComponent& Hero) { Hero.CancelAction(ModularWeaponsTags::Weapon_Action_Attack); } },
				{ TEXT("Put Away Weapon"), [](UModularTestWeaponComponent& Hero) { Hero.PutAwayWeapon(); } },
				{ TEXT("Unequip Weapon"), [](UModularTestWeaponComponent& Hero) { Hero.UnequipWeapon(Hero.GetDrawnWeapon()); } },
				{ TEXT("destroying its user"), [](UModularTestWeaponComponent& Hero) { Hero.GetOwner()->Destroy(); } },
			};
			for (const FWay& Way : Ways)
			{
				for (const bool bInsideHit : { false, true })
				{
					MakeWorld();
					UModularTestWeaponComponent& Hero = World->AddSwinger();
					UModularTestMesh& Blade = World->GetBlade(Hero);

					// The blade is in the first two from the start, so both come at the same moment.
					UModularTestHitReceiver& Goblin = World->AddReceiver(World->AddWall(TEXT("Goblin"), World->At(-90.0, 80.0), FVector(10.0)));
					UModularTestHitReceiver& Imp = World->AddReceiver(World->AddWall(TEXT("Imp"), World->At(-90.0, 130.0), FVector(10.0)));
					UModularTestHitReceiver& Troll = World->AddReceiver(World->AddWall(TEXT("Troll"), World->At(0.0, 110.0), FVector(10.0)));
					UModularTestHitReceiver& Ogre = World->AddReceiver(World->AddWall(TEXT("Ogre"), World->At(60.0, 110.0), FVector(10.0)));
					if (bInsideHit)
					{
						Goblin.React = [&Way, &Hero](const FModularHit&) { Way.Cut(Hero); };
					}

					StartSwing(Hero, -90.0);
					World->Turn(Blade, -90.0, -30.0, 0.1);
					if (!bInsideHit)
					{
						Way.Cut(Hero);
					}
					World->Turn(Blade, -30.0, 90.0, 0.2);
					World->TickFor(0.2);
					TestEqual(FString::Printf(TEXT("How often the four are hit with %s%s"), Way.Name, bInsideHit ? TEXT(" inside the first hit") : TEXT("")),
						FString::Printf(TEXT("%d, %d, %d, %d"), Goblin.Received.Num(), Imp.Received.Num(), Troll.Received.Num(), Ogre.Received.Num()), bInsideHit ? TEXT("1, 0, 0, 0") : TEXT("1, 1, 0, 0"));
				}
			}
		});

		It("the next one ends it, and can hit everyone again", [this]()
		{
			UModularTestWeaponComponent& Hero = World->AddSwinger();
			UModularTestMesh& Blade = World->GetBlade(Hero);
			World->GetAttack(Hero).Trigger->TimeBetweenAttacks = 0.2f;
			World->AddTarget(TEXT("Goblin"), World->At(-45.0, 100.0), FVector(10.0));
			World->AddTarget(TEXT("Troll"), World->At(45.0, 100.0), FVector(10.0));

			// The troll is only on the second half of the way, which neither of the two gets to.
			for (int32 Attack = 0; Attack < 2; ++Attack)
			{
				StartSwing(Hero, -90.0);
				World->Turn(Blade, -90.0, 0.0, 0.2);
			}
			TestEqual(TEXT("Its hits"), World->TakeHits(Hero), TEXT("Goblin 10, Goblin 10"));
		});

		It("another attack that waited for its turn doesn't take its last frame", [this]()
		{
			UModularWeaponDefinition& Knife = World->MakeKnife();
			World->AddAttack<UModularWeaponDelivery_Swing>(Knife);
			UModularWeaponAction_Attack& Light = *CastChecked<UModularWeaponAction_Attack>(Knife.Actions[0]);
			UModularWeaponAction_Attack& Heavy = *CastChecked<UModularWeaponAction_Attack>(Knife.Actions[1]);
			Light.Trigger->TimeBetweenAttacks = 0.2f;
			Heavy.Tag = ModularWeaponTestTags::Action_Heavy;
			Heavy.Trigger = &World->MakePart<UModularWeaponTrigger_Press>(Heavy);
			Heavy.HitEffects[0].Amount = 25.0f;
			Heavy.Animation.Time = 0.4f;
			UModularTestWeaponComponent& Hero = World->AddSwinger(Knife);
			UModularTestMesh& Blade = World->GetBlade(Hero);
			World->AddTarget(TEXT("Goblin"), World->At(-45.0, 100.0), FVector(10.0));
			World->AddTarget(TEXT("Troll"), World->At(45.0, 100.0), FVector(10.0));

			// The blade gets to the goblin in the frame in which the heavy one takes over.
			StartSwing(Hero, -90.0);
			World->TickFor(0.1, 0.05f);
			TestTrue(TEXT("The heavy attack waits"), Hero.StartAction(ModularWeaponTestTags::Action_Heavy));
			World->TickFor(0.05, 0.05f);
			World->Turn(Blade, -90.0, 0.0, 0.05, 20.0);
			World->Turn(Blade, 0.0, 90.0, 0.2, 20.0);
			TestEqual(TEXT("The hits of the two"), World->TakeHits(Hero), TEXT("Goblin 10, Troll 25"));
		});

		It("the mesh with its sockets can go, and nobody is hit after that", [this]()
		{
			UModularTestWeaponComponent& Hero = World->AddSwinger();
			UModularTestMesh& Blade = World->GetBlade(Hero);
			World->AddTarget(TEXT("Goblin"), World->At(-60.0, 110.0), FVector(10.0));
			World->AddTarget(TEXT("Troll"), World->At(0.0, 110.0), FVector(10.0));
			AActor& Imp = World->AddTarget(TEXT("Imp"), World->At(180.0, 110.0), FVector(10.0));
			StartSwing(Hero, -90.0);
			World->Turn(Blade, -90.0, -30.0, 0.1);
			Blade.DestroyComponent();

			// Someone walks to where the blade was last.
			Imp.SetActorLocation(World->At(-30.0, 110.0));
			World->TickFor(0.5);
			TestEqual(TEXT("Its hits"), World->TakeHits(Hero), TEXT("Goblin 10"));
		});

		It("another mesh with these sockets can take over, and nobody between the two is hit", [this]()
		{
			UModularTestWeaponComponent& Hero = World->AddSwinger();
			UModularTestMesh& Blade = World->GetBlade(Hero);
			World->AddTarget(TEXT("Goblin"), World->At(0.0, 110.0), FVector(10.0));
			World->AddTarget(TEXT("Troll"), World->At(75.0, 110.0), FVector(10.0));
			StartSwing(Hero, -90.0);
			World->Turn(Blade, -90.0, -60.0, 0.1);
			Blade.DestroyComponent();
			UModularTestMesh& Other = World->AddBlade(*Hero.GetOwner());
			World->Turn(Other, 60.0, 90.0, 0.1);
			TestEqual(TEXT("Its hits"), World->TakeHits(Hero), TEXT("Troll 10"));
		});
	});

	Describe("A blade that wears down", [this]()
	{
		It("does so once for each target, and not for walls", [this]()
		{
			UModularTestWeaponComponent& Hero = AddWearingKnife(10.0f);
			World->AddTarget(TEXT("Goblin"), World->At(-60.0, 110.0), FVector(10.0));
			World->AddWall(TEXT("Post"), World->At(0.0, 110.0), FVector(10.0));
			World->AddTarget(TEXT("Troll"), World->At(60.0, 110.0), FVector(10.0));
			TestEqual(TEXT("Its hits"), World->Swing(Hero), TEXT("Goblin 10, Troll 10"));
			TestEqual(TEXT("What's left of it"), World->GetWeapon(Hero).GetWeaponValue(ModularWeaponTestTags::Rounds), 8.0f);
		});

		It("still hits everyone in the swing it breaks in, and is gone after that", [this]()
		{
			UModularTestWeaponComponent& Hero = AddWearingKnife(1.0f);
			World->AddTarget(TEXT("Goblin"), World->At(-60.0, 110.0), FVector(10.0));
			World->AddTarget(TEXT("Troll"), World->At(0.0, 110.0), FVector(10.0));
			World->AddTarget(TEXT("Ogre"), World->At(60.0, 110.0), FVector(10.0));
			TestEqual(TEXT("Its hits"), World->Swing(Hero), TEXT("Goblin 10, Troll 10, Ogre 10"));
			TestEqual(TEXT("How many weapons are left"), Hero.GetWeapons().Num(), 0);
		});
	});

	Describe("The Weapon Swing task", [this]()
	{
		It("tells of everyone once and of walls too, in order, at any frame rate", [this]()
		{
			for (const double FrameRate : FModularSwingTestWorld::FrameRates)
			{
				MakeWorld();
				UModularTestWeaponComponent& Hero = AddAbilityUser();
				World->SetTeam(World->GetShooter(Hero), 1);
				World->AddTarget(TEXT("Goblin"), World->At(-60.0, 110.0), FVector(10.0));
				World->AddTarget(TEXT("Rat"), FVector(156.0, 0.0, 0.0), FVector(5.0, 3.0, 20.0));
				World->AddWall(TEXT("Post"), World->At(-25.0, 110.0), FVector(10.0));
				World->AddFighter(TEXT("Friend"), World->At(60.0, 130.0), 1);

				StartSwing(Hero, -90.0);
				World->Turn(World->GetBlade(Hero), -90.0, 90.0, 0.15, FrameRate);
				World->Turn(World->GetBlade(Hero), 90.0, -90.0, 0.15, FrameRate);
				TestEqual(FString::Printf(TEXT("What it hit at %g frames a second"), FrameRate), AbilityOf(Hero).TakeHits(), TEXT("Goblin, Post, Rat, Friend"));
				TestEqual(TEXT("What On Hit told, as it does nothing to them by itself"), World->TakeHits(Hero), TEXT(""));
			}
		});

		It("ends with its ability, also inside On Hit", [this]()
		{
			for (const bool bInsideHit : { false, true })
			{
				// Two of them at the same moment, so the second one would be next in line.
				MakeWorld();
				UModularTestWeaponComponent& Hero = AddAbilityUser();
				AbilityOf(Hero).bEndsWithHit = bInsideHit;
				World->AddTarget(TEXT("Near"), World->At(0.0, 80.0), FVector(10.0));
				World->AddTarget(TEXT("Far"), World->At(0.0, 130.0), FVector(10.0));
				World->AddTarget(TEXT("Troll"), World->At(60.0, 110.0), FVector(10.0));
				StartSwing(Hero, 0.0);
				World->Tick();
				if (!bInsideHit)
				{
					AbilityOf(Hero).End();
				}
				World->Turn(World->GetBlade(Hero), 0.0, 90.0, 0.2);
				TestEqual(bInsideHit ? TEXT("What it hit when it ends inside On Hit") : TEXT("What it hit when it ends later"), AbilityOf(Hero).TakeHits(), bInsideHit ? TEXT("Near") : TEXT("Near, Far"));
			}
		});

		It("counts the blade's way since the last frame when it's ended by End Task, and not when its ability ends", [this]()
		{
			struct FCase
			{
				const TCHAR* Name;
				bool bEndsAbility;
				bool bEndsWithHit;
				const TCHAR* Hits;
			};
			const FCase Cases[] =
			{
				{ TEXT("End Task"), false, false, TEXT("Near, Far") },
				{ TEXT("End Task, and End Ability in the first On Hit of that"), false, true, TEXT("Near") },
				{ TEXT("End Ability"), true, false, TEXT("") },
			};
			for (const FCase& Case : Cases)
			{
				MakeWorld();
				UModularTestWeaponComponent& Hero = AddAbilityUser();
				UModularTestMesh& Blade = World->GetBlade(Hero);
				AbilityOf(Hero).bEndsWithHit = Case.bEndsWithHit;
				World->AddTarget(TEXT("Near"), World->At(90.0, 80.0), FVector(10.0));
				World->AddTarget(TEXT("Far"), World->At(90.0, 130.0), FVector(10.0));
				World->AddTarget(TEXT("Troll"), World->At(-60.0, 110.0), FVector(10.0));
				StartSwing(Hero, 0.0);
				World->Tick();
				World->Point(Blade, 90.0);
				if (Case.bEndsAbility)
				{
					AbilityOf(Hero).End();
				}
				else
				{
					AbilityOf(Hero).EndSwing();
				}
				World->Turn(Blade, 90.0, -90.0, 0.2);
				TestEqual(FString::Printf(TEXT("What it hit with %s"), Case.Name), AbilityOf(Hero).TakeHits(), Case.Hits);
			}
		});

		It("ends when its weapon is taken away", [this]()
		{
			UModularTestWeaponComponent& Hero = AddAbilityUser();
			UModularTestMesh& Blade = World->GetBlade(Hero);
			const TWeakObjectPtr<UModularTestAbility_Swing> Ability = &AbilityOf(Hero);
			World->AddTarget(TEXT("Goblin"), World->At(-45.0, 110.0), FVector(10.0));
			World->AddTarget(TEXT("Troll"), World->At(45.0, 110.0), FVector(10.0));
			StartSwing(Hero, -90.0);
			World->Turn(Blade, -90.0, 0.0, 0.1);
			TestEqual(TEXT("What it hit until then"), Ability->TakeHits(), TEXT("Goblin"));
			Hero.UnequipWeapon(Hero.GetDrawnWeapon());
			World->Turn(Blade, 0.0, 90.0, 0.1);

			// The ability went with it, but its memory is still there.
			UModularTestAbility_Swing* Gone = Ability.Get(true);
			TestEqual(TEXT("What it hit after that"), Gone ? Gone->TakeHits() : FString(), TEXT(""));
		});

		It("does nothing without a weapon, and says so", [this]()
		{
			AddExpectedMessagePlain(TEXT("Weapon Swing has no Weapon"), ELogVerbosity::Warning, EAutomationExpectedMessageFlags::Contains, 1);
			UAbilitySystemComponent& AbilitySystem = World->GetAbilitySystem(World->AddCharacter(FVector::ZeroVector));
			AbilitySystem.GiveAbility(FGameplayAbilitySpec(UModularTestAbility_Swing::StaticClass()));
			TestTrue(TEXT("The ability starts"), AbilitySystem.TryActivateAbilityByClass(UModularTestAbility_Swing::StaticClass()));
			World->TickFor(0.1);
		});
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS
