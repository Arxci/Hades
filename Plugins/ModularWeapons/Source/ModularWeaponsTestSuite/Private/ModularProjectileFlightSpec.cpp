#include "Projectiles/ModularProjectile.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "AbilitySystemComponent.h"
#include "Components/BoxComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "GameFramework/Controller.h"
#include "GameFramework/ProjectileMovementComponent.h"
#include "Misc/AutomationTest.h"

#include "Actions/ModularWeaponAction.h"
#include "ModularDamageLibrary.h"
#include "ModularProjectileTestWorld.h"
#include "ModularWeapon.h"
#include "ModularWeaponPartTestTypes.h"
#include "ModularWeaponsTags.h"
#include "Parts/ModularWeaponCost.h"
#include "Parts/ModularWeaponDelivery.h"
#include "Parts/ModularWeaponTrigger.h"

BEGIN_DEFINE_SPEC(FModularProjectileFlightSpec, "ModularWeapons.ProjectileFlight", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
	TUniquePtr<FModularProjectileTestWorld> World;

	/** A new world, for the next case of a test that has several, with projectiles that do this when they hit. */
	void MakeWorld(EModularProjectileImpact WhenItHits = EModularProjectileImpact::Disappear);

	/** Settings with one thing changed. */
	static FModularTestProjectileSettings MakeSettings(EModularProjectileImpact WhenItHits);

	/** Adds someone 1000 away who has a capsule and no body in it yet. */
	AActor& AddOgre();

	/** Makes a part of someone their head, where hits count this many times. */
	void AddHead(AActor& Ogre, FName Part, float Multiplier);

	/** Launches a projectile another way with what it does, and with the credit to someone else. */
	static void LaunchAgain(AModularProjectile& Projectile, AActor& By, const FVector& Velocity);
END_DEFINE_SPEC(FModularProjectileFlightSpec)

FModularTestProjectileSettings FModularProjectileFlightSpec::MakeSettings(EModularProjectileImpact WhenItHits)
{
	FModularTestProjectileSettings Settings;
	Settings.WhenItHits = WhenItHits;
	return Settings;
}

void FModularProjectileFlightSpec::MakeWorld(EModularProjectileImpact WhenItHits)
{
	World.Reset();
	World = MakeUnique<FModularProjectileTestWorld>(*this);
	World->SetProjectiles(MakeSettings(WhenItHits));
}

AActor& FModularProjectileFlightSpec::AddOgre()
{
	AActor& Ogre = World->AddCharacter(FVector(1000.0, 0.0, 64.0));
	Ogre.Rename(TEXT("Ogre"));
	return Ogre;
}

void FModularProjectileFlightSpec::AddHead(AActor& Ogre, FName Part, float Multiplier)
{
	World->AddReceiver(Ogre, { World->MakeZone(ModularTargetTestTags::Zone_Head, Multiplier, {}, { Part }) });
}

void FModularProjectileFlightSpec::LaunchAgain(AModularProjectile& Projectile, AActor& By, const FVector& Velocity)
{
	FModularHitSource Source = Projectile.GetHitSource();
	Source.User = &By;
	Projectile.Launch(Source, Projectile.GetHitEffects(), Velocity);
}

void FModularProjectileFlightSpec::Define()
{
	BeforeEach([this]()
	{
		MakeWorld();
	});

	AfterEach([this]()
	{
		World.Reset();
	});

	Describe("On its way", [this]()
	{
		It("meets someone on time and hits them once, at any frame rate", [this]()
		{
			UModularTestWeaponComponent& Hero = World->AddLauncher();
			World->AddTarget(TEXT("Goblin"), FVector(1055.0, 0.0, 64.0));
			for (const double FrameRate : { 20.0, 30.0, 60.0, 144.0 })
			{
				const double Start = World->GetTime();
				TestEqual(FString::Printf(TEXT("Its hits at %g frames a second"), FrameRate), World->Shoot(Hero, 1.0, FrameRate), TEXT("Goblin 10"));
				const TArray<FModularTestProjectileEvent> Told = World->TakeTold();
				if (TestEqual(TEXT("How often it hit something"), Told.Num(), 1))
				{
					const double Took = Told[0].Time - Start;
					TestTrue(FString::Printf(TEXT("It takes %.3f seconds at %g frames a second"), Took, FrameRate), Took > 0.499 && Took < 0.501 + 1.0 / FrameRate);
				}
			}
		});

		It("never flies through a wall, however thin that is and however long a frame takes", [this]()
		{
			FModularTestProjectileSettings Settings = MakeSettings(EModularProjectileImpact::Stick);
			Settings.InitialSpeed = 10000.0f;
			World->SetProjectiles(Settings);
			UModularTestWeaponComponent& Hero = World->AddLauncher();
			World->AddWall(TEXT("Wall"), FVector(1001.0, 0.0, 64.0), FVector(1.0, 500.0, 500.0));
			World->AddTarget(TEXT("Goblin"), FVector(1200.0, 0.0, 64.0));

			const AModularTestProjectile& Arrow = World->Launch(Hero);
			World->Tick(0.4f);
			TestEqual(TEXT("What it met"), World->TakeEvents(), TEXT("Wall at 1000"));
			TestEqual(TEXT("Its hits"), World->TakeHits(Hero), TEXT(""));
			TestEqual(TEXT("How far it came"), Arrow.GetActorLocation().X, 990.0, 6.0);
		});

		It("flies through a friend and their shield when Who is Enemies, and hits the enemy behind them", [this]()
		{
			FModularTestProjectileSettings Settings;
			Settings.ImpactCue = ModularTargetTestTags::Cue_Hit;
			World->SetProjectiles(Settings);
			UModularTestWeaponComponent& Hero = World->AddLauncher();
			World->GetAttack(Hero).HitEffects[0].Who = EModularHitWho::Enemies;
			World->SetTeam(World->GetShooter(Hero), 1);
			AModularTestShooter& Friend = World->AddFighter(TEXT("Friend"), FVector(500.0, 0.0, 64.0), 1);
			AActor& Shield = World->AddWall(TEXT("Shield"), FVector(430.0, 0.0, 64.0), FVector(5.0, 60.0, 60.0));
			World->Attach(Shield, Friend);
			World->AddFighter(TEXT("Enemy"), FVector(1000.0, 0.0, 64.0), 2);

			TestEqual(TEXT("Its hits"), World->Shoot(Hero), TEXT("Enemy 10"));
			TestEqual(TEXT("What it met"), World->TakeEvents(), TEXT("Enemy at 960"));
			TestEqual(TEXT("How many cues played"), World->GetShooter(Hero).Cues.Num(), 1);
		});

		It("goes through as many as Max Targets says, and stops at a wall either way", [this]()
		{
			for (const int32 MaxTargets : { 1, 2 })
			{
				for (const bool bWithWall : { false, true })
				{
					MakeWorld();
					FModularTestProjectileSettings Settings;
					Settings.MaxTargets = MaxTargets;
					World->SetProjectiles(Settings);
					UModularTestWeaponComponent& Hero = World->AddLauncher();
					World->AddTarget(TEXT("Goblin"), FVector(500.0, 0.0, 64.0));
					World->AddTarget(TEXT("Troll"), FVector(1000.0, 0.0, 64.0));
					World->AddTarget(TEXT("Ogre"), FVector(1500.0, 0.0, 64.0));
					if (bWithWall)
					{
						World->AddWall(TEXT("Wall"), FVector(710.0, 0.0, 64.0), FVector(10.0, 200.0, 200.0));
					}

					const FString Case = FString::Printf(TEXT(" with a Max Targets of %d and %s wall"), MaxTargets, bWithWall ? TEXT("a") : TEXT("no"));
					const bool bReachesTroll = MaxTargets == 2 && !bWithWall;
					TestEqual(TEXT("Its hits") + Case, World->Shoot(Hero), bReachesTroll ? TEXT("Goblin 10, Troll 10") : TEXT("Goblin 10"));
					TestEqual(TEXT("What it met") + Case, World->TakeEvents(), MaxTargets == 1 ? TEXT("Goblin at 450") : bWithWall ? TEXT("Goblin at 450, Wall at 700") : TEXT("Goblin at 450, Troll at 950"));
					TestEqual(TEXT("How many are left") + Case, World->CountProjectiles(), 0);
				}
			}
		});

		It("never hits its user or what they carry, and is in their way as little", [this]()
		{
			FModularTestProjectileSettings Settings;
			Settings.InitialSpeed = 100.0f;
			World->SetProjectiles(Settings);
			UModularTestWeaponComponent& Hero = World->AddLauncher();
			AActor& Shield = World->AddWall(TEXT("Shield"), FVector(80.0, 0.0, 64.0), FVector(5.0, 50.0, 50.0));
			World->Attach(Shield, World->GetShooter(Hero));

			// As a game does it, or whoever carries something would bump into it.
			World->GetShooter(Hero).MoveIgnoreActorAdd(&Shield);
			AModularTestShooter& Stranger = World->AddFighter(TEXT("Stranger"), FVector(150.0, 500.0, 64.0), 2);

			AModularTestProjectile& Balloon = World->Launch(Hero);
			Balloon.Rename(TEXT("Balloon"));
			World->TickFor(1.5);
			TestEqual(TEXT("Where it is after 1.5 seconds"), Balloon.GetActorLocation(), FVector(150.0, 0.0, 64.0), 2.0f);
			TestEqual(TEXT("What stops its user"), World->Walk(World->GetShooter(Hero), FVector(300.0, 0.0, 0.0)), TEXT("None"));
			TestEqual(TEXT("What stops someone else"), World->Walk(Stranger, FVector(150.0, -500.0, 64.0)), TEXT("Balloon"));
			TestEqual(TEXT("What it met"), World->TakeEvents(), TEXT(""));
		});

		It("leaves its Owner without hitting it", [this]()
		{
			AActor& Turret = World->AddWall(TEXT("Turret"), World->Eyes, FVector(100.0));
			World->AddWall(TEXT("Wall"), FVector(1010.0, 0.0, 64.0), FVector(10.0, 200.0, 200.0));
			World->Spawn(World->Eyes, FRotator::ZeroRotator, &Turret);
			World->TickFor(1.0);
			TestEqual(TEXT("What it met"), World->TakeEvents(), TEXT("Wall at 1000"));
		});

		It("flies through an arrow that sticks in someone, and hits them", [this]()
		{
			World->SetProjectiles(MakeSettings(EModularProjectileImpact::Stick));
			UModularTestWeaponComponent& Hero = World->AddLauncher();
			World->AddTarget(TEXT("Goblin"), FVector(1000.0, 0.0, 64.0));
			TestEqual(TEXT("The hits of the first"), World->Shoot(Hero), TEXT("Goblin 10"));
			TestEqual(TEXT("The hits of the second"), World->Shoot(Hero), TEXT("Goblin 10"));
			TestEqual(TEXT("What they met"), World->TakeEvents(), TEXT("Goblin at 950, Goblin at 950"));
			TestEqual(TEXT("How many stick in them"), World->CountProjectiles(), 2);
		});

		It("does as much By Distance as it flew", [this]()
		{
			UModularTestWeaponComponent& Hero = World->AddLauncher();
			World->GetAttack(Hero).HitEffects[0].ByDistance = World->MakeFading();
			World->AddTarget(TEXT("Goblin"), FVector(550.0, 0.0, 64.0));
			TestEqual(TEXT("Its hits"), World->Shoot(Hero), TEXT("Goblin 5"));
		});

		It("is gone after a minute unless it has an Initial Life Span, and says so once", [this]()
		{
			AddExpectedMessagePlain(TEXT("still flew after 60 seconds"), ELogVerbosity::Warning, EAutomationExpectedMessageFlags::Contains, 1);
			FModularTestProjectileSettings Settings;
			Settings.InitialSpeed = 100.0f;
			World->SetProjectiles(Settings);
			World->Spawn(World->Eyes);
			World->Spawn(World->Eyes + FVector(0.0, 500.0, 0.0));
			Settings.LifeSpan = 90.0f;
			World->SetProjectiles(Settings);
			World->Spawn(World->Eyes + FVector(0.0, 1000.0, 0.0));

			World->TickFor(59.0, 0.4f);
			TestEqual(TEXT("How many there are after 59 seconds"), World->CountProjectiles(), 3);
			World->TickFor(2.0, 0.4f);
			TestEqual(TEXT("How many there are after a minute"), World->CountProjectiles(), 1);
			World->TickFor(30.0, 0.4f);
			TestEqual(TEXT("How many there are after its Initial Life Span"), World->CountProjectiles(), 0);
		});
	});

	Describe("When it hits", [this]()
	{
		It("does its Hit Effects, tells On Impact, and is gone with Disappear", [this]()
		{
			TArray<FString> Order;
			FModularTestProjectileSettings Settings;
			Settings.OnImpact = [&Order](AModularTestProjectile&, const FHitResult&) { Order.Add(TEXT("On Impact")); };
			World->SetProjectiles(Settings);
			UModularTestWeaponComponent& Hero = World->AddLauncher();
			World->AddListener(TEXT("Goblin"), FVector(1000.0, 0.0, 64.0)).React = [&Order](const FModularHit&) { Order.Add(TEXT("hit")); };

			World->Shoot(Hero);
			TestEqual(TEXT("What happened"), FString::Join(Order, TEXT(", ")), TEXT("hit, On Impact"));
			TestEqual(TEXT("How many are left"), World->CountProjectiles(), 0);
		});

		It("only tells On Impact of a wall", [this]()
		{
			UModularTestWeaponComponent& Hero = World->AddLauncher();
			World->AddWall(TEXT("Wall"), FVector(1010.0, 0.0, 64.0), FVector(10.0, 200.0, 200.0));
			TestEqual(TEXT("Its hits"), World->Shoot(Hero), TEXT(""));
			TestEqual(TEXT("What it met"), World->TakeEvents(), TEXT("Wall at 1000"));
			TestEqual(TEXT("How many are left"), World->CountProjectiles(), 0);
		});

		It("stays in what it hits with Stick, moves along with it, and goes with it", [this]()
		{
			World->SetProjectiles(MakeSettings(EModularProjectileImpact::Stick));
			UModularTestWeaponComponent& Hero = World->AddLauncher();
			AActor& Goblin = World->AddTarget(TEXT("Goblin"), FVector(1000.0, 0.0, 64.0));
			World->AddTarget(TEXT("Troll"), FVector(980.0, 300.0, 64.0));

			const AModularTestProjectile& Arrow = World->Launch(Hero);
			World->TickFor(1.0);
			TestEqual(TEXT("Its hits"), World->TakeHits(Hero), TEXT("Goblin 10"));
			TestTrue(TEXT("It sticks in the part it hit"), Arrow.GetRootComponent()->GetAttachParent() == Goblin.GetRootComponent());

			// It's carried into someone else, whom it doesn't hit any more.
			const FVector Before = Arrow.GetActorLocation();
			Goblin.SetActorLocation(Goblin.GetActorLocation() + FVector(0.0, 300.0, 0.0));
			World->TickFor(0.5);
			TestEqual(TEXT("Where it is once the goblin moved"), Arrow.GetActorLocation(), Before + FVector(0.0, 300.0, 0.0), 0.01f);
			TestEqual(TEXT("Its hits after that"), World->TakeHits(Hero), TEXT(""));

			Goblin.Destroy();
			World->Tick();
			TestEqual(TEXT("How many are left once the goblin is gone"), World->CountProjectiles(), 0);
		});

		It("sticks in the bone it hits, so it moves along with that", [this]()
		{
			World->SetProjectiles(MakeSettings(EModularProjectileImpact::Stick));
			UModularTestWeaponComponent& Hero = World->AddLauncher();
			AActor& Ogre = AddOgre();
			World->AddReceiver(Ogre);
			USkeletalMeshComponent* Body = NewObject<USkeletalMeshComponent>(&Ogre, TEXT("Body"));
			Body->SetSkeletalMeshAsset(LoadObject<USkeletalMesh>(nullptr, TEXT("/Engine/Tutorial/SubEditors/TutorialAssets/Character/TutorialTPP.TutorialTPP")));
			Body->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
			Body->SetCollisionResponseToAllChannels(ECR_Block);
			Body->SetupAttachment(Ogre.GetRootComponent());
			Body->SetRelativeLocation(FVector(0.0, 0.0, -88.0));
			Body->RegisterComponent();

			const AModularTestProjectile& Arrow = World->Launch(Hero);
			World->TickFor(1.0);
			const TArray<FModularTestProjectileEvent> Told = World->TakeTold();
			if (TestEqual(TEXT("How often it hit something"), Told.Num(), 1) && Told[0].HitResult)
			{
				TestTrue(TEXT("It hit a bone"), !Told[0].HitResult->BoneName.IsNone());
				TestTrue(TEXT("It sticks in their body"), Arrow.GetRootComponent()->GetAttachParent() == Body);
				TestEqual(TEXT("The bone it sticks in"), Arrow.GetRootComponent()->GetAttachSocketName(), Told[0].HitResult->BoneName);
			}
		});

		It("is in nobody's way once it sticks in a wall, whatever Object Type they are", [this]()
		{
			for (const ECollisionChannel ObjectType : { ECC_Pawn, ECC_Vehicle, ECC_WorldDynamic, ECC_WorldStatic })
			{
				MakeWorld(EModularProjectileImpact::Stick);
				UModularTestWeaponComponent& Hero = World->AddLauncher();
				World->AddWall(TEXT("Wall"), FVector(1010.0, 0.0, 64.0), FVector(10.0, 800.0, 200.0));
				AModularTestShooter& Stranger = World->AddFighter(TEXT("Stranger"), FVector(955.0, 500.0, 64.0), 2);
				CastChecked<UPrimitiveComponent>(Stranger.GetRootComponent())->SetCollisionObjectType(ObjectType);

				AModularTestProjectile& Arrow = World->Launch(Hero);
				Arrow.Rename(TEXT("Arrow"));
				World->TickFor(1.0);
				const double Gap = FVector::Dist2D(Arrow.GetActorLocation(), FVector(955.0, 0.0, 64.0));
				TestTrue(FString::Printf(TEXT("The stranger's way is through it, as it's %.1f from its middle"), Gap), Gap < 44.0);
				TestEqual(FString::Printf(TEXT("What stops the stranger as a %s"), *UEnum::GetValueAsString(ObjectType)), World->Walk(Stranger, FVector(955.0, -500.0, 64.0)), TEXT("None"));
			}
		});

		It("bounces off a wall by its Bounciness with Bounce", [this]()
		{
			FModularTestProjectileSettings Settings = MakeSettings(EModularProjectileImpact::Bounce);
			Settings.InitialSpeed = 1000.0f;
			Settings.Bounciness = 0.5f;
			Settings.Friction = 0.0f;
			World->SetProjectiles(Settings);
			UModularTestWeaponComponent& Hero = World->AddLauncher();
			World->AddWall(TEXT("Wall"), FVector(1010.0, 0.0, 64.0), FVector(10.0, 200.0, 200.0));

			const AModularTestProjectile& Grenade = World->Launch(Hero);
			World->TickFor(1.2);
			TestEqual(TEXT("What it met"), World->TakeEvents(), TEXT("Wall at 1000"));
			TestEqual(TEXT("Its velocity after the wall"), Grenade.GetVelocity(), FVector(-500.0, 0.0, 0.0), 1.0f);
		});

		It("hits whom it bounces off once, and nobody beyond Max Targets", [this]()
		{
			FModularTestProjectileSettings Settings = MakeSettings(EModularProjectileImpact::Bounce);
			Settings.InitialSpeed = 1000.0f;
			Settings.Bounciness = 1.0f;
			Settings.Friction = 0.0f;
			World->SetProjectiles(Settings);
			UModularTestWeaponComponent& Hero = World->AddLauncher();
			World->AddTarget(TEXT("Goblin"), FVector(500.0, 0.0, 64.0));
			World->AddTarget(TEXT("Troll"), FVector(-500.0, 0.0, 64.0));

			TestEqual(TEXT("Its hits"), World->Shoot(Hero, 2.5), TEXT("Goblin 10"));
			TestEqual(TEXT("What it met"), World->TakeEvents(), TEXT("Goblin at 450, Troll at -450, Goblin at 450"));
		});

		It("lies still in the end, and is only heard for its larger bounces", [this]()
		{
			for (const double FrameRate : { 30.0, 60.0, 144.0 })
			{
				MakeWorld();
				FModularTestProjectileSettings Settings = MakeSettings(EModularProjectileImpact::Bounce);
				Settings.InitialSpeed = 0.0f;
				Settings.Gravity = 1.0f;
				World->SetProjectiles(Settings);
				AActor& Lift = World->AddWall(TEXT("Lift"), FVector(0.0, 0.0, -50.0), FVector(300.0, 300.0, 50.0));

				// It lands at 500 a second, and then at 300, 180, 108, 65 and 39.
				const double Fall = FMath::Square(500.0) / (-2.0 * Lift.GetWorld()->GetGravityZ());
				const AModularTestProjectile& Grenade = World->Spawn(FVector(0.0, 0.0, 5.0 + Fall));
				World->TickFor(5.0, static_cast<float>(1.0 / FrameRate));

				const FString Case = FString::Printf(TEXT(" at %g frames a second"), FrameRate);
				TestEqual(TEXT("What was heard of it") + Case, World->TakeEvents(), TEXT("Lift at 0, Lift at 0, Lift at 0, Lift at 0, Lift at 0"));
				TestEqual(TEXT("Its velocity in the end") + Case, Grenade.GetVelocity(), FVector::ZeroVector, 0.001f);
				TestEqual(TEXT("Where it lies") + Case, Grenade.GetActorLocation(), FVector(0.0, 0.0, 5.0), 1.5f);
				TestEqual(TEXT("What stops the lift under it") + Case, World->Walk(Lift, FVector(0.0, 0.0, 50.0)), TEXT("None"));
				TestEqual(TEXT("Where it lies once the lift is up") + Case, Grenade.GetActorLocation(), FVector(0.0, 0.0, 105.0), 1.5f);
			}
		});

		It("isn't heard again and again while it rolls", [this]()
		{
			FModularTestProjectileSettings Settings = MakeSettings(EModularProjectileImpact::Bounce);
			Settings.InitialSpeed = 400.0f;
			Settings.Gravity = 1.0f;
			Settings.Bounciness = 0.2f;
			World->SetProjectiles(Settings);
			World->AddWall(TEXT("Floor"), FVector(0.0, 0.0, -50.0), FVector(5000.0, 5000.0, 50.0));
			const AModularTestProjectile& Grenade = World->Spawn(FVector(0.0, 0.0, 6.0));
			World->TickFor(5.0);
			TestEqual(TEXT("What was heard of it"), World->TakeEvents(), TEXT(""));
			TestTrue(TEXT("It rolled"), Grenade.GetActorLocation().X > 50.0);
			TestEqual(TEXT("Its velocity in the end"), Grenade.GetVelocity(), FVector::ZeroVector, 0.001f);
		});

		It("rolls on through a friend as if they weren't there, however uneven the frames are", [this]()
		{
			TArray<double> Distances;
			for (const bool bWithFriend : { false, true })
			{
				MakeWorld();
				FModularTestProjectileSettings Settings = MakeSettings(EModularProjectileImpact::Bounce);
				Settings.InitialSpeed = 600.0f;
				Settings.Gravity = 1.0f;
				Settings.Bounciness = 0.2f;
				Settings.OwnHitEffects = { World->MakeDamage(10.0f) };
				Settings.OwnHitEffects[0].Who = EModularHitWho::Enemies;
				World->SetProjectiles(Settings);
				World->AddWall(TEXT("Floor"), FVector(0.0, 0.0, -50.0), FVector(5000.0, 5000.0, 50.0));
				AModularTestShooter& Thrower = World->AddFighter(TEXT("Thrower"), FVector(-500.0, 0.0, 64.0), 1);
				if (bWithFriend)
				{
					World->AddFighter(TEXT("Friend"), FVector(150.0, 0.0, 64.0), 1);
				}

				const AModularTestProjectile& Grenade = World->Spawn(FVector(0.0, 0.0, 6.0), FRotator::ZeroRotator, nullptr, &Thrower);
				for (int32 Frame = 0; Frame < 300; ++Frame)
				{
					World->Tick(Frame % 2 == 0 ? 0.014f : 0.02f);
				}
				TestEqual(TEXT("Its velocity in the end"), Grenade.GetVelocity(), FVector::ZeroVector, 0.001f);
				Distances.Add(Grenade.GetActorLocation().X);
			}
			TestTrue(FString::Printf(TEXT("It rolls past where the friend stands, up to %.1f"), Distances[0]), Distances[0] > 250.0);
			TestEqual(TEXT("How far it rolls with the friend"), Distances[1], Distances[0], 10.0);
		});

		It("plays its Impact Cue on the user, with how fast it went into the surface", [this]()
		{
			FModularTestProjectileSettings Settings;
			Settings.ImpactCue = ModularTargetTestTags::Cue_Hit;
			World->SetProjectiles(Settings);
			UModularTestWeaponComponent& Hero = World->AddLauncher();
			World->GetDelivery<UModularWeaponDelivery_Projectile>(Hero).UpwardAngle = 60.0f;
			World->AddWall(TEXT("Wall"), FVector(1010.0, 0.0, 1000.0), FVector(10.0, 500.0, 5000.0));
			World->Shoot(Hero, 1.5);

			const TArray<FModularTestCue>& Cues = World->GetShooter(Hero).Cues;
			if (TestEqual(TEXT("How many cues played"), Cues.Num(), 1))
			{
				const FGameplayCueParameters& Cue = Cues[0].Parameters;
				TestTrue(TEXT("It's the Impact Cue"), Cues[0].Tag == ModularTargetTestTags::Cue_Hit && Cues[0].Event == EGameplayCueEvent::Executed);
				TestEqual(TEXT("How fast it went into the wall"), Cue.RawMagnitude, 1000.0f, 1.0f);
				TestEqual(TEXT("Where along X"), Cue.Location.X, 1000.0, 0.1);
				TestEqual(TEXT("Which way the wall faces"), FVector(Cue.Normal), FVector::BackwardVector, 0.001f);
			}
		});
	});

	Describe("At someone's capsule", [this]()
	{
		It("hits the part of their body that is behind it, with its hit zone", [this]()
		{
			World->SetProjectiles(MakeSettings(EModularProjectileImpact::Stick));
			UModularTestWeaponComponent& Hero = World->AddLauncher();
			AActor& Ogre = AddOgre();
			World->AddPart(Ogre, TEXT("Head"), FVector::ZeroVector, FVector(20.0));
			AddHead(Ogre, TEXT("Head"), 2.0f);

			const AModularTestProjectile& Arrow = World->Launch(Hero);
			World->TickFor(1.0);
			TestEqual(TEXT("Its hits"), World->TakeHits(Hero), TEXT("Ogre 20"));
			TestEqual(TEXT("What it met"), World->TakeEvents(), TEXT("Ogre at 980"));
			TestEqual(TEXT("Where it sticks"), Arrow.GetActorLocation().X, 975.0, 1.5);
			TestEqual(TEXT("The part it sticks in"), GetNameSafe(Arrow.GetRootComponent()->GetAttachParent()), TEXT("Head"));
		});

		It("hits them there when nothing of their body is behind it", [this]()
		{
			UModularTestWeaponComponent& Hero = World->AddLauncher();
			AActor& Ogre = AddOgre();
			World->AddPart(Ogre, TEXT("Head"), FVector(0.0, 0.0, 70.0), FVector(10.0));
			AddHead(Ogre, TEXT("Head"), 2.0f);
			TestEqual(TEXT("Its hits"), World->Shoot(Hero), TEXT("Ogre 10"));
			TestEqual(TEXT("What it met"), World->TakeEvents(), TEXT("Ogre at 960"));
		});

		It("hits the capsule itself when that is a hit zone", [this]()
		{
			UModularTestWeaponComponent& Hero = World->AddLauncher();
			AActor& Ogre = AddOgre();
			World->AddPart(Ogre, TEXT("Body"), FVector::ZeroVector, FVector(20.0));
			AddHead(Ogre, Ogre.GetRootComponent()->GetFName(), 3.0f);
			TestEqual(TEXT("Its hits"), World->Shoot(Hero), TEXT("Ogre 30"));
			TestEqual(TEXT("What it met"), World->TakeEvents(), TEXT("Ogre at 960"));
		});

		It("is stopped by a shield they hold in it", [this]()
		{
			UModularTestWeaponComponent& Hero = World->AddLauncher();
			AActor& Ogre = AddOgre();
			World->AddPart(Ogre, TEXT("Body"), FVector::ZeroVector, FVector(20.0));
			AActor& Shield = World->AddWall(TEXT("Shield"), FVector(970.0, 0.0, 64.0), FVector(2.0, 30.0, 30.0));
			World->Attach(Shield, Ogre);
			TestEqual(TEXT("Its hits"), World->Shoot(Hero), TEXT(""));
			TestEqual(TEXT("What it met"), World->TakeEvents(), TEXT("Shield at 968"));
		});
	});

	Describe("Launched again", [this]()
	{
		It("flies the new way with the new user, and can hit who launched it first", [this]()
		{
			UModularTestWeaponComponent& Hero = World->AddLauncher();
			UModularTestHitReceiver& Monk = World->AddPerson(TEXT("Monk"), FVector(500.0, 0.0, 64.0), 2);
			Monk.ListenTo(*UModularHitReceiverComponent::FindHitReceiver(Hero.GetOwner()));

			// They send it back in the middle of the hit.
			Monk.React = [&Monk](const FModularHit& Hit)
			{
				if (Hit.Target == Monk.GetOwner())
				{
					LaunchAgain(*CastChecked<AModularProjectile>(Hit.Source.Causer), *Monk.GetOwner(), FVector(-2000.0, 0.0, 0.0));
				}
			};
			TestEqual(TEXT("What On Hit of the first user told"), World->Shoot(Hero), TEXT("Monk 10"));
			TestEqual(TEXT("The hits"), World->TakeReceived(Monk), TEXT("Monk 10 by Hero, Hero 10 by Monk"));
			TestEqual(TEXT("How many are left"), World->CountProjectiles(), 0);
		});

		It("belongs to who sent it back", [this]()
		{
			UModularTestWeaponComponent& Hero = World->AddLauncher();
			AModularTestShooter& Monk = World->AddFighter(TEXT("Monk"), FVector(0.0, 5000.0, 0.0), 2);
			AModularTestProjectile& Arrow = World->Launch(Hero);
			World->TickFor(0.1);
			LaunchAgain(Arrow, Monk, FVector(0.0, 0.0, 2000.0));
			TestTrue(TEXT("The credit goes to them"), Arrow.GetHitSource().User == &Monk);
			TestTrue(TEXT("Its Instigator"), Arrow.GetInstigator() == &Monk);
			TestTrue(TEXT("Its Owner"), Arrow.GetOwner() == &Monk);
			TestEqual(TEXT("Its team"), static_cast<int32>(Arrow.GetGenericTeamId().GetId()), 2);
		});

		It("still leaves its Owner when someone else launches it from there, such as a rocket that waits in a turret", [this]()
		{
			FModularTestProjectileSettings Settings;
			Settings.InitialSpeed = 0.0f;
			World->SetProjectiles(Settings);
			AActor& Turret = World->AddWall(TEXT("Turret"), World->Eyes, FVector(100.0));
			AModularTestShooter& Gunner = World->AddFighter(TEXT("Gunner"), FVector(0.0, 5000.0, 0.0), 1);
			World->AddWall(TEXT("Wall"), FVector(1010.0, 0.0, 64.0), FVector(10.0, 200.0, 200.0));
			AModularTestProjectile& Rocket = World->Spawn(World->Eyes, FRotator::ZeroRotator, &Turret);
			World->TickFor(0.5);
			LaunchAgain(Rocket, Gunner, FVector(2000.0, 0.0, 0.0));
			World->TickFor(1.0);
			TestEqual(TEXT("What it met"), World->TakeEvents(), TEXT("Wall at 1000"));
		});

		It("flies the new way when On Impact launches it, or Unreal's Event Hit before that, whatever When It Hits says", [this]()
		{
			for (const EModularProjectileImpact WhenItHits : { EModularProjectileImpact::Disappear, EModularProjectileImpact::Explode, EModularProjectileImpact::Stick, EModularProjectileImpact::Bounce })
			{
				for (const bool bEventHit : { false, true })
				{
					MakeWorld();
					UModularTestWeaponComponent& Hero = World->AddLauncher();
					bool bLaunched = false;
					const auto LaunchOnce = [&bLaunched, &Hero](AModularTestProjectile& Projectile)
					{
						if (!bLaunched)
						{
							bLaunched = true;
							LaunchAgain(Projectile, *Hero.GetOwner(), FVector(0.0, 2000.0, 0.0));
						}
					};
					FModularTestProjectileSettings Settings = MakeSettings(WhenItHits);
					if (bEventHit)
					{
						Settings.OnEventHit = LaunchOnce;
					}
					else
					{
						Settings.OnImpact = [LaunchOnce](AModularTestProjectile& Projectile, const FHitResult&) { LaunchOnce(Projectile); };
					}
					World->SetProjectiles(Settings);
					World->AddWall(TEXT("Wall"), FVector(1010.0, 0.0, 64.0), FVector(10.0, 200.0, 200.0));
					World->AddTarget(TEXT("Goblin"), FVector(980.0, 700.0, 64.0));
					const FString Case = FString::Printf(TEXT(" with %s from %s"), *UEnum::GetValueAsString(WhenItHits), bEventHit ? TEXT("Event Hit") : TEXT("On Impact"));
					TestEqual(TEXT("Its hits") + Case, World->Shoot(Hero), TEXT("Goblin 10"));
				}
			}
		});

		It("flies on from whoever it hit without hitting them again, until it comes back to them", [this]()
		{
			for (const EModularProjectileImpact WhenItHits : { EModularProjectileImpact::Disappear, EModularProjectileImpact::Stick, EModularProjectileImpact::Bounce })
			{
				MakeWorld();
				UModularTestWeaponComponent& Hero = World->AddLauncher();
				World->AddPerson(TEXT("Goblin"), FVector(1000.0, 0.0, 64.0), 2);
				World->AddPerson(TEXT("Troll"), FVector(1500.0, 0.0, 64.0), 2);

				// Through the goblin to the troll, and from there back to the goblin.
				int32 Hits = 0;
				FModularTestProjectileSettings Settings = MakeSettings(WhenItHits);
				Settings.OnImpact = [&Hits, &Hero](AModularTestProjectile& Projectile, const FHitResult&)
				{
					++Hits;
					if (Hits <= 2)
					{
						LaunchAgain(Projectile, *Hero.GetOwner(), FVector(Hits == 1 ? 2000.0 : -2000.0, 0.0, 0.0));
					}
				};
				World->SetProjectiles(Settings);
				TestEqual(FString::Printf(TEXT("Its hits with %s"), *UEnum::GetValueAsString(WhenItHits)), World->Shoot(Hero, 1.1), TEXT("Goblin 10, Troll 10, Goblin 10"));
			}
		});

		It("doesn't go back and forth between two who stand in each other", [this]()
		{
			UModularTestWeaponComponent& Hero = World->AddLauncher();
			World->AddPerson(TEXT("Goblin"), FVector(1000.0, 0.0, 64.0), 2);
			World->AddPerson(TEXT("Troll"), FVector(1060.0, 0.0, 64.0), 2);
			FModularTestProjectileSettings Settings;
			Settings.OnImpact = [&Hero](AModularTestProjectile& Projectile, const FHitResult& HitResult)
			{
				LaunchAgain(Projectile, *Hero.GetOwner(), FVector(GetNameSafe(HitResult.GetActor()) == TEXT("Goblin") ? 2000.0 : -2000.0, 0.0, 0.0));
			};
			World->SetProjectiles(Settings);
			TestEqual(TEXT("Its hits"), World->Shoot(Hero), TEXT("Goblin 10, Troll 10"));
		});

		It("leaves whoever holds the shield it bounces off without hitting them", [this]()
		{
			UModularTestWeaponComponent& Hero = World->AddLauncher();
			AActor& Ogre = AddOgre();
			World->AddPart(Ogre, TEXT("Body"), FVector::ZeroVector, FVector(20.0));
			AActor& Shield = World->AddWall(TEXT("Shield"), FVector(970.0, 0.0, 64.0), FVector(2.0, 30.0, 30.0));
			World->Attach(Shield, Ogre);
			FModularTestProjectileSettings Settings;
			Settings.OnImpact = [&Hero](AModularTestProjectile& Projectile, const FHitResult&) { LaunchAgain(Projectile, *Hero.GetOwner(), FVector(-2000.0, 0.0, 0.0)); };
			World->SetProjectiles(Settings);
			TestEqual(TEXT("Its hits"), World->Shoot(Hero, 0.7), TEXT(""));
			TestEqual(TEXT("What it met"), World->TakeEvents(), TEXT("Shield at 968"));
		});

		It("comes out of whoever it sticks in without hitting them, such as an axe that's called back", [this]()
		{
			World->SetProjectiles(MakeSettings(EModularProjectileImpact::Stick));
			UModularTestWeaponComponent& Hero = World->AddLauncher();
			World->AddPerson(TEXT("Goblin"), FVector(1000.0, 0.0, 64.0), 2);
			AModularTestProjectile& Axe = World->Launch(Hero);
			World->TickFor(1.0);
			TestEqual(TEXT("Its hits until then"), World->TakeHits(Hero), TEXT("Goblin 10"));
			LaunchAgain(Axe, *Hero.GetOwner(), FVector(-2000.0, 0.0, 0.0));
			World->TickFor(0.3);
			TestEqual(TEXT("Its hits on the way back"), World->TakeHits(Hero), TEXT(""));
			TestTrue(FString::Printf(TEXT("It's on its way, at %.0f"), Axe.GetActorLocation().X), Axe.GetActorLocation().X < 500.0);
		});

		It("doesn't fall through the crate it lies on when it's kicked, and can hit that again", [this]()
		{
			FModularTestProjectileSettings Settings = MakeSettings(EModularProjectileImpact::Bounce);
			Settings.InitialSpeed = 0.0f;
			Settings.Gravity = 1.0f;
			Settings.OwnHitEffects = { World->MakeDamage(10.0f) };
			World->SetProjectiles(Settings);
			UModularTestHitReceiver& Crate = World->AddListener(TEXT("Crate"), FVector(0.0, 0.0, -50.0), FVector(2000.0, 2000.0, 50.0));
			AModularTestShooter& Monk = World->AddFighter(TEXT("Monk"), FVector(0.0, 1000.0, 64.0), 2);
			AModularTestProjectile& Grenade = World->Spawn(FVector(0.0, 0.0, 100.0));
			Grenade.Rename(TEXT("Grenade"));
			World->TickFor(4.0);
			LaunchAgain(Grenade, Monk, FVector(300.0, 0.0, -100.0));
			World->TickFor(2.0);
			TestTrue(FString::Printf(TEXT("It rolled to %s"), *Grenade.GetActorLocation().ToCompactString()), Grenade.GetActorLocation().X > 50.0 && FMath::IsNearlyEqual(Grenade.GetActorLocation().Z, 5.0, 1.5));
			TestEqual(TEXT("What the crate heard of"), World->TakeReceived(Crate), TEXT("Crate 10 by Grenade, Crate 10 by Monk"));
		});

		It("can hit a character after it lay in nobody's way", [this]()
		{
			World->SetProjectiles(MakeSettings(EModularProjectileImpact::Stick));
			UModularTestWeaponComponent& Hero = World->AddLauncher();
			World->AddWall(TEXT("Wall"), FVector(1010.0, 0.0, 64.0), FVector(10.0, 200.0, 200.0));
			AActor& Goblin = World->AddCharacter(FVector(990.0, 600.0, 64.0));
			Goblin.Rename(TEXT("Goblin"));
			World->AddReceiver(Goblin);
			AModularTestProjectile& Arrow = World->Launch(Hero);
			World->TickFor(1.0);
			LaunchAgain(Arrow, *Hero.GetOwner(), FVector(0.0, 2000.0, 0.0));
			World->TickFor(1.0);
			TestEqual(TEXT("Its hits"), World->TakeHits(Hero), TEXT("Goblin 10"));
		});

		It("still counts for the attack's costs with the same user, and not with someone else", [this]()
		{
			for (const bool bSameUser : { true, false })
			{
				MakeWorld();
				UModularWeaponDefinition& Bow = World->MakeLauncher(TEXT("Bow"));
				UModularWeaponAction_Attack& Attack = *CastChecked<UModularWeaponAction_Attack>(Bow.Actions[0]);
				Attack.Costs.Add(&World->MakePart<UModularTestCost_Jam>(Attack));
				UModularTestWeaponComponent& Hero = World->AddLauncher(Bow);
				AActor& Monk = World->AddFighter(TEXT("Monk"), FVector(0.0, 5000.0, 64.0), 2);
				World->AddTarget(TEXT("Goblin"), FVector(200.0, 1000.0, 64.0));

				AModularTestProjectile& Arrow = World->Launch(Hero);
				World->TickFor(0.1);
				LaunchAgain(Arrow, bSameUser ? *Hero.GetOwner() : Monk, FVector(0.0, 2000.0, 0.0));
				World->TickFor(1.0);
				const FString Case = bSameUser ? TEXT(" with the same user") : TEXT(" with someone else");
				TestEqual(TEXT("Its hits") + Case, World->TakeHits(Hero), bSameUser ? TEXT("Goblin 10") : TEXT(""));
				TestEqual(TEXT("How many hits the cost heard of") + Case, CastChecked<UModularTestCost_Jam>(World->GetAttack(Hero).Costs[0])->Hits, bSameUser ? 1 : 0);
			}
		});

		It("has its whole Initial Life Span again", [this]()
		{
			FModularTestProjectileSettings Settings;
			Settings.InitialSpeed = 100.0f;
			Settings.LifeSpan = 1.0f;
			World->SetProjectiles(Settings);
			UModularTestWeaponComponent& Hero = World->AddLauncher();
			AModularTestProjectile& Balloon = World->Launch(Hero);
			World->TickFor(0.8);
			LaunchAgain(Balloon, *Hero.GetOwner(), FVector(100.0, 0.0, 0.0));
			World->TickFor(0.8);
			TestEqual(TEXT("How many there are 0.8 seconds later"), World->CountProjectiles(), 1);
			World->TickFor(0.4);
			TestEqual(TEXT("How many there are 1.2 seconds later"), World->CountProjectiles(), 0);
		});

		It("only starts to move then with its Movement's Auto Activate off, such as a grenade in someone's hand", [this]()
		{
			FModularTestProjectileSettings Settings;
			Settings.bAutoActivate = false;
			World->SetProjectiles(Settings);
			AModularTestShooter& Monk = World->AddFighter(TEXT("Monk"), World->Eyes, 1);
			AModularTestProjectile& Grenade = World->Spawn(World->Eyes, FRotator::ZeroRotator, &Monk, &Monk);
			World->Attach(Grenade, Monk);
			World->TickFor(0.5);
			TestEqual(TEXT("Where it is while they hold it"), Grenade.GetActorLocation(), World->Eyes, 0.01f);
			LaunchAgain(Grenade, Monk, FVector(2000.0, 0.0, 0.0));
			World->TickFor(0.25, 0.05f);
			TestEqual(TEXT("Where it is a quarter of a second after they threw it"), Grenade.GetActorLocation(), FVector(500.0, 0.0, 64.0), 1.0f);

			MakeWorld();
			World->SetProjectiles(Settings);
			const AModularTestProjectile& Rocket = World->Launch(World->AddLauncher());
			World->TickFor(0.25, 0.05f);
			TestEqual(TEXT("Where one is a quarter of a second after a weapon launched it"), Rocket.GetActorLocation(), FVector(500.0, 0.0, 64.0), 1.0f);
		});

		It("comes loose from what it's stuck in, and its times and its distance start again", [this]()
		{
			FModularTestProjectileSettings Settings = MakeSettings(EModularProjectileImpact::Stick);
			Settings.Explosion.AfterSeconds = 1.0f;
			Settings.Explosion.Radius = 100.0f;
			World->SetProjectiles(Settings);
			UModularTestWeaponComponent& Hero = World->AddLauncher();
			World->AddWall(TEXT("Wall"), FVector(1010.0, 0.0, 64.0), FVector(10.0, 200.0, 200.0));

			AModularTestProjectile& Mine = World->Launch(Hero);
			World->TickFor(0.9);
			TestTrue(TEXT("It sticks in the wall"), Mine.GetRootComponent()->GetAttachParent() != nullptr);
			World->TakeTold();

			const double Start = World->GetTime();
			const double From = Mine.GetActorLocation().X;
			LaunchAgain(Mine, *Hero.GetOwner(), FVector(-1000.0, 0.0, 0.0));
			TestTrue(TEXT("It came loose"), Mine.GetRootComponent()->GetAttachParent() == nullptr);
			World->TickFor(1.5);
			const TArray<FModularTestProjectileEvent> Told = World->TakeTold();
			if (TestEqual(TEXT("How often it told something"), Told.Num(), 1))
			{
				TestEqual(TEXT("When it exploded, from the second launch on"), Told[0].Time - Start, 1.0, 0.02);
				TestEqual(TEXT("How far it flew until then"), From - Told[0].Place.X, 1000.0, 2.0);
			}
		});

		It("counts By Distance from where it was launched last", [this]()
		{
			World->SetProjectiles(MakeSettings(EModularProjectileImpact::Stick));
			UModularTestWeaponComponent& Hero = World->AddLauncher();
			World->GetAttack(Hero).HitEffects[0].Amount = 1000.0f;
			World->GetAttack(Hero).HitEffects[0].ByDistance = World->MakeFading();
			World->AddWall(TEXT("Wall"), FVector(1010.0, 0.0, 64.0), FVector(10.0, 200.0, 200.0));
			AModularTestProjectile& Arrow = World->Launch(Hero);
			World->TickFor(1.0);

			// From about 995 to the near side of the goblin at 995 along Y, so 400 away.
			UModularTestHitReceiver& Goblin = World->AddListener(TEXT("Goblin"), FVector(990.0, 450.0, 64.0));
			LaunchAgain(Arrow, *Hero.GetOwner(), FVector(0.0, 2000.0, 0.0));
			World->TickFor(1.0);
			if (TestEqual(TEXT("How often it hit the goblin"), Goblin.Received.Num(), 1))
			{
				TestEqual(TEXT("Its damage 400 from there"), Goblin.Received[0].GetTotal(EModularHitType::Damage), 600.0f, 1.0f);
			}
		});
	});

	Describe("Once its weapon isn't out any more", [this]()
	{
		It("still tells On Hit and the attack's costs", [this]()
		{
			UModularWeaponDefinition& Bow = World->MakeLauncher(TEXT("Bow"));
			UModularWeaponAction_Attack& Attack = *CastChecked<UModularWeaponAction_Attack>(Bow.Actions[0]);
			Attack.Costs.Add(&World->MakePart<UModularTestCost_Jam>(Attack));
			UModularTestWeaponComponent& Hero = World->AddLauncher(Bow);
			World->AddTarget(TEXT("Goblin"), FVector(1000.0, 0.0, 64.0));

			World->Launch(Hero);
			Hero.PutAwayWeapon();
			World->TickFor(1.0);
			TestTrue(TEXT("The bow is away"), World->GetWeapon(Hero).GetState() == EModularWeaponState::PutAway);
			TestEqual(TEXT("Its hits"), World->TakeHits(Hero), TEXT("Goblin 10"));
			TestEqual(TEXT("How many hits the cost heard of"), CastChecked<UModularTestCost_Jam>(World->GetAttack(Hero).Costs[0])->Hits, 1);
		});

		It("still tells On Hit when its user doesn't have the weapon any more, such as their last grenade", [this]()
		{
			UModularWeaponDefinition& Grenade = World->MakeLauncher(TEXT("Grenade"));
			UModularWeaponAction_Attack& Attack = *CastChecked<UModularWeaponAction_Attack>(Grenade.Actions[0]);
			Attack.Trigger = &World->MakePart<UModularWeaponTrigger_Press>(Attack);
			Attack.Costs.Add(&World->MakePart<UModularWeaponCost_UseUp>(Attack));
			UModularTestWeaponComponent& Hero = World->AddLauncher(Grenade);
			World->AddTarget(TEXT("Goblin"), FVector(1500.0, 0.0, 64.0));
			Hero.StartAction(ModularWeaponsTags::Weapon_Action_Attack);
			World->TickFor(0.5);
			TestEqual(TEXT("How many weapons they have as it flies"), Hero.GetWeapons().Num(), 0);
			World->TickFor(0.5);
			TestEqual(TEXT("Its hits"), World->TakeHits(Hero), TEXT("Goblin 10"));
		});

		It("still knows its user's friends when they're dead and their body lies there", [this]()
		{
			UModularTestWeaponComponent& Hero = World->AddLauncher();
			World->GetAttack(Hero).HitEffects[0].Who = EModularHitWho::Enemies;
			World->SetTeam(World->GetShooter(Hero), 1);
			World->AddPerson(TEXT("Friend"), FVector(500.0, 0.0, 64.0), 1);
			World->AddPerson(TEXT("Enemy"), FVector(1000.0, 0.0, 64.0), 2);

			World->Launch(Hero);
			AController* Controller = World->GetShooter(Hero).GetController();
			if (!TestNotNull(TEXT("Who controls them"), Controller))
			{
				return;
			}
			Controller->UnPossess();
			TestTrue(TEXT("Their body has no team"), UModularDamageLibrary::FindTeam(&World->GetShooter(Hero)) == FGenericTeamId::NoTeam);
			World->TickFor(1.0);
			TestEqual(TEXT("Its hits"), World->TakeHits(Hero), TEXT("Enemy 10"));
		});

		It("still knows its user's friends when they're gone too", [this]()
		{
			UModularTestWeaponComponent& Hero = World->AddLauncher();
			World->GetAttack(Hero).HitEffects[0].Who = EModularHitWho::Enemies;
			World->SetTeam(World->GetShooter(Hero), 1);
			UModularTestHitReceiver& Friend = World->AddPerson(TEXT("Friend"), FVector(500.0, 0.0, 64.0), 1);
			UModularTestHitReceiver& Enemy = World->AddPerson(TEXT("Enemy"), FVector(1000.0, 0.0, 64.0), 2);

			AModularTestProjectile& Arrow = World->Launch(Hero);
			Arrow.Rename(TEXT("Arrow"));
			World->GetShooter(Hero).Destroy();
			World->TickFor(1.0);
			TestEqual(TEXT("What the friend heard of"), World->TakeReceived(Friend), TEXT(""));
			TestEqual(TEXT("What the enemy heard of"), World->TakeReceived(Enemy), TEXT("Enemy 10 by Arrow"));
		});
	});

	Describe("What the game does in the middle of a hit", [this]()
	{
		It("can be to destroy the projectile", [this]()
		{
			for (const EModularProjectileImpact WhenItHits : { EModularProjectileImpact::Disappear, EModularProjectileImpact::Explode, EModularProjectileImpact::Stick, EModularProjectileImpact::Bounce })
			{
				for (const int32 MaxTargets : { 1, 2 })
				{
					MakeWorld();
					FModularTestProjectileSettings Settings = MakeSettings(WhenItHits);
					Settings.MaxTargets = MaxTargets;
					Settings.OnImpact = [](AModularTestProjectile& Projectile, const FHitResult&) { Projectile.Destroy(); };
					World->SetProjectiles(Settings);
					UModularTestWeaponComponent& Hero = World->AddLauncher();
					World->AddTarget(TEXT("Goblin"), FVector(500.0, 0.0, 64.0));
					World->AddTarget(TEXT("Troll"), FVector(1000.0, 0.0, 64.0));
					const FString Case = FString::Printf(TEXT(" with %s and a Max Targets of %d"), *UEnum::GetValueAsString(WhenItHits), MaxTargets);
					TestEqual(TEXT("Its hits") + Case, World->Shoot(Hero), TEXT("Goblin 10"));
					TestEqual(TEXT("What it met") + Case, World->TakeEvents(), TEXT("Goblin at 450"));
					TestEqual(TEXT("How many are left") + Case, World->CountProjectiles(), 0);
				}
			}
		});

		It("can be to destroy whom it hit, or its user", [this]()
		{
			for (const EModularProjectileImpact WhenItHits : { EModularProjectileImpact::Disappear, EModularProjectileImpact::Stick, EModularProjectileImpact::Bounce })
			{
				for (const bool bUser : { false, true })
				{
					MakeWorld(WhenItHits);
					UModularTestWeaponComponent& Hero = World->AddLauncher();
					AModularTestShooter& Shooter = World->GetShooter(Hero);
					World->AddListener(TEXT("Goblin"), FVector(500.0, 0.0, 64.0)).React = [bUser, &Shooter](const FModularHit& Hit)
					{
						(bUser ? static_cast<AActor*>(&Shooter) : Hit.Target.Get())->Destroy();
					};
					World->Launch(Hero);
					World->TickFor(1.0);

					const FString Case = FString::Printf(TEXT(" with %s when it destroys %s"), *UEnum::GetValueAsString(WhenItHits), bUser ? TEXT("the user") : TEXT("the target"));
					TestEqual(TEXT("How often it hit something") + Case, World->TakeTold().Num(), 1);
					const bool bIsStillThere = WhenItHits == EModularProjectileImpact::Bounce || (WhenItHits == EModularProjectileImpact::Stick && bUser);
					TestEqual(TEXT("How many are left") + Case, World->CountProjectiles(), bIsStillThere ? 1 : 0);
				}
			}
		});

		It("can be to destroy whom it hit between two of its Hit Effects", [this]()
		{
			UModularTestWeaponComponent& Hero = World->AddLauncher();
			TArray<FModularWeaponHitEffect>& HitEffects = World->GetAttack(Hero).HitEffects;
			HitEffects[0].Effect = UModularTestEffect_Amount::StaticClass();
			HitEffects.Add(FModularWeaponHitEffect(HitEffects[0]));
			AActor& Ogre = AddOgre();
			int32 Applied = 0;
			World->GetAbilitySystem(Ogre).OnGameplayEffectAppliedDelegateToSelf.AddLambda([&Applied, &Ogre](UAbilitySystemComponent*, const FGameplayEffectSpec&, FActiveGameplayEffectHandle)
			{
				++Applied;
				Ogre.Destroy();
			});
			World->Launch(Hero);
			World->TickFor(1.0);
			TestEqual(TEXT("How many effects they got"), Applied, 1);
			TestEqual(TEXT("How many are left"), World->CountProjectiles(), 0);
		});
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS
