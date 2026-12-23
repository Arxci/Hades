#include "ModularDamageLibrary.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Components/PrimitiveComponent.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerState.h"
#include "Misc/AutomationTest.h"

#include "ModularDamageSet.h"
#include "ModularDamageTestTypes.h"
#include "ModularDamageTestWorld.h"

BEGIN_DEFINE_SPEC(FModularBlastSpec, "ModularDamage.Blasts", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
	/** A place in the test world, counted from the middle of the blast. The middle isn't the world's origin, so nothing works by accident. */
	static FVector At(double X, double Y = 0.0, double Z = 0.0)
	{
		return FVector(1000.0 + X, 500.0 + Y, 200.0 + Z);
	}

	/** Hits everyone in reach with the Blueprint node, with only its first pins connected. */
	TArray<AActor*> BlastWithNode(AActor& Causer, const FModularHitEffect& HitEffect, float Radius = 500.0f, bool bBlockedByWalls = true)
	{
		return UModularDamageLibrary::ApplyHitInRadius(At(0.0), Radius, { HitEffect }, &Causer, nullptr, FGameplayTagContainer(), bBlockedByWalls);
	}

	TUniquePtr<FModularDamageTestWorld> World;
END_DEFINE_SPEC(FModularBlastSpec)

void FModularBlastSpec::Define()
{
	BeforeEach([this]()
	{
		World = MakeUnique<FModularDamageTestWorld>(*this);
	});

	AfterEach([this]()
	{
		World.Reset();
	});

	Describe("Its reach", [this]()
	{
		It("takes in everyone within the radius, nearest first, and no one beyond it", [this]()
		{
			AActor& Bomb = World->AddActor();
			AActor& Far = World->AddCharacter(At(0.0, 400.0));
			AActor& Beyond = World->AddCharacter(At(0.0, 0.0, 600.0));
			AActor& Near = World->AddCharacter(At(-200.0));

			const TArray<AActor*> Targets = BlastWithNode(Bomb, World->MakeHitEffect(20.0f));
			TestTrue(TEXT("Whom it hit, nearest first"), Targets == TArray<AActor*>{ &Near, &Far });
			TestEqual(TEXT("What the near one got"), World->GetSum(Near), 20.0f, 0.001f);
			TestEqual(TEXT("What the far one got"), World->GetSum(Far), 20.0f, 0.001f);
			TestEqual(TEXT("What the one beyond got"), World->GetSum(Beyond), 0.0f);
		});

		It("takes in something large whose middle is beyond the radius, and counts By Distance from its nearest point", [this]()
		{
			AActor& Bomb = World->AddActor();
			AActor& Giant = World->AddActor();
			World->AddBox(Giant, At(700.0), FVector(300.0));
			World->AddAbilitySystem(Giant);
			FModularHitEffect HitEffect = World->MakeHitEffect(20.0f);
			HitEffect.ByDistance = World->MakeFading();

			TestEqual(TEXT("Whom it hit"), BlastWithNode(Bomb, HitEffect).Num(), 1);
			TestEqual(TEXT("20 at 400 from the giant's side, x 0.6"), World->GetSum(Giant), 12.0f, 0.1f);

			FHitResult HitResult;
			HitResult.Distance = 400.0f;
			TestEqual(TEXT("The same in a preview"), UModularDamageLibrary::PreviewHitAmount(&Giant, HitEffect, &Bomb, nullptr, HitResult, FGameplayTagContainer()), 12.0f, 0.1f);
		});

		It("counts By Distance from the part it touches, also when that is welded to one that moves by physics", [this]()
		{
			AActor& Bomb = World->AddActor();
			AActor& Cart = World->AddActor();
			World->AddBox(Cart, At(700.0), FVector(50.0)).SetSimulatePhysics(true);
			const UPrimitiveComponent& Beam = World->AddBox(Cart, At(400.0), FVector(300.0, 10.0, 10.0), TEXT("BlockAllDynamic"), TEXT("Beam"));
			TestNotNull(TEXT("What the beam is welded to"), Beam.BodyInstance.WeldParent);
			World->AddAbilitySystem(Cart);
			FModularHitEffect HitEffect = World->MakeHitEffect(20.0f);
			HitEffect.ByDistance = World->MakeFading();

			TestEqual(TEXT("Whom it hit"), BlastWithNode(Bomb, HitEffect, 300.0f).Num(), 1);
			TestEqual(TEXT("20 at 100 from the end of the cart's beam, x 0.9"), World->GetSum(Cart), 18.0f, 0.1f);
		});

		It("gives the full amount to someone it starts in", [this]()
		{
			AActor& Bomb = World->AddActor();
			AActor& Giant = World->AddActor();
			World->AddBox(Giant, At(0.0, 0.0, 900.0), FVector(1000.0));
			World->AddAbilitySystem(Giant);
			FModularHitEffect HitEffect = World->MakeHitEffect(20.0f);
			HitEffect.ByDistance = World->MakeFading();
			BlastWithNode(Bomb, HitEffect);
			TestEqual(TEXT("What the giant got"), World->GetSum(Giant), 20.0f, 0.1f);
		});

		It("takes in what never moves, such as a window", [this]()
		{
			AActor& Bomb = World->AddActor();
			AActor& Window = World->AddActor();
			World->AddBox(Window, At(200.0), FVector(5.0, 100.0, 100.0), TEXT("BlockAll"));
			const UModularTestHitReceiver& Receiver = World->AddReceiver(Window);
			BlastWithNode(Bomb, World->MakeHitEffect(20.0f));
			TestEqual(TEXT("Hits"), Receiver.Received.Num(), 1);
		});

		It("hits someone once, however many of their parts it touches, and outside every hit zone", [this]()
		{
			AActor& Bomb = World->AddActor();
			AActor& Target = World->AddCharacter(At(200.0));
			World->AddBox(Target, At(200.0, 0.0, 110.0), FVector(20.0), TEXT("BlockAllDynamic"), TEXT("Head"));
			World->AddBox(Target, At(150.0), FVector(20.0), TEXT("BlockAllDynamic"), TEXT("Chest"));
			const UModularTestHitReceiver& Receiver = World->AddReceiver(Target, {
				World->MakeZone(ModularDamageTestTags::Zone_Head, 2.0f, {}, { TEXT("Head") }),
				World->MakeZone(ModularDamageTestTags::Zone_Body, 3.0f, {}, { TEXT("Chest") })
			});

			TestEqual(TEXT("Whom it hit"), BlastWithNode(Bomb, World->MakeHitEffect(20.0f)).Num(), 1);
			TestEqual(TEXT("What they got"), World->GetSum(Target), 20.0f, 0.001f);
			if (TestEqual(TEXT("Hits"), Receiver.Received.Num(), 1))
			{
				TestFalse(TEXT("It has a hit zone"), Receiver.Received[0].Zone.IsValid());
				TestTrue(TEXT("Its hit result names them"), Receiver.Received[0].HitResult.GetActor() == &Target);
			}
		});

		It("tells effects its level, strength and middle, but no place of a hit", [this]()
		{
			AActor& Bomb = World->AddActor();
			AActor& Target = World->AddCharacter(At(200.0));
			const UModularTestHitReceiver& Receiver = World->AddReceiver(Target);
			const TSharedRef<TArray<FGameplayEffectSpec>> Effects = World->RecordEffects(Target);
			UModularDamageLibrary::ApplyHitInRadius(At(0.0), 500.0f, { World->MakeHitEffect(20.0f) }, &Bomb, nullptr, FGameplayTagContainer(ModularDamageTestTags::Weapon_Handgun), true,
				ECC_Visibility, 3.0f, 0.5f);

			TestEqual(TEXT("20 at half its strength"), World->GetSum(Target), 10.0f, 0.001f);
			if (TestEqual(TEXT("Hits"), Receiver.Received.Num(), 1))
			{
				TestTrue(TEXT("The target hears what it came from"), Receiver.Received[0].Source.Tags.HasTag(ModularDamageTestTags::Weapon_Handgun));
			}
			if (TestEqual(TEXT("Effects"), Effects->Num(), 1))
			{
				TestEqual(TEXT("Its level"), (*Effects)[0].GetLevel(), 3.0f, 0.001f);
				const FGameplayEffectContextHandle& Context = (*Effects)[0].GetContext();
				TestTrue(TEXT("It has an origin"), Context.HasOrigin());
				TestEqual(TEXT("Its origin"), Context.GetOrigin(), At(0.0), 0.1f);
				TestNull(TEXT("Its hit result"), Context.GetHitResult());
			}
		});
	});

	Describe("Walls", [this]()
	{
		It("stop it, unless Blocked By Walls is off", [this]()
		{
			AActor& Bomb = World->AddActor();
			AActor& Target = World->AddCharacter(At(300.0));
			AActor& Wall = World->AddActor();
			World->AddBox(Wall, At(150.0), FVector(10.0, 400.0, 400.0), TEXT("BlockAll"));

			TestEqual(TEXT("Behind the wall"), BlastWithNode(Bomb, World->MakeHitEffect(20.0f)).Num(), 0);
			TestEqual(TEXT("With Blocked By Walls off"), BlastWithNode(Bomb, World->MakeHitEffect(20.0f), 500.0f, false).Num(), 1);
			TestEqual(TEXT("What the target got"), World->GetSum(Target), 20.0f, 0.001f);
		});

		It("only count when they block Wall Channel", [this]()
		{
			AActor& Bomb = World->AddActor();
			World->AddCharacter(At(300.0));
			AActor& Glass = World->AddActor();
			World->AddBox(Glass, At(150.0), FVector(10.0, 400.0, 400.0), TEXT("InvisibleWall"));

			TestEqual(TEXT("Behind glass, with the Visibility channel"), BlastWithNode(Bomb, World->MakeHitEffect(20.0f)).Num(), 1);
			TestEqual(TEXT("Behind glass, with the Camera channel"),
				UModularDamageLibrary::ApplyHitInRadius(At(0.0), 500.0f, { World->MakeHitEffect(20.0f) }, &Bomb, nullptr, FGameplayTagContainer(), true, ECC_Camera).Num(), 0);
		});

		It("don't hide someone whose middle is behind a corner, but not their nearest side", [this]()
		{
			AActor& Bomb = World->AddActor();
			AActor& Target = World->AddActor();
			World->AddBox(Target, At(300.0, -50.0), FVector(50.0, 200.0, 90.0));
			World->AddAbilitySystem(Target);
			AActor& Wall = World->AddActor();
			World->AddBox(Wall, At(150.0, -260.0), FVector(10.0, 250.0, 400.0), TEXT("BlockAll"));
			TestEqual(TEXT("Whom it hit"), BlastWithNode(Bomb, World->MakeHitEffect(20.0f)).Num(), 1);
		});

		It("don't hide someone whose nearest side is behind a pole, but not their middle", [this]()
		{
			AActor& Bomb = World->AddActor();
			AActor& Target = World->AddActor();
			World->AddBox(Target, At(300.0, 100.0), FVector(50.0, 200.0, 90.0));
			World->AddAbilitySystem(Target);
			AActor& Pole = World->AddActor();
			World->AddBox(Pole, At(150.0), FVector(10.0, 10.0, 400.0), TEXT("BlockAll"));
			TestEqual(TEXT("Whom it hit"), BlastWithNode(Bomb, World->MakeHitEffect(20.0f)).Num(), 1);
		});

		It("aren't the parts of whoever is hit, nor of whoever sets it off", [this]()
		{
			AActor& Barrel = World->AddActor();
			World->AddBox(Barrel, At(0.0), FVector(40.0), TEXT("BlockAll"));
			AActor& Target = World->AddCharacter(At(300.0));
			World->AddBox(Target, At(200.0), FVector(10.0, 100.0, 100.0), TEXT("BlockAll"), TEXT("Shield"));
			World->AddReceiver(Target);
			TestEqual(TEXT("Whom a barrel hit"), BlastWithNode(Barrel, World->MakeHitEffect(20.0f)).Num(), 1);
			TestEqual(TEXT("Whom it hit when it's only connected as the User"),
				UModularDamageLibrary::ApplyHitInRadius(At(0.0), 500.0f, { World->MakeHitEffect(20.0f) }, nullptr, &Barrel, FGameplayTagContainer()).Num(), 1);
		});

		It("aren't what whoever sets it off carries, such as the shield of someone who shouts", [this]()
		{
			APawn& Singer = World->AddCharacter<APawn>(At(0.0));
			AActor& Shield = World->AddActor();
			World->AddBox(Shield, At(60.0), FVector(5.0, 200.0, 200.0), TEXT("BlockAll"));
			AActor& Target = World->AddCharacter(At(300.0));

			TestEqual(TEXT("Whom it hit, with the shield on the ground"), BlastWithNode(Singer, World->MakeHitEffect(20.0f)).Num(), 0);
			Shield.AttachToActor(&Singer, FAttachmentTransformRules::KeepWorldTransform);
			TestTrue(TEXT("Whom it hit, with the shield in their hand"), BlastWithNode(Singer, World->MakeHitEffect(20.0f)) == TArray<AActor*>{ &Target });
		});

		It("aren't the floor it starts on, which still hides whoever is under it", [this]()
		{
			AActor& Rocket = World->AddActor();
			AActor& Floor = World->AddActor();
			World->AddBox(Floor, At(0.0, 0.0, -20.0), FVector(1000.0, 1000.0, 20.0), TEXT("BlockAll"));
			AActor& Above = World->AddCharacter(At(400.0, 0.0, 90.0));
			World->AddCharacter(At(0.0, 0.0, -140.0));
			TestTrue(TEXT("Whom it hit"), BlastWithNode(Rocket, World->MakeHitEffect(20.0f)) == TArray<AActor*>{ &Above });
		});
	});

	Describe("A trigger", [this]()
	{
		It("around someone doesn't put them in the blast, and doesn't bring them nearer", [this]()
		{
			AActor& Bomb = World->AddActor();
			AActor& Beyond = World->AddCharacter(At(800.0));
			World->AddSphere(Beyond, At(800.0), 600.0f, TEXT("Trigger"));
			AActor& Inside = World->AddCharacter(At(0.0, 440.0));
			World->AddSphere(Inside, At(0.0, 440.0), 300.0f, TEXT("OverlapAllDynamic"));

			FModularHitEffect HitEffect = World->MakeHitEffect(20.0f);
			HitEffect.ByDistance = World->MakeFading();
			TestTrue(TEXT("Whom it hit"), BlastWithNode(Bomb, HitEffect) == TArray<AActor*>{ &Inside });
			TestEqual(TEXT("20 at 400 from their body, x 0.6"), World->GetSum(Inside), 12.0f, 0.1f);
		});

		It("that only looks out for pawns doesn't put them in it either, not through a wall", [this]()
		{
			AActor& Bomb = World->AddActor();
			AActor& Guard = World->AddCharacter(At(500.0));
			World->AddSphere(Guard, At(500.0), 600.0f, TEXT("OverlapOnlyPawn"));
			AActor& Wall = World->AddActor();
			World->AddBox(Wall, At(250.0), FVector(10.0, 400.0, 400.0), TEXT("BlockAll"));

			// The same sphere as all there is of something, to see that the blast does touch it.
			AActor& Alarm = World->AddActor();
			World->AddSphere(Alarm, At(500.0), 600.0f, TEXT("OverlapOnlyPawn"));
			World->AddReceiver(Alarm);
			TestTrue(TEXT("Whom it hit, with a radius of 100"), BlastWithNode(Bomb, World->MakeHitEffect(20.0f), 100.0f) == TArray<AActor*>{ &Alarm });
		});

		It("counts when it's one of their hit zones, such as the box around a dragon's tail", [this]()
		{
			AActor& Bomb = World->AddActor();
			AActor& Dragon = World->AddCharacter(At(900.0));
			World->AddBox(Dragon, At(200.0), FVector(50.0), TEXT("OverlapAllDynamic"), TEXT("Tail"));
			TestEqual(TEXT("Whom it hit, with a trigger at the tail"), BlastWithNode(Bomb, World->MakeHitEffect(20.0f), 300.0f).Num(), 0);
			World->AddReceiver(Dragon, { World->MakeZone(ModularDamageTestTags::Zone_Body, 2.0f, {}, { TEXT("Tail") }) });
			TestEqual(TEXT("Whom it hit, with a hit zone at the tail"), BlastWithNode(Bomb, World->MakeHitEffect(20.0f), 300.0f).Num(), 1);
		});

		It("counts when it's all there is, such as a coin's", [this]()
		{
			AActor& Bomb = World->AddActor();
			AActor& Coin = World->AddActor();
			World->AddSphere(Coin, At(200.0), 30.0f, TEXT("Trigger"));
			World->AddBox(Coin, At(200.0), FVector(5.0), TEXT("NoCollision"));
			World->AddReceiver(Coin);
			TestEqual(TEXT("Whom it hit"), BlastWithNode(Bomb, World->MakeHitEffect(20.0f)).Num(), 1);
		});
	});

	Describe("Whoever sets it off", [this]()
	{
		It("isn't in it, when it's a barrel with nobody behind it", [this]()
		{
			AActor& Hero = World->AddCharacter(At(300.0));
			AActor& Barrel = World->AddCharacter(At(0.0));
			World->AddMultiplier(Barrel, UModularDamageSet::GetDamageDealtAttribute(), 2.0f);
			UModularTestHitReceiver& BarrelReceiver = World->AddReceiver(Barrel);
			const UModularTestHitReceiver& HeroReceiver = World->AddReceiver(Hero);
			FModularHitEffect Explosion = World->MakeHitEffect(20.0f);
			Explosion.Who = EModularHitWho::Anyone;
			BarrelReceiver.React = [this, &Barrel, Explosion](const FModularHit& Hit) { BlastWithNode(Barrel, Explosion); };

			UModularDamageLibrary::ApplyHitToTarget(&Barrel, { World->MakeHitEffect(1.0f) }, &Hero, nullptr, FHitResult(), FGameplayTagContainer());
			TestEqual(TEXT("Hits on the barrel"), BarrelReceiver.Received.Num(), 1);
			TestEqual(TEXT("What the hero got, with the barrel's own bonus"), World->GetSum(Hero), 40.0f, 0.001f);
			if (TestEqual(TEXT("Hits on the hero"), HeroReceiver.Received.Num(), 1))
			{
				TestTrue(TEXT("The barrel gets the credit"), HeroReceiver.Received[0].Source.User == &Barrel);
			}
		});

		It("is in it, when it's a character who shouts", [this]()
		{
			APawn& Singer = World->AddCharacter<APawn>(At(0.0));
			World->AddController(Singer, 1);
			AModularTestTeamActor& Friend = World->AddCharacter<AModularTestTeamActor>(At(300.0));
			Friend.SetGenericTeamId(FGenericTeamId(1));
			AModularTestTeamActor& Enemy = World->AddCharacter<AModularTestTeamActor>(At(0.0, 300.0));
			Enemy.SetGenericTeamId(FGenericTeamId(2));

			FModularHitEffect Healing = World->MakeHitEffect(10.0f);
			Healing.CountsAs = EModularHitType::Healing;
			Healing.Who = EModularHitWho::Friends;
			TestTrue(TEXT("Whom it healed"), BlastWithNode(Singer, Healing) == TArray<AActor*>{ &Singer, &Friend });
			TestEqual(TEXT("What the singer got"), World->GetSum(Singer), 10.0f, 0.001f);
			TestEqual(TEXT("What a friend got"), World->GetSum(Friend), 10.0f, 0.001f);
			TestEqual(TEXT("What an enemy got"), World->GetSum(Enemy), 0.0f);
		});

		It("is in it, when they're connected as the User", [this]()
		{
			AActor& Bomber = World->AddCharacter(At(0.0));
			FModularHitEffect Explosion = World->MakeHitEffect(20.0f);
			Explosion.Who = EModularHitWho::Anyone;
			UModularDamageLibrary::ApplyHitInRadius(At(0.0), 500.0f, { Explosion }, &Bomber, &Bomber, FGameplayTagContainer());
			TestEqual(TEXT("What the bomber got"), World->GetSum(Bomber), 20.0f, 0.001f);
		});

		It("is in it as their pawn, when an ability gives it their player state", [this]()
		{
			AModularTestPlayer& Bomber = World->AddPlayer(At(0.0));
			AActor* PlayerState = Bomber.GetPlayerState();
			FModularHitEffect Explosion = World->MakeHitEffect(20.0f);
			Explosion.Who = EModularHitWho::User;
			UModularDamageLibrary::ApplyHitInRadius(At(0.0), 500.0f, { Explosion }, &Bomber, PlayerState, FGameplayTagContainer());
			TestEqual(TEXT("What the bomber got, with the player state as the User"), World->GetSum(Bomber), 20.0f, 0.001f);
			UModularDamageLibrary::ApplyHitInRadius(At(0.0), 500.0f, { Explosion }, PlayerState, nullptr, FGameplayTagContainer());
			TestEqual(TEXT("What the bomber got, with the player state as the Causer"), World->GetSum(Bomber), 40.0f, 0.001f);

			FModularHitSource Source;
			Source.Causer = &Bomber;
			Source.User = PlayerState;
			UModularDamageLibrary::ApplyHitsInRadius(Source, { Explosion }, At(0.0), 500.0f, true, ECC_Visibility);
			TestEqual(TEXT("What the bomber got, in C++"), World->GetSum(Bomber), 60.0f, 0.001f);
		});

		It("is in it, when they threw a grenade, but the grenade isn't, even once it's gone", [this]()
		{
			APawn& Thrower = World->AddCharacter<APawn>(At(300.0));
			AActor& Grenade = World->AddCharacter(At(0.0));
			Grenade.SetInstigator(&Thrower);
			FModularHitEffect Explosion = World->MakeHitEffect(20.0f);
			Explosion.Who = EModularHitWho::Anyone;
			TestTrue(TEXT("Whom it hit"), BlastWithNode(Grenade, Explosion) == TArray<AActor*>{ &Thrower });

			Grenade.Destroy();
			TestTrue(TEXT("Whom it hit, for a grenade that was destroyed just before"), BlastWithNode(Grenade, Explosion) == TArray<AActor*>{ &Thrower });
			Explosion.Who = EModularHitWho::AnyoneButUser;
			TestEqual(TEXT("The same for anyone but the user, who is still the thrower"), BlastWithNode(Grenade, Explosion).Num(), 0);
		});

		It("goes by its User in C++", [this]()
		{
			AActor& Projectile = World->AddCharacter(At(0.0));
			FModularHitEffect Explosion = World->MakeHitEffect(20.0f);
			Explosion.Who = EModularHitWho::Anyone;
			FModularHitSource Source;
			Source.Causer = &Projectile;
			TestEqual(TEXT("With nobody as its User"), UModularDamageLibrary::ApplyHitsInRadius(Source, { Explosion }, At(0.0), 500.0f, true, ECC_Visibility).Num(), 0);
			Source.User = &Projectile;
			TestEqual(TEXT("With itself as its User"), UModularDamageLibrary::ApplyHitsInRadius(Source, { Explosion }, At(0.0), 500.0f, true, ECC_Visibility).Num(), 1);
		});
	});

	Describe("What its first hit does", [this]()
	{
		It("can destroy the next target, which then isn't hit", [this]()
		{
			AActor& Bomb = World->AddActor();
			AActor& Near = World->AddCharacter(At(100.0));
			AActor& Far = World->AddCharacter(At(300.0));
			World->AddReceiver(Near).React = [&Far](const FModularHit& Hit) { Far.Destroy(); };
			const UModularTestHitReceiver& FarReceiver = World->AddReceiver(Far);

			TestTrue(TEXT("Whom it hit"), BlastWithNode(Bomb, World->MakeHitEffect(20.0f)) == TArray<AActor*>{ &Near });
			TestEqual(TEXT("Hits on the one who was destroyed"), FarReceiver.Received.Num(), 0);
		});

		It("can break the wall in front of the next target, who is still safe from this blast", [this]()
		{
			AActor& Bomb = World->AddActor();
			AActor& Wall = World->AddActor();
			World->AddBox(Wall, At(150.0), FVector(10.0, 400.0, 400.0), TEXT("BlockAll"));
			World->AddReceiver(Wall).React = [&Wall](const FModularHit& Hit) { Wall.Destroy(); };
			AActor& Behind = World->AddCharacter(At(300.0));

			TestTrue(TEXT("Whom the first blast hit"), BlastWithNode(Bomb, World->MakeHitEffect(20.0f)) == TArray<AActor*>{ &Wall });
			TestTrue(TEXT("Whom the next blast hits"), BlastWithNode(Bomb, World->MakeHitEffect(20.0f)) == TArray<AActor*>{ &Behind });
		});

		It("can set off a blast of each target, and three who do that stop", [this]()
		{
			AActor& Bomb = World->AddActor();
			TArray<UModularTestHitReceiver*> Receivers;
			for (int32 Index = 0; Index < 3; ++Index)
			{
				AActor& Spiky = World->AddCharacter(At(100.0 * Index));
				UModularTestHitReceiver& Receiver = World->AddReceiver(Spiky);
				Receiver.React = [this, &Spiky](const FModularHit& Hit) { BlastWithNode(Spiky, World->MakeHitEffect(1.0f)); };
				Receivers.Add(&Receiver);
			}

			AddExpectedMessagePlain(TEXT("hits answer each other 16 deep"), ELogVerbosity::Warning, EAutomationExpectedMessageFlags::Contains, 3);
			TestEqual(TEXT("Whom the first blast hit"), BlastWithNode(Bomb, World->MakeHitEffect(1.0f)).Num(), 3);
			int32 Hits = 0;
			for (const UModularTestHitReceiver* Receiver : Receivers)
			{
				Hits += Receiver->Received.Num();
			}
			TestEqual(TEXT("Hits in all, 16 for each of the first three"), Hits, 48);
		});
	});

	Describe("A setup mistake", [this]()
	{
		It("gets a warning: no world, no radius, no Hit Effects", [this]()
		{
			AActor& Bomb = World->AddActor();
			AActor& Target = World->AddCharacter(At(100.0));

			AddExpectedMessagePlain(TEXT("has no Causer and no User, so it doesn't know its world"), ELogVerbosity::Warning, EAutomationExpectedMessageFlags::Contains, 1);
			AddExpectedMessagePlain(TEXT("hits in a radius of 0, which reaches no one"), ELogVerbosity::Warning, EAutomationExpectedMessageFlags::Contains, 1);
			AddExpectedMessagePlain(TEXT("has no Hit Effects, so it does nothing"), ELogVerbosity::Warning, EAutomationExpectedMessageFlags::Contains, 1);
			UModularDamageLibrary::ApplyHitInRadius(At(0.0), 500.0f, { World->MakeHitEffect(20.0f) }, nullptr, nullptr, FGameplayTagContainer());
			BlastWithNode(Bomb, World->MakeHitEffect(20.0f), 0.0f);
			UModularDamageLibrary::ApplyHitInRadius(At(0.0), 500.0f, {}, &Bomb, nullptr, FGameplayTagContainer());
			TestEqual(TEXT("What the target got"), World->GetSum(Target), 0.0f);
		});
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS
