#include "ModularWeaponDefinition.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "AIController.h"
#include "Misc/AutomationTest.h"

#include "Actions/ModularWeaponAction.h"
#include "ModularTargetTestWorld.h"
#include "ModularWeaponActionTestTypes.h"
#include "Parts/ModularWeaponTrigger.h"

BEGIN_DEFINE_SPEC(FModularWeaponGunSpec, "ModularWeapons.Gun", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
	/** The middle of a goblin's body, and of the head on top of it. */
	const FVector Body = FVector(1000.0, 0.0, 64.0);
	const FVector Head = FVector(1000.0, 0.0, 134.0);

	TUniquePtr<FModularTargetTestWorld> World;

	/** Makes a gun that is nothing but its asset: three rounds of 10 damage, one every 0.1 seconds, and 0.3 seconds for its Draw and its Reload. */
	UModularWeaponDefinition& MakeRifle();

	/** Adds a goblin whose head counts twice. */
	void AddGoblin();

	/** Lets someone do everything such a gun is for, with a goblin in front of them. */
	void TestGun(UModularTestWeaponComponent& User, TFunctionRef<void(const FVector& Place)> AimAt);
END_DEFINE_SPEC(FModularWeaponGunSpec)

UModularWeaponDefinition& FModularWeaponGunSpec::MakeRifle()
{
	UModularWeaponDefinition& Rifle = World->MakeGun(TEXT("Rifle"), 3.0f);
	Rifle.Draw.Time = 0.3f;

	World->AddAttack<UModularWeaponDelivery_Trace>(Rifle);
	UModularWeaponAction_Attack& Attack = *CastChecked<UModularWeaponAction_Attack>(Rifle.Actions[0]);
	Attack.InputTag = ModularWeaponTestTags::Input_Fire;
	Attack.Trigger = &World->MakePart<UModularWeaponTrigger_Hold>(Attack);
	Attack.Trigger->TimeBetweenAttacks = 0.1f;
	Attack.Costs.Add(&World->MakePart<UModularWeaponCost_Ammo>(Attack));
	Attack.bReloadWhenEmpty = true;

	World->AddAction<UModularWeaponAction_Reload>(Rifle).Animation.Time = 0.3f;
	return Rifle;
}

void FModularWeaponGunSpec::AddGoblin()
{
	AActor& Goblin = World->AddWall(TEXT("Goblin"), Body, FVector(50.0));
	World->AddPart(Goblin, TEXT("Head"), Head - Body, FVector(20.0));

	FModularHitZone Zone;
	Zone.Zone = ModularTargetTestTags::Zone_Head;
	Zone.Components = { TEXT("Head") };
	Zone.Multiplier = 2.0f;
	World->AddReceiver(Goblin, { Zone });
}

void FModularWeaponGunSpec::TestGun(UModularTestWeaponComponent& User, TFunctionRef<void(const FVector& Place)> AimAt)
{
	using namespace ModularWeaponTestInput;
	using namespace ModularWeaponTestTags;

	AddGoblin();
	AimAt(Body);

	// Fire is held all the time, from the start of its Draw until after its reload.
	User.EquipWeapon(&MakeRifle(), true);
	Press(User, Input_Fire);
	World->TickFor(0.25);
	TestEqual(TEXT("During its Draw"), User.TakeEvents(), TEXT("Rifle equipped, Rifle drawn"));

	World->TickFor(0.3);
	TestEqual(TEXT("Once it's ready"), User.TakeEvents(), TEXT("Rifle Attack started, Rifle attacks, Rifle hits, Rifle attacks, Rifle hits, Rifle attacks, Rifle hits"));
	TestEqual(TEXT("What the body took"), World->TakeHits(User), TEXT("Goblin 10, Goblin 10, Goblin 10"));

	World->TickFor(0.15);
	TestEqual(TEXT("After three rounds"), User.TakeEvents(), TEXT("Rifle empty, Rifle Attack ended, Rifle Reload started"));

	AimAt(Head);
	World->TickFor(0.25);
	TestEqual(TEXT("With new rounds"), User.TakeEvents(), TEXT("Rifle Reload ended, Rifle Attack started, Rifle attacks, Rifle hits"));
	TestEqual(TEXT("What the head took"), World->TakeHits(User), TEXT("Goblin 20"));
	TestEqual(TEXT("Its rounds"), User.GetRounds(), 2);

	Release(User, Input_Fire);
	World->TickFor(0.2);
	TestEqual(TEXT("Let go"), User.TakeEvents(), TEXT("Rifle Attack ended"));
}

void FModularWeaponGunSpec::Define()
{
	BeforeEach([this]()
	{
		World = MakeUnique<FModularTargetTestWorld>(*this);
	});

	AfterEach([this]()
	{
		World.Reset();
	});

	It("works for a player whose ability system is on their player state", [this]()
	{
		UModularTestWeaponComponent& Player = World->AddPlayerUser({});
		TestGun(Player, [&Player](const FVector& Place)
		{
			FVector Eyes;
			FRotator View;
			Player.GetOwner()->GetActorEyesViewPoint(Eyes, View);
			Player.GetOwner()->SetActorRotation((Place - Eyes).Rotation());
		});
	});

	It("works for a player who looks through a camera", [this]()
	{
		UModularTestWeaponComponent& Player = World->AddShooter({});
		AModularTestCamera& Camera = World->AddPlayerController(Player);
		const FVector Eyes = World->GetShooter(Player).GetPawnViewLocation();
		TestGun(Player, [&Camera, Eyes](const FVector& Place) { Camera.Look(Eyes, (Place - Eyes).Rotation()); });
	});

	It("works for an enemy who aims at the focus of their AI", [this]()
	{
		UModularTestWeaponComponent& Enemy = World->AddShooter({});
		AAIController& Controller = World->AddAIController(Enemy);
		TestGun(Enemy, [&Controller](const FVector& Place) { Controller.SetFocalPoint(Place); });
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS
