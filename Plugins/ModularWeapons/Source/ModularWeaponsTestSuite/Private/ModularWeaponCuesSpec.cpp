#include "Actions/ModularWeaponAction.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Components/BoxComponent.h"
#include "Misc/AutomationTest.h"
#include "PhysicalMaterials/PhysicalMaterial.h"

#include "ModularTargetTestWorld.h"
#include "ModularWeapon.h"
#include "ModularWeaponActionTestTypes.h"
#include "ModularWeaponPartTestTypes.h"
#include "ModularWeaponsTags.h"
#include "Parts/ModularWeaponTrigger.h"

BEGIN_DEFINE_SPEC(FModularWeaponCuesSpec, "ModularWeapons.Cues", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
	/** Where the shooter aims from, and where their muzzle is. */
	const FVector Eyes = FVector(0.0, 0.0, 64.0);
	const FVector Muzzle = FVector(50.0, 10.0, 54.0);

	TUniquePtr<FModularTargetTestWorld> World;

	/** Adds someone at the middle who looks along X, with weapons of level 3, and with a muzzle. */
	UModularTestWeaponComponent& AddShooter(const TArray<UModularWeaponDefinition*>& Weapons);

	/** The same with a rifle that has a Hit and a Trail cue. */
	template <typename T>
	UModularTestWeaponComponent& AddShooter()
	{
		UModularWeaponDefinition& Rifle = World->MakeWeapon(TEXT("Rifle"));
		Rifle.Tags.AddTag(ModularTargetTestTags::Type_Rifle);
		World->AddAttack<T>(Rifle);
		FModularWeaponCues& Cues = CastChecked<UModularWeaponAction_Attack>(Rifle.Actions[0])->Cues;
		Cues.Hit = ModularTargetTestTags::Cue_Hit;
		Cues.Trail = ModularTargetTestTags::Cue_Trail;
		return AddShooter({ &Rifle });
	}

	/** Makes a weapon asset with a magazine, and an attack that an input starts every 0.1 seconds at most and that costs a round. */
	template <typename T>
	UModularWeaponDefinition& MakeGun(float MagazineSize, FGameplayTag Input)
	{
		UModularWeaponDefinition& Gun = World->MakeGun(TEXT("Rifle"), MagazineSize);
		Gun.Tags.AddTag(ModularTargetTestTags::Type_Rifle);
		World->AddAttack<UModularWeaponDelivery_Trace>(Gun);
		UModularWeaponAction_Attack& Attack = *CastChecked<UModularWeaponAction_Attack>(Gun.Actions[0]);
		Attack.InputTag = Input;
		Attack.Trigger = &World->MakePart<T>(Attack);
		Attack.Trigger->TimeBetweenAttacks = 0.1f;
		Attack.Costs.Add(&World->MakePart<UModularWeaponCost_Ammo>(Attack));
		return Gun;
	}

	/** The cues of the attack of a weapon asset, to set them up. */
	static FModularWeaponCues& CuesOf(UModularWeaponDefinition& Gun);

	/** The cues of a tag that played since the last time it was asked, of all that did. */
	TArray<FGameplayCueParameters> TakeCues(const UModularTestWeaponComponent& Weapons, FGameplayTag Tag);

	/** What all of them did, in order, such as "Use, Loop begins, Loop plays, Loop ends". */
	FString TakeNames(const UModularTestWeaponComponent& Weapons);

	/** Where each of them was, along X, such as "500, 1000". */
	static FString GetPlaces(const TArray<FGameplayCueParameters>& Cues);

	/** Where the first Trail cue started since the last time it was asked, or 0 without one. */
	FVector TakeTrailStart(const UModularTestWeaponComponent& Weapons);

	/** Tests what every cue of the rifle has. */
	void TestWhatEachHas(const UModularTestWeaponComponent& Weapons, const FGameplayCueParameters& Cue);

	/** The mesh with the muzzle of the shooter who was added last. */
	UModularTestMesh* MuzzleMesh = nullptr;

	/** What happened, in order. The world's end still adds to it. */
	TArray<FString> Order;
END_DEFINE_SPEC(FModularWeaponCuesSpec)

UModularTestWeaponComponent& FModularWeaponCuesSpec::AddShooter(const TArray<UModularWeaponDefinition*>& Weapons)
{
	TArray<FModularStartingWeapon> StartingWeapons;
	for (UModularWeaponDefinition* Weapon : Weapons)
	{
		StartingWeapons.Add(World->MakeStart(*Weapon, true, 3));
	}

	UModularTestWeaponComponent& Shooter = World->AddShooter(StartingWeapons);
	MuzzleMesh = &World->AddSocket(*Shooter.GetOwner(), TEXT("Muzzle"), FTransform(Muzzle));
	return Shooter;
}

FModularWeaponCues& FModularWeaponCuesSpec::CuesOf(UModularWeaponDefinition& Gun)
{
	return CastChecked<UModularWeaponAction_Attack>(Gun.Actions[0])->Cues;
}

TArray<FGameplayCueParameters> FModularWeaponCuesSpec::TakeCues(const UModularTestWeaponComponent& Weapons, FGameplayTag Tag)
{
	TArray<FGameplayCueParameters> Found;
	for (const FModularTestCue& Cue : World->GetShooter(Weapons).Cues)
	{
		if (Cue.Tag == Tag)
		{
			Found.Add(Cue.Parameters);
		}
	}
	World->GetShooter(Weapons).Cues.Reset();
	return Found;
}

FString FModularWeaponCuesSpec::TakeNames(const UModularTestWeaponComponent& Weapons)
{
	TArray<FModularTestCue>& Cues = World->GetShooter(Weapons).Cues;
	const FString Names = FString::JoinBy(Cues, TEXT(", "), [](const FModularTestCue& Cue)
	{
		const FString Name = Cue.Tag.ToString().Replace(TEXT("GameplayCue.Weapon.Test."), TEXT(""));
		switch (Cue.Event)
		{
		case EGameplayCueEvent::OnActive:
			return Name + TEXT(" begins");

		case EGameplayCueEvent::WhileActive:
			return Name + TEXT(" plays");

		case EGameplayCueEvent::Removed:
			return Name + TEXT(" ends");

		default:
			return Name;
		}
	});
	Cues.Reset();
	return Names;
}

FString FModularWeaponCuesSpec::GetPlaces(const TArray<FGameplayCueParameters>& Cues)
{
	return FString::JoinBy(Cues, TEXT(", "), [](const FGameplayCueParameters& Cue) { return FString::Printf(TEXT("%d"), FMath::RoundToInt32(Cue.Location.X)); });
}

FVector FModularWeaponCuesSpec::TakeTrailStart(const UModularTestWeaponComponent& Weapons)
{
	const TArray<FGameplayCueParameters> Cues = TakeCues(Weapons, ModularTargetTestTags::Cue_Trail);
	const FHitResult* HitResult = Cues.IsEmpty() ? nullptr : Cues[0].EffectContext.GetHitResult();
	return HitResult ? FVector(HitResult->TraceStart) : FVector::ZeroVector;
}

void FModularWeaponCuesSpec::TestWhatEachHas(const UModularTestWeaponComponent& Weapons, const FGameplayCueParameters& Cue)
{
	TestTrue(TEXT("The user is behind it"), Cue.Instigator == Weapons.GetOwner() && Cue.EffectCauser == Weapons.GetOwner());
	TestTrue(TEXT("It comes from the weapon"), Cue.SourceObject == &World->GetWeapon(Weapons));
	TestTrue(TEXT("The weapon's tag"), Cue.AggregatedSourceTags.HasTagExact(ModularTargetTestTags::Type_Rifle));
	TestEqual(TEXT("The weapon's level"), Cue.GameplayEffectLevel, 3);
}

void FModularWeaponCuesSpec::Define()
{
	using namespace ModularTargetTestTags;
	using namespace ModularWeaponsTags;
	using namespace ModularWeaponTestInput;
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

	Describe("Hit", [this]()
	{
		It("plays wherever something was hit, a wall included", [this]()
		{
			UModularTestWeaponComponent& Shooter = AddShooter<UModularWeaponDelivery_Trace>();
			World->GetDelivery<UModularWeaponDelivery_Trace>(Shooter).MaxTargets = 5.0f;
			World->AddTarget(TEXT("Goblin"), FVector(550.0, 0.0, 64.0));
			UBoxComponent& Wall = *World->AddWall(TEXT("Wall"), FVector(1050.0, 0.0, 64.0), FVector(50.0)).FindComponentByClass<UBoxComponent>();
			UPhysicalMaterial* Stone = NewObject<UPhysicalMaterial>();
			Wall.SetPhysMaterialOverride(Stone);

			// Unreal's traces only know a new material from the next frame on.
			World->Tick();
			World->Deliver(Shooter);
			const TArray<FGameplayCueParameters> Cues = TakeCues(Shooter, Cue_Hit);
			TestEqual(TEXT("On the goblin, and on the wall behind them"), GetPlaces(Cues), TEXT("500, 1000"));
			if (Cues.Num() == 2)
			{
				const FGameplayCueParameters& Cue = Cues[1];
				TestWhatEachHas(Shooter, Cue);
				TestEqual(TEXT("Which way the wall looks"), FVector(Cue.Normal), FVector::BackwardVector, 0.01f);
				TestTrue(TEXT("What was hit"), Cue.TargetAttachComponent == &Wall);
				TestTrue(TEXT("What it's made of"), Cue.PhysicalMaterial == Stone);

				const FHitResult* HitResult = Cue.EffectContext.GetHitResult();
				TestTrue(TEXT("The Effect Context's hit result names the wall"), HitResult && HitResult->GetComponent() == &Wall);
			}
		});

		It("plays once for each ray", [this]()
		{
			UModularTestWeaponComponent& Shooter = AddShooter<UModularWeaponDelivery_Trace>();
			World->GetDelivery<UModularWeaponDelivery_Trace>(Shooter).Rays = 3.0f;
			World->AddTarget(TEXT("Goblin"), FVector(550.0, 0.0, 64.0));

			TestEqual(TEXT("One hit"), World->Deliver(Shooter), TEXT("Goblin 30"));
			TestEqual(TEXT("Three places"), GetPlaces(TakeCues(Shooter, Cue_Hit)), TEXT("500, 500, 500"));
		});

		It("doesn't play on someone none of the Hit Effects is for", [this]()
		{
			UModularTestWeaponComponent& Shooter = AddShooter<UModularWeaponDelivery_Area>();
			World->SetTeam(World->GetShooter(Shooter), 1);
			World->AddFighter(TEXT("Friend"), FVector(250.0, 0.0, 64.0), 1);

			World->GetAttack(Shooter).HitEffects[0].Who = EModularHitWho::Enemies;
			World->Deliver(Shooter);
			TestEqual(TEXT("For enemies"), TakeCues(Shooter, Cue_Hit).Num(), 0);

			World->GetAttack(Shooter).HitEffects[0].Who = EModularHitWho::Friends;
			World->Deliver(Shooter);
			TestTrue(TEXT("For friends"), TakeCues(Shooter, Cue_Hit).Num() > 0);
		});

		It("plays at the target when nothing tells where they were hit", [this]()
		{
			UModularTestWeaponComponent& Shooter = AddShooter<UModularWeaponDelivery_Self>();
			Shooter.GetOwner()->SetActorLocation(FVector(300.0, 0.0, 0.0));
			World->GetAttack(Shooter).HitEffects[0].Who = EModularHitWho::User;

			World->Deliver(Shooter);
			const TArray<FGameplayCueParameters> Cues = TakeCues(Shooter, Cue_Hit);
			TestEqual(TEXT("Where the user is"), GetPlaces(Cues), TEXT("300"));
			TestTrue(TEXT("On the user"), Cues.Num() == 1 && Cues[0].TargetAttachComponent == Shooter.GetOwner()->GetRootComponent());
			TestTrue(TEXT("There's no hit result, as it would name the middle of the world"), Cues.Num() == 1 && !Cues[0].EffectContext.GetHitResult());
		});
	});

	Describe("Trail", [this]()
	{
		It("plays for each ray, from the muzzle to where it ended", [this]()
		{
			UModularTestWeaponComponent& Shooter = AddShooter<UModularWeaponDelivery_Trace>();
			UModularWeaponDelivery_Trace& Trace = World->GetDelivery<UModularWeaponDelivery_Trace>(Shooter);
			Trace.Range = 3000.0f;
			Trace.Rays = 2.0f;

			World->Deliver(Shooter);
			const TArray<FGameplayCueParameters> Missed = TakeCues(Shooter, Cue_Trail);
			TestEqual(TEXT("When nothing was hit"), GetPlaces(Missed), TEXT("3000, 3000"));
			if (Missed.Num() == 2)
			{
				TestWhatEachHas(Shooter, Missed[0]);
				TestTrue(TEXT("It can attach to the mesh with the muzzle"), Missed[0].TargetAttachComponent == MuzzleMesh);

				const FHitResult* HitResult = Missed[0].EffectContext.GetHitResult();
				TestTrue(TEXT("Trace Start is the muzzle"), HitResult && HitResult->TraceStart.Equals(Muzzle, 0.1));
			}

			Trace.MaxTargets = 2.0f;
			World->AddTarget(TEXT("Goblin"), FVector(550.0, 0.0, 64.0));
			World->AddWall(TEXT("Wall"), FVector(1050.0, 0.0, 64.0), FVector(50.0));
			World->Deliver(Shooter);
			TestEqual(TEXT("Through a goblin, up to a wall"), GetPlaces(TakeCues(Shooter, Cue_Trail)), TEXT("1000, 1000"));
		});

		It("starts where the player sees the muzzle", [this]()
		{
			UModularTestWeaponComponent& Shooter = AddShooter<UModularWeaponDelivery_Trace>();
			MuzzleMesh->SetFirstPersonPrimitiveType(EFirstPersonPrimitiveType::FirstPerson);

			// Half as wide as the rest at the same distance, so it's seen twice as far from the middle.
			World->AddPlayerController(Shooter).SetFirstPerson(FMath::RadiansToDegrees(2.0f * FMath::Atan(0.5f)));

			World->Deliver(Shooter);
			TestEqual(TEXT("Where it starts"), TakeTrailStart(Shooter), FVector(50.0, 20.0, 44.0), 0.1f);
		});

		It("starts at the weapon's mesh without a Muzzle Socket, and where the user aims from without a mesh", [this]()
		{
			for (const bool bHasMesh : { true, false })
			{
				UModularWeaponDefinition& Rifle = World->MakeWeapon(TEXT("Rifle"));
				Rifle.Look.Actor = bHasMesh ? AModularTestLook::StaticClass() : nullptr;
				World->AddAttack<UModularWeaponDelivery_Trace>(Rifle).MuzzleSocket = NAME_None;
				CastChecked<UModularWeaponAction_Attack>(Rifle.Actions[0])->Cues.Trail = Cue_Trail;
				UModularTestWeaponComponent& Shooter = World->AddShooter({ World->MakeStart(Rifle) }, FVector(300.0, 0.0, 0.0));

				World->Deliver(Shooter);
				TestEqual(bHasMesh ? TEXT("With a mesh") : TEXT("Without one"), TakeTrailStart(Shooter), FVector(300.0, 0.0, bHasMesh ? 0.0 : 64.0), 0.1f);
			}
		});

		It("starts where the muzzle was when a hit takes the weapon away", [this]()
		{
			UModularWeaponDefinition& Rifle = World->MakeWeapon(TEXT("Rifle"));
			Rifle.Look.Actor = AModularTestLook::StaticClass();
			World->AddAttack<UModularWeaponDelivery_Trace>(Rifle);
			CastChecked<UModularWeaponAction_Attack>(Rifle.Actions[0])->Cues.Trail = Cue_Trail;
			UModularTestWeaponComponent& Shooter = World->AddShooter({ World->MakeStart(Rifle) });
			World->AddTarget(TEXT("Goblin"), FVector(550.0, 0.0, 64.0));
			const FVector MuzzlePlace = World->GetWeapon(Shooter).GetWeaponSocketTransform(TEXT("Muzzle")).GetLocation();

			Shooter.React = [&Shooter](const FString& Event, UModularWeapon& Weapon)
			{
				if (Event == TEXT("Rifle hits"))
				{
					Shooter.UnequipWeapon(&Weapon);
				}
			};
			World->GetDelivery<UModularWeaponDelivery_Trace>(Shooter).Deliver(World->MakeAttack(Shooter));
			TestEqual(TEXT("The weapons that are left"), Shooter.GetWeapons().Num(), 0);
			TestEqual(TEXT("Where it starts"), TakeTrailStart(Shooter), MuzzlePlace, 0.1f);
		});
	});

	Describe("Use", [this]()
	{
		It("plays at the muzzle each time the attack goes off", [this]()
		{
			UModularWeaponDefinition& Rifle = MakeGun<UModularWeaponTrigger_Hold>(10.0f, Input_Fire);
			CuesOf(Rifle).Use = Cue_Use;
			UModularTestWeaponComponent& Shooter = AddShooter({ &Rifle });

			Press(Shooter, Input_Fire);
			World->TickFor(0.25);
			TestEqual(TEXT("Attacks"), Shooter.Attacks.Num(), 3);
			const TArray<FGameplayCueParameters> Cues = TakeCues(Shooter, Cue_Use);
			TestEqual(TEXT("Where it played"), GetPlaces(Cues), TEXT("50, 50, 50"));
			if (!Cues.IsEmpty())
			{
				TestWhatEachHas(Shooter, Cues[0]);
				TestTrue(TEXT("It can attach to the mesh with the muzzle"), Cues[0].TargetAttachComponent == MuzzleMesh);
			}
		});
	});

	Describe("Empty", [this]()
	{
		It("plays once for each press without a round, also when the weapon runs dry while it's held", [this]()
		{
			UModularWeaponDefinition& Rifle = MakeGun<UModularWeaponTrigger_Hold>(2.0f, Input_Fire);
			CuesOf(Rifle).Use = Cue_Use;
			CuesOf(Rifle).Empty = Cue_Empty;
			UModularTestWeaponComponent& Shooter = AddShooter({ &Rifle });

			Press(Shooter, Input_Fire);
			World->TickFor(0.5);
			TestEqual(TEXT("With two rounds"), TakeNames(Shooter), TEXT("Use, Use, Empty"));
			Release(Shooter, Input_Fire);
			World->Tick();
			Press(Shooter, Input_Fire);
			World->TickFor(0.5);
			TestEqual(TEXT("Without one"), TakeNames(Shooter), TEXT("Empty"));
		});
	});

	Describe("Loop", [this]()
	{
		It("plays from the first attack until it's let go, runs dry, is cut short or loses its weapon", [this]()
		{
			struct FCase
			{
				const TCHAR* Name;
				float MagazineSize;
				TFunction<void(UModularTestWeaponComponent& Shooter)> End;
			};
			const FCase Cases[] =
			{
				{ TEXT("Let go"), 100.0f, [](UModularTestWeaponComponent& Shooter) { Release(Shooter, Input_Fire); } },
				{ TEXT("Dry"), 3.0f, [](UModularTestWeaponComponent& Shooter) {} },
				{ TEXT("Cut short"), 100.0f, [](UModularTestWeaponComponent& Shooter) { Shooter.CancelAction(Weapon_Action_Attack); } },
				{ TEXT("Without its weapon"), 100.0f, [](UModularTestWeaponComponent& Shooter) { Shooter.UnequipWeapon(Shooter.GetWeapons()[0]); } }
			};
			for (const FCase& Case : Cases)
			{
				UModularWeaponDefinition& Rifle = MakeGun<UModularWeaponTrigger_Hold>(Case.MagazineSize, Input_Fire);
				CuesOf(Rifle).Loop = Cue_Loop;
				UModularTestWeaponComponent& Shooter = AddShooter({ &Rifle });
				const FString Who = Case.Name;

				Press(Shooter, Input_Fire);
				TestEqual(Who + TEXT(", with the first attack"), TakeNames(Shooter), TEXT("Loop begins, Loop plays"));
				World->TickFor(0.25);
				TestEqual(Who + TEXT(", with the next ones"), TakeNames(Shooter), FString());
				Case.End(Shooter);
				World->TickFor(0.1);
				TestEqual(Who + TEXT(", at its end"), TakeNames(Shooter), TEXT("Loop ends"));
				World->TickFor(0.5);
				TestEqual(Who + TEXT(", after that"), TakeNames(Shooter), FString());
			}
		});

		It("ends only for the weapon that stops, with two out that have the same one", [this]()
		{
			UModularWeaponDefinition& Left = MakeGun<UModularWeaponTrigger_Hold>(100.0f, Input_Fire);
			UModularWeaponDefinition& Right = MakeGun<UModularWeaponTrigger_Hold>(100.0f, Input_Aim);
			CuesOf(Left).Loop = Cue_Loop;
			CuesOf(Right).Loop = Cue_Loop;
			UModularTestWeaponComponent& Shooter = AddShooter({ &Left, &Right });

			Press(Shooter, Input_Fire);
			Press(Shooter, Input_Aim);
			TestEqual(TEXT("With both"), TakeNames(Shooter), TEXT("Loop begins, Loop plays, Loop begins, Loop plays"));
			Release(Shooter, Input_Fire);
			World->TickFor(0.2);
			const TArray<FGameplayCueParameters> First = TakeCues(Shooter, Cue_Loop);
			TestTrue(TEXT("The left one ends alone"), First.Num() == 1 && First[0].SourceObject == &World->GetWeapon(Shooter, 0));
			Release(Shooter, Input_Aim);
			World->TickFor(0.2);
			const TArray<FGameplayCueParameters> Second = TakeCues(Shooter, Cue_Loop);
			TestTrue(TEXT("The right one ends after it"), Second.Num() == 1 && Second[0].SourceObject == &World->GetWeapon(Shooter, 1));
		});
	});

	Describe("Charge", [this]()
	{
		It("plays while it charges: until it goes off, is let go too early or is cut short", [this]()
		{
			struct FCase
			{
				const TCHAR* Name;
				double Seconds;
				bool bIsCutShort;
				const TCHAR* End;
			};
			const FCase Cases[] =
			{
				{ TEXT("Long enough"), 0.6, false, TEXT("Charge ends, Use") },
				{ TEXT("Too early"), 0.3, false, TEXT("Charge ends") },
				{ TEXT("Cut short"), 0.6, true, TEXT("Charge ends") }
			};
			for (const FCase& Case : Cases)
			{
				UModularWeaponDefinition& Bow = MakeGun<UModularWeaponTrigger_Charge>(10.0f, Input_Fire);
				CastChecked<UModularWeaponTrigger_Charge>(CastChecked<UModularWeaponAction_Attack>(Bow.Actions[0])->Trigger)->MinCharge = 0.5f;
				CuesOf(Bow).Use = Cue_Use;
				CuesOf(Bow).Charge = Cue_Charge;
				UModularTestWeaponComponent& Shooter = AddShooter({ &Bow });
				const FString Who = Case.Name;

				Press(Shooter, Input_Fire);
				TestEqual(Who + TEXT(", at once"), TakeNames(Shooter), TEXT("Charge begins, Charge plays"));
				World->TickFor(Case.Seconds);
				TestEqual(Who + TEXT(", while it charges"), TakeNames(Shooter), FString());
				if (Case.bIsCutShort)
				{
					Shooter.CancelAction(Weapon_Action_Attack);
				}
				else
				{
					Release(Shooter, Input_Fire);
				}
				World->TickFor(0.3);
				TestEqual(Who + TEXT(", after that"), TakeNames(Shooter), Case.End);
			}
		});
	});

	It("plays after the hits, the Hit cues first", [this]()
	{
		UModularTestWeaponComponent& Shooter = AddShooter<UModularWeaponDelivery_Trace>();
		World->GetDelivery<UModularWeaponDelivery_Trace>(Shooter).MaxTargets = 2.0f;
		World->AddTarget(TEXT("Goblin"), FVector(550.0, 0.0, 64.0));
		World->AddTarget(TEXT("Troll"), FVector(1050.0, 0.0, 64.0));

		Shooter.React = [this](const FString& Event, UModularWeapon& Weapon) { Order.Add(Event); };
		World->GetShooter(Shooter).React = [this](const FModularTestCue& Cue) { Order.Add(Cue.Tag == Cue_Hit ? TEXT("Hit cue") : TEXT("Trail cue")); };

		World->Deliver(Shooter);
		TestEqual(TEXT("In order"), FString::Join(Order, TEXT(", ")), TEXT("Rifle hits, Rifle hits, Hit cue, Hit cue, Trail cue"));
	});

	It("doesn't play without a cue, and stops once the user is gone", [this]()
	{
		UModularTestWeaponComponent& Shooter = AddShooter<UModularWeaponDelivery_Trace>();
		AModularTestShooter& User = World->GetShooter(Shooter);
		World->GetDelivery<UModularWeaponDelivery_Trace>(Shooter).Rays = 3.0f;
		World->AddTarget(TEXT("Goblin"), FVector(550.0, 0.0, 64.0));

		User.React = [&User](const FModularTestCue& Cue) { User.Destroy(); };
		World->Deliver(Shooter);
		TestEqual(TEXT("The first one removed the user, so no other played"), User.Cues.Num(), 1);

		UModularTestWeaponComponent& Other = AddShooter<UModularWeaponDelivery_Trace>();
		World->GetAttack(Other).Cues = FModularWeaponCues();
		TestEqual(TEXT("It still hits"), World->Deliver(Other), TEXT("Goblin 10"));
		TestEqual(TEXT("Without a cue"), World->GetShooter(Other).Cues.Num(), 0);
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS
