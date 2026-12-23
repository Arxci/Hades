#include "Actions/ModularWeaponAction.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Components/PrimitiveComponent.h"
#include "Misc/AutomationTest.h"

#include "ModularTargetTestWorld.h"
#include "ModularWeaponPartTestTypes.h"
#include "ModularWeaponsLibrary.h"

BEGIN_DEFINE_SPEC(FModularWeaponHitsSpec, "ModularWeapons.Hits", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
	/** Where a shooter aims from. */
	const FVector Eyes = FVector(0.0, 0.0, 64.0);

	TUniquePtr<FModularTargetTestWorld> World;

	/** Makes a rifle that hits what a test says, with a cost that hears of each hit. */
	UModularWeaponDefinition& MakeReportingRifle();

	/** Adds someone with such a rifle. */
	UModularTestWeaponComponent& AddReporter();

	/** Lets the rifle hit these. Returns whom On Hit named, with their damage. */
	FString Report(UModularTestWeaponComponent& Weapons, const TArray<FHitResult>& HitResults);

	UModularTestCost_Jam& GetCost(const UModularTestWeaponComponent& Weapons);

	/** What a ray gives for someone it met. */
	static FHitResult Meet(const AActor& Actor);

	/** Adds someone at the middle who looks along X, with a weapon that hits an area. */
	UModularTestWeaponComponent& AddFlamethrower();

	/** Adds a shooter who is named Shooter in the lists a test compares. */
	template <typename T>
	UModularTestWeaponComponent& AddShooter()
	{
		UModularWeaponDefinition& Weapon = World->MakeWeapon(TEXT("Weapon"));
		World->AddAttack<T>(Weapon);
		UModularTestWeaponComponent& Weapons = World->AddShooter({ World->MakeStart(Weapon) });
		World->GetShooter(Weapons).Rename(TEXT("Shooter"));
		return Weapons;
	}

	/** What happened, in order. The world's end still adds to it. */
	TArray<FString> Order;
END_DEFINE_SPEC(FModularWeaponHitsSpec)

UModularWeaponDefinition& FModularWeaponHitsSpec::MakeReportingRifle()
{
	UModularWeaponDefinition& Rifle = World->MakeWeapon(TEXT("Rifle"));
	Rifle.Tags.AddTag(ModularTargetTestTags::Type_Rifle);
	World->AddAttack<UModularTestDelivery_Reporting>(Rifle);
	UModularWeaponAction_Attack& Attack = *CastChecked<UModularWeaponAction_Attack>(Rifle.Actions[0]);
	Attack.Costs.Add(&World->MakePart<UModularTestCost_Jam>(Attack));
	return Rifle;
}

UModularTestWeaponComponent& FModularWeaponHitsSpec::AddReporter()
{
	return World->AddShooter({ World->MakeStart(MakeReportingRifle()) });
}

FString FModularWeaponHitsSpec::Report(UModularTestWeaponComponent& Weapons, const TArray<FHitResult>& HitResults)
{
	World->GetDelivery<UModularTestDelivery_Reporting>(Weapons).HitResults = HitResults;
	return World->Deliver(Weapons);
}

UModularTestCost_Jam& FModularWeaponHitsSpec::GetCost(const UModularTestWeaponComponent& Weapons)
{
	return *CastChecked<UModularTestCost_Jam>(World->GetAttack(Weapons).Costs[0]);
}

FHitResult FModularWeaponHitsSpec::Meet(const AActor& Actor)
{
	FHitResult HitResult(FVector::ZeroVector, Actor.GetActorLocation());
	HitResult.bBlockingHit = true;
	HitResult.HitObjectHandle = FActorInstanceHandle(const_cast<AActor*>(&Actor));
	HitResult.Component = Actor.FindComponentByClass<UPrimitiveComponent>();
	HitResult.Location = Actor.GetActorLocation();
	HitResult.ImpactPoint = Actor.GetActorLocation();
	HitResult.Distance = static_cast<float>(Actor.GetActorLocation().Size());
	return HitResult;
}

UModularTestWeaponComponent& FModularWeaponHitsSpec::AddFlamethrower()
{
	return AddShooter<UModularWeaponDelivery_Area>();
}

void FModularWeaponHitsSpec::Define()
{
	using namespace ModularWeaponTestTags;

	BeforeEach([this]()
	{
		World = MakeUnique<FModularTargetTestWorld>(*this);
		Order.Reset();
	});

	AfterEach([this]()
	{
		World.Reset();
	});

	Describe("Report Hits", [this]()
	{
		It("makes one hit of all the places a target was met, and none of walls and of rays that met nothing", [this]()
		{
			UModularTestWeaponComponent& Shooter = AddReporter();
			const AActor& Goblin = World->AddTarget(TEXT("Goblin"), FVector(500.0, 0.0, 0.0));
			const AActor& Troll = World->AddTarget(TEXT("Troll"), FVector(1000.0, 0.0, 0.0));
			const AActor& Wall = World->AddWall(TEXT("Wall"), FVector(1500.0, 0.0, 0.0), FVector(50.0));

			TestEqual(TEXT("In the order they were met"), Report(Shooter, { Meet(Wall), Meet(Troll), FHitResult(), Meet(Goblin), Meet(Troll) }), TEXT("Troll 20, Goblin 10"));
			TestEqual(TEXT("Nobody"), Report(Shooter, {}), TEXT(""));
		});

		It("tells On Hit and then each of the Costs, once for each target", [this]()
		{
			UModularTestWeaponComponent& Shooter = AddReporter();
			const AActor& Goblin = World->AddTarget(TEXT("Goblin"), FVector(500.0, 0.0, 0.0));
			const AActor& Troll = World->AddTarget(TEXT("Troll"), FVector(1000.0, 0.0, 0.0));

			Shooter.React = [this](const FString& Event, UModularWeapon& Weapon) { Order.Add(Event); };
			GetCost(Shooter).ReactToHit = [this](const FModularHit& Hit) { Order.Add(TEXT("cost of ") + GetNameSafe(Hit.Target)); };

			Report(Shooter, { Meet(Goblin), Meet(Troll), Meet(Goblin) });
			TestEqual(TEXT("In order"), FString::Join(Order, TEXT(", ")), TEXT("Rifle hits, cost of Goblin, Rifle hits, cost of Troll"));
		});

		It("gives the credit to the user, with the weapon's level and tags, also when their ability system is on another actor", [this]()
		{
			UModularTestWeaponComponent& Player = World->AddPlayerUser({ World->MakeStart(MakeReportingRifle(), true, 3) });
			const AActor& Goblin = World->AddTarget(TEXT("Goblin"), FVector(500.0, 0.0, 0.0));

			FModularHitSource Source;
			GetCost(Player).ReactToHit = [&Source](const FModularHit& Hit) { Source = Hit.Source; };
			TestEqual(TEXT("It landed"), Report(Player, { Meet(Goblin) }), TEXT("Goblin 10"));

			TestTrue(TEXT("The player's pawn is who did it"), Source.User == Player.GetOwner());
			TestTrue(TEXT("Nothing in between did"), Source.Causer == Player.GetOwner());
			TestTrue(TEXT("The weapon it came from"), Source.SourceObject == &World->GetWeapon(Player));
			TestTrue(TEXT("The weapon's tag"), Source.Tags.HasTagExact(ModularTargetTestTags::Type_Rifle));
			TestEqual(TEXT("The weapon's level"), Source.Level, 3.0f);
		});

		It("tells nobody when nothing it does works on the target", [this]()
		{
			UModularTestWeaponComponent& Shooter = AddReporter();
			const AActor& Goblin = World->AddTarget(TEXT("Goblin"), FVector(500.0, 0.0, 0.0));

			World->GetAttack(Shooter).HitEffects[0].Chance = 0.0f;
			TestEqual(TEXT("With no chance at all"), Report(Shooter, { Meet(Goblin) }), TEXT(""));
			TestEqual(TEXT("What the cost heard"), GetCost(Shooter).Hits, 0);

			World->GetAttack(Shooter).HitEffects[0].Chance = 1.0f;
			TestEqual(TEXT("With one"), Report(Shooter, { Meet(Goblin) }), TEXT("Goblin 10"));
			TestEqual(TEXT("What the cost heard then"), GetCost(Shooter).Hits, 1);
		});

		It("leaves out what the weapon has none of, such as fire damage", [this]()
		{
			UModularWeaponDefinition& Rifle = MakeReportingRifle();
			World->AddStat(Rifle, Stat_Damage, 0.0f);
			UModularTestWeaponComponent& Shooter = World->AddShooter({ World->MakeStart(Rifle) });
			const AActor& Goblin = World->AddTarget(TEXT("Goblin"), FVector(500.0, 0.0, 0.0));

			int32 Amounts = 0;
			GetCost(Shooter).ReactToHit = [&Amounts](const FModularHit& Hit) { Amounts = Hit.Amounts.Num(); };

			FModularWeaponHitEffect Fire;
			Fire.Amount = 1.0f;
			Fire.AmountStat = Stat_Damage;
			World->GetAttack(Shooter).HitEffects.Add(Fire);
			Report(Shooter, { Meet(Goblin) });
			TestEqual(TEXT("Only the bullet's own damage is in the hit"), Amounts, 1);

			World->GetAttack(Shooter).HitEffects = { Fire };
			TestEqual(TEXT("Without anything else, nothing lands"), Report(Shooter, { Meet(Goblin) }), TEXT(""));

			World->GetAttack(Shooter).HitEffects[0].Amount = 0.0f;
			TestEqual(TEXT("An Amount of 0 itself always works, such as a stun"), Report(Shooter, { Meet(Goblin) }), TEXT("Goblin 0"));
		});

		It("goes on when whoever hears of a hit takes the weapon away", [this]()
		{
			UModularTestWeaponComponent& Shooter = AddReporter();
			const AActor& Goblin = World->AddTarget(TEXT("Goblin"), FVector(500.0, 0.0, 0.0));
			const AActor& Troll = World->AddTarget(TEXT("Troll"), FVector(1000.0, 0.0, 0.0));
			const UModularTestCost_Jam& Cost = GetCost(Shooter);

			Shooter.React = [&Shooter](const FString& Event, UModularWeapon& Weapon)
			{
				if (Event == TEXT("Rifle hits"))
				{
					Shooter.UnequipWeapon(&Weapon);
				}
			};
			TestEqual(TEXT("The hits"), Report(Shooter, { Meet(Goblin), Meet(Troll) }), TEXT("Goblin 10, Troll 10"));
			TestEqual(TEXT("What the cost heard"), Cost.Hits, 2);
			TestEqual(TEXT("The weapons that are left"), Shooter.GetWeapons().Num(), 0);
		});

		It("leaves out whoever an earlier hit removed from the world", [this]()
		{
			UModularTestWeaponComponent& Shooter = AddReporter();
			const AActor& Goblin = World->AddTarget(TEXT("Goblin"), FVector(500.0, 0.0, 0.0));
			AActor& Troll = World->AddTarget(TEXT("Troll"), FVector(1000.0, 0.0, 0.0));

			GetCost(Shooter).ReactToHit = [&Troll](const FModularHit& Hit) { Troll.Destroy(); };
			TestEqual(TEXT("The hits"), Report(Shooter, { Meet(Goblin), Meet(Troll) }), TEXT("Goblin 10"));
		});

		It("stops telling once its user is gone", [this]()
		{
			UModularTestWeaponComponent& Shooter = AddReporter();
			const AActor& Goblin = World->AddTarget(TEXT("Goblin"), FVector(500.0, 0.0, 0.0));
			const AActor& Troll = World->AddTarget(TEXT("Troll"), FVector(1000.0, 0.0, 0.0));

			GetCost(Shooter).ReactToHit = [&Shooter](const FModularHit& Hit) { Shooter.GetOwner()->Destroy(); };
			TestEqual(TEXT("The hits"), Report(Shooter, { Meet(Goblin), Meet(Troll) }), TEXT("Goblin 10"));
		});
	});

	Describe("Area", [this]()
	{
		It("hits everyone in front of the user, nearest first", [this]()
		{
			UModularTestWeaponComponent& Shooter = AddFlamethrower();
			World->AddTarget(TEXT("Goblin"), FVector(400.0, 0.0, 64.0));
			World->AddTarget(TEXT("Troll"), FVector(200.0, 90.0, 64.0));
			World->AddTarget(TEXT("Imp"), FVector(0.0, 250.0, 64.0));
			World->AddTarget(TEXT("Ogre"), FVector(-200.0, 0.0, 64.0));
			World->AddTarget(TEXT("Dragon"), FVector(1000.0, 0.0, 64.0));

			TestEqual(TEXT("In front"), World->Deliver(Shooter), TEXT("Troll 10, Goblin 10"));

			World->GetDelivery<UModularWeaponDelivery_Area>(Shooter).Angle = 180.0f;
			TestEqual(TEXT("All around"), World->Deliver(Shooter), TEXT("Ogre 10, Troll 10, Imp 10, Goblin 10"));

			World->GetDelivery<UModularWeaponDelivery_Area>(Shooter).Range = 0.0f;
			TestEqual(TEXT("Without a Range"), World->Deliver(Shooter), TEXT(""));
		});

		It("goes the way the user aims, from its Muzzle Socket", [this]()
		{
			UModularTestWeaponComponent& Shooter = AddFlamethrower();
			World->AddSocket(*Shooter.GetOwner(), TEXT("Nozzle"), FTransform(FRotator(0.0, 90.0, 0.0), Eyes + FVector(200.0, 0.0, 0.0)));
			World->AddTarget(TEXT("Goblin"), FVector(650.0, 0.0, 64.0));

			TestEqual(TEXT("Too far from the user's eyes"), World->Deliver(Shooter), TEXT(""));

			World->GetDelivery<UModularWeaponDelivery_Area>(Shooter).MuzzleSocket = TEXT("Nozzle");
			TestEqual(TEXT("Near enough to the nozzle"), World->Deliver(Shooter), TEXT("Goblin 10"));
		});

		It("reaches someone who stands so close that the nozzle is past them", [this]()
		{
			UModularTestWeaponComponent& Shooter = AddFlamethrower();
			World->AddSocket(*Shooter.GetOwner(), TEXT("Nozzle"), FTransform(Eyes + FVector(200.0, 0.0, 0.0)));
			AActor& Goblin = World->AddTarget(TEXT("Goblin"), FVector(60.0, 0.0, 64.0));
			AActor& Troll = World->AddTarget(TEXT("Troll"), FVector(400.0, 0.0, 64.0));

			// Nobody is a wall here, as with Unreal's characters.
			UModularWeaponDelivery_Area& Area = World->GetDelivery<UModularWeaponDelivery_Area>(Shooter);
			Area.MuzzleSocket = TEXT("Nozzle");
			Area.WallChannel = ECC_Camera;
			for (const AActor* Someone : { &Goblin, &Troll })
			{
				Someone->FindComponentByClass<UPrimitiveComponent>()->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
			}

			TestEqual(TEXT("Whom it hits"), World->Deliver(Shooter), TEXT("Goblin 10, Troll 10"));
		});

		It("leaves out whoever is behind a wall, unless Blocked By Walls is off", [this]()
		{
			UModularTestWeaponComponent& Shooter = AddFlamethrower();
			World->AddTarget(TEXT("Goblin"), FVector(400.0, 0.0, 64.0));
			World->AddWall(TEXT("Wall"), FVector(200.0, 0.0, 64.0), FVector(5.0, 100.0, 100.0));

			TestEqual(TEXT("On"), World->Deliver(Shooter), TEXT(""));

			World->GetDelivery<UModularWeaponDelivery_Area>(Shooter).bBlockedByWalls = false;
			TestEqual(TEXT("Off"), World->Deliver(Shooter), TEXT("Goblin 10"));
		});

		It("starts on the user's side of a wall that the weapon is pushed through", [this]()
		{
			UModularTestWeaponComponent& Shooter = AddFlamethrower();
			World->AddSocket(*Shooter.GetOwner(), TEXT("Nozzle"), FTransform(Eyes + FVector(150.0, 0.0, 0.0)));
			World->AddTarget(TEXT("Goblin"), FVector(400.0, 0.0, 64.0));
			AActor& Wall = World->AddWall(TEXT("Wall"), FVector(100.0, 0.0, 64.0), FVector(5.0, 100.0, 100.0));
			UModularWeaponDelivery_Area& Area = World->GetDelivery<UModularWeaponDelivery_Area>(Shooter);
			Area.MuzzleSocket = TEXT("Nozzle");

			TestEqual(TEXT("With the wall"), World->Deliver(Shooter), TEXT(""));

			Area.bBlockedByWalls = false;
			TestEqual(TEXT("When walls don't count"), World->Deliver(Shooter), TEXT("Goblin 10"));

			Area.bBlockedByWalls = true;
			Wall.SetActorEnableCollision(false);
			TestEqual(TEXT("Without the wall"), World->Deliver(Shooter), TEXT("Goblin 10"));
		});

		It("does less far away, by By Distance", [this]()
		{
			UModularTestWeaponComponent& Shooter = AddFlamethrower();
			World->AddTarget(TEXT("Goblin"), FVector(400.0, 0.0, 64.0));
			FRichCurve& ByDistance = *World->GetAttack(Shooter).HitEffects[0].ByDistance.GetRichCurve();
			ByDistance.AddKey(300.0f, 1.0f);
			ByDistance.AddKey(400.0f, 0.0f);

			TestEqual(TEXT("350 away"), World->Deliver(Shooter), TEXT("Goblin 5"));
		});

		It("reaches the user too when a Hit Effect is for them", [this]()
		{
			UModularTestWeaponComponent& Shooter = AddFlamethrower();
			World->AddTarget(TEXT("Goblin"), FVector(400.0, 0.0, 64.0));

			TestEqual(TEXT("Anyone but the user"), World->Deliver(Shooter), TEXT("Goblin 10"));

			World->GetAttack(Shooter).HitEffects[0].Who = EModularHitWho::Anyone;
			TestEqual(TEXT("Anyone"), World->Deliver(Shooter), TEXT("Shooter 10, Goblin 10"));
		});
	});

	Describe("Self", [this]()
	{
		It("hits the user, when a Hit Effect is for them", [this]()
		{
			UModularTestWeaponComponent& Shooter = AddShooter<UModularWeaponDelivery_Self>();
			World->AddTarget(TEXT("Goblin"), FVector(100.0, 0.0, 64.0));

			World->GetAttack(Shooter).HitEffects[0].Who = EModularHitWho::User;
			TestEqual(TEXT("For the user"), World->Deliver(Shooter), TEXT("Shooter 10"));

			World->GetAttack(Shooter).HitEffects[0].Who = EModularHitWho::AnyoneButUser;
			TestEqual(TEXT("For others"), World->Deliver(Shooter), TEXT(""));
		});
	});

	Describe("Apply Weapon Hits", [this]()
	{
		It("hits each target once, tells On Hit, and returns how many it landed on", [this]()
		{
			UModularTestWeaponComponent& Shooter = AddReporter();
			UModularWeapon* Rifle = &World->GetWeapon(Shooter);
			const AActor& Goblin = World->AddTarget(TEXT("Goblin"), FVector(500.0, 0.0, 0.0));
			const AActor& Troll = World->AddTarget(TEXT("Troll"), FVector(1000.0, 0.0, 0.0));
			const AActor& Wall = World->AddWall(TEXT("Wall"), FVector(1500.0, 0.0, 0.0), FVector(50.0));
			FModularWeaponHitEffect HitEffect;
			HitEffect.Amount = 40.0f;

			const TArray<FHitResult> HitResults = { Meet(Goblin), Meet(Wall), Meet(Troll), FHitResult(), Meet(Goblin) };
			TestEqual(TEXT("How many"), UModularWeaponsLibrary::ApplyWeaponHits(Rifle, HitResults, { HitEffect }, 0.5f), 2);
			TestEqual(TEXT("Whom On Hit told"), World->TakeHits(Shooter), TEXT("Goblin 40, Troll 20"));
			TestEqual(TEXT("What the cost of the weapon's attack heard, as it wasn't that attack"), GetCost(Shooter).Hits, 0);

			HitEffect.Chance = 0.0f;
			TestEqual(TEXT("How many when nothing works"), UModularWeaponsLibrary::ApplyWeaponHits(Rifle, HitResults, { HitEffect }), 0);
			TestEqual(TEXT("How many without any hits"), UModularWeaponsLibrary::ApplyWeaponHits(Rifle, {}, { HitEffect }), 0);
			TestEqual(TEXT("On Hit stays silent then"), World->TakeHits(Shooter), TEXT(""));
		});

		It("counts the weapon's stats, level and tags", [this]()
		{
			UModularWeaponDefinition& Rifle = MakeReportingRifle();
			World->AddStat(Rifle, Stat_Damage, 25.0f);
			UModularTestWeaponComponent& Shooter = World->AddShooter({ World->MakeStart(Rifle, true, 3) });
			const AActor& Goblin = World->AddTarget(TEXT("Goblin"), FVector(500.0, 0.0, 0.0));
			FModularWeaponHitEffect HitEffect;
			HitEffect.Amount = 2.0f;
			HitEffect.AmountStat = Stat_Damage;

			UModularWeaponsLibrary::ApplyWeaponHits(&World->GetWeapon(Shooter), { Meet(Goblin) }, { HitEffect });
			const FModularHitSource Source = Shooter.Hits.IsEmpty() ? FModularHitSource() : Shooter.Hits[0].Source;
			TestTrue(TEXT("Who did it"), Source.User == Shooter.GetOwner());
			TestTrue(TEXT("The weapon's tag"), Source.Tags.HasTagExact(ModularTargetTestTags::Type_Rifle));
			TestEqual(TEXT("The weapon's level"), Source.Level, 3.0f);
			TestEqual(TEXT("Twice its damage"), World->TakeHits(Shooter), TEXT("Goblin 50"));
		});

		It("asks for a weapon", [this]()
		{
			const AActor& Goblin = World->AddTarget(TEXT("Goblin"), FVector(500.0, 0.0, 0.0));
			AddExpectedMessagePlain(TEXT("Apply Weapon Hits has no Weapon"), ELogVerbosity::Warning, EAutomationExpectedMessageFlags::Contains, 1);
			TestEqual(TEXT("Without one"), UModularWeaponsLibrary::ApplyWeaponHits(nullptr, { Meet(Goblin) }, { FModularWeaponHitEffect() }), 0);
		});
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS
