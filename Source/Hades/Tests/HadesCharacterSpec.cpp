#include "Hades/Character/HadesCharacterMovementComponent.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Components/BoxComponent.h"
#include "GameFramework/PlayerController.h"
#include "Misc/AutomationTest.h"
#include "Tests/AutomationCommon.h"
#include "UObject/Package.h"

#include "Hades/AbilitySystem/HadesAbilitySystemComponent.h"
#include "Hades/Character/Abilities/HadesAbility_Crouch.h"
#include "Hades/Character/Abilities/HadesAbility_Run.h"
#include "Hades/Character/HadesCharacterBase.h"
#include "Hades/HadesGameplayTags.h"

#include "Actions/ModularWeaponAction.h"
#include "ModularWeapon.h"
#include "ModularWeaponComponent.h"
#include "ModularWeaponDefinition.h"
#include "ModularWeaponsTags.h"

BEGIN_DEFINE_SPEC(FHadesCharacterSpec, "Hades.Character", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
	TUniquePtr<FTestWorldWrapper> World;
	AHadesCharacterBase* Character = nullptr;
	UModularWeaponComponent* Weapons = nullptr;

	/** Lets time pass. Walking, the character goes straight ahead. */
	void TickFor(float Seconds, bool bWalk = false)
	{
		constexpr float FrameTime = 1.0f / 60.0f;
		for (int32 Frame = 0; Frame < FMath::RoundToInt32(Seconds / FrameTime); ++Frame)
		{
			if (bWalk)
			{
				Character->AddMovementInput(Character->GetActorForwardVector());
			}
			World->TickTestWorld(FrameTime);
		}
	}

	bool HasTag(const FGameplayTag& Tag) const
	{
		return Character->GetHadesAbilitySystemComponent()->HasMatchingGameplayTag(Tag);
	}

	void Press(const FGameplayTag& InputTag) const
	{
		Character->GetHadesAbilitySystemComponent()->AbilityInputTagPressed(InputTag);
	}

	void Release(const FGameplayTag& InputTag) const
	{
		Character->GetHadesAbilitySystemComponent()->AbilityInputTagReleased(InputTag);
	}

	/** Gives the character a gun, and takes it in their hands. Input.Aim aims it. Input.Reload loads it within a second, and ends an aim. */
	void GiveGun()
	{
		UModularWeaponDefinition* Gun = NewObject<UModularWeaponDefinition>(GetTransientPackage());
		FModularWeaponMagazine& Magazine = Gun->Magazines.AddDefaulted_GetRef();
		Magazine.Rounds = HadesGameplayTags::Item_Stat_Rounds;
		Magazine.Size = 6.0f;

		UModularWeaponAction_Aim* Aim = NewObject<UModularWeaponAction_Aim>(Gun);
		Aim->InputTag = HadesGameplayTags::Input_Aim;
		Gun->Actions.Add(Aim);

		UModularWeaponAction_Reload* Reload = NewObject<UModularWeaponAction_Reload>(Gun);
		Reload->InputTag = HadesGameplayTags::Input_Reload;
		Reload->Animation.Time = 1.0f;
		Reload->StopsAbilities.AddTag(ModularWeaponsTags::Weapon_Action_Aim);
		Gun->Actions.Add(Reload);

		if (!Weapons)
		{
			Weapons = NewObject<UModularWeaponComponent>(Character);
			Weapons->RegisterComponent();
		}
		Weapons->EquipWeapon(Gun)->SetWeaponValue(HadesGameplayTags::Item_Stat_Rounds, 1.0f);
	}

	/** Aims in the middle of a run, with the run key held on. */
	void RunAndAim()
	{
		Press(HadesGameplayTags::Input_Run);
		TickFor(0.5f, /*bWalk*/ true);
		TestTrue(TEXT("It runs before it aims"), Character->IsRunning());

		Press(HadesGameplayTags::Input_Aim);
		TickFor(0.5f, /*bWalk*/ true);
		TestTrue(TEXT("It aims"), HasTag(ModularWeaponsTags::Weapon_Action_Aim));
		TestFalse(TEXT("It runs while it aims"), Character->IsRunning());
	}
END_DEFINE_SPEC(FHadesCharacterSpec)

void FHadesCharacterSpec::Define()
{
	BeforeEach([this]()
	{
		World = MakeUnique<FTestWorldWrapper>();
		if (!TestTrue(TEXT("The test has a world"), World->CreateTestWorld(EWorldType::Game) && World->BeginPlayInTestWorld()))
		{
			return;
		}

		AActor* Floor = World->GetTestWorld()->SpawnActor<AActor>();
		UBoxComponent* Box = NewObject<UBoxComponent>(Floor);
		Box->InitBoxExtent(FVector(5000.0f, 5000.0f, 50.0f));
		Box->SetCollisionProfileName(TEXT("BlockAll"));
		Box->SetRelativeLocation(FVector(0.0f, 0.0f, -50.0f));
		Floor->SetRootComponent(Box);
		Box->RegisterComponent();

		// Nobody plays it, so it has to be told to move on its own.
		Character = World->GetTestWorld()->SpawnActor<AHadesCharacterBase>(FVector(0.0f, 0.0f, 100.0f), FRotator::ZeroRotator);
		Character->GetCharacterMovement()->bRunPhysicsWithNoController = true;
		Character->GetCharacterMovement()->SetDefaultMovementMode();
		Character->GetHadesAbilitySystemComponent()->GiveAbility(FGameplayAbilitySpec(UHadesAbility_Run::StaticClass()));
		Character->GetHadesAbilitySystemComponent()->GiveAbility(FGameplayAbilitySpec(UHadesAbility_Crouch::StaticClass()));
		TickFor(0.5f);
		TestTrue(TEXT("The character stands on the floor"), Character->GetCharacterMovement()->IsMovingOnGround());
	});

	AfterEach([this]()
	{
		Character = nullptr;
		Weapons = nullptr;
		World->DestroyTestWorld(true);
		World->ForwardErrorMessages(this);
		World.Reset();
	});

	It("has the tag of moving while it walks, and not while it stands", [this]()
	{
		TestFalse(TEXT("The tag while it stands"), HasTag(HadesGameplayTags::Character_State_Moving));

		TickFor(0.5f, /*bWalk*/ true);
		TestTrue(TEXT("The tag while it walks"), HasTag(HadesGameplayTags::Character_State_Moving));
		TestTrue(TEXT("Is Moving while it walks"), Character->GetHadesCharacterMovement()->IsMoving());

		TickFor(1.0f);
		TestFalse(TEXT("The tag once it stopped"), HasTag(HadesGameplayTags::Character_State_Moving));
		TestFalse(TEXT("Is Moving once it stopped"), Character->GetHadesCharacterMovement()->IsMoving());
	});

	It("doesn't count as moving or running anymore once nobody plays it", [this]()
	{
		// As in the game, it only moves for a player.
		Character->GetCharacterMovement()->bRunPhysicsWithNoController = false;
		APlayerController* Player = World->GetTestWorld()->SpawnActor<APlayerController>();
		Player->SetActorTickEnabled(false);
		Player->SetAsLocalPlayerController();
		Player->Possess(Character);
		Press(HadesGameplayTags::Input_Run);
		TickFor(0.5f, /*bWalk*/ true);
		TestTrue(TEXT("The tag of moving while it's played"), HasTag(HadesGameplayTags::Character_State_Moving));
		TestTrue(TEXT("The tag of running while it's played"), HasTag(HadesGameplayTags::Character_State_Running));

		Player->UnPossess();
		TickFor(0.5f);
		TestFalse(TEXT("The tag of moving after that"), HasTag(HadesGameplayTags::Character_State_Moving));
		TestFalse(TEXT("The tag of running after that"), HasTag(HadesGameplayTags::Character_State_Running));
	});

	It("stops running as it aims, and goes on afterwards while the key is still held", [this]()
	{
		GiveGun();
		RunAndAim();

		Release(HadesGameplayTags::Input_Aim);
		TickFor(0.5f, /*bWalk*/ true);
		TestTrue(TEXT("It runs again after it aimed"), Character->IsRunning());

		Release(HadesGameplayTags::Input_Run);
		TickFor(0.5f, /*bWalk*/ true);
		TestFalse(TEXT("It runs without the key"), Character->IsRunning());
	});

	It("doesn't start to run while it aims, but once the aim is over", [this]()
	{
		GiveGun();
		Press(HadesGameplayTags::Input_Aim);
		TickFor(0.5f, /*bWalk*/ true);
		Press(HadesGameplayTags::Input_Run);
		TickFor(0.5f, /*bWalk*/ true);
		TestTrue(TEXT("It aims"), HasTag(ModularWeaponsTags::Weapon_Action_Aim));
		TestFalse(TEXT("It runs while it aims"), Character->IsRunning());

		Release(HadesGameplayTags::Input_Aim);
		TickFor(0.5f, /*bWalk*/ true);
		TestTrue(TEXT("It runs after it aimed"), Character->IsRunning());
	});

	Describe("While the run key is held, it runs again", [this]()
	{
		const auto ItRunsAgain = [this](const TCHAR* When, TFunction<void()> EndAim)
		{
			It(When, [this, EndAim]()
			{
				GiveGun();
				RunAndAim();
				EndAim();
				TickFor(0.25f, /*bWalk*/ true);
				TestFalse(TEXT("It still aims"), HasTag(ModularWeaponsTags::Weapon_Action_Aim));
				TestTrue(TEXT("It runs again"), Character->IsRunning());
			});
		};

		ItRunsAgain(TEXT("after its gun was put away in the middle of an aim"), [this]() { Weapons->PutAwayWeapon(); });
		ItRunsAgain(TEXT("after its gun was taken away in the middle of an aim"), [this]() { Weapons->UnequipWeapon(Weapons->GetDrawnWeapon()); });
		ItRunsAgain(TEXT("after it took another gun in the middle of an aim"), [this]()
		{
			GiveGun();
			Release(HadesGameplayTags::Input_Aim);
		});
		ItRunsAgain(TEXT("during a reload that ended the aim"), [this]()
		{
			Press(HadesGameplayTags::Input_Reload);
			TestTrue(TEXT("It reloads"), HasTag(ModularWeaponsTags::Weapon_Action_Reload));
		});
	});

	It("stays crouched when an aim or a reload ends, although the run key is held since before", [this]()
	{
		GiveGun();
		Press(HadesGameplayTags::Input_Run);
		TickFor(0.25f, /*bWalk*/ true);
		Press(HadesGameplayTags::Input_Crouch);
		Press(HadesGameplayTags::Input_Aim);
		TickFor(0.25f, /*bWalk*/ true);
		TestTrue(TEXT("It crouches while it aims"), HasTag(HadesGameplayTags::Character_State_Crouching));

		Release(HadesGameplayTags::Input_Aim);
		TickFor(0.25f, /*bWalk*/ true);
		TestTrue(TEXT("It crouches after the aim"), HasTag(HadesGameplayTags::Character_State_Crouching));

		Press(HadesGameplayTags::Input_Reload);
		Release(HadesGameplayTags::Input_Reload);
		TickFor(1.25f, /*bWalk*/ true);
		TestFalse(TEXT("It still reloads"), HasTag(ModularWeaponsTags::Weapon_Action_Reload));
		TestTrue(TEXT("It crouches after the reload"), HasTag(HadesGameplayTags::Character_State_Crouching));

		Release(HadesGameplayTags::Input_Crouch);
		TickFor(0.25f, /*bWalk*/ true);
		TestTrue(TEXT("It runs once the crouch is over"), Character->IsRunning());
	});

	It("gets up and runs after a crouched aim when the run key was pressed last", [this]()
	{
		GiveGun();
		Press(HadesGameplayTags::Input_Crouch);
		Press(HadesGameplayTags::Input_Aim);
		TickFor(0.25f, /*bWalk*/ true);
		Press(HadesGameplayTags::Input_Run);
		TickFor(0.25f, /*bWalk*/ true);
		TestTrue(TEXT("It crouches as long as it aims"), HasTag(HadesGameplayTags::Character_State_Crouching));

		Release(HadesGameplayTags::Input_Aim);
		TickFor(0.25f, /*bWalk*/ true);
		TestTrue(TEXT("It runs after that"), Character->IsRunning());

		Release(HadesGameplayTags::Input_Run);
		TickFor(0.25f, /*bWalk*/ true);
		TestTrue(TEXT("It crouches again without the run key"), HasTag(HadesGameplayTags::Character_State_Crouching));
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS
