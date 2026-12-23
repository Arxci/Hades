#include "Projectiles/ModularProjectile.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Engine/World.h"
#include "GameFramework/Controller.h"
#include "Misc/AutomationTest.h"
#include "Perception/AIPerceptionComponent.h"
#include "Perception/AISense_Hearing.h"

#include "Actions/ModularWeaponAction.h"
#include "ModularProjectileTestWorld.h"
#include "ModularWeapon.h"
#include "ModularWeaponPartTestTypes.h"
#include "ModularWeaponsTags.h"
#include "Parts/ModularWeaponCost.h"
#include "Parts/ModularWeaponDelivery.h"

BEGIN_DEFINE_SPEC(FModularExplosionSpec, "ModularWeapons.Explosion", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
	TUniquePtr<FModularProjectileTestWorld> World;

	/** A new world, for the next case of a test that has several. */
	void MakeWorld();

	/** Projectiles that do this when they hit, and explode with a radius of 300. */
	static FModularTestProjectileSettings MakeSettings(EModularProjectileImpact WhenItHits);

	/** Adds someone whose projectiles do 1000 less the distance in centimeters, so a test reads how far someone was from the blast. */
	UModularTestWeaponComponent& AddMeasuringLauncher();

	/** Adds a wall whose near side is 1000 away. */
	AActor& AddWallAhead();

	/** Adds a mine that lies in front of the middle, set by someone on team 1. It goes off when an enemy comes within 200, a second after it was set. */
	AModularTestProjectile& AddMine(const TArray<FModularHitEffect>& HitEffects, bool bBlockedByWalls = true);

	/** The seconds from a moment until the one explosion since then. Fails without one, or with several. */
	double GetSecondsUntilExplosion(double Start);

	/** Who set the last mine. */
	AModularTestShooter* Setter = nullptr;
END_DEFINE_SPEC(FModularExplosionSpec)

void FModularExplosionSpec::MakeWorld()
{
	World.Reset();
	World = MakeUnique<FModularProjectileTestWorld>(*this);
}

FModularTestProjectileSettings FModularExplosionSpec::MakeSettings(EModularProjectileImpact WhenItHits)
{
	FModularTestProjectileSettings Settings;
	Settings.WhenItHits = WhenItHits;
	Settings.Explosion.Radius = 300.0f;
	return Settings;
}

UModularTestWeaponComponent& FModularExplosionSpec::AddMeasuringLauncher()
{
	UModularTestWeaponComponent& Hero = World->AddLauncher();
	FModularWeaponHitEffect& HitEffect = World->GetAttack(Hero).HitEffects[0];
	HitEffect.Amount = 1000.0f;
	HitEffect.ByDistance = World->MakeFading();
	return Hero;
}

AActor& FModularExplosionSpec::AddWallAhead()
{
	return World->AddWall(TEXT("Wall"), FVector(1010.0, 0.0, 64.0), FVector(10.0, 500.0, 500.0));
}

AModularTestProjectile& FModularExplosionSpec::AddMine(const TArray<FModularHitEffect>& HitEffects, bool bBlockedByWalls)
{
	FModularTestProjectileSettings Settings = MakeSettings(EModularProjectileImpact::Bounce);
	Settings.InitialSpeed = 0.0f;
	Settings.Explosion.WhenNear = 200.0f;
	Settings.Explosion.ArmingTime = 1.0f;
	Settings.Explosion.bBlockedByWalls = bBlockedByWalls;
	Settings.OwnHitEffects = HitEffects;
	World->SetProjectiles(Settings);
	Setter = &World->AddFighter(TEXT("Setter"), FVector(0.0, 5000.0, 64.0), 1);
	return World->Spawn(World->Eyes, FRotator::ZeroRotator, nullptr, Setter);
}

double FModularExplosionSpec::GetSecondsUntilExplosion(double Start)
{
	TOptional<double> Time;
	for (const FModularTestProjectileEvent& Event : World->TakeTold())
	{
		if (!Event.HitResult)
		{
			TestFalse(TEXT("It explodes twice"), Time.IsSet());
			Time = Event.Time;
		}
	}
	TestTrue(TEXT("It explodes"), Time.IsSet());
	return Time.Get(0.0) - Start;
}

void FModularExplosionSpec::Define()
{
	BeforeEach([this]()
	{
		MakeWorld();
	});

	AfterEach([this]()
	{
		World.Reset();
	});

	Describe("A blast", [this]()
	{
		It("comes after On Impact and before On Exploded, and the projectile is gone", [this]()
		{
			TArray<FString> Order;
			FModularTestProjectileSettings Settings = MakeSettings(EModularProjectileImpact::Explode);
			Settings.OnImpact = [&Order](AModularTestProjectile&, const FHitResult&) { Order.Add(TEXT("On Impact")); };
			Settings.OnExploded = [&Order](AModularTestProjectile&) { Order.Add(TEXT("On Exploded")); };
			World->SetProjectiles(Settings);
			UModularTestWeaponComponent& Hero = World->AddLauncher();
			World->AddListener(TEXT("Goblin"), FVector(1000.0, 0.0, 64.0)).React = [&Order](const FModularHit&) { Order.Add(TEXT("hit")); };

			// Whoever it runs into only gets the blast, and not a hit besides.
			TestEqual(TEXT("Its hits"), World->Shoot(Hero), TEXT("Goblin 10"));
			TestEqual(TEXT("What happened"), FString::Join(Order, TEXT(", ")), TEXT("On Impact, hit, On Exploded"));
			TestEqual(TEXT("How many are left"), World->CountProjectiles(), 0);
		});

		It("is only at the last one of Max Targets, and goes through the others without hurting them", [this]()
		{
			FModularTestProjectileSettings Settings = MakeSettings(EModularProjectileImpact::Explode);
			Settings.MaxTargets = 2;
			World->SetProjectiles(Settings);
			UModularTestWeaponComponent& Hero = World->AddLauncher();
			World->AddTarget(TEXT("Goblin"), FVector(500.0, 0.0, 64.0));
			World->AddTarget(TEXT("Troll"), FVector(1000.0, 0.0, 64.0));
			TestEqual(TEXT("Its hits"), World->Shoot(Hero), TEXT("Troll 10"));
			TestEqual(TEXT("What it told"), World->TakeEvents(), TEXT("Goblin at 450, Troll at 950, explodes at 940"));
		});

		It("tells the attack's costs of everyone it reaches, such as for wear", [this]()
		{
			World->SetProjectiles(MakeSettings(EModularProjectileImpact::Explode));
			UModularWeaponDefinition& Launcher = World->MakeLauncher(TEXT("Launcher"));
			UModularWeaponAction_Attack& Attack = *CastChecked<UModularWeaponAction_Attack>(Launcher.Actions[0]);
			Attack.Costs.Add(&World->MakePart<UModularTestCost_Jam>(Attack));
			UModularTestWeaponComponent& Hero = World->AddLauncher(Launcher);
			AddWallAhead();
			World->AddTarget(TEXT("Goblin"), FVector(940.0, 200.0, 64.0));
			World->AddTarget(TEXT("Troll"), FVector(940.0, -200.0, 64.0));
			World->Shoot(Hero);
			TestEqual(TEXT("How many hits the cost heard of"), CastChecked<UModularTestCost_Jam>(World->GetAttack(Hero).Costs[0])->Hits, 2);
		});

		It("reaches the others when the projectile, its user or one of them is gone in the middle of it", [this]()
		{
			const TCHAR* const Cases[] = { TEXT("the projectile"), TEXT("its user"), TEXT("one of them") };
			for (int32 Case = 0; Case < UE_ARRAY_COUNT(Cases); ++Case)
			{
				MakeWorld();
				World->SetProjectiles(MakeSettings(EModularProjectileImpact::Stick));
				UModularTestWeaponComponent& Hero = World->AddLauncher();
				AActor* const User = Hero.GetOwner();
				AddWallAhead();
				AModularTestProjectile* const Charge = &World->Launch(Hero);
				World->TickFor(1.0);

				// Whoever is hit first removes the projectile, its user, or someone who isn't hit yet.
				TArray<AActor*> Goblins;
				int32 Hits = 0;
				for (const double Side : { -150.0, 0.0, 150.0 })
				{
					UModularTestHitReceiver& Receiver = World->AddListener(*FString::Printf(TEXT("Goblin%d"), Goblins.Num()), FVector(900.0, Side, 64.0));
					AActor* const Goblin = Receiver.GetOwner();
					Goblins.Add(Goblin);
					Receiver.React = [Case, User, Charge, Goblin, &Goblins, &Hits](const FModularHit&)
					{
						++Hits;
						if (Hits == 1)
						{
							AActor* const Doomed[] = { Charge, User, Goblins[Goblin == Goblins[0] ? 1 : 0] };
							Doomed[Case]->Destroy();
						}
					};
				}
				Charge->Explode();
				TestEqual(FString::Printf(TEXT("How many it reaches when %s is gone"), Cases[Case]), Hits, Case == 2 ? 2 : 3);
				World->TickFor(0.1);
				TestEqual(TEXT("How many projectiles are left"), World->CountProjectiles(), 0);
			}
		});

		It("reaches everyone in its Radius once, by how far they are from 10 in front of the wall it's at", [this]()
		{
			World->SetProjectiles(MakeSettings(EModularProjectileImpact::Explode));
			UModularTestWeaponComponent& Hero = AddMeasuringLauncher();
			AddWallAhead();
			World->AddTarget(TEXT("Goblin"), FVector(940.0, 200.0, 64.0));
			World->AddTarget(TEXT("Troll"), FVector(940.0, -300.0, 64.0));
			World->AddTarget(TEXT("Ogre"), FVector(940.0, 400.0, 64.0));
			TestEqual(TEXT("Its hits, with 1000 less the distance"), World->Shoot(Hero), TEXT("Goblin 850, Troll 750"));
		});

		It("starts where the projectile is when that's in the air", [this]()
		{
			FModularTestProjectileSettings Settings = MakeSettings(EModularProjectileImpact::Explode);
			Settings.Explosion.AfterSeconds = 0.5f;
			World->SetProjectiles(Settings);
			UModularTestWeaponComponent& Hero = AddMeasuringLauncher();
			World->AddTarget(TEXT("Goblin"), FVector(1000.0, 200.0, 64.0));
			TestEqual(TEXT("Its hits, with 1000 less the distance"), World->Shoot(Hero), TEXT("Goblin 850"));
		});

		It("leaves out whoever is behind a wall only with Blocked By Walls", [this]()
		{
			for (const bool bBlockedByWalls : { true, false })
			{
				MakeWorld();
				FModularTestProjectileSettings Settings = MakeSettings(EModularProjectileImpact::Explode);
				Settings.Explosion.bBlockedByWalls = bBlockedByWalls;
				World->SetProjectiles(Settings);
				UModularTestWeaponComponent& Hero = World->AddLauncher();
				AddWallAhead();
				World->AddTarget(TEXT("Goblin"), FVector(1090.0, 0.0, 64.0));
				World->AddTarget(TEXT("Troll"), FVector(900.0, 200.0, 64.0));
				TestEqual(bBlockedByWalls ? TEXT("With it") : TEXT("Without it"), World->Shoot(Hero), bBlockedByWalls ? TEXT("Troll 10") : TEXT("Goblin 10, Troll 10"));
			}
		});

		It("never reaches through a thin door or a thin floor, however small the projectile is", [this]()
		{
			FModularTestProjectileSettings Settings = MakeSettings(EModularProjectileImpact::Explode);
			Settings.Radius = 2.0f;
			World->SetProjectiles(Settings);
			UModularTestWeaponComponent& Hero = World->AddLauncher();
			World->AddWall(TEXT("Door"), FVector(1002.0, 0.0, 64.0), FVector(2.0, 200.0, 200.0));
			World->AddTarget(TEXT("Behind"), FVector(1055.0, 0.0, 64.0));
			World->AddTarget(TEXT("Before"), FVector(900.0, 150.0, 64.0));
			TestEqual(TEXT("Its hits at a door"), World->Shoot(Hero), TEXT("Before 10"));

			MakeWorld();
			Settings.WhenItHits = EModularProjectileImpact::Bounce;
			Settings.InitialSpeed = 0.0f;
			Settings.Gravity = 1.0f;
			Settings.Explosion.AfterSeconds = 3.0f;
			Settings.OwnHitEffects = { World->MakeDamage(10.0f) };
			World->SetProjectiles(Settings);
			World->AddWall(TEXT("Floor"), FVector(0.0, 0.0, -2.0), FVector(500.0, 500.0, 2.0));
			UModularTestHitReceiver& Below = World->AddListener(TEXT("Below"), FVector(0.0, 0.0, -55.0));
			UModularTestHitReceiver& Above = World->AddListener(TEXT("Above"), FVector(150.0, 0.0, 51.0));
			World->Spawn(FVector(0.0, 0.0, 50.0)).Rename(TEXT("Grenade"));
			World->TickFor(3.5);
			TestEqual(TEXT("What the one below the floor heard of"), World->TakeReceived(Below), TEXT(""));
			TestEqual(TEXT("What the one on the floor heard of"), World->TakeReceived(Above), TEXT("Above 10 by Grenade"));
		});

		It("never reaches through a thin door that it was only placed at", [this]()
		{
			// How far its middle is from the door. It's 5 thick to each side, so it's a little in the door, or a little off it.
			for (const double Distance : { 3.0, 6.0, 14.0 })
			{
				MakeWorld();
				FModularTestProjectileSettings Settings = MakeSettings(EModularProjectileImpact::Bounce);
				Settings.InitialSpeed = 0.0f;
				Settings.OwnHitEffects = { World->MakeDamage(10.0f) };
				World->SetProjectiles(Settings);
				World->AddWall(TEXT("Door"), FVector(2.0, 0.0, 64.0), FVector(2.0, 200.0, 200.0));
				UModularTestHitReceiver& Behind = World->AddListener(TEXT("Behind"), FVector(55.0, 0.0, 64.0));
				UModularTestHitReceiver& Before = World->AddListener(TEXT("Before"), FVector(-100.0, 150.0, 64.0));
				AModularTestProjectile& Charge = World->Spawn(FVector(-Distance, 0.0, 64.0));
				Charge.Rename(TEXT("Charge"));
				World->TickFor(0.5);
				Charge.Explode();
				TestEqual(FString::Printf(TEXT("What the one behind the door heard of with it %g away"), Distance), World->TakeReceived(Behind), TEXT(""));
				TestEqual(FString::Printf(TEXT("What the one before the door heard of with it %g away"), Distance), World->TakeReceived(Before), TEXT("Before 10 by Charge"));
			}
		});

		It("never reaches through the door it sticks in once that is open", [this]()
		{
			World->SetProjectiles(MakeSettings(EModularProjectileImpact::Stick));
			UModularTestWeaponComponent& Hero = World->AddLauncher();
			AActor& Door = World->AddWall(TEXT("Door"), FVector(1002.0, 0.0, 64.0), FVector(2.0, 200.0, 200.0));
			AModularTestProjectile& Charge = World->Launch(Hero);
			World->TickFor(1.0);

			// It turns around its middle, so its near side is the one at the left then.
			Door.SetActorRotation(FRotator(0.0, 90.0, 0.0));
			TestEqual(TEXT("Where the charge is"), Charge.GetActorLocation(), FVector(1002.0, -7.0, 64.0), 1.5f);
			World->AddTarget(TEXT("Right"), FVector(1100.0, 60.0, 64.0));
			World->AddTarget(TEXT("Left"), FVector(900.0, -150.0, 64.0));
			Charge.Explode();
			TestEqual(TEXT("Its hits"), World->TakeHits(Hero), TEXT("Left 10"));
		});

		It("comes when what it sticks in is gone, and an arrow is gone too", [this]()
		{
			for (const bool bHasRadius : { true, false })
			{
				for (const bool bInOnImpact : { true, false })
				{
					MakeWorld();
					FModularTestProjectileSettings Settings = MakeSettings(EModularProjectileImpact::Stick);
					Settings.Explosion.Radius = bHasRadius ? 300.0f : 0.0f;
					if (bInOnImpact)
					{
						Settings.OnImpact = [](AModularTestProjectile&, const FHitResult& HitResult) { HitResult.GetActor()->Destroy(); };
					}
					World->SetProjectiles(Settings);
					UModularTestWeaponComponent& Hero = World->AddLauncher();
					AActor& Crate = World->AddWall(TEXT("Crate"), FVector(1050.0, 0.0, 64.0), FVector(50.0));
					World->AddTarget(TEXT("Goblin"), FVector(900.0, 200.0, 64.0));
					World->Launch(Hero);
					World->TickFor(0.7);
					if (!bInOnImpact)
					{
						TestEqual(TEXT("How many there are while the crate is there"), World->CountProjectiles(), 1);
						Crate.Destroy();
						World->Tick();
					}

					const FString Case = FString::Printf(TEXT(" with a Radius of %g and the crate gone %s"), Settings.Explosion.Radius, bInOnImpact ? TEXT("in On Impact") : TEXT("later"));
					TestEqual(TEXT("Its hits") + Case, World->TakeHits(Hero), bHasRadius ? TEXT("Goblin 10") : TEXT(""));
					TestEqual(TEXT("What it told") + Case, World->TakeEvents(), bHasRadius ? TEXT("Crate at 1000, explodes at 990") : TEXT("Crate at 1000"));
					TestEqual(TEXT("How many are left") + Case, World->CountProjectiles(), 0);
				}
			}
		});

		It("works for a user who isn't a pawn and has no ability system, such as a turret", [this]()
		{
			FModularTestProjectileSettings Settings = MakeSettings(EModularProjectileImpact::Explode);
			Settings.ImpactCue = ModularTargetTestTags::Cue_Hit;
			Settings.ExplosionCue = ModularTargetTestTags::Cue_Hit;
			Settings.OwnHitEffects = { World->MakeDamage(10.0f) };
			World->SetProjectiles(Settings);
			AActor& Turret = World->AddWall(TEXT("Turret"), World->Eyes, FVector(50.0));
			UAIPerceptionComponent& Ears = World->AddEars(FVector(0.0, 2000.0, 0.0));
			UModularTestHitReceiver& Goblin = World->AddListener(TEXT("Goblin"), FVector(1000.0, 0.0, 64.0));
			World->Spawn(FVector(60.0, 0.0, 64.0), FRotator::ZeroRotator, &Turret);
			World->TickFor(1.0);
			TestEqual(TEXT("What the goblin heard of"), World->TakeReceived(Goblin), TEXT("Goblin 10 by Turret"));
			TestEqual(TEXT("The noise of the turret"), World->TakeNoise(Ears, Turret), ModularWeaponsTags::Weapon_Action_Attack.GetTag().GetTagName());
		});

		It("reaches its user when Who takes them in", [this]()
		{
			for (const EModularHitWho Who : { EModularHitWho::AnyoneButUser, EModularHitWho::Anyone })
			{
				MakeWorld();
				World->SetProjectiles(MakeSettings(EModularProjectileImpact::Explode));
				UModularTestWeaponComponent& Hero = World->AddLauncher();
				World->GetAttack(Hero).HitEffects[0].Who = Who;
				World->AddWall(TEXT("Wall"), FVector(210.0, 0.0, 64.0), FVector(10.0, 200.0, 200.0));
				TestEqual(*UEnum::GetValueAsString(Who), World->Shoot(Hero), Who == EModularHitWho::Anyone ? TEXT("Hero 10") : TEXT(""));
			}
		});

		It("is the only thing that hurts someone its projectile bounces off", [this]()
		{
			FModularTestProjectileSettings Settings = MakeSettings(EModularProjectileImpact::Bounce);
			Settings.InitialSpeed = 1000.0f;
			Settings.Explosion.AfterSeconds = 0.6f;
			World->SetProjectiles(Settings);
			UModularTestWeaponComponent& Hero = World->AddLauncher();
			World->AddTarget(TEXT("Goblin"), FVector(500.0, 0.0, 64.0));
			World->Launch(Hero);
			World->TickFor(0.55);
			TestEqual(TEXT("Its hits before it explodes"), World->TakeHits(Hero), TEXT(""));
			World->TickFor(0.2);
			TestEqual(TEXT("Its hits after that"), World->TakeHits(Hero), TEXT("Goblin 10"));
		});

		It("plays its Explosion Cue on the user, flat on the surface it's at or facing up in the air", [this]()
		{
			for (const bool bInTheAir : { false, true })
			{
				MakeWorld();
				FModularTestProjectileSettings Settings = MakeSettings(EModularProjectileImpact::Explode);
				Settings.ExplosionCue = ModularTargetTestTags::Cue_Hit;
				Settings.Explosion.AfterSeconds = bInTheAir ? 0.25f : 0.0f;
				World->SetProjectiles(Settings);
				UModularTestWeaponComponent& Hero = World->AddLauncher();
				AddWallAhead();
				World->Shoot(Hero);

				const FString Case = bInTheAir ? TEXT(" in the air") : TEXT(" at a wall");
				const TArray<FModularTestCue>& Cues = World->GetShooter(Hero).Cues;
				if (TestEqual(TEXT("How many cues played") + Case, Cues.Num(), 1))
				{
					const FGameplayCueParameters& Cue = Cues[0].Parameters;
					TestTrue(TEXT("It's the Explosion Cue") + Case, Cues[0].Tag == ModularTargetTestTags::Cue_Hit && Cues[0].Event == EGameplayCueEvent::Executed);
					TestEqual(TEXT("How far it says it reaches") + Case, Cue.RawMagnitude, 300.0f);
					TestEqual(TEXT("Where") + Case, FVector(Cue.Location), FVector(bInTheAir ? 500.0 : 1000.0, 0.0, 64.0), 1.0f);
					TestEqual(TEXT("Which way it faces") + Case, FVector(Cue.Normal), bInTheAir ? FVector::UpVector : FVector::BackwardVector, 0.001f);
				}
			}
		});

		It("is heard by an AI as its attack unless its Loudness is 0", [this]()
		{
			for (const float Loudness : { 1.0f, 0.0f })
			{
				MakeWorld();
				FModularTestProjectileSettings Settings = MakeSettings(EModularProjectileImpact::Explode);
				Settings.Explosion.Loudness = Loudness;
				World->SetProjectiles(Settings);
				UModularTestWeaponComponent& Hero = World->AddLauncher();
				World->GetAttack(Hero).Tag = ModularTargetTestTags::Type_Rifle;
				AActor& User = *Hero.GetOwner();
				UAIPerceptionComponent& Ears = World->AddEars(FVector(0.0, 2000.0, 0.0));
				AddWallAhead();

				// Whoever doesn't hear this one wouldn't hear the blast either.
				UAISense_Hearing::ReportNoiseEvent(&User, User.GetActorLocation(), 1.0f, &User, 0.0f, TEXT("Steps"));
				TestEqual(TEXT("A noise of the game's own"), World->TakeNoise(Ears, User), FName(TEXT("Steps")));

				World->Shoot(Hero);
				TestEqual(FString::Printf(TEXT("With a Loudness of %g"), Loudness), World->TakeNoise(Ears, User), Loudness > 0.0f ? ModularTargetTestTags::Type_Rifle.GetTagName() : FName());
			}
		});
	});

	Describe("After Seconds", [this]()
	{
		It("is on time at any frame rate, so a fast projectile always explodes in the same place", [this]()
		{
			FModularTestProjectileSettings Settings = MakeSettings(EModularProjectileImpact::Explode);
			Settings.Explosion.AfterSeconds = 0.75f;
			World->SetProjectiles(Settings);
			UModularTestWeaponComponent& Hero = World->AddLauncher();
			for (const double FrameRate : { 3.0, 20.0, 30.0, 60.0, 144.0 })
			{
				World->Shoot(Hero, 1.0, FrameRate);
				const TArray<FModularTestProjectileEvent> Told = World->TakeTold();
				if (TestEqual(TEXT("How often it exploded"), Told.Num(), 1))
				{
					// 2 centimeters are a thousandth of a second.
					TestEqual(FString::Printf(TEXT("Where at %g frames a second"), FrameRate), Told[0].Place.X, 1500.0, 2.0);
				}
			}
		});

		It("is on time for one that bounces too, and that never falls through a thin floor", [this]()
		{
			for (const double FrameRate : { 3.0, 20.0, 60.0 })
			{
				MakeWorld();
				FModularTestProjectileSettings Settings = MakeSettings(EModularProjectileImpact::Bounce);
				Settings.Explosion.AfterSeconds = 2.0f;
				Settings.InitialSpeed = 600.0f;
				Settings.Gravity = 1.0f;
				Settings.OwnHitEffects = { World->MakeDamage(10.0f) };
				World->SetProjectiles(Settings);
				World->AddWall(TEXT("Floor"), FVector(0.0, 0.0, -2.0), FVector(5000.0, 5000.0, 2.0));

				const double Start = World->GetTime();
				World->Spawn(FVector(0.0, 0.0, 200.0), FRotator(-45.0, 0.0, 0.0));
				World->TickFor(2.5, static_cast<float>(1.0 / FrameRate));
				const TArray<FModularTestProjectileEvent> Told = World->TakeTold();
				if (TestTrue(FString::Printf(TEXT("It bounces and explodes at %g frames a second"), FrameRate), Told.Num() > 1 && !Told.Last().HitResult))
				{
					const double Late = Told.Last().Time - Start - 2.0;
					const double Height = Told.Last().Place.Z;
					TestTrue(FString::Printf(TEXT("It's %.3f seconds late at %g frames a second"), Late, FrameRate), Late > -0.001 && Late < 1.0 / FrameRate + 0.001);
					TestTrue(FString::Printf(TEXT("It's %.1f high then at %g frames a second"), Height, FrameRate), Height > 3.0 && Height < 200.0);
				}
			}
		});

		It("counts on while it sticks in something or lies still", [this]()
		{
			for (const EModularProjectileImpact WhenItHits : { EModularProjectileImpact::Stick, EModularProjectileImpact::Bounce })
			{
				MakeWorld();
				FModularTestProjectileSettings Settings = MakeSettings(WhenItHits);
				Settings.Explosion.AfterSeconds = 2.0f;
				Settings.OwnHitEffects = { World->MakeDamage(10.0f) };
				Settings.InitialSpeed = 0.0f;
				Settings.Gravity = 1.0f;
				Settings.Bounciness = 0.0f;
				World->SetProjectiles(Settings);
				World->AddWall(TEXT("Floor"), FVector(0.0, 0.0, -50.0), FVector(500.0, 500.0, 50.0));

				const double Start = World->GetTime();
				const AModularTestProjectile& Grenade = World->Spawn(FVector(0.0, 0.0, 50.0));
				World->TickFor(1.0);
				TestEqual(TEXT("Its velocity after a second"), Grenade.GetVelocity(), FVector::ZeroVector, 0.001f);
				World->TickFor(2.0);
				TestEqual(FString::Printf(TEXT("When it explodes with %s"), *UEnum::GetValueAsString(WhenItHits)), GetSecondsUntilExplosion(Start), 2.0, 0.018);
			}
		});

		It("counts slower with the projectile's own time", [this]()
		{
			FModularTestProjectileSettings Settings = MakeSettings(EModularProjectileImpact::Explode);
			Settings.Explosion.AfterSeconds = 0.5f;
			Settings.OwnHitEffects = { World->MakeDamage(10.0f) };
			World->SetProjectiles(Settings);
			const double Start = World->GetTime();
			World->Spawn(World->Eyes).CustomTimeDilation = 0.5f;
			World->TickFor(1.5);
			TestEqual(TEXT("When it explodes at half the speed"), GetSecondsUntilExplosion(Start), 1.0, 0.018);
		});
	});

	Describe("When Near", [this]()
	{
		It("sets it off for whom its Hit Effects work on, once Arming Time is over", [this]()
		{
			struct FCase
			{
				const TCHAR* Name;
				uint8 Team;
				bool bIsPawn;
				bool bBehindWall;
				bool bMeetsRequirements;
				bool bBlockedByWalls;
				bool bSetsItOff;
			};
			const FCase Cases[] =
			{
				{ TEXT("Enemy"), 2, true, false, true, true, true },
				{ TEXT("Friend"), 1, true, false, true, true, false },
				{ TEXT("EnemyBehindWall"), 2, true, true, true, true, false },
				{ TEXT("EnemyBehindWallThatDoesNotCount"), 2, true, true, true, false, true },
				{ TEXT("EnemyWithoutTheTag"), 2, true, false, false, true, false },
				{ TEXT("Barrel"), 2, false, false, true, true, false },
			};
			for (const FCase& Case : Cases)
			{
				MakeWorld();
				FModularHitEffect Damage = World->MakeDamage(10.0f);
				Damage.Who = EModularHitWho::Enemies;
				if (!Case.bMeetsRequirements)
				{
					Damage.TargetRequirements.RequireTags.AddTag(ModularTargetTestTags::Type_Rifle);
				}

				const FVector Place = FVector(200.0, 0.0, 64.0);
				if (Case.bIsPawn)
				{
					World->AddFighter(Case.Name, Place, Case.Team);
				}
				else
				{
					World->AddTarget(Case.Name, Place);
				}
				if (Case.bBehindWall)
				{
					World->AddWall(TEXT("Wall"), FVector(100.0, 0.0, 64.0), FVector(10.0, 200.0, 200.0));
				}

				const double Start = World->GetTime();
				AddMine({ Damage }, Case.bBlockedByWalls);
				World->TickFor(2.0);
				if (Case.bSetsItOff)
				{
					TestEqual(FString::Printf(TEXT("When it explodes for %s"), Case.Name), GetSecondsUntilExplosion(Start), 1.0, 0.018);
				}
				else
				{
					TestEqual(FString::Printf(TEXT("What happens for %s"), Case.Name), World->TakeEvents(), TEXT(""));
				}
			}
		});

		It("waits for someone to come", [this]()
		{
			AddMine({ World->MakeDamage(10.0f) });
			AModularTestShooter& Goblin = World->AddFighter(TEXT("Goblin"), FVector(1000.0, 0.0, 64.0), 2);
			World->TickFor(1.5);
			Goblin.SetActorLocation(FVector(255.0, 0.0, 64.0));
			World->TickFor(0.2);
			TestEqual(TEXT("What happens with them 205 away"), World->TakeEvents(), TEXT(""));
			Goblin.SetActorLocation(FVector(245.0, 0.0, 64.0));
			World->TickFor(0.05);
			TestEqual(TEXT("What happens with them 195 away"), World->TakeEvents(), TEXT("explodes at 0"));
		});

		It("isn't set off by who set it, however close they stand and also when it can hurt them", [this]()
		{
			for (const EModularHitWho Who : { EModularHitWho::AnyoneButUser, EModularHitWho::Anyone })
			{
				MakeWorld();
				FModularHitEffect Damage = World->MakeDamage(10.0f);
				Damage.Who = Who;
				AddMine({ Damage });
				Setter->SetActorLocation(FVector(100.0, 0.0, 64.0));
				World->TickFor(2.0);
				TestEqual(FString::Printf(TEXT("What happens with Who on %s"), *UEnum::GetValueAsString(Who)), World->TakeEvents(), TEXT(""));
			}
		});

		It("takes anyone but who set it without Hit Effects, such as a smoke mine", [this]()
		{
			AddExpectedMessagePlain(TEXT("has no Hit Effects, so it does nothing"), ELogVerbosity::Warning, EAutomationExpectedMessageFlags::Contains, 1);
			AddMine({});
			Setter->SetActorLocation(FVector(100.0, 0.0, 64.0));
			World->TickFor(2.0);
			TestEqual(TEXT("What happens with who set it there"), World->TakeEvents(), TEXT(""));
			World->AddFighter(TEXT("Friend"), FVector(-200.0, 0.0, 64.0), 1);
			World->TickFor(0.1);
			TestEqual(TEXT("What happens with a friend there"), World->TakeEvents(), TEXT("explodes at 0"));
		});

		It("is for one that is in nobody's way where it was placed", [this]()
		{
			AddMine({ World->MakeDamage(10.0f) });
			World->Tick();
			AModularTestShooter& Goblin = World->AddFighter(TEXT("Goblin"), FVector(-500.0, 0.0, 64.0), 2);
			TestEqual(TEXT("What stops someone who walks over it"), World->Walk(Goblin, FVector(500.0, 0.0, 64.0)), TEXT("None"));
		});

		It("isn't missed by a fast projectile, however few frames there are", [this]()
		{
			for (const double FrameRate : { 20.0, 30.0, 60.0, 144.0 })
			{
				MakeWorld();
				FModularTestProjectileSettings Settings = MakeSettings(EModularProjectileImpact::Explode);
				Settings.InitialSpeed = 6000.0f;
				Settings.Explosion.WhenNear = 110.0f;
				Settings.Explosion.ArmingTime = 0.0f;
				World->SetProjectiles(Settings);
				UModularTestWeaponComponent& Hero = World->AddLauncher();
				World->AddFighter(TEXT("Goblin"), FVector(1050.0, 150.0, 64.0), 2);
				World->Shoot(Hero, 0.5, FrameRate);

				// They're 100 from its way, from 1000 on. It looks at least every 55, so it's near them by 1010 at the latest.
				const TArray<FModularTestProjectileEvent> Told = World->TakeTold();
				if (TestEqual(FString::Printf(TEXT("How often it explodes at %g frames a second"), FrameRate), Told.Num(), 1))
				{
					TestTrue(FString::Printf(TEXT("It explodes at %.0f with %g frames a second"), Told[0].Place.X, FrameRate), Told[0].Place.X > 950.0 && Told[0].Place.X < 1011.0);
				}
			}
		});
	});

	Describe("Explode", [this]()
	{
		It("sets it off from outside, and only once", [this]()
		{
			FModularTestProjectileSettings Settings = MakeSettings(EModularProjectileImpact::Stick);
			Settings.OnExploded = [](AModularTestProjectile& Projectile) { Projectile.Explode(); };
			World->SetProjectiles(Settings);
			UModularTestWeaponComponent& Hero = World->AddLauncher();
			World->AddTarget(TEXT("Goblin"), FVector(1000.0, 0.0, 64.0));
			AModularTestProjectile& Charge = World->Launch(Hero);
			World->TickFor(1.0);
			TestEqual(TEXT("Its hits before"), World->TakeHits(Hero), TEXT(""));
			Charge.Explode();
			Charge.Explode();
			TestEqual(TEXT("Its hits"), World->TakeHits(Hero), TEXT("Goblin 10"));
			TestEqual(TEXT("What it told"), World->TakeEvents(), TEXT("Goblin at 950, explodes at 940"));
			TestEqual(TEXT("How many are left"), World->CountProjectiles(), 0);
		});

		It("can come from Unreal's Event Hit, which is before On Impact", [this]()
		{
			FModularTestProjectileSettings Settings = MakeSettings(EModularProjectileImpact::Bounce);
			Settings.OnEventHit = [](AModularTestProjectile& Projectile) { Projectile.Explode(); };
			World->SetProjectiles(Settings);
			UModularTestWeaponComponent& Hero = World->AddLauncher();
			World->AddTarget(TEXT("Goblin"), FVector(1000.0, 0.0, 64.0));
			TestEqual(TEXT("Its hits"), World->Shoot(Hero), TEXT("Goblin 10"));
			TestEqual(TEXT("What it told"), World->TakeEvents(), TEXT("explodes at 940"));
			TestEqual(TEXT("How many are left"), World->CountProjectiles(), 0);
		});

		It("can come from a hit on one that lies there, once it has a Hit Receiver", [this]()
		{
			FModularTestProjectileSettings Settings = MakeSettings(EModularProjectileImpact::Bounce);
			Settings.InitialSpeed = 0.0f;
			Settings.OwnHitEffects = { World->MakeDamage(10.0f) };
			World->SetProjectiles(Settings);
			AModularTestProjectile* const Mine = &World->Spawn(FVector(1000.0, 0.0, 64.0));
			Mine->Rename(TEXT("Mine"));
			World->AddReceiver(*Mine).React = [Mine](const FModularHit&) { Mine->Explode(); };
			World->Tick();

			World->SetProjectiles(FModularTestProjectileSettings());
			UModularTestWeaponComponent& Hero = World->AddLauncher();
			TestEqual(TEXT("The hits of an arrow"), World->Shoot(Hero), TEXT("Mine 10"));
			TestEqual(TEXT("How many are left"), World->CountProjectiles(), 0);
		});

		It("does nothing with a Radius of 0, and before the projectile starts", [this]()
		{
			AModularTestProjectile& Arrow = World->Spawn(World->Eyes);
			Arrow.Explode();
			World->TickFor(0.5);
			TestEqual(TEXT("Where it is with a Radius of 0"), Arrow.GetActorLocation().X, 1000.0, 1.0);

			World->SetProjectiles(MakeSettings(EModularProjectileImpact::Explode));
			const FTransform Start(World->Eyes);
			AModularTestProjectile& Rocket = *Arrow.GetWorld()->SpawnActorDeferred<AModularTestProjectile>(AModularTestProjectile::StaticClass(), Start);
			Rocket.Explode();
			Rocket.FinishSpawning(Start);
			World->TickFor(0.5);
			TestEqual(TEXT("Where it is after a call before it started"), Rocket.GetActorLocation().X, 1000.0, 1.0);
			TestEqual(TEXT("What they told"), World->TakeEvents(), TEXT(""));
		});

		It("lets two mines set each other off, each once", [this]()
		{
			FModularTestProjectileSettings Settings = MakeSettings(EModularProjectileImpact::Bounce);
			Settings.InitialSpeed = 0.0f;
			Settings.OwnHitEffects = { World->MakeDamage(10.0f) };
			World->SetProjectiles(Settings);
			UModularTestHitReceiver& Goblin = World->AddListener(TEXT("Goblin"), FVector(0.0, 150.0, 64.0));

			TArray<AModularTestProjectile*> Mines;
			for (const double Place : { -100.0, 100.0 })
			{
				AModularTestProjectile* Mine = &World->Spawn(FVector(Place, 0.0, 64.0));
				Mine->Rename(*FString::Printf(TEXT("Mine%d"), Mines.Num()));
				World->AddReceiver(*Mine).React = [Mine](const FModularHit&) { Mine->Explode(); };
				Mines.Add(Mine);
			}
			World->Tick();
			Mines[0]->Explode();
			World->Tick();
			TestEqual(TEXT("How many are left"), World->CountProjectiles(), 0);
			TestEqual(TEXT("How often they exploded"), World->TakeTold().Num(), 2);
			TestEqual(TEXT("How often the goblin was hit"), Goblin.Received.Num(), 2);
		});

		It("still knows its user's team when they're dead or gone", [this]()
		{
			for (const bool bIsGone : { false, true })
			{
				MakeWorld();
				World->SetProjectiles(MakeSettings(EModularProjectileImpact::Stick));
				UModularTestWeaponComponent& Hero = World->AddLauncher();
				World->GetAttack(Hero).HitEffects[0].Who = EModularHitWho::Enemies;
				AModularTestShooter& User = World->GetShooter(Hero);
				World->SetTeam(User, 1);
				AddWallAhead();
				UModularTestHitReceiver& Friend = World->AddPerson(TEXT("Friend"), FVector(900.0, 200.0, 64.0), 1);
				UModularTestHitReceiver& Enemy = World->AddPerson(TEXT("Enemy"), FVector(900.0, -200.0, 64.0), 2);

				AModularTestProjectile& Charge = World->Launch(Hero);
				Charge.Rename(TEXT("Charge"));
				World->TickFor(1.0);
				const FString Case = bIsGone ? TEXT(" once its user is gone") : TEXT(" once its user is dead");
				TestEqual(TEXT("Its team before"), static_cast<int32>(Charge.GetGenericTeamId().GetId()), 1);
				AController* Controller = User.GetController();
				if (bIsGone)
				{
					User.Destroy();
				}
				else if (TestNotNull(TEXT("Who controls its user"), Controller))
				{
					Controller->UnPossess();
				}
				TestEqual(TEXT("Its team") + Case, static_cast<int32>(Charge.GetGenericTeamId().GetId()), 1);
				Charge.Explode();
				TestEqual(TEXT("What the friend heard of") + Case, World->TakeReceived(Friend), TEXT(""));
				TestEqual(TEXT("What the enemy heard of") + Case, World->TakeReceived(Enemy), bIsGone ? TEXT("Enemy 10 by Charge") : TEXT("Enemy 10 by Hero"));
			}
		});
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS
