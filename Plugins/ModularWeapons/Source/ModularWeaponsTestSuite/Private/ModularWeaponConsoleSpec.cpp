#include "HAL/IConsoleManager.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "AbilitySystemComponent.h"
#include "Components/LineBatchComponent.h"
#include "Engine/World.h"
#include "Misc/AutomationTest.h"

#include "Actions/ModularWeaponAction.h"
#include "ModularTargetTestWorld.h"
#include "ModularWeaponDefinition.h"
#include "ModularWeaponsLibrary.h"
#include "ModularWeaponsTags.h"
#include "Parts/ModularWeaponTrigger.h"

BEGIN_DEFINE_SPEC(FModularWeaponConsoleSpec, "ModularWeapons.Console", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
	/** Where the shooter aims from. */
	const FVector Eyes = FVector(0.0, 0.0, 64.0);

	TUniquePtr<FModularTargetTestWorld> World;

	/** Someone at the middle who aims along X. */
	UModularTestWeaponComponent* Shooter = nullptr;

	/** Adds the shooter, with a weapon whose attack has this delivery. */
	template <typename T>
	T& AddShooterWith()
	{
		UModularWeaponDefinition& Weapon = World->MakeWeapon(TEXT("Weapon"));
		World->AddAttack<T>(Weapon);
		Shooter = &World->AddShooter({ World->MakeStart(Weapon) });
		return World->GetDelivery<T>(*Shooter);
	}

	/** Makes a weapon asset with a magazine and an attack that goes off by this trigger. */
	template <typename T>
	UModularWeaponDefinition& MakeRifle()
	{
		UModularWeaponDefinition& Rifle = World->MakeGun(TEXT("Rifle"), 3.0f);
		World->AddAttack<UModularWeaponDelivery_Trace>(Rifle);
		UModularWeaponAction_Attack& Attack = *CastChecked<UModularWeaponAction_Attack>(Rifle.Actions[0]);
		Attack.Trigger = &World->MakePart<T>(Attack);
		return Rifle;
	}

	/** Runs a console command, as if someone typed it in while they play in the shooter's world. */
	void Run(const TCHAR* Command);

	bool HasEndlessAmmo() const;

	/** Everything that's drawn for a few seconds in the shooter's world. */
	ULineBatchComponent& GetDrawing() const;

	/** Takes the drawing away and describes it: each line with its color, where it starts and where it ends, then each point. */
	FString TakeDrawing();

	/** Takes the drawing away and returns where each of its lines starts and ends. */
	TArray<FVector> TakeLineEnds();
END_DEFINE_SPEC(FModularWeaponConsoleSpec)

void FModularWeaponConsoleSpec::Run(const TCHAR* Command)
{
	IConsoleManager::Get().ProcessUserConsoleInput(Command, *GLog, Shooter->GetWorld());
}

bool FModularWeaponConsoleSpec::HasEndlessAmmo() const
{
	return Shooter->GetAbilitySystem()->HasMatchingGameplayTag(ModularWeaponsTags::Cheat_EndlessAmmo);
}

ULineBatchComponent& FModularWeaponConsoleSpec::GetDrawing() const
{
	return *Shooter->GetWorld()->GetLineBatcher(UWorld::ELineBatcherType::WorldPersistent);
}

FString FModularWeaponConsoleSpec::TakeDrawing()
{
	const auto NameColor = [](const FLinearColor& Color) { return Color.G > 0.5f ? TEXT("White") : TEXT("Red"); };
	ULineBatchComponent& Drawing = GetDrawing();
	TArray<FString> Parts;
	for (const FBatchedLine& Line : Drawing.BatchedLines)
	{
		Parts.Add(FString::Printf(TEXT("%s line %s to %s"), NameColor(Line.Color), *Line.Start.ToCompactString(), *Line.End.ToCompactString()));
	}
	for (const FBatchedPoint& Point : Drawing.BatchedPoints)
	{
		Parts.Add(FString::Printf(TEXT("%s point %s"), NameColor(Point.Color), *Point.Position.ToCompactString()));
	}
	Drawing.Flush();
	return FString::Join(Parts, TEXT(", "));
}

TArray<FVector> FModularWeaponConsoleSpec::TakeLineEnds()
{
	ULineBatchComponent& Drawing = GetDrawing();
	TArray<FVector> Ends;
	for (const FBatchedLine& Line : Drawing.BatchedLines)
	{
		Ends.Add(Line.Start);
		Ends.Add(Line.End);
	}
	Drawing.Flush();
	return Ends;
}

void FModularWeaponConsoleSpec::Define()
{
	BeforeEach([this]()
	{
		World = MakeUnique<FModularTargetTestWorld>(*this);
	});

	AfterEach([this]()
	{
		Shooter = nullptr;
		World.Reset();
	});

	Describe("ModularWeapons.Debug", [this]()
	{
		It("draws a ray to where it ends, in red when it reaches someone", [this]()
		{
			AddShooterWith<UModularWeaponDelivery_Trace>().Range = 1000.0f;
			World->Deliver(*Shooter);
			TestEqual(TEXT("Without it"), TakeDrawing(), TEXT(""));

			const TGuardConsoleVariable<float> Debug(TEXT("ModularWeapons.Debug"), 2.0f);
			World->Deliver(*Shooter);
			TestEqual(TEXT("At nothing"), TakeDrawing(), TEXT("White line V(Z=64.00) to V(X=1000.00, Z=64.00)"));

			World->AddWall(TEXT("Wall"), FVector(850.0, 0.0, 64.0), FVector(50.0));
			World->Deliver(*Shooter);
			TestEqual(TEXT("At a wall"), TakeDrawing(), TEXT("White line V(Z=64.00) to V(X=800.00, Z=64.00), White point V(X=800.00, Z=64.00)"));

			World->AddTarget(TEXT("Goblin"), FVector(550.0, 0.0, 64.0));
			World->Deliver(*Shooter);
			TestEqual(TEXT("At someone"), TakeDrawing(), TEXT("Red line V(Z=64.00) to V(X=500.00, Z=64.00), Red point V(X=500.00, Z=64.00)"));

			World->GetDelivery<UModularWeaponDelivery_Trace>(*Shooter).MaxTargets = 2.0f;
			World->Deliver(*Shooter);
			TestEqual(TEXT("Through someone, to the wall"), TakeDrawing(),
				TEXT("Red line V(Z=64.00) to V(X=800.00, Z=64.00), Red point V(X=500.00, Z=64.00), Red point V(X=800.00, Z=64.00)"));
		});

		It("draws for as many seconds as it says", [this]()
		{
			AddShooterWith<UModularWeaponDelivery_Trace>();
			const TGuardConsoleVariable<float> Debug(TEXT("ModularWeapons.Debug"), 0.5f);
			World->Deliver(*Shooter);
			if (TestEqual(TEXT("Lines"), GetDrawing().BatchedLines.Num(), 1))
			{
				TestEqual(TEXT("Seconds"), GetDrawing().BatchedLines[0].RemainingLifeTime, 0.5f);
			}
		});

		It("draws a ray from the muzzle when it starts there", [this]()
		{
			AddShooterWith<UModularWeaponDelivery_Trace>().Range = 1000.0f;
			World->AddSocket(*Shooter->GetOwner(), TEXT("Muzzle"), FTransform(Eyes + FVector(0.0, 100.0, 0.0)));
			World->AddTarget(TEXT("Goblin"), FVector(1050.0, 0.0, 64.0));

			// It's in the way of the muzzle, and not of the eyes.
			World->AddWall(TEXT("Wall"), FVector(500.0, 50.0, 64.0), FVector(100.0, 20.0, 50.0));

			const TGuardConsoleVariable<float> Debug(TEXT("ModularWeapons.Debug"), 2.0f);
			World->Deliver(*Shooter);
			TestEqual(TEXT("From the muzzle"), TakeDrawing(), TEXT("White line V(Y=100.00, Z=64.00) to V(X=400.00, Y=60.00, Z=64.00), White point V(X=400.00, Y=60.00, Z=64.00)"));
		});

		It("draws every ray, also those of Weapon Trace", [this]()
		{
			AddShooterWith<UModularWeaponDelivery_Trace>().Rays = 8.0f;
			const TGuardConsoleVariable<float> Debug(TEXT("ModularWeapons.Debug"), 2.0f);
			World->Deliver(*Shooter);
			TestEqual(TEXT("The delivery's"), TakeLineEnds().Num(), 16);

			UModularWeaponsLibrary::WeaponTrace(&World->GetWeapon(*Shooter), 1000.0f, 5);
			TestEqual(TEXT("Those of Weapon Trace"), TakeLineEnds().Num(), 10);
		});

		It("draws how thick a ray is", [this]()
		{
			AddShooterWith<UModularWeaponDelivery_Trace>().Radius = 20.0f;
			const TGuardConsoleVariable<float> Debug(TEXT("ModularWeapons.Debug"), 2.0f);
			World->Deliver(*Shooter);

			double FromMiddle = 0.0;
			for (const FVector& End : TakeLineEnds())
			{
				FromMiddle = FMath::Max(FromMiddle, FMath::PointDistToLine(End, FVector::ForwardVector, Eyes));
			}
			TestNearlyEqual(TEXT("From its middle to its edge"), FromMiddle, 20.0, 0.01);
		});

		It("draws an area as wide as it is, and a line to whomever it reaches", [this]()
		{
			UModularWeaponDelivery_Area& Area = AddShooterWith<UModularWeaponDelivery_Area>();
			Area.Range = 400.0f;
			Area.Angle = 30.0f;
			const TGuardConsoleVariable<float> Debug(TEXT("ModularWeapons.Debug"), 2.0f);
			World->Deliver(*Shooter);

			double Reach = 0.0;
			double WidestAngle = 0.0;
			for (const FVector& End : TakeLineEnds())
			{
				const FVector Way = End - Eyes;
				Reach = FMath::Max(Reach, Way.Size());
				WidestAngle = FMath::Max(WidestAngle, Way.IsNearlyZero() ? 0.0 : FMath::RadiansToDegrees(FMath::Acos(Way.GetSafeNormal().X)));
			}
			TestNearlyEqual(TEXT("How far"), Reach, 400.0, 0.1);
			TestNearlyEqual(TEXT("How wide"), WidestAngle, 30.0, 0.1);

			Area.Angle = 180.0f;
			World->Deliver(*Shooter);
			double Behind = 0.0;
			for (const FVector& End : TakeLineEnds())
			{
				Behind = FMath::Max(Behind, -End.X);
			}
			TestNearlyEqual(TEXT("All around"), Behind, 400.0, 0.1);

			World->AddTarget(TEXT("Goblin"), FVector(350.0, 0.0, 64.0));
			World->Deliver(*Shooter);
			TestTrue(TEXT("A line to someone"), TakeDrawing().Contains(TEXT("Red line V(Z=64.00) to V(X=300.00, Z=64.00)")));
		});
	});

	Describe("ModularWeapons.List", [this]()
	{
		It("logs each weapon with its level, whether it's out, its rounds and its actions", [this]()
		{
			UModularWeaponDefinition& Rifle = MakeRifle<UModularWeaponTrigger_Press>();
			World->AddAction<UModularWeaponAction_Reload>(Rifle);
			UModularWeaponDefinition& Knife = World->MakeWeapon(TEXT("Knife"));
			Shooter = &World->AddShooter({ World->MakeStart(Rifle, true, 4), World->MakeStart(Knife, false) });
			Shooter->bEndlessSpareAmmo = false;
			Shooter->AddSpareAmmo(ModularWeaponTestTags::Ammo_Bullet, 42);
			World->AddPlayerController(*Shooter);

			AddExpectedMessagePlain(FString::Printf(TEXT("ModularWeapons.List: %s, level 4: Ready. Rounds: 3 of 3, and 42 spare. Actions: Weapon.Action.Attack can start, Weapon.Action.Reload can't start now."), *Rifle.GetName()),
				EAutomationExpectedMessageFlags::Contains, 1);
			AddExpectedMessagePlain(FString::Printf(TEXT("ModularWeapons.List: %s, level 1: Put Away. Rounds: 0 of 0, and 0 spare. Actions: none."), *Knife.GetName()),
				EAutomationExpectedMessageFlags::Contains, 1);
			AddExpectedMessagePlain(TEXT("ModularWeapons.List: endless ammo is off."), EAutomationExpectedMessageFlags::Contains, 1);
			Run(TEXT("ModularWeapons.List"));
		});

		It("tells which action runs, and when rounds never run out", [this]()
		{
			Shooter = &World->AddShooter({ World->MakeStart(MakeRifle<UModularWeaponTrigger_Hold>()) });
			World->AddPlayerController(*Shooter);
			Run(TEXT("ModularWeapons.EndlessAmmo 1"));
			Shooter->StartAction(ModularWeaponsTags::Weapon_Action_Attack);

			AddExpectedMessagePlain(TEXT("Rounds: 3 of 3, and endless spare. Actions: Weapon.Action.Attack runs."), EAutomationExpectedMessageFlags::Contains, 1);
			AddExpectedMessagePlain(TEXT("ModularWeapons.List: endless ammo is on."), EAutomationExpectedMessageFlags::Contains, 1);
			Run(TEXT("ModularWeapons.List"));
		});

		It("says when someone has no weapons, and what's missing", [this]()
		{
			Shooter = &World->AddShooter({});
			AddExpectedMessagePlain(TEXT("ModularWeapons.List: there's no local player's pawn"), ELogVerbosity::Warning, EAutomationExpectedMessageFlags::Contains, 1);
			Run(TEXT("ModularWeapons.List"));

			World->AddPlayerController(*Shooter);
			AddExpectedMessagePlain(TEXT("has no weapons."), EAutomationExpectedMessageFlags::Contains, 1);
			Run(TEXT("ModularWeapons.List"));
		});
	});

	Describe("ModularWeapons.EndlessAmmo", [this]()
	{
		BeforeEach([this]()
		{
			AddShooterWith<UModularWeaponDelivery_Trace>();
		});

		It("is on with 1 and off with 0, however often it was turned on", [this]()
		{
			World->AddPlayerController(*Shooter);
			TestFalse(TEXT("At first"), HasEndlessAmmo());

			Run(TEXT("ModularWeapons.EndlessAmmo 1"));
			Run(TEXT("ModularWeapons.EndlessAmmo 1"));
			TestTrue(TEXT("On"), HasEndlessAmmo());

			Run(TEXT("ModularWeapons.EndlessAmmo 0"));
			TestFalse(TEXT("Off"), HasEndlessAmmo());
		});

		It("is turned on or off without a number", [this]()
		{
			World->AddPlayerController(*Shooter);
			Run(TEXT("ModularWeapons.EndlessAmmo"));
			TestTrue(TEXT("On"), HasEndlessAmmo());

			Run(TEXT("ModularWeapons.EndlessAmmo"));
			TestFalse(TEXT("Off"), HasEndlessAmmo());
		});

		It("goes to the ability system their weapons use, also one that's on another actor", [this]()
		{
			World->AddPlayerController(*Shooter);
			UAbilitySystemComponent& Own = *Shooter->GetAbilitySystem();
			Shooter->UninitializeFromAbilitySystem();
			Shooter->InitializeWithAbilitySystem(&World->GetAbilitySystem(World->AddCharacter(FVector(0.0, 500.0, 0.0))));

			Run(TEXT("ModularWeapons.EndlessAmmo 1"));
			TestTrue(TEXT("On the one they use"), HasEndlessAmmo());
			TestFalse(TEXT("On their own"), Own.HasMatchingGameplayTag(ModularWeaponsTags::Cheat_EndlessAmmo));
		});

		It("says what's missing", [this]()
		{
			AddExpectedMessagePlain(TEXT("ModularWeapons.EndlessAmmo: there's no local player's pawn"), ELogVerbosity::Warning, EAutomationExpectedMessageFlags::Contains, 1);
			Run(TEXT("ModularWeapons.EndlessAmmo 1"));

			World->AddPlayerController(*Shooter);
			AddExpectedMessagePlain(TEXT("Usage: ModularWeapons.EndlessAmmo"), ELogVerbosity::Warning, EAutomationExpectedMessageFlags::Contains, 1);
			Run(TEXT("ModularWeapons.EndlessAmmo on"));
			TestFalse(TEXT("A word changes nothing"), HasEndlessAmmo());

			Shooter->UninitializeFromAbilitySystem();
			AddExpectedMessagePlain(TEXT("has no ability system"), ELogVerbosity::Warning, EAutomationExpectedMessageFlags::Contains, 1);
			Run(TEXT("ModularWeapons.EndlessAmmo 1"));

			Shooter->DestroyComponent();
			AddExpectedMessagePlain(TEXT("has no Weapon Component"), ELogVerbosity::Warning, EAutomationExpectedMessageFlags::Contains, 1);
			Run(TEXT("ModularWeapons.EndlessAmmo 1"));
		});
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS
