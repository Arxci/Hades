#include "Projectiles/ModularProjectile.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "AIController.h"
#include "Engine/World.h"
#include "GameFramework/ProjectileMovementComponent.h"
#include "Misc/AutomationTest.h"

#include "Actions/ModularWeaponAction.h"
#include "ModularProjectileTestWorld.h"
#include "ModularWeapon.h"
#include "ModularWeaponsLibrary.h"
#include "ModularWeaponsTags.h"
#include "Parts/ModularWeaponDelivery.h"
#include "Parts/ModularWeaponTrigger.h"

BEGIN_DEFINE_SPEC(FModularProjectileLaunchSpec, "ModularWeapons.ProjectileLaunch", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
	TUniquePtr<FModularProjectileTestWorld> World;

	/** A new world, for the next case of a test that has several. */
	void MakeWorld();

	/** How the attack of someone's first weapon launches. */
	UModularWeaponDelivery_Projectile& DeliveryOf(const UModularWeaponComponent& Weapons) const;
END_DEFINE_SPEC(FModularProjectileLaunchSpec)

void FModularProjectileLaunchSpec::MakeWorld()
{
	World.Reset();
	World = MakeUnique<FModularProjectileTestWorld>(*this);
}

UModularWeaponDelivery_Projectile& FModularProjectileLaunchSpec::DeliveryOf(const UModularWeaponComponent& Weapons) const
{
	return World->GetDelivery<UModularWeaponDelivery_Projectile>(Weapons);
}

void FModularProjectileLaunchSpec::Define()
{
	using namespace ModularWeaponTestTags;

	BeforeEach([this]()
	{
		MakeWorld();
	});

	AfterEach([this]()
	{
		World.Reset();
	});

	Describe("A weapon's projectile", [this]()
	{
		It("starts at the muzzle, and meets the very point the user aims at", [this]()
		{
			const FVector Muzzle = FVector(50.0, 30.0, 64.0);
			for (const double Distance : { 200.0, 3000.0 })
			{
				MakeWorld();
				UModularTestWeaponComponent& Hero = World->AddLauncher(Muzzle);
				World->AddWall(TEXT("Wall"), FVector(Distance + 50.0, 0.0, 64.0), FVector(50.0, 500.0, 500.0));

				TestEqual(TEXT("Where it starts"), World->Launch(Hero).GetActorLocation(), Muzzle, 0.01f);
				World->TickFor(2.0);
				const TArray<FModularTestProjectileEvent> Told = World->TakeTold();
				if (TestEqual(TEXT("How often it hit something"), Told.Num(), 1) && Told[0].HitResult)
				{
					// It's 5 thick to each side and comes from the side, so it touches the wall a little before its middle is there.
					TestEqual(FString::Printf(TEXT("Where it hits the wall %g away"), Distance), Told[0].HitResult->ImpactPoint, FVector(Distance, 0.0, 64.0), 1.5f);
				}
			}
		});

		It("goes toward a point 100 meters away when the user aims at nothing", [this]()
		{
			const FVector Muzzle = FVector(50.0, 30.0, 54.0);
			UModularTestWeaponComponent& Hero = World->AddLauncher(Muzzle);
			const FVector Direction = (World->Eyes + FVector(10000.0, 0.0, 0.0) - Muzzle).GetSafeNormal();
			TestEqual(TEXT("Its velocity"), World->Launch(Hero).GetVelocity(), Direction * 2000.0, 0.1f);
		});

		It("starts where the player sees the muzzle", [this]()
		{
			UModularTestWeaponComponent& Hero = World->AddLauncher(FVector(50.0, 10.0, 54.0));
			const UModularWeapon& Bow = World->GetWeapon(Hero);
			CastChecked<UModularTestMesh>(Bow.FindMeshWithSocket(TEXT("Muzzle")))->SetFirstPersonPrimitiveType(EFirstPersonPrimitiveType::FirstPerson);
			World->AddPlayerController(Hero).SetFirstPerson(50.0f);

			const FVector Seen = Bow.GetWeaponSocketTransform(TEXT("Muzzle"), true).GetLocation();
			TestFalse(TEXT("The player sees it where it is"), Seen.Equals(Bow.GetWeaponSocketTransform(TEXT("Muzzle")).GetLocation(), 1.0));
			TestEqual(TEXT("Where it starts"), World->Launch(Hero).GetActorLocation(), Seen, 0.01f);
		});

		It("starts on the user's side of a wall that the muzzle is in or behind", [this]()
		{
			for (const double Muzzle : { 100.0, 150.0 })
			{
				MakeWorld();
				UModularTestWeaponComponent& Hero = World->AddLauncher(FVector(Muzzle, 0.0, 64.0));
				World->AddWall(TEXT("Wall"), FVector(100.0, 0.0, 64.0), FVector(10.0, 200.0, 200.0));
				World->AddTarget(TEXT("Goblin"), FVector(300.0, 0.0, 64.0));

				TestEqual(FString::Printf(TEXT("Its hits with the muzzle at %g"), Muzzle), World->Shoot(Hero), TEXT(""));
				TestEqual(FString::Printf(TEXT("What it met with the muzzle at %g"), Muzzle), World->TakeEvents(), TEXT("Wall at 90"));
			}
		});

		It("hits an enemy who stands so close that the muzzle is in them or past them", [this]()
		{
			for (const double Muzzle : { 100.0, 170.0 })
			{
				MakeWorld();
				UModularTestWeaponComponent& Hero = World->AddLauncher(FVector(Muzzle, 0.0, 64.0));
				World->AddTarget(TEXT("Goblin"), FVector(100.0, 0.0, 64.0));
				TestEqual(FString::Printf(TEXT("Its hits with the muzzle at %g"), Muzzle), World->Shoot(Hero), TEXT("Goblin 10"));
			}
		});

		It("flies the way the user aims when the muzzle is past what they aim at", [this]()
		{
			UModularTestWeaponComponent& Hero = World->AddLauncher(FVector(100.0, 30.0, 64.0));
			World->AddWall(TEXT("Post"), FVector(80.0, 0.0, 64.0), FVector(5.0, 5.0, 200.0));

			const AModularTestProjectile& Arrow = World->Launch(Hero);
			TestEqual(TEXT("Where it starts"), Arrow.GetActorLocation(), FVector(100.0, 30.0, 64.0), 0.01f);
			TestEqual(TEXT("Its velocity"), Arrow.GetVelocity(), FVector(2000.0, 0.0, 0.0), 0.1f);
		});

		It("starts right under a low ceiling too, where it's too thick to fit at the user's eyes", [this]()
		{
			// The ceiling is 3 above their eyes, and it's 5 thick to each side.
			const FVector Muzzle = FVector(100.0, 0.0, 44.0);
			UModularTestWeaponComponent& Hero = World->AddLauncher(Muzzle);
			World->AddWall(TEXT("Ceiling"), World->Eyes + FVector(0.0, 0.0, 53.0), FVector(500.0, 500.0, 50.0));
			TestEqual(TEXT("Where it starts"), World->Launch(Hero).GetActorLocation(), Muzzle, 0.01f);
			World->AddWall(TEXT("Wall"), FVector(70.0, 0.0, 0.0), FVector(10.0, 200.0, 200.0));
			const double Place = World->Launch(Hero).GetActorLocation().X;
			TestTrue(FString::Printf(TEXT("It starts at %.1f, before a wall at 60"), Place), Place > 0.0 && Place < 60.0);
		});

		It("comes as often as Count says, each time with a direction of its own within the whole spread", [this]()
		{
			UModularTestWeaponComponent& Hero = World->AddLauncher();
			DeliveryOf(Hero).Count = 100.0f;
			FModularAttack Attack = World->MakeAttack(Hero);
			Attack.Spread = 10.0f;
			Attack.Action->Delivery->Deliver(Attack);

			const TArray<AModularTestProjectile*> Arrows = World->TakeStarted();
			TestEqual(TEXT("How many it launched"), Arrows.Num(), 100);
			double Widest = 0.0;
			for (int32 Index = 0; Index < Arrows.Num(); ++Index)
			{
				const FVector Direction = Arrows[Index]->GetVelocity().GetSafeNormal();
				const double Strayed = FMath::RadiansToDegrees(FMath::Acos(Direction.X));
				Widest = FMath::Max(Widest, Strayed);
				TestTrue(FString::Printf(TEXT("Number %d strays by %.2f degrees"), Index, Strayed), Strayed <= 10.01);
				TestEqual(TEXT("Which way it faces"), Arrows[Index]->GetActorForwardVector(), Direction, 0.001f);
				TestFalse(TEXT("Two of them go the same way"), Index > 0 && Direction.Equals(Arrows[Index - 1]->GetVelocity().GetSafeNormal(), 0.000001));
			}
			TestTrue(FString::Printf(TEXT("One of them strays by %.2f degrees"), Widest), Widest > 8.0);
		});

		It("doesn't come from an attack whose Projectile is empty", [this]()
		{
			UModularTestWeaponComponent& Hero = World->AddLauncher();
			DeliveryOf(Hero).Projectile.Reset();
			World->Deliver(Hero);
			TestEqual(TEXT("How many there are"), World->CountProjectiles(), 0);
		});

		It("never meets the others of the same attack", [this]()
		{
			UModularTestWeaponComponent& Hero = World->AddLauncher();
			DeliveryOf(Hero).Count = 3.0f;
			World->AddTarget(TEXT("Goblin"), FVector(1000.0, 0.0, 64.0));
			World->Deliver(Hero);

			// Each could be hit, and one is slower and further ahead, so the others have to pass it.
			const TArray<AModularTestProjectile*> Arrows = World->TakeStarted();
			if (TestEqual(TEXT("How many it launched"), Arrows.Num(), 3))
			{
				for (AModularTestProjectile* Arrow : Arrows)
				{
					World->AddReceiver(*Arrow);
				}
				Arrows[0]->SetActorLocation(FVector(300.0, 0.0, 64.0));
				Arrows[0]->Movement->Velocity = FVector(100.0, 0.0, 0.0);
				World->TickFor(1.0);
				TestEqual(TEXT("Their hits"), World->TakeHits(Hero), TEXT("Goblin 10, Goblin 10"));
				TestEqual(TEXT("What they met"), World->TakeEvents(), TEXT("Goblin at 950, Goblin at 950"));
			}
		});

		It("starts at the Speed of the delivery, or else at its own Initial Speed", [this]()
		{
			UModularTestWeaponComponent& Hero = World->AddLauncher();
			TestEqual(TEXT("With a Speed of 0"), World->Launch(Hero).GetVelocity(), FVector(2000.0, 0.0, 0.0), 0.1f);
			DeliveryOf(Hero).Speed = 900.0f;
			TestEqual(TEXT("With a Speed of 900"), World->Launch(Hero).GetVelocity(), FVector(900.0, 0.0, 0.0), 0.1f);
		});

		It("isn't slowed down by a lower Max Speed of its own", [this]()
		{
			FModularTestProjectileSettings Settings;
			Settings.MaxSpeed = 1000.0f;
			World->SetProjectiles(Settings);
			UModularTestWeaponComponent& Hero = World->AddLauncher();
			DeliveryOf(Hero).Speed = 3000.0f;

			const AModularTestProjectile& Arrow = World->Launch(Hero);
			World->TickFor(0.5, 0.05f);
			TestEqual(TEXT("Where it is after half a second"), Arrow.GetActorLocation(), FVector(1500.0, 0.0, 64.0), 1.0f);
		});

		It("starts slower by how far the attack was charged only with Charge Changes Speed", [this]()
		{
			UModularTestWeaponComponent& Hero = World->AddLauncher();
			World->AddTarget(TEXT("Goblin"), FVector(500.0, 0.0, 64.0));
			TestEqual(TEXT("Without it"), World->Launch(Hero, 0.5f).GetVelocity(), FVector(2000.0, 0.0, 0.0), 0.1f);
			DeliveryOf(Hero).bChargeChangesSpeed = true;
			TestEqual(TEXT("With it"), World->Launch(Hero, 0.5f).GetVelocity(), FVector(1000.0, 0.0, 0.0), 0.1f);

			World->TickFor(1.0);
			TestEqual(TEXT("Both do half the damage"), World->TakeHits(Hero), TEXT("Goblin 5, Goblin 5"));
		});

		It("starts above where the user aims by the Upward Angle, and straight up at most", [this]()
		{
			UModularTestWeaponComponent& Hero = World->AddLauncher();
			AModularTestCamera& Camera = World->AddPlayerController(Hero);
			DeliveryOf(Hero).UpwardAngle = 10.0f;
			for (const double Aim : { 0.0, 30.0, 85.0 })
			{
				Camera.Look(World->Eyes, FRotator(Aim, 0.0, 0.0));
				const FVector Velocity = World->Launch(Hero).GetVelocity();
				TestEqual(FString::Printf(TEXT("How far up it starts when they aim up by %g degrees"), Aim), FMath::RadiansToDegrees(FMath::Asin(Velocity.Z / 2000.0)), FMath::Min(Aim + 10.0, 90.0), 0.1);
				TestTrue(TEXT("It doesn't go back over their head"), Velocity.X > -1.0);
			}
		});

		It("explodes as far as the delivery's Explosion Radius says, or else its own", [this]()
		{
			FModularTestProjectileSettings Settings;
			Settings.Explosion.Radius = 300.0f;
			World->SetProjectiles(Settings);
			UModularTestWeaponComponent& Hero = World->AddLauncher();
			TestEqual(TEXT("With an Explosion Radius of 0"), World->Launch(Hero).Explosion.Radius, 300.0f);
			DeliveryOf(Hero).ExplosionRadius = 500.0f;
			TestEqual(TEXT("With an Explosion Radius of 500"), World->Launch(Hero).Explosion.Radius, 500.0f);
		});

		It("takes all these numbers from the weapon's stats too", [this]()
		{
			UModularWeaponDefinition& Bow = World->MakeLauncher(TEXT("Bow"));
			World->AddStat(Bow, Stat_Damage, 2.0f);
			UModularTestWeaponComponent& Hero = World->AddLauncher(Bow);
			UModularWeaponDelivery_Projectile& Delivery = DeliveryOf(Hero);
			Delivery.Count = World->MakeNumber(1.0f, Stat_Damage);
			Delivery.Speed = World->MakeNumber(500.0f, Stat_Damage);
			Delivery.ExplosionRadius = World->MakeNumber(100.0f, Stat_Damage);
			World->Deliver(Hero);

			const TArray<AModularTestProjectile*> Arrows = World->TakeStarted();
			TestEqual(TEXT("How many it launched"), Arrows.Num(), 2);
			for (const AModularTestProjectile* Arrow : Arrows)
			{
				TestEqual(TEXT("Its velocity"), Arrow->GetVelocity(), FVector(1000.0, 0.0, 0.0), 0.1f);
				TestEqual(TEXT("How far it explodes"), Arrow->Explosion.Radius, 200.0f);
			}
		});

		It("knows who launched it, and with what", [this]()
		{
			UModularWeaponDefinition& Bow = World->MakeLauncher(TEXT("Bow"));
			Bow.Tags.AddTag(ModularTargetTestTags::Type_Rifle);
			UModularTestWeaponComponent& Hero = World->AddShooter({ World->MakeStart(Bow, true, 3) });
			World->AddSocket(*Hero.GetOwner(), TEXT("Muzzle"), FTransform(World->Eyes));

			const AModularTestProjectile& Arrow = World->Launch(Hero, 0.5f);
			const FModularHitSource& Source = Arrow.GetHitSource();
			TestTrue(TEXT("Its Instigator is the user"), Arrow.GetInstigator() == &World->GetShooter(Hero));
			TestTrue(TEXT("The credit goes to the user"), Source.User == &World->GetShooter(Hero));
			TestTrue(TEXT("It did it itself"), Source.Causer == &Arrow);
			TestTrue(TEXT("It came from the weapon"), Source.SourceObject == &World->GetWeapon(Hero));
			TestTrue(TEXT("It has the weapon's tags"), Source.Tags.HasTagExact(ModularTargetTestTags::Type_Rifle));
			TestEqual(TEXT("Its level"), Source.Level, 3.0f);
			TestEqual(TEXT("Its strength"), Source.Strength, 0.5f);
			TestEqual(TEXT("How many Hit Effects it has"), Arrow.GetHitEffects().Num(), 1);
		});

		It("keeps the damage it was launched with, and the next one has the new", [this]()
		{
			UModularWeaponDefinition& Bow = World->MakeLauncher(TEXT("Bow"));
			World->AddStat(Bow, Stat_Damage, 25.0f);
			UModularWeaponAction_Attack& Attack = *CastChecked<UModularWeaponAction_Attack>(Bow.Actions[0]);
			Attack.HitEffects[0].Amount = 1.0f;
			Attack.HitEffects[0].AmountStat = Stat_Damage;
			UModularTestWeaponComponent& Hero = World->AddLauncher(Bow);
			World->AddTarget(TEXT("Goblin"), FVector(1000.0, 0.0, 64.0));

			World->Launch(Hero);
			Bow.Stats[0].Number = 50.0f;
			World->Launch(Hero);
			World->TickFor(1.0);
			TestEqual(TEXT("Their hits"), World->TakeHits(Hero), TEXT("Goblin 25, Goblin 50"));
		});

		It("doesn't move yet in the frame it's launched in", [this]()
		{
			UModularWeaponDefinition& Bow = World->MakeLauncher(TEXT("Bow"));
			UModularWeaponAction_Attack& Attack = *CastChecked<UModularWeaponAction_Attack>(Bow.Actions[0]);
			Attack.Trigger = &World->MakePart<UModularWeaponTrigger_Hold>(Attack);
			Attack.Trigger->TimeBetweenAttacks = 0.1f;
			UModularTestWeaponComponent& Hero = World->AddLauncher(Bow);

			// The first one starts with the press, between two frames. The next one starts in the middle of a frame, before that moves projectiles.
			Hero.StartAction(ModularWeaponsTags::Weapon_Action_Attack);
			TestEqual(TEXT("How many the press launches"), World->TakeStarted().Num(), 1);
			TArray<AModularTestProjectile*> Next;
			for (int32 Frame = 0; Frame < 20 && Next.IsEmpty(); ++Frame)
			{
				World->Tick();
				Next = World->TakeStarted();
			}
			if (TestEqual(TEXT("How many the hold launches in one frame"), Next.Num(), 1))
			{
				TestEqual(TEXT("Where it is after the frame it started in"), Next[0]->GetActorLocation(), World->Eyes, 0.01f);
				World->Tick();
				TestEqual(TEXT("Where it is a frame later"), Next[0]->GetActorLocation(), World->Eyes + FVector(2000.0 / 60.0, 0.0, 0.0), 0.1f);
			}
		});

		It("has its class loaded once the weapon is out", [this]()
		{
			// Only that it's in memory counts here, so any Blueprint of the engine does.
			const FSoftObjectPath Class(TEXT("/Engine/EngineSky/BP_Sky_Sphere.BP_Sky_Sphere_C"));
			if (Class.ResolveObject())
			{
				AddWarning(FString::Printf(TEXT("%s is in memory already, so this test can't see whether a weapon loads it."), *Class.ToString()));
				return;
			}
			UModularWeaponDefinition& Bow = World->MakeLauncher(TEXT("Bow"));
			CastChecked<UModularWeaponDelivery_Projectile>(CastChecked<UModularWeaponAction_Attack>(Bow.Actions[0])->Delivery)->Projectile = TSoftClassPtr<AModularProjectile>(Class);
			World->AddLauncher(Bow);
			TestNotNull(TEXT("The class"), Class.ResolveObject());
		});
	});

	Describe("Launch Weapon Projectile", [this]()
	{
		It("launches one from the muzzle, as it's told", [this]()
		{
			const FVector Muzzle = FVector(50.0, 0.0, 64.0);
			UModularTestWeaponComponent& Hero = World->AddLauncher(Muzzle);
			World->AddTarget(TEXT("Goblin"), FVector(50.0, 500.0, 64.0));
			FModularWeaponHitEffect Damage;
			Damage.Amount = 10.0f;

			const AModularProjectile* Rocket = UModularWeaponsLibrary::LaunchWeaponProjectile(&World->GetWeapon(Hero), AModularTestProjectile::StaticClass(), { Damage }, FVector(0.0, 1000.0, 0.0), 2.0f, TEXT("Muzzle"));
			if (!TestNotNull(TEXT("What it returns"), Rocket))
			{
				return;
			}
			TestEqual(TEXT("Where it starts"), Rocket->GetActorLocation(), Muzzle, 0.01f);
			TestEqual(TEXT("Its velocity"), Rocket->GetVelocity(), FVector(0.0, 1000.0, 0.0), 0.1f);
			TestEqual(TEXT("Which way it faces"), Rocket->GetActorForwardVector(), FVector::RightVector, 0.001f);
			World->TickFor(1.0);
			TestEqual(TEXT("Its hits"), World->TakeHits(Hero), TEXT("Goblin 20"));
		});

		It("starts it on the user's side of a wall that the muzzle is behind", [this]()
		{
			UModularTestWeaponComponent& Hero = World->AddLauncher(FVector(150.0, 0.0, 64.0));
			World->AddWall(TEXT("Wall"), FVector(100.0, 0.0, 64.0), FVector(10.0, 200.0, 200.0));
			UModularWeaponsLibrary::LaunchWeaponProjectile(&World->GetWeapon(Hero), AModularTestProjectile::StaticClass(), {}, FVector(1000.0, 0.0, 0.0), 1.0f, TEXT("Muzzle"));
			World->TickFor(1.0);
			TestEqual(TEXT("What it met"), World->TakeEvents(), TEXT("Wall at 90"));
		});

		It("starts it where the user aims from without a muzzle", [this]()
		{
			UModularTestWeaponComponent& Hero = World->AddLauncher(FVector(150.0, 0.0, 64.0));
			const AModularProjectile* Rocket = UModularWeaponsLibrary::LaunchWeaponProjectile(&World->GetWeapon(Hero), AModularTestProjectile::StaticClass(), {}, FVector(1000.0, 0.0, 0.0));
			if (TestNotNull(TEXT("What it returns"), Rocket))
			{
				TestEqual(TEXT("Where it starts"), Rocket->GetActorLocation(), World->Eyes, 0.01f);
			}
		});

		It("does nothing without a weapon or without a projectile, and says so", [this]()
		{
			UModularTestWeaponComponent& Hero = World->AddLauncher();
			AddExpectedMessagePlain(TEXT("Launch Weapon Projectile has no Weapon"), ELogVerbosity::Warning, EAutomationExpectedMessageFlags::Contains, 1);
			AddExpectedMessagePlain(TEXT("Launch Weapon Projectile has no Projectile"), ELogVerbosity::Warning, EAutomationExpectedMessageFlags::Contains, 1);
			TestNull(TEXT("Without a weapon"), UModularWeaponsLibrary::LaunchWeaponProjectile(nullptr, AModularTestProjectile::StaticClass(), {}, FVector(1000.0, 0.0, 0.0)));
			TestNull(TEXT("Without a projectile"), UModularWeaponsLibrary::LaunchWeaponProjectile(&World->GetWeapon(Hero), nullptr, {}, FVector(1000.0, 0.0, 0.0)));
			TestEqual(TEXT("How many there are"), World->CountProjectiles(), 0);
		});
	});

	Describe("A projectile without a weapon", [this]()
	{
		It("flies ahead at its Initial Speed, and does its Own Hit Effects", [this]()
		{
			FModularTestProjectileSettings Settings;
			Settings.OwnHitEffects = { World->MakeDamage(7.0f) };
			World->SetProjectiles(Settings);
			UModularTestHitReceiver& Goblin = World->AddListener(TEXT("Goblin"), FVector(0.0, 1000.0, 64.0));

			AModularTestProjectile& Dart = World->Spawn(World->Eyes, FRotator(0.0, 90.0, 0.0));
			Dart.Rename(TEXT("Dart"));
			World->TickFor(0.25, 0.05f);
			TestEqual(TEXT("Where it is after a quarter of a second"), Dart.GetActorLocation(), FVector(0.0, 500.0, 64.0), 1.0f);
			World->TickFor(0.5);
			TestEqual(TEXT("What the target heard of"), World->TakeReceived(Goblin), TEXT("Goblin 7 by Dart"));
		});

		It("gives the credit to its Instigator, or else to its Owner, or else to itself", [this]()
		{
			AModularTestShooter& Guard = World->AddFighter(TEXT("Guard"), FVector(0.0, 5000.0, 0.0), 1);
			AActor& Turret = World->AddWall(TEXT("Turret"), FVector(0.0, -5000.0, 0.0), FVector(50.0));

			TestTrue(TEXT("With an Instigator and an Owner"), World->Spawn(World->Eyes, FRotator::ZeroRotator, &Turret, &Guard).GetHitSource().User == &Guard);
			TestTrue(TEXT("With an Owner"), World->Spawn(World->Eyes, FRotator::ZeroRotator, &Turret).GetHitSource().User == &Turret);
			TestTrue(TEXT("With a controller as its Owner"), World->Spawn(World->Eyes, FRotator::ZeroRotator, Guard.GetController()).GetHitSource().User == &Guard);
			const AModularTestProjectile& Dart = World->Spawn(World->Eyes);
			TestTrue(TEXT("With neither"), Dart.GetHitSource().User == &Dart);
			TestTrue(TEXT("It did it itself"), Dart.GetHitSource().Causer == &Dart);
		});

		It("takes what Launch gives it, before its Begin Play and after", [this]()
		{
			FModularTestProjectileSettings Settings;
			Settings.OwnHitEffects = { World->MakeDamage(7.0f) };
			World->SetProjectiles(Settings);
			UModularTestHitReceiver& Goblin = World->AddListener(TEXT("Goblin"), FVector(0.0, 1000.0, 64.0));
			AActor& Trap = World->AddWall(TEXT("Trap"), FVector(0.0, -5000.0, 0.0), FVector(50.0));
			FModularHitSource Source;
			Source.User = &Trap;

			const FTransform Start(World->Eyes);
			AModularTestProjectile& Early = *Trap.GetWorld()->SpawnActorDeferred<AModularTestProjectile>(AModularTestProjectile::StaticClass(), Start);
			Early.Launch(Source, { World->MakeDamage(3.0f) }, FVector(0.0, 1500.0, 0.0));
			Early.FinishSpawning(Start);
			TestEqual(TEXT("Its velocity when it was launched before"), Early.GetVelocity(), FVector(0.0, 1500.0, 0.0), 0.1f);
			World->TickFor(1.0);
			TestEqual(TEXT("What the target heard of one that was launched before"), World->TakeReceived(Goblin), TEXT("Goblin 3 by Trap"));

			AModularTestProjectile& Late = World->Spawn(World->Eyes);
			Late.Launch(Source, { World->MakeDamage(4.0f) }, FVector(0.0, 1500.0, 0.0));
			TestEqual(TEXT("Its velocity when it was launched after"), Late.GetVelocity(), FVector(0.0, 1500.0, 0.0), 0.1f);
			World->TickFor(1.0);
			TestEqual(TEXT("What the target heard of one that was launched after"), World->TakeReceived(Goblin), TEXT("Goblin 4 by Trap"));
		});

		It("can be launched another way in its own Begin Play, and still belongs to its attack", [this]()
		{
			FModularTestProjectileSettings Settings;
			Settings.OnBeginPlay = [](AModularTestProjectile& Projectile) { Projectile.Launch(Projectile.GetHitSource(), Projectile.GetHitEffects(), FVector(0.0, 1000.0, 0.0)); };
			World->SetProjectiles(Settings);
			UModularTestWeaponComponent& Hero = World->AddLauncher();
			World->AddTarget(TEXT("Goblin"), FVector(0.0, 500.0, 64.0));
			TestEqual(TEXT("Its velocity"), World->Launch(Hero).GetVelocity(), FVector(0.0, 1000.0, 0.0), 0.1f);
			World->TickFor(1.0);
			TestEqual(TEXT("Its hits"), World->TakeHits(Hero), TEXT("Goblin 10"));
		});

		It("lies still without an Initial Speed", [this]()
		{
			FModularTestProjectileSettings Settings;
			Settings.InitialSpeed = 0.0f;
			World->SetProjectiles(Settings);
			const AModularTestProjectile& Mine = World->Spawn(World->Eyes);
			World->TickFor(1.0);
			TestEqual(TEXT("Where it is after a second"), Mine.GetActorLocation(), World->Eyes, 0.001f);
			TestEqual(TEXT("What it told"), World->TakeEvents(), TEXT(""));
		});
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS
