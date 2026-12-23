#include "ModularDamageLibrary.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Components/BoxComponent.h"
#include "Misc/AutomationTest.h"

#include "ModularTargetTestWorld.h"

BEGIN_DEFINE_SPEC(FModularAreaSpec, "ModularDamage.Area", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
	TUniquePtr<FModularTargetTestWorld> World;

	/** Who makes the areas, far away from where they are unless a test says otherwise. */
	AActor* Caster = nullptr;

	/** What an area at the origin that goes along X finds, 500 centimeters around. Without a Causer, the caster makes it themselves. */
	TArray<FHitResult> Find(float Angle, bool bBlockedByWalls = true, AActor* Causer = nullptr);

	/** The same as names, nearest first. */
	FString FindNames(float Angle, bool bBlockedByWalls = true, AActor* Causer = nullptr);
END_DEFINE_SPEC(FModularAreaSpec)

TArray<FHitResult> FModularAreaSpec::Find(float Angle, bool bBlockedByWalls, AActor* Causer)
{
	FModularHitSource Source;
	Source.User = Caster;
	Source.Causer = Causer ? Causer : Caster;
	// How long the direction is makes no difference.
	return UModularDamageLibrary::FindTargetsInArea(Source, FVector::ZeroVector, 500.0f, FVector(10.0, 0.0, 0.0), Angle, bBlockedByWalls, ECC_Visibility);
}

FString FModularAreaSpec::FindNames(float Angle, bool bBlockedByWalls, AActor* Causer)
{
	return World->GetNames(Find(Angle, bBlockedByWalls, Causer));
}

void FModularAreaSpec::Define()
{
	BeforeEach([this]()
	{
		World = MakeUnique<FModularTargetTestWorld>(*this);
		Caster = &World->AddTarget(TEXT("Caster"), FVector(0.0, 0.0, -5000.0));
	});

	AfterEach([this]()
	{
		Caster = nullptr;
		World.Reset();
	});

	Describe("Find Targets In Area", [this]()
	{
		It("finds who is in front, and who is beside or behind only at a wider angle", [this]()
		{
			World->AddTarget(TEXT("Front"), FVector(300.0, 0.0, 0.0));
			World->AddTarget(TEXT("Beside"), FVector(0.0, 320.0, 0.0));
			World->AddTarget(TEXT("Behind"), FVector(-340.0, 0.0, 0.0));
			World->AddTarget(TEXT("TooFar"), FVector(600.0, 0.0, 0.0));

			TestEqual(TEXT("30 degrees to each side"), FindNames(30.0f), TEXT("Front"));
			TestEqual(TEXT("90 degrees"), FindNames(90.0f), TEXT("Front, Beside"));
			TestEqual(TEXT("All around"), FindNames(180.0f), TEXT("Front, Beside, Behind"));
		});

		It("counts someone as soon as a part of them is in it, wherever their middle is", [this]()
		{
			World->AddTarget(TEXT("Giant"), FVector(300.0, 310.0, 0.0), FVector(50.0, 300.0, 50.0));
			World->AddTarget(TEXT("Goblin"), FVector(300.0, -310.0, 0.0));

			TestEqual(TEXT("A giant whose middle is as far out as a goblin's"), FindNames(15.0f), TEXT("Giant"));
			TestEqual(TEXT("Wide enough for both"), FindNames(60.0f), TEXT("Giant, Goblin"));
		});

		It("counts a long one that goes along beside it, where that comes into it", [this]()
		{
			World->AddTarget(TEXT("Dragon"), FVector(100.0, 120.0, 0.0), FVector(500.0, 20.0, 50.0));

			TestEqual(TEXT("Its head is 11 degrees out at the end of the area"), FindNames(15.0f), TEXT("Dragon"));
			TestEqual(TEXT("Too narrow for that"), FindNames(8.0f), TEXT(""));
		});

		It("finds who stands where it starts, however narrow it is", [this]()
		{
			World->AddTarget(TEXT("Goblin"), FVector::ZeroVector);
			World->AddTarget(TEXT("Troll"), FVector(300.0, 0.0, 0.0));
			World->AddTarget(TEXT("Giant"), FVector(300.0, 200.0, 0.0), FVector(50.0, 100.0, 50.0));

			// The goblin's own box is around the start, so with walls it would hide the troll.
			const TArray<FHitResult> Found = Find(0.0f, false);
			TestEqual(TEXT("At 0 degrees it's only who the line itself meets"), World->GetNames(Found), TEXT("Goblin, Troll"));
			TestEqual(TEXT("How far away the goblin is"), Found.IsEmpty() ? -1.0f : Found[0].Distance, 0.0f);
		});

		It("gives each of them once, with the nearest part of them and its nearest point", [this]()
		{
			AActor& Knight = World->AddTarget(TEXT("Knight"), FVector(400.0, 0.0, 0.0));
			const UBoxComponent& Shield = World->AddPart(Knight, TEXT("Shield"), FVector(-110.0, 0.0, 0.0), FVector(10.0, 50.0, 50.0));

			const TArray<FHitResult> Found = Find(30.0f);
			TestEqual(TEXT("Who is found"), World->GetNames(Found), TEXT("Knight"));
			if (Found.Num() == 1)
			{
				TestTrue(TEXT("It's the shield in front of them"), Found[0].GetComponent() == &Shield);
				TestEqual(TEXT("Where"), Found[0].ImpactPoint, FVector(280.0, 0.0, 0.0), 0.1f);
				TestEqual(TEXT("How far that is"), Found[0].Distance, 280.0f, 0.1f);
				TestEqual(TEXT("Which way its surface faces"), Found[0].ImpactNormal, FVector(-1.0, 0.0, 0.0), 0.01f);
				TestEqual(TEXT("Where it was looked from"), Found[0].TraceStart, FVector::ZeroVector);
				TestTrue(TEXT("It counts as a hit"), Found[0].bBlockingHit);
			}
		});

		It("leaves out who is behind a wall, unless walls don't count", [this]()
		{
			World->AddWall(TEXT("Wall"), FVector(200.0, 0.0, 0.0), FVector(10.0, 200.0, 200.0));
			World->AddTarget(TEXT("Goblin"), FVector(300.0, 0.0, 0.0));

			TestEqual(TEXT("With the wall"), FindNames(30.0f), TEXT(""));
			TestEqual(TEXT("When it doesn't count"), FindNames(30.0f, false), TEXT("Goblin"));
		});

		It("finds who makes it, but not a thing that only causes it", [this]()
		{
			AActor& Totem = World->AddTarget(TEXT("Totem"), FVector::ZeroVector);
			World->AddTarget(TEXT("Goblin"), FVector(300.0, 0.0, 0.0));

			TestEqual(TEXT("A totem that someone else set up"), FindNames(30.0f, true, &Totem), TEXT("Goblin"));
			Caster = &Totem;
			TestEqual(TEXT("A totem that does it itself"), FindNames(30.0f), TEXT("Totem, Goblin"));
		});

		It("goes by someone's body, and not by what they sense with", [this]()
		{
			AActor& Guard = World->AddTarget(TEXT("Guard"), FVector(0.0, 320.0, 0.0));
			World->AddTrigger(Guard, 400.0f);

			TestEqual(TEXT("Only what they sense with reaches into it"), FindNames(30.0f), TEXT(""));
			TestEqual(TEXT("They are in it themselves"), FindNames(90.0f), TEXT("Guard"));
		});

		It("finds the same ones as a blast when it goes all around", [this]()
		{
			World->AddWall(TEXT("Wall"), FVector(0.0, 200.0, 0.0), FVector(200.0, 10.0, 200.0));
			World->AddTarget(TEXT("Hidden"), FVector(0.0, 300.0, 0.0));
			World->AddTarget(TEXT("Near"), FVector(-200.0, 0.0, 0.0));
			World->AddTarget(TEXT("Far"), FVector(450.0, 0.0, 0.0));
			World->AddTarget(TEXT("Above"), FVector(0.0, 0.0, 330.0));

			FModularHitSource Source;
			Source.User = Caster;
			Source.Causer = Caster;
			FModularHitEffect HitEffect;
			HitEffect.Amount = 10.0f;
			TArray<FString> Blasted;
			for (const FModularHit& Hit : UModularDamageLibrary::ApplyHitsInRadius(Source, { HitEffect }, FVector::ZeroVector, 500.0f, true, ECC_Visibility))
			{
				Blasted.Add(GetNameSafe(Hit.Target));
			}
			TestEqual(TEXT("Who the blast hits"), FString::Join(Blasted, TEXT(", ")), TEXT("Near, Above, Far"));
			TestEqual(TEXT("Who is found"), FindNames(180.0f), TEXT("Near, Above, Far"));
		});

		It("finds nobody without a radius, or without knowing its world, and says so", [this]()
		{
			AddExpectedMessagePlain(TEXT("hits in a radius of 0, which reaches no one"), ELogVerbosity::Warning, EAutomationExpectedMessageFlags::Contains, 1);
			AddExpectedMessagePlain(TEXT("has no Causer and no User"), ELogVerbosity::Warning, EAutomationExpectedMessageFlags::Contains, 1);
			World->AddTarget(TEXT("Goblin"), FVector::ZeroVector);

			FModularHitSource Source;
			Source.Causer = Caster;
			TestEqual(TEXT("Without a radius"), UModularDamageLibrary::FindTargetsInArea(Source, FVector::ZeroVector, 0.0f, FVector::ForwardVector, 180.0f, false, ECC_Visibility).Num(), 0);
			TestEqual(TEXT("Without a world"), UModularDamageLibrary::FindTargetsInArea({}, FVector::ZeroVector, 500.0f, FVector::ForwardVector, 180.0f, false, ECC_Visibility).Num(), 0);
		});
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS
