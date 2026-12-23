#include "Parts/ModularWeaponDelivery.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Components/BoxComponent.h"
#include "Misc/AutomationTest.h"
#include "PhysicalMaterials/PhysicalMaterial.h"

#include "ModularHitReceiverComponent.h"
#include "ModularTargetTestWorld.h"
#include "ModularWeaponsLibrary.h"

BEGIN_DEFINE_SPEC(FModularWeaponTraceSpec, "ModularWeapons.Trace", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
	/** Where the shooter aims from. */
	const FVector Eyes = FVector(0.0, 0.0, 64.0);

	TUniquePtr<FModularTargetTestWorld> World;

	/** Adds someone at the middle, who aims along X, with a rifle that does 10 damage. */
	UModularTestWeaponComponent& AddShooter();

	/** Puts the rifle's muzzle somewhere, seen from the shooter's eyes. */
	void AddMuzzle(const UModularTestWeaponComponent& Shooter, const FVector& Offset);

	/** Turns the shooter until they aim at a place. */
	void AimAt(const UModularTestWeaponComponent& Shooter, const FVector& Place);

	/** Adds a target whose head, a box of its own on a long body, counts twice. */
	void AddGoblinWithHead();

	/** The furthest one of 200 rays strays from where the shooter aims, in degrees. */
	double FindLargestAngle(const UModularTestWeaponComponent& Shooter, float Spread);

	/** The first of them, or an empty one when there is none. */
	static FHitResult GetFirst(const TArray<FHitResult>& HitResults) { return HitResults.IsEmpty() ? FHitResult() : HitResults[0]; }
END_DEFINE_SPEC(FModularWeaponTraceSpec)

UModularTestWeaponComponent& FModularWeaponTraceSpec::AddShooter()
{
	UModularWeaponDefinition& Rifle = World->MakeWeapon(TEXT("Rifle"));
	World->AddAttack<UModularWeaponDelivery_Trace>(Rifle);
	return World->AddShooter({ World->MakeStart(Rifle) });
}

void FModularWeaponTraceSpec::AddMuzzle(const UModularTestWeaponComponent& Shooter, const FVector& Offset)
{
	World->AddSocket(*Shooter.GetOwner(), TEXT("Muzzle"), FTransform(Eyes + Offset));
}

void FModularWeaponTraceSpec::AimAt(const UModularTestWeaponComponent& Shooter, const FVector& Place)
{
	Shooter.GetOwner()->SetActorRotation((Place - Eyes).Rotation());
}

void FModularWeaponTraceSpec::AddGoblinWithHead()
{
	AActor& Goblin = World->AddWall(TEXT("Goblin"), FVector(1000.0, 0.0, 64.0), FVector(200.0, 50.0, 50.0));
	World->AddPart(Goblin, TEXT("Head"), FVector(0.0, 0.0, 70.0), FVector(20.0));

	FModularHitZone Head;
	Head.Zone = ModularTargetTestTags::Zone_Head;
	Head.Components = { TEXT("Head") };
	Head.Multiplier = 2.0f;
	World->AddReceiver(Goblin, { Head });
}

double FModularWeaponTraceSpec::FindLargestAngle(const UModularTestWeaponComponent& Shooter, float Spread)
{
	double Largest = 0.0;
	for (const FHitResult& Ray : UModularWeaponsLibrary::WeaponTrace(&World->GetWeapon(Shooter), 1000.0f, 200, Spread))
	{
		const double Cosine = (Ray.Location - Eyes).GetSafeNormal() | FVector::ForwardVector;
		Largest = FMath::Max(Largest, FMath::RadiansToDegrees(FMath::Acos(FMath::Min(Cosine, 1.0))));
	}
	return Largest;
}

void FModularWeaponTraceSpec::Define()
{
	BeforeEach([this]()
	{
		World = MakeUnique<FModularTargetTestWorld>(*this);
	});

	AfterEach([this]()
	{
		World.Reset();
	});

	Describe("Trace", [this]()
	{
		It("hits whoever the user aims at, and nobody beside them", [this]()
		{
			UModularTestWeaponComponent& Shooter = AddShooter();
			World->AddTarget(TEXT("Goblin"), FVector(1000.0, 0.0, 64.0));
			World->AddTarget(TEXT("Troll"), FVector(0.0, 1000.0, 64.0));

			TestEqual(TEXT("Straight ahead"), World->Deliver(Shooter), TEXT("Goblin 10"));

			AimAt(Shooter, FVector(0.0, 1000.0, 64.0));
			TestEqual(TEXT("To the right"), World->Deliver(Shooter), TEXT("Troll 10"));

			AimAt(Shooter, FVector(-1000.0, 0.0, 64.0));
			TestEqual(TEXT("At nobody"), World->Deliver(Shooter), TEXT(""));
		});

		It("stops at a wall", [this]()
		{
			UModularTestWeaponComponent& Shooter = AddShooter();
			World->AddTarget(TEXT("Goblin"), FVector(1000.0, 0.0, 64.0));
			AActor& Wall = World->AddWall(TEXT("Wall"), FVector(500.0, 0.0, 64.0), FVector(5.0, 100.0, 100.0));
			World->GetDelivery<UModularWeaponDelivery_Trace>(Shooter).MaxTargets = 3.0f;

			TestEqual(TEXT("With the wall"), World->Deliver(Shooter), TEXT(""));

			Wall.SetActorEnableCollision(false);
			TestEqual(TEXT("Without it"), World->Deliver(Shooter), TEXT("Goblin 10"));
		});

		It("reaches as far as its Range", [this]()
		{
			UModularTestWeaponComponent& Shooter = AddShooter();
			World->AddTarget(TEXT("Goblin"), FVector(1000.0, 0.0, 64.0));
			UModularWeaponDelivery_Trace& Trace = World->GetDelivery<UModularWeaponDelivery_Trace>(Shooter);

			Trace.Range = 949.0f;
			TestEqual(TEXT("Not quite there"), World->Deliver(Shooter), TEXT(""));

			Trace.Range = 951.0f;
			TestEqual(TEXT("There"), World->Deliver(Shooter), TEXT("Goblin 10"));

			Trace.Range = 0.0f;
			TestEqual(TEXT("Nowhere"), World->Deliver(Shooter), TEXT(""));
		});

		It("is as thick as its Radius", [this]()
		{
			UModularTestWeaponComponent& Shooter = AddShooter();
			World->AddTarget(TEXT("Goblin"), FVector(1000.0, 70.0, 64.0));
			UModularWeaponDelivery_Trace& Trace = World->GetDelivery<UModularWeaponDelivery_Trace>(Shooter);

			TestEqual(TEXT("A line passes 20 beside them"), World->Deliver(Shooter), TEXT(""));

			Trace.Radius = 19.0f;
			TestEqual(TEXT("Not thick enough"), World->Deliver(Shooter), TEXT(""));

			Trace.Radius = 21.0f;
			TestEqual(TEXT("Thick enough"), World->Deliver(Shooter), TEXT("Goblin 10"));
		});

		It("hits whom its middle meets first when it's thick, and where that is", [this]()
		{
			UModularTestWeaponComponent& Shooter = AddShooter();
			World->AddTarget(TEXT("Troll"), FVector(500.0, 70.0, 64.0));
			AddGoblinWithHead();
			UModularWeaponDelivery_Trace& Trace = World->GetDelivery<UModularWeaponDelivery_Trace>(Shooter);
			Trace.Radius = 30.0f;

			TestEqual(TEXT("The goblin straight ahead, and not the troll beside them"), World->Deliver(Shooter), TEXT("Goblin 10"));

			Trace.MaxTargets = 2.0f;
			TestEqual(TEXT("Both, in order"), World->Deliver(Shooter), TEXT("Troll 10, Goblin 10"));

			// Its edge touches the goblin's body on the way.
			Trace.MaxTargets = 1.0f;
			AimAt(Shooter, FVector(980.0, 0.0, 134.0));
			TestEqual(TEXT("The head, when that's in the middle"), World->Deliver(Shooter), TEXT("Goblin 20"));
		});

		It("isn't stopped by a wall that only its edge touches", [this]()
		{
			UModularTestWeaponComponent& Shooter = AddShooter();
			World->AddTarget(TEXT("Goblin"), FVector(1000.0, 70.0, 64.0));
			AActor& Wall = World->AddWall(TEXT("Wall"), FVector(300.0, -15.0, 64.0), FVector(200.0, 5.0, 100.0));
			World->GetDelivery<UModularWeaponDelivery_Trace>(Shooter).Radius = 30.0f;

			TestEqual(TEXT("Along a wall"), World->Deliver(Shooter), TEXT("Goblin 10"));

			Wall.SetActorLocation(FVector(300.0, 0.0, 64.0));
			TestEqual(TEXT("At a wall"), World->Deliver(Shooter), TEXT(""));
		});

		It("reaches nobody through a wall beside it", [this]()
		{
			UModularTestWeaponComponent& Shooter = AddShooter();
			World->AddTarget(TEXT("Goblin"), FVector(300.0, 75.0, 64.0));
			AActor& Wall = World->AddWall(TEXT("Wall"), FVector(300.0, 15.0, 64.0), FVector(200.0, 5.0, 100.0));
			World->GetDelivery<UModularWeaponDelivery_Trace>(Shooter).Radius = 30.0f;

			TestEqual(TEXT("With the wall"), World->Deliver(Shooter), TEXT(""));

			Wall.SetActorEnableCollision(false);
			TestEqual(TEXT("Without it"), World->Deliver(Shooter), TEXT("Goblin 10"));
		});

		It("goes through the user and what they hold", [this]()
		{
			UModularTestWeaponComponent& Shooter = AddShooter();
			World->AddTarget(TEXT("Goblin"), FVector(1000.0, 0.0, 64.0));
			World->AddPart(*Shooter.GetOwner(), TEXT("Helmet"), Eyes, FVector(20.0));
			AActor& Shield = World->AddWall(TEXT("Shield"), FVector(100.0, 0.0, 64.0), FVector(5.0, 50.0, 50.0));

			World->Attach(Shield, *Shooter.GetOwner());
			TestEqual(TEXT("With the shield in their hand"), World->Deliver(Shooter), TEXT("Goblin 10"));

			Shield.DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
			TestEqual(TEXT("With it on the ground"), World->Deliver(Shooter), TEXT(""));
		});

		It("goes through someone none of the Hit Effects is for, and what they hold", [this]()
		{
			UModularTestWeaponComponent& Shooter = AddShooter();
			World->SetTeam(World->GetShooter(Shooter), 1);
			AModularTestShooter& Friend = World->AddFighter(TEXT("Friend"), FVector(500.0, 0.0, 64.0), 1);
			AActor& Shield = World->AddWall(TEXT("Shield"), FVector(400.0, 0.0, 64.0), FVector(5.0, 50.0, 50.0));
			World->Attach(Shield, Friend);
			World->AddTarget(TEXT("Goblin"), FVector(1000.0, 0.0, 64.0));

			World->GetAttack(Shooter).HitEffects[0].Who = EModularHitWho::Enemies;
			TestEqual(TEXT("Only for enemies"), World->Deliver(Shooter), TEXT("Goblin 10"));

			World->GetAttack(Shooter).HitEffects.AddDefaulted_GetRef().Who = EModularHitWho::Friends;
			TestEqual(TEXT("With something for friends too, their shield is a wall"), World->Deliver(Shooter), TEXT(""));

			Shield.SetActorEnableCollision(false);
			TestEqual(TEXT("Without the shield"), World->Deliver(Shooter), TEXT("Friend 0"));
		});

		It("stops at a wall, whoever the Hit Effects are for", [this]()
		{
			UModularTestWeaponComponent& Shooter = AddShooter();
			World->SetTeam(World->GetShooter(Shooter), 1);
			World->AddFighter(TEXT("Friend"), FVector(1000.0, 0.0, 64.0), 1);
			AActor& Wall = World->AddWall(TEXT("Wall"), FVector(500.0, 0.0, 64.0), FVector(5.0, 100.0, 100.0));

			World->GetAttack(Shooter).HitEffects[0].Who = EModularHitWho::Friends;
			TestEqual(TEXT("With the wall"), World->Deliver(Shooter), TEXT(""));

			Wall.SetActorEnableCollision(false);
			TestEqual(TEXT("Without it"), World->Deliver(Shooter), TEXT("Friend 10"));
		});

		It("goes through as many targets as Max Targets says", [this]()
		{
			UModularTestWeaponComponent& Shooter = AddShooter();
			World->AddTarget(TEXT("Goblin"), FVector(500.0, 0.0, 64.0));
			World->AddTarget(TEXT("Troll"), FVector(1000.0, 0.0, 64.0));
			World->AddTarget(TEXT("Ogre"), FVector(1500.0, 0.0, 64.0));
			UModularWeaponDelivery_Trace& Trace = World->GetDelivery<UModularWeaponDelivery_Trace>(Shooter);

			TestEqual(TEXT("1"), World->Deliver(Shooter), TEXT("Goblin 10"));

			Trace.MaxTargets = 2.0f;
			TestEqual(TEXT("2"), World->Deliver(Shooter), TEXT("Goblin 10, Troll 10"));

			Trace.MaxTargets = 5.0f;
			TestEqual(TEXT("More than there are"), World->Deliver(Shooter), TEXT("Goblin 10, Troll 10, Ogre 10"));

			Trace.MaxTargets = 0.0f;
			TestEqual(TEXT("0 is one, as for anything that stops at whoever it hits"), World->Deliver(Shooter), TEXT("Goblin 10"));

			Trace.MaxTargets = 5.0f;
			World->AddWall(TEXT("Wall"), FVector(750.0, 0.0, 64.0), FVector(5.0, 100.0, 100.0));
			TestEqual(TEXT("With a wall after the first"), World->Deliver(Shooter), TEXT("Goblin 10"));
		});

		It("makes one hit of all its rays on a target", [this]()
		{
			UModularTestWeaponComponent& Shooter = AddShooter();
			World->AddTarget(TEXT("Goblin"), FVector(1000.0, 0.0, 64.0));
			UModularWeaponDelivery_Trace& Trace = World->GetDelivery<UModularWeaponDelivery_Trace>(Shooter);

			Trace.Rays = 8.0f;
			TestEqual(TEXT("8 rays"), World->Deliver(Shooter), TEXT("Goblin 80"));

			Trace.Rays = 0.0f;
			TestEqual(TEXT("0 is one, as an attack without a ray reaches nobody"), World->Deliver(Shooter), TEXT("Goblin 10"));
		});

		It("does less far away, by By Distance", [this]()
		{
			UModularTestWeaponComponent& Shooter = AddShooter();
			AActor& Goblin = World->AddTarget(TEXT("Goblin"), FVector(1000.0, 0.0, 64.0));
			FRichCurve& ByDistance = *World->GetAttack(Shooter).HitEffects[0].ByDistance.GetRichCurve();
			ByDistance.AddKey(900.0f, 1.0f);
			ByDistance.AddKey(1000.0f, 0.0f);

			TestEqual(TEXT("950 away"), World->Deliver(Shooter), TEXT("Goblin 5"));

			Goblin.SetActorLocation(FVector(800.0, 0.0, 64.0));
			TestEqual(TEXT("750 away"), World->Deliver(Shooter), TEXT("Goblin 10"));
		});

		It("counts the hit zone it meets", [this]()
		{
			UModularTestWeaponComponent& Shooter = AddShooter();
			AddGoblinWithHead();

			TestEqual(TEXT("The body"), World->Deliver(Shooter), TEXT("Goblin 10"));

			AimAt(Shooter, FVector(980.0, 0.0, 134.0));
			TestEqual(TEXT("The head"), World->Deliver(Shooter), TEXT("Goblin 20"));
		});

		It("does as much as the attack's Strength says", [this]()
		{
			UModularTestWeaponComponent& Shooter = AddShooter();
			World->AddTarget(TEXT("Goblin"), FVector(1000.0, 0.0, 64.0));

			TestEqual(TEXT("Half charged"), World->Deliver(Shooter, 0.5f), TEXT("Goblin 5"));
		});
	});

	Describe("From the muzzle", [this]()
	{
		It("stops at a wall between it and what the user aims at", [this]()
		{
			UModularTestWeaponComponent& Shooter = AddShooter();
			AddMuzzle(Shooter, FVector(50.0, 100.0, 0.0));
			World->AddTarget(TEXT("Goblin"), FVector(1000.0, 0.0, 64.0));
			AActor& Pillar = World->AddWall(TEXT("Pillar"), FVector(200.0, 85.0, 64.0), FVector(10.0, 20.0, 50.0));

			TestEqual(TEXT("With a pillar beside where the user looks"), World->Deliver(Shooter), TEXT(""));

			Pillar.SetActorEnableCollision(false);
			TestEqual(TEXT("Without it"), World->Deliver(Shooter), TEXT("Goblin 10"));
		});

		It("hits someone in between instead, and goes on from there", [this]()
		{
			UModularTestWeaponComponent& Shooter = AddShooter();
			AddMuzzle(Shooter, FVector(50.0, 100.0, 0.0));
			World->AddTarget(TEXT("Goblin"), FVector(1000.0, 0.0, 64.0));
			World->AddTarget(TEXT("Troll"), FVector(200.0, 85.0, 64.0), FVector(10.0, 20.0, 50.0));
			UModularWeaponDelivery_Trace& Trace = World->GetDelivery<UModularWeaponDelivery_Trace>(Shooter);

			TestEqual(TEXT("One target"), World->Deliver(Shooter), TEXT("Troll 10"));

			Trace.MaxTargets = 2.0f;
			TestEqual(TEXT("Two of them"), World->Deliver(Shooter), TEXT("Troll 10, Goblin 10"));

			Trace.MuzzleSocket = NAME_None;
			TestEqual(TEXT("Without a muzzle, only the user's aim counts"), World->Deliver(Shooter), TEXT("Goblin 10"));
		});

		It("goes through a friend in between when the Hit Effects are for enemies", [this]()
		{
			UModularTestWeaponComponent& Shooter = AddShooter();
			AddMuzzle(Shooter, FVector(50.0, 100.0, 0.0));
			World->SetTeam(World->GetShooter(Shooter), 1);
			World->AddFighter(TEXT("Friend"), FVector(200.0, 135.0, 64.0), 1);
			World->AddTarget(TEXT("Goblin"), FVector(1000.0, 0.0, 64.0));

			TestEqual(TEXT("For anyone"), World->Deliver(Shooter), TEXT("Friend 10"));

			World->GetAttack(Shooter).HitEffects[0].Who = EModularHitWho::Enemies;
			TestEqual(TEXT("For enemies"), World->Deliver(Shooter), TEXT("Goblin 10"));
		});

		It("still hits the part of a target that the user aims at", [this]()
		{
			UModularTestWeaponComponent& Shooter = AddShooter();
			AddMuzzle(Shooter, FVector(50.0, 0.0, -64.0));
			AddGoblinWithHead();

			// Seen from the muzzle, the long body hides the head.
			AimAt(Shooter, FVector(980.0, 0.0, 134.0));
			TestEqual(TEXT("The head"), World->Deliver(Shooter), TEXT("Goblin 20"));
		});

		It("counts the distance from there", [this]()
		{
			UModularTestWeaponComponent& Shooter = AddShooter();
			AddMuzzle(Shooter, FVector(50.0, 100.0, 0.0));
			World->AddTarget(TEXT("Goblin"), FVector(1000.0, 0.0, 64.0));
			World->AddTarget(TEXT("Troll"), FVector(500.0, 50.0, 64.0), FVector(10.0, 20.0, 50.0));

			// The troll is 443 away from the muzzle, and 493 from the user's eyes.
			FRichCurve& ByDistance = *World->GetAttack(Shooter).HitEffects[0].ByDistance.GetRichCurve();
			ByDistance.AddKey(460.0f, 1.0f);
			ByDistance.AddKey(480.0f, 0.0f);
			TestEqual(TEXT("From the muzzle"), World->Deliver(Shooter), TEXT("Troll 10"));
		});

		It("says so once when the weapon's meshes don't have its Muzzle Socket, and goes by the user's aim", [this]()
		{
			UModularWeaponDefinition& Rifle = World->MakeWeapon(TEXT("Rifle"));
			Rifle.Look.Actor = AModularTestLook::StaticClass();
			World->AddAttack<UModularWeaponDelivery_Trace>(Rifle);
			UModularTestWeaponComponent& Shooter = World->AddShooter({ World->MakeStart(Rifle) });
			World->AddTarget(TEXT("Goblin"), FVector(1000.0, 0.0, 64.0));
			TestEqual(TEXT("With one they have"), World->Deliver(Shooter), TEXT("Goblin 10"));

			AddExpectedMessagePlain(TEXT("no socket named Barrel"), ELogVerbosity::Warning, EAutomationExpectedMessageFlags::Contains, 1);
			World->GetDelivery<UModularWeaponDelivery_Trace>(Shooter).MuzzleSocket = TEXT("Barrel");
			TestEqual(TEXT("With one they don't have"), World->Deliver(Shooter), TEXT("Goblin 10"));
			TestEqual(TEXT("Again"), World->Deliver(Shooter), TEXT("Goblin 10"));
		});
	});

	Describe("Weapon Trace", [this]()
	{
		It("gives one result for each ray, whether it hit or not", [this]()
		{
			UModularWeapon* Rifle = &World->GetWeapon(AddShooter());

			const TArray<FHitResult> Missed = UModularWeaponsLibrary::WeaponTrace(Rifle, 1000.0f, 3);
			TestEqual(TEXT("Rays that hit nothing"), Missed.Num(), 3);
			for (const FHitResult& Ray : Missed)
			{
				TestFalse(TEXT("It hit nothing"), Ray.bBlockingHit);
				TestEqual(TEXT("Where it ended"), Ray.Location, Eyes + FVector(1000.0, 0.0, 0.0), 0.01f);
			}

			World->AddWall(TEXT("Wall"), FVector(505.0, 0.0, 64.0), FVector(5.0, 100.0, 100.0));
			const TArray<FHitResult> Hit = UModularWeaponsLibrary::WeaponTrace(Rifle, 1000.0f, 3);
			TestEqual(TEXT("Rays that hit a wall"), World->GetNames(Hit), TEXT("Wall, Wall, Wall"));
			for (const FHitResult& Ray : Hit)
			{
				TestTrue(TEXT("It hit something"), Ray.bBlockingHit);
				TestEqual(TEXT("Where"), Ray.ImpactPoint, FVector(500.0, 0.0, 64.0), 0.1f);
				TestEqual(TEXT("How far away"), Ray.Distance, 500.0f, 0.1f);
			}
		});

		It("strays as far as Spread says, and no further", [this]()
		{
			UModularTestWeaponComponent& Shooter = AddShooter();

			TestEqual(TEXT("Without a spread"), FindLargestAngle(Shooter, 0.0f), 0.0, 0.01);
			TestEqual(TEXT("With a negative one"), FindLargestAngle(Shooter, -5.0f), 0.0, 0.01);

			const double Largest = FindLargestAngle(Shooter, 5.0f);
			TestTrue(TEXT("With 5 degrees, some of 200 rays stray more than 4"), Largest > 4.0);
			TestTrue(TEXT("None of them strays more than 5"), Largest < 5.01);
		});

		It("starts where the user aims from, or at the muzzle when something is in between", [this]()
		{
			UModularTestWeaponComponent& Shooter = AddShooter();
			UModularWeapon* Rifle = &World->GetWeapon(Shooter);
			AddMuzzle(Shooter, FVector(50.0, 100.0, 0.0));
			World->AddWall(TEXT("Wall"), FVector(1000.0, 0.0, 64.0), FVector(50.0));
			const auto Trace = [Rifle](FName MuzzleSocket) { return UModularWeaponsLibrary::WeaponTrace(Rifle, 5000.0f, 1, 0.0f, 0.0f, MuzzleSocket); };

			const TArray<FHitResult> Clear = Trace(TEXT("Muzzle"));
			TestEqual(TEXT("With nothing in between"), World->GetNames(Clear), TEXT("Wall"));
			TestEqual(TEXT("It starts at the user's eyes"), GetFirst(Clear).TraceStart, Eyes, 0.01f);

			World->AddWall(TEXT("Pillar"), FVector(200.0, 85.0, 64.0), FVector(10.0, 20.0, 50.0));
			const TArray<FHitResult> Blocked = Trace(TEXT("Muzzle"));
			TestEqual(TEXT("With a pillar in between"), World->GetNames(Blocked), TEXT("Pillar"));
			TestEqual(TEXT("It starts at the muzzle"), GetFirst(Blocked).TraceStart, Eyes + FVector(50.0, 100.0, 0.0), 0.01f);

			TestEqual(TEXT("Without a socket"), World->GetNames(Trace(NAME_None)), TEXT("Wall"));
		});

		It("goes by the user's aim when the muzzle is past what's there already", [this]()
		{
			UModularTestWeaponComponent& Shooter = AddShooter();
			AddMuzzle(Shooter, FVector(60.0, 30.0, 0.0));
			World->AddWall(TEXT("Door"), FVector(40.0, 0.0, 64.0), FVector(5.0, 50.0, 50.0));

			const TArray<FHitResult> Results = UModularWeaponsLibrary::WeaponTrace(&World->GetWeapon(Shooter), 5000.0f, 1, 0.0f, 0.0f, TEXT("Muzzle"));
			TestEqual(TEXT("The door the gun is pushed through"), World->GetNames(Results), TEXT("Door"));
			TestEqual(TEXT("On this side of it"), GetFirst(Results).ImpactPoint, FVector(35.0, 0.0, 64.0), 0.1f);
		});

		It("tells what the surface is made of", [this]()
		{
			UPhysicalMaterial* Wood = NewObject<UPhysicalMaterial>();
			AActor& Crate = World->AddWall(TEXT("Crate"), FVector(500.0, 0.0, 64.0), FVector(50.0));
			Crate.FindComponentByClass<UBoxComponent>()->SetPhysMaterialOverride(Wood);
			const UModularTestWeaponComponent& Shooter = AddShooter();

			// Unreal's traces only know a new material from the next frame on.
			World->Tick();
			const TArray<FHitResult> Results = UModularWeaponsLibrary::WeaponTrace(&World->GetWeapon(Shooter));
			TestEqual(TEXT("What it hit"), World->GetNames(Results), TEXT("Crate"));
			TestTrue(TEXT("It's made of wood"), GetFirst(Results).PhysMaterial == Wood);
		});

		It("asks for a weapon", [this]()
		{
			AddExpectedMessagePlain(TEXT("Weapon Trace has no Weapon"), ELogVerbosity::Warning, EAutomationExpectedMessageFlags::Contains, 1);
			TestEqual(TEXT("Without one"), UModularWeaponsLibrary::WeaponTrace(nullptr).Num(), 0);
		});
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS
