#include "ModularWeaponComponent.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "AIController.h"
#include "AbilitySystemComponent.h"
#include "GameFramework/PlayerController.h"
#include "Misc/AutomationTest.h"

#include "ModularTargetTestWorld.h"
#include "ModularWeapon.h"
#include "ModularWeaponsTags.h"

BEGIN_DEFINE_SPEC(FModularWeaponAimSpec, "ModularWeapons.Aim", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
	TUniquePtr<FModularTargetTestWorld> World;

	/** Tests where someone aims from and which way. */
	void TestAim(const FString& When, const UModularWeaponComponent& Weapons, const FVector& Start, const FVector& Direction);

	/** Tests where a socket is, and which way it points. */
	void TestSocket(const FString& When, const FTransform& Socket, const FVector& Place, const FVector& Direction);

	static FModularTagMultiplier MakeMultiplier(FGameplayTag Tag, float Multiplier);
END_DEFINE_SPEC(FModularWeaponAimSpec)

void FModularWeaponAimSpec::TestAim(const FString& When, const UModularWeaponComponent& Weapons, const FVector& Start, const FVector& Direction)
{
	FVector FoundStart = FVector::ZeroVector;
	FVector FoundDirection = FVector::ZeroVector;
	Weapons.FindAim(FoundStart, FoundDirection);
	TestSocket(When, FTransform(FoundDirection.Rotation(), FoundStart), Start, Direction);
	TestEqual(*(When + TEXT(", how long the direction is")), FoundDirection.Size(), 1.0, 0.001);
}

void FModularWeaponAimSpec::TestSocket(const FString& When, const FTransform& Socket, const FVector& Place, const FVector& Direction)
{
	TestEqual(*(When + TEXT(", where")), Socket.GetLocation(), Place, 0.01f);
	TestEqual(*(When + TEXT(", which way")), Socket.GetUnitAxis(EAxis::X), Direction, 0.001f);
}

FModularTagMultiplier FModularWeaponAimSpec::MakeMultiplier(FGameplayTag Tag, float Multiplier)
{
	FModularTagMultiplier Made;
	Made.Tag = Tag;
	Made.Multiplier = Multiplier;
	return Made;
}

void FModularWeaponAimSpec::Define()
{
	using namespace ModularWeaponTestTags;

	BeforeEach([this]()
	{
		World = MakeUnique<FModularTargetTestWorld>(*this);
	});

	AfterEach([this]()
	{
		World.Reset();
	});

	Describe("Get Aim", [this]()
	{
		It("starts at a player's camera, moved forward until it's level with their eyes", [this]()
		{
			const UModularWeaponComponent& Weapons = World->AddShooter({}, FVector(1000.0, 200.0, 0.0));
			const FVector Eyes = World->GetShooter(Weapons).GetPawnViewLocation();
			AModularTestCamera& Camera = World->AddPlayerController(Weapons);

			Camera.Look(Eyes + FVector(-300.0, 50.0, 40.0), FRotator::ZeroRotator);
			TestAim(TEXT("Over the shoulder"), Weapons, Eyes + FVector(0.0, 50.0, 40.0), FVector::ForwardVector);

			Camera.Look(Eyes + FVector(-200.0, 0.0, 300.0), FRotator(-45.0, 0.0, 0.0));
			TestAim(TEXT("From above, looking down"), Weapons, Eyes + FVector(50.0, 0.0, 50.0), FVector(1.0, 0.0, -1.0).GetSafeNormal());
		});

		It("stays at a camera that is level with their eyes already, or in front of them", [this]()
		{
			const UModularWeaponComponent& Weapons = World->AddShooter();
			const FVector Eyes = World->GetShooter(Weapons).GetPawnViewLocation();
			AModularTestCamera& Camera = World->AddPlayerController(Weapons);

			Camera.Look(Eyes, FRotator(20.0, 90.0, 0.0));
			TestAim(TEXT("In first person"), Weapons, Eyes, FRotator(20.0, 90.0, 0.0).Vector());

			Camera.Look(Eyes + FVector(100.0, 0.0, 0.0), FRotator::ZeroRotator);
			TestAim(TEXT("In front of them"), Weapons, Eyes + FVector(100.0, 0.0, 0.0), FVector::ForwardVector);
		});

		It("goes from an AI's eyes to what it focuses on, or straight ahead without that", [this]()
		{
			const UModularWeaponComponent& Weapons = World->AddShooter({}, FVector(1000.0, 0.0, 0.0));
			const FVector Eyes = World->GetShooter(Weapons).GetPawnViewLocation();
			AAIController& Controller = World->AddAIController(Weapons);

			TestAim(TEXT("Without a focus"), Weapons, Eyes, FVector::ForwardVector);

			Controller.SetFocalPoint(Eyes + FVector(0.0, 300.0, 400.0));
			TestAim(TEXT("With one that's beside them and higher"), Weapons, Eyes, FVector(0.0, 0.6, 0.8));

			Controller.SetFocalPoint(Eyes);
			TestAim(TEXT("With one right where its eyes are"), Weapons, Eyes, FVector::ForwardVector);
		});

		It("goes straight ahead from someone nobody controls", [this]()
		{
			const UModularWeaponComponent& Weapons = World->AddUser({}, FVector(0.0, 0.0, 300.0));
			Weapons.GetOwner()->SetActorRotation(FRotator(0.0, 90.0, 0.0));

			TestAim(TEXT("A turret"), Weapons, FVector(0.0, 0.0, 300.0), FVector::RightVector);
		});

		It("can be the game's own, such as along a turret's barrel", [this]()
		{
			const UModularWeaponComponent& Weapons = World->AddTurret({ World->MakeStart(World->MakeWeapon(TEXT("Cannon"))) }, TEXT("Barrel"));
			World->AddSocket(*Weapons.GetOwner(), TEXT("Barrel"), FTransform(FRotator(0.0, 90.0, 0.0), FVector(0.0, 0.0, 200.0)));

			TestAim(TEXT("With its barrel turned"), Weapons, FVector(0.0, 0.0, 200.0), FVector::RightVector);
		});

		It("still has a direction when the game's own leaves it empty", [this]()
		{
			const UModularWeaponComponent& Weapons = World->AddTurret({ World->MakeStart(World->MakeWeapon(TEXT("Cannon"))) }, NAME_None);
			Weapons.GetOwner()->SetActorRotation(FRotator(0.0, 90.0, 0.0));

			TestAim(TEXT("Straight ahead"), Weapons, FVector::ZeroVector, FVector::RightVector);
		});

		It("doesn't go around in circles when the game's own asks for a socket that isn't there", [this]()
		{
			const UModularWeaponComponent& Weapons = World->AddTurret({ World->MakeStart(World->MakeWeapon(TEXT("Cannon"))) }, TEXT("Barrel"));
			Weapons.GetOwner()->SetActorLocationAndRotation(FVector(0.0, 0.0, 300.0), FRotator(0.0, 90.0, 0.0));

			TestAim(TEXT("From the turret itself"), Weapons, FVector(0.0, 0.0, 300.0), FVector::RightVector);
		});
	});

	Describe("Get Weapon Socket Transform", [this]()
	{
		It("is where the socket is, or where the user aims from without it", [this]()
		{
			const UModularWeaponComponent& Weapons = World->AddShooter({ World->MakeStart(World->MakeWeapon(TEXT("Rifle"))) });
			World->AddSocket(*Weapons.GetOwner(), TEXT("Muzzle"), FTransform(FRotator(0.0, 90.0, 0.0), FVector(50.0, 20.0, 0.0)));
			AModularTestCamera& Camera = World->AddPlayerController(Weapons);
			Camera.Look(FVector(0.0, 0.0, 500.0), FRotator(0.0, 180.0, 0.0));

			const UModularWeapon& Rifle = World->GetWeapon(Weapons);
			TestSocket(TEXT("The one it has"), Rifle.GetWeaponSocketTransform(TEXT("Muzzle")), FVector(50.0, 20.0, 0.0), FVector::RightVector);
			TestSocket(TEXT("One it doesn't have"), Rifle.GetWeaponSocketTransform(TEXT("Grip")), FVector(0.0, 0.0, 500.0), FVector::BackwardVector);
			TestSocket(TEXT("None"), Rifle.GetWeaponSocketTransform(NAME_None, true), FVector(0.0, 0.0, 500.0), FVector::BackwardVector);
		});

		It("is where a player sees it, for a mesh that's drawn as first person", [this]()
		{
			const UModularWeaponComponent& Weapons = World->AddShooter({ World->MakeStart(World->MakeWeapon(TEXT("Rifle"))) });
			const FVector Eyes = World->GetShooter(Weapons).GetPawnViewLocation();
			UModularTestMesh& Mesh = World->AddSocket(*Weapons.GetOwner(), TEXT("Muzzle"), FTransform(Eyes + FVector(100.0, 10.0, -10.0)));
			AModularTestCamera& Camera = World->AddPlayerController(Weapons);

			// Half as wide as the rest at the same distance, so it's seen twice as far from the middle. How much smaller it's drawn makes no difference.
			Camera.SetFirstPerson(FMath::RadiansToDegrees(2.0f * FMath::Atan(0.5f)), 0.25f);
			Mesh.SetFirstPersonPrimitiveType(EFirstPersonPrimitiveType::FirstPerson);

			const UModularWeapon& Rifle = World->GetWeapon(Weapons);
			TestSocket(TEXT("In the world"), Rifle.GetWeaponSocketTransform(TEXT("Muzzle")), Eyes + FVector(100.0, 10.0, -10.0), FVector::ForwardVector);
			TestSocket(TEXT("As seen"), Rifle.GetWeaponSocketTransform(TEXT("Muzzle"), true), Eyes + FVector(100.0, 20.0, -20.0), FVector::ForwardVector);

			Mesh.SetFirstPersonPrimitiveType(EFirstPersonPrimitiveType::WorldSpaceRepresentation);
			TestSocket(TEXT("As seen on the body others see"), Rifle.GetWeaponSocketTransform(TEXT("Muzzle"), true), Eyes + FVector(100.0, 10.0, -10.0), FVector::ForwardVector);
		});

		It("is the same as seen while the camera draws everything alike, or looks through someone else", [this]()
		{
			const UModularWeaponComponent& Weapons = World->AddShooter({ World->MakeStart(World->MakeWeapon(TEXT("Rifle"))) });
			const FVector Muzzle = World->GetShooter(Weapons).GetPawnViewLocation() + FVector(100.0, 10.0, -10.0);
			World->AddSocket(*Weapons.GetOwner(), TEXT("Muzzle"), FTransform(Muzzle)).SetFirstPersonPrimitiveType(EFirstPersonPrimitiveType::FirstPerson);
			const UModularWeapon& Rifle = World->GetWeapon(Weapons);
			TestSocket(TEXT("Without a player"), Rifle.GetWeaponSocketTransform(TEXT("Muzzle"), true), Muzzle, FVector::ForwardVector);

			AModularTestCamera& Camera = World->AddPlayerController(Weapons);
			Camera.SetFirstPerson(0.0f);
			TestSocket(TEXT("With a camera that draws everything alike"), Rifle.GetWeaponSocketTransform(TEXT("Muzzle"), true), Muzzle, FVector::ForwardVector);

			Camera.SetFirstPerson(50.0f);
			TestFalse(TEXT("It's somewhere else with one that doesn't"), Rifle.GetWeaponSocketTransform(TEXT("Muzzle"), true).GetLocation().Equals(Muzzle, 1.0));

			World->GetShooter(Weapons).GetController<APlayerController>()->SetViewTarget(&World->AddTarget(TEXT("SecurityCamera"), FVector(0.0, 0.0, 1000.0)));
			TestSocket(TEXT("While the player looks through a security camera"), Rifle.GetWeaponSocketTransform(TEXT("Muzzle"), true), Muzzle, FVector::ForwardVector);
		});
	});

	Describe("Get Tag Multiplier", [this]()
	{
		It("is what those whose tag the user has make together", [this]()
		{
			const UModularWeaponComponent& Weapons = World->AddShooter();
			UAbilitySystemComponent& AbilitySystem = World->GetAbilitySystem(*Weapons.GetOwner());
			const TArray<FModularTagMultiplier> Multipliers = { MakeMultiplier(State_Crouching, 0.5f), MakeMultiplier(ModularWeaponsTags::Weapon_Action, 0.3f), MakeMultiplier(FGameplayTag(), 10.0f) };

			TestEqual(TEXT("Without a tag"), Weapons.GetTagMultiplier(Multipliers), 1.0f);

			AbilitySystem.AddLooseGameplayTag(State_Crouching);
			TestEqual(TEXT("With one of them"), Weapons.GetTagMultiplier(Multipliers), 0.5f);

			AbilitySystem.AddLooseGameplayTag(ModularWeaponsTags::Weapon_Action_Aim);
			TestEqual(TEXT("With a tag under the other one too"), Weapons.GetTagMultiplier(Multipliers), 0.15f);
			TestEqual(TEXT("Without any multiplier"), Weapons.GetTagMultiplier({}), 1.0f);
		});

		It("never turns anything around, and is 1 once the ability system is gone", [this]()
		{
			UModularWeaponComponent& Weapons = World->AddShooter();
			World->GetAbilitySystem(*Weapons.GetOwner()).AddLooseGameplayTag(State_Crouching);

			TestEqual(TEXT("A negative one"), Weapons.GetTagMultiplier({ MakeMultiplier(State_Crouching, -2.0f) }), 0.0f);

			Weapons.UninitializeFromAbilitySystem();
			TestEqual(TEXT("Without an ability system"), Weapons.GetTagMultiplier({ MakeMultiplier(State_Crouching, 0.5f) }), 1.0f);
		});
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS
