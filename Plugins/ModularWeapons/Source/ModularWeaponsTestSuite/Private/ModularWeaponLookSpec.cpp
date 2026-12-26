#include "ModularWeaponComponent.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/Pawn.h"
#include "Misc/AutomationTest.h"

#include "Actions/ModularWeaponAction.h"
#include "Animation/ModularWeaponAnimInstance.h"
#include "ModularWeapon.h"
#include "ModularWeaponAnimationTestWorld.h"
#include "ModularWeaponDefinition.h"
#include "ModularWeaponsTags.h"

BEGIN_DEFINE_SPEC(FModularWeaponLookSpec, "ModularWeapons.Look", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
	TUniquePtr<FModularWeaponAnimationTestWorld> World;

	/** Makes a weapon asset with a Look, and maybe with a layer for how the user stands with it. */
	UModularWeaponDefinition& MakeWeapon(FName Name, TSubclassOf<UAnimInstance> AnimLayer = nullptr);

	/** The first Look attached to someone. The test fails without one. */
	AModularTestLook* FindLook(const UModularTestWeaponComponent& User);

	/** The layers linked to someone's first skeletal mesh. */
	TArray<TSubclassOf<UAnimInstance>> GetLayers(const UModularTestWeaponComponent& User);
END_DEFINE_SPEC(FModularWeaponLookSpec)

UModularWeaponDefinition& FModularWeaponLookSpec::MakeWeapon(FName Name, TSubclassOf<UAnimInstance> AnimLayer)
{
	UModularWeaponDefinition& Weapon = World->MakeWeapon(Name);
	Weapon.Look.Actor = AModularTestLook::StaticClass();
	Weapon.Look.AnimLayer = AnimLayer.Get();
	return Weapon;
}

AModularTestLook* FModularWeaponLookSpec::FindLook(const UModularTestWeaponComponent& User)
{
	const TArray<AActor*> Looks = World->GetLooks(User);
	AModularTestLook* Look = Looks.IsEmpty() ? nullptr : Cast<AModularTestLook>(Looks[0]);
	TestNotNull(TEXT("What the user holds"), Look);
	return Look;
}

TArray<TSubclassOf<UAnimInstance>> FModularWeaponLookSpec::GetLayers(const UModularTestWeaponComponent& User)
{
	return CastChecked<UModularTestAnimInstance>(User.GetOwner()->FindComponentByClass<USkeletalMeshComponent>()->GetAnimInstance())->Layers;
}

void FModularWeaponLookSpec::Define()
{
	BeforeEach([this]()
	{
		World = MakeUnique<FModularWeaponAnimationTestWorld>(*this);
	});

	AfterEach([this]()
	{
		World.Reset();
	});

	Describe("A weapon's Look", [this]()
	{
		It("is attached to the user for as long as the weapon is out", [this]()
		{
			UModularWeaponDefinition& Rifle = MakeWeapon(TEXT("Rifle"));
			Rifle.PutAway.Time = 0.5f;
			UModularTestWeaponComponent& Hero = World->AddAnimatedUser({ World->MakeStart(Rifle, false) });
			TestEqual(TEXT("How many there are while it's away"), World->GetLooks(Hero).Num(), 0);

			Hero.SwitchToWeapon(&World->GetWeapon(Hero));
			const AModularTestLook* Look = FindLook(Hero);
			TestTrue(TEXT("It's on the User Mesh"), Look && Look->GetRootComponent()->GetAttachParent() == Hero.GetOwner()->FindComponentByClass<USkeletalMeshComponent>());
			Hero.PutAwayWeapon();
			TestEqual(TEXT("How many there are while the Put Away plays"), World->GetLooks(Hero).Num(), 1);
			World->TickFor(0.55);
			TestEqual(TEXT("How many there are after it"), World->GetLooks(Hero).Num(), 0);
		});

		It("belongs to the user", [this]()
		{
			UModularTestWeaponComponent& Player = World->AddPlayerUser({ World->MakeStart(MakeWeapon(TEXT("Rifle"))) });

			if (const AModularTestLook* Look = FindLook(Player))
			{
				TestTrue(TEXT("Its owner"), Look->GetOwner() == Player.GetOwner());
				TestTrue(TEXT("Its instigator"), Look->GetInstigator() == Player.GetOwner());
			}
		});

		It("goes where Attach Component and Attach Socket say", [this]()
		{
			AActor& Pawn = World->AddCharacter(FVector(100.0, 0.0, 0.0));
			World->AddMesh(Pawn);
			UModularTestMesh* Hand = NewObject<UModularTestMesh>(&Pawn, TEXT("Hand"));
			Hand->ComponentTags.Add(TEXT("RightHand"));
			Hand->Sockets.Add(TEXT("Grip"), FTransform(FVector(0.0, 0.0, 50.0)));
			Hand->SetupAttachment(Pawn.GetRootComponent());
			Hand->RegisterComponent();

			UModularWeaponDefinition& ByName = MakeWeapon(TEXT("ByName"));
			ByName.Look.AttachComponent = TEXT("Hand");
			ByName.Look.AttachSocket = TEXT("Grip");
			UModularWeaponDefinition& ByTag = MakeWeapon(TEXT("ByTag"));
			ByTag.Look.AttachComponent = TEXT("RightHand");
			UModularTestWeaponComponent& Hero = World->AddWeaponComponent(Pawn, { World->MakeStart(ByName) });

			if (const AModularTestLook* Look = FindLook(Hero))
			{
				TestTrue(TEXT("By the component's name"), Look->GetRootComponent()->GetAttachParent() == Hand);
				TestEqual(TEXT("Where the socket is"), Look->GetActorLocation(), FVector(100.0, 0.0, 50.0));
			}
			Hero.EquipWeapon(&ByTag);
			if (const AModularTestLook* Look = FindLook(Hero))
			{
				TestTrue(TEXT("By a component tag"), Look->GetRootComponent()->GetAttachParent() == Hand);
				TestEqual(TEXT("Where the component is, without a socket"), Look->GetActorLocation(), FVector(100.0, 0.0, 0.0));
			}
		});

		It("is as large as what it's attached to, whatever scale the socket has", [this]()
		{
			AActor& Giant = World->AddCharacter();
			UModularTestMesh* Hand = NewObject<UModularTestMesh>(&Giant, TEXT("Hand"));
			Hand->Sockets.Add(TEXT("Grip"), FTransform(FQuat::Identity, FVector::ZeroVector, FVector(100.0)));
			Hand->SetupAttachment(Giant.GetRootComponent());
			Hand->SetRelativeScale3D(FVector(2.0));
			Hand->RegisterComponent();
			UModularWeaponDefinition& Club = MakeWeapon(TEXT("Club"));
			Club.Look.AttachComponent = TEXT("Hand");
			Club.Look.AttachSocket = TEXT("Grip");
			UModularTestWeaponComponent& User = World->AddWeaponComponent(Giant, { World->MakeStart(Club) });

			if (const AModularTestLook* Look = FindLook(User))
			{
				TestEqual(TEXT("Its scale"), Look->GetActorScale3D(), FVector(2.0));
			}
		});

		It("goes on the User Mesh when its Attach Component is missing, which is said once for each weapon asset", [this]()
		{
			AddExpectedMessagePlain(TEXT("has no component with the name or component tag Hand"), ELogVerbosity::Warning, EAutomationExpectedMessageFlags::Contains, 1);
			UModularWeaponDefinition& Rifle = MakeWeapon(TEXT("Rifle"));
			Rifle.Look.AttachComponent = TEXT("Hand");

			for (int32 Enemy = 0; Enemy < 2; ++Enemy)
			{
				const UModularTestWeaponComponent& User = World->AddAnimatedUser({ World->MakeStart(Rifle) });
				const AModularTestLook* Look = FindLook(User);
				TestTrue(TEXT("It's on the User Mesh"), Look && Look->GetRootComponent()->GetAttachParent() == User.FindUserMesh());
			}
		});

		It("goes on the user itself when they have no skeletal mesh", [this]()
		{
			const UModularTestWeaponComponent& Turret = World->AddUser({ World->MakeStart(MakeWeapon(TEXT("Cannon"))) });

			const AModularTestLook* Look = FindLook(Turret);
			TestTrue(TEXT("It's on the root"), Look && Look->GetRootComponent()->GetAttachParent() == Turret.GetOwner()->GetRootComponent());
		});

		It("doesn't get in its user's way", [this]()
		{
			const UModularTestWeaponComponent& Hero = World->AddAnimatedUser({ World->MakeStart(MakeWeapon(TEXT("Rifle"))) });

			const AModularTestLook* Look = FindLook(Hero);
			TestTrue(TEXT("Its collision is off"), Look && !Look->GetActorEnableCollision());
		});

		It("is gone once the weapon is taken away, or the user is gone", [this]()
		{
			UModularWeaponDefinition& Rifle = MakeWeapon(TEXT("Rifle"));
			UModularTestWeaponComponent& Hero = World->AddAnimatedUser({ World->MakeStart(Rifle) });
			const TWeakObjectPtr<AModularTestLook> HeroLook = FindLook(Hero);
			const UModularTestWeaponComponent& Enemy = World->AddAnimatedUser({ World->MakeStart(Rifle) });
			const TWeakObjectPtr<AModularTestLook> EnemyLook = FindLook(Enemy);

			Hero.UnequipWeapon(Hero.GetDrawnWeapon());
			TestFalse(TEXT("The hero's is still there"), HeroLook.IsValid());
			Enemy.GetOwner()->Destroy();
			TestFalse(TEXT("The enemy's is still there"), EnemyLook.IsValid());
		});

		It("may destroy itself, or take the weapon away as it appears", [this]()
		{
			UModularWeaponDefinition& Rifle = MakeWeapon(TEXT("Rifle"));
			UModularTestWeaponComponent& Hero = World->AddAnimatedUser({ World->MakeStart(Rifle) });
			if (AModularTestLook* Look = FindLook(Hero))
			{
				Look->Destroy();
			}
			Hero.PutAwayWeapon();
			TestEqual(TEXT("A weapon whose Look was destroyed"), World->DescribeWeapons(Hero), TEXT("Rifle PutAway"));
			Hero.SwitchToWeapon(&World->GetWeapon(Hero));
			TestEqual(TEXT("How many there are once it comes out again"), World->GetLooks(Hero).Num(), 1);

			UModularTestWeaponComponent& Enemy = World->AddAnimatedUser();
			Enemy.ReactToLook = [&Enemy]() { Enemy.UnequipWeapon(Enemy.GetDrawnWeapon()); };
			TestNull(TEXT("What Equip Weapon gives when the Look takes the weapon away"), Enemy.EquipWeapon(&Rifle));
			TestEqual(TEXT("How many Looks are left then"), World->GetLooks(Enemy).Num(), 0);
			TestEqual(TEXT("What happened"), Enemy.TakeEvents(), TEXT("Rifle equipped, Rifle unequipped"));
			Enemy.ReactToLook = nullptr;
		});

		It("links its Anim Layer to the user while the weapon is out", [this]()
		{
			UModularTestWeaponComponent& Hero = World->AddAnimatedUser({ World->MakeStart(MakeWeapon(TEXT("Rifle"), UModularTestAnimLayer::StaticClass())),
				World->MakeStart(MakeWeapon(TEXT("Knife"), UModularTestAnimLayer_Other::StaticClass()), false) });
			TestTrue(TEXT("With the rifle"), GetLayers(Hero) == TArray<TSubclassOf<UAnimInstance>>({ UModularTestAnimLayer::StaticClass() }));

			Hero.SwitchToWeapon(&World->GetWeapon(Hero, 1));
			TestTrue(TEXT("With the knife"), GetLayers(Hero) == TArray<TSubclassOf<UAnimInstance>>({ UModularTestAnimLayer_Other::StaticClass() }));
			Hero.PutAwayWeapon();
			TestEqual(TEXT("How many there are with empty hands"), GetLayers(Hero).Num(), 0);
		});

		It("keeps the Anim Layer of a weapon that is still out", [this]()
		{
			UModularWeaponDefinition& Pistol = MakeWeapon(TEXT("Pistol"), UModularTestAnimLayer::StaticClass());
			UModularTestWeaponComponent& Hero = World->AddAnimatedUser({ World->MakeStart(Pistol), World->MakeStart(Pistol) });

			Hero.PutAwayWeapon(&World->GetWeapon(Hero, 0));
			TestTrue(TEXT("With one of two pistols put away"), GetLayers(Hero).Contains(UModularTestAnimLayer::StaticClass()));
			Hero.PutAwayWeapon(&World->GetWeapon(Hero, 1));
			TestEqual(TEXT("How many there are with both away"), GetLayers(Hero).Num(), 0);
		});
	});

	Describe("The Modular Weapon Anim Instance of a weapon's own mesh", [this]()
	{
		It("knows the weapon's rounds, whether it's empty, and whether it's aimed", [this]()
		{
			UModularWeaponDefinition& Rifle = MakeWeapon(TEXT("Rifle"));
			World->AddMagazine(Rifle, ModularWeaponTestTags::Rounds, 5.0f, ModularWeaponTestTags::Ammo_Bullet);
			World->AddAction<UModularWeaponAction_Aim>(Rifle);
			UModularTestWeaponComponent& Hero = World->AddUser({ World->MakeStart(Rifle) });
			const AModularTestLook* Look = FindLook(Hero);
			if (Look)
			{
				Look->Slide->SetAnimInstanceClass(UModularWeaponAnimInstance::StaticClass());
			}
			const UModularWeaponAnimInstance* Slide = Look ? Cast<UModularWeaponAnimInstance>(Look->Slide->GetAnimInstance()) : nullptr;
			if (!TestNotNull(TEXT("The Anim Instance"), Slide))
			{
				return;
			}

			World->Tick();
			TestTrue(TEXT("Its weapon"), Slide->GetWeapon() == &World->GetWeapon(Hero));
			TestEqual(TEXT("Rounds"), Slide->Rounds, 5);
			TestFalse(TEXT("It's empty"), Slide->bIsEmpty);
			TestFalse(TEXT("It's aimed"), Slide->bIsAiming);

			World->GetWeapon(Hero).SetWeaponValue(ModularWeaponTestTags::Rounds, 0.0f);
			Hero.StartAction(ModularWeaponsTags::Weapon_Action_Aim);
			World->Tick();
			TestEqual(TEXT("Rounds without one"), Slide->Rounds, 0);
			TestTrue(TEXT("It's empty then"), Slide->bIsEmpty);
			TestTrue(TEXT("It's aimed after an Aim started"), Slide->bIsAiming);
		});

		It("is never empty without a magazine, and finds no weapon on the user's own mesh", [this]()
		{
			AActor& Pawn = World->AddCharacter();
			USkeletalMeshComponent& Arms = World->AddMesh(Pawn, NAME_None, UModularWeaponAnimInstance::StaticClass());
			UModularTestWeaponComponent& Hero = World->AddWeaponComponent(Pawn, { World->MakeStart(MakeWeapon(TEXT("Knife"))) });
			const AModularTestLook* Look = FindLook(Hero);
			if (Look)
			{
				Look->Slide->SetAnimInstanceClass(UModularWeaponAnimInstance::StaticClass());
			}
			const UModularWeaponAnimInstance* Blade = Look ? Cast<UModularWeaponAnimInstance>(Look->Slide->GetAnimInstance()) : nullptr;
			const UModularWeaponAnimInstance* Hands = Cast<UModularWeaponAnimInstance>(Arms.GetAnimInstance());

			World->Tick();
			TestTrue(TEXT("The knife's weapon"), Blade && Blade->GetWeapon() == &World->GetWeapon(Hero));
			TestFalse(TEXT("The knife is empty"), Blade && Blade->bIsEmpty);
			TestTrue(TEXT("The arms have no weapon"), Hands && !Hands->GetWeapon());
		});
	});

	Describe("Find Mesh With Socket", [this]()
	{
		It("finds the weapon's own mesh, or that of the weapon it's attached to", [this]()
		{
			UModularTestWeaponComponent& Hero = World->AddAnimatedUser({ World->MakeStart(MakeWeapon(TEXT("Rifle"))) });
			UModularWeapon& Rifle = World->GetWeapon(Hero);
			Hero.AddWeapon(NewObject<UModularWeapon>(&Hero), &World->MakeWeapon(TEXT("Launcher")), 1, true, &Rifle);

			const AModularTestLook* Look = FindLook(Hero);
			TestTrue(TEXT("Its own"), Look && Rifle.FindMeshWithSocket(TEXT("Muzzle")) == Look->Body);
			TestTrue(TEXT("Its parent's"), Look && World->GetWeapon(Hero, 1).FindMeshWithSocket(TEXT("Muzzle")) == Look->Body);
		});

		It("finds the user's own, such as an enemy's hand, and the User Mesh before others", [this]()
		{
			AActor& Pawn = World->AddCharacter();
			USkeletalMeshComponent& Body = World->AddMesh(Pawn, TEXT("Body"));
			USkeletalMeshComponent& Arms = World->AddMesh(Pawn, TEXT("Arms"));
			UModularTestWeaponComponent& Hero = World->AddWeaponComponent(Pawn, { World->MakeStart(World->MakeWeapon(TEXT("Claws"))) });
			const UModularWeapon& Claws = World->GetWeapon(Hero);
			const FName Bone = Body.GetBoneName(0);

			TestTrue(TEXT("By a bone of the first mesh"), Claws.FindMeshWithSocket(Bone) == &Body);
			Hero.UserMesh = TEXT("Arms");
			TestTrue(TEXT("By one that both have, with the arms as the User Mesh"), Claws.FindMeshWithSocket(Bone) == &Arms);
		});

		It("finds none without a name, or for a socket nobody has", [this]()
		{
			UModularTestWeaponComponent& Hero = World->AddAnimatedUser({ World->MakeStart(MakeWeapon(TEXT("Rifle"))) });
			const UModularWeapon& Rifle = World->GetWeapon(Hero);

			TestNull(TEXT("Without a name"), Rifle.FindMeshWithSocket(NAME_None));
			TestNull(TEXT("One nobody has"), Rifle.FindMeshWithSocket(TEXT("Bayonet")));
			Hero.PutAwayWeapon();
			TestNull(TEXT("The weapon's own, while it's away"), Rifle.FindMeshWithSocket(TEXT("Muzzle")));
		});
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS
