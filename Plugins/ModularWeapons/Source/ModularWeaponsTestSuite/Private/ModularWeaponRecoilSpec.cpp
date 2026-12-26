#include "Parts/ModularWeaponRecoil.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "AIController.h"
#include "AbilitySystemComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "GameFramework/PlayerController.h"
#include "Misc/AutomationTest.h"

#include "Actions/ModularWeaponAction.h"
#include "ModularTargetTestWorld.h"
#include "ModularWeapon.h"

BEGIN_DEFINE_SPEC(FModularWeaponRecoilSpec, "ModularWeapons.Recoil", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
	TUniquePtr<FModularTargetTestWorld> World;

	/** Gives a weapon asset an attack that kicks the view this far up and not to a side, of which half comes back. */
	UModularWeaponRecoil_ViewKick& AddViewKick(UModularWeaponDefinition& Weapon, float Up = 2.0f);

	/** Adds someone a player plays, with a weapon that kicks as far as this. */
	UModularTestWeaponComponent& AddPlayer(float Up = 2.0f);
	UModularTestWeaponComponent& AddPlayer(const TArray<FModularStartingWeapon>& StartingWeapons);

	static UModularWeaponRecoil_ViewKick& GetViewKick(const UModularWeapon& Weapon);

	/** An attack of a weapon goes off. */
	void Attack(const UModularTestWeaponComponent& Weapons, int32 Index = 0);

	/** Where someone's view points, in degrees: up, and to the right. */
	static FVector2D GetView(const UModularTestWeaponComponent& Weapons);

	/** Turns it up, as the player does. */
	static void TurnView(const UModularTestWeaponComponent& Weapons, double Up);
END_DEFINE_SPEC(FModularWeaponRecoilSpec)

UModularWeaponRecoil_ViewKick& FModularWeaponRecoilSpec::AddViewKick(UModularWeaponDefinition& Weapon, float Up)
{
	UModularWeaponAction_Attack& Attack = World->AddAction<UModularWeaponAction_Attack>(Weapon);
	UModularWeaponRecoil_ViewKick& Recoil = World->MakePart<UModularWeaponRecoil_ViewKick>(Attack);
	Recoil.Up = Up;
	Recoil.Sideways = 0.0f;
	Recoil.KickTime = 0.05f;
	Recoil.Recovery = 0.5f;
	Recoil.RecoveryTime = 0.3f;
	Attack.Recoil = &Recoil;
	return Recoil;
}

UModularTestWeaponComponent& FModularWeaponRecoilSpec::AddPlayer(float Up)
{
	UModularWeaponDefinition& Rifle = World->MakeWeapon(TEXT("Rifle"));
	AddViewKick(Rifle, Up);
	return AddPlayer({ World->MakeStart(Rifle) });
}

UModularTestWeaponComponent& FModularWeaponRecoilSpec::AddPlayer(const TArray<FModularStartingWeapon>& StartingWeapons)
{
	UModularTestWeaponComponent& Player = World->AddShooter(StartingWeapons);
	World->AddPlayerController(Player);
	return Player;
}

UModularWeaponRecoil_ViewKick& FModularWeaponRecoilSpec::GetViewKick(const UModularWeapon& Weapon)
{
	return *CastChecked<UModularWeaponRecoil_ViewKick>(CastChecked<UModularWeaponAction_Attack>(Weapon.GetActions()[0])->Recoil);
}

void FModularWeaponRecoilSpec::Attack(const UModularTestWeaponComponent& Weapons, int32 Index)
{
	GetViewKick(World->GetWeapon(Weapons, Index)).Kick(FModularAttack());
}

FVector2D FModularWeaponRecoilSpec::GetView(const UModularTestWeaponComponent& Weapons)
{
	const FRotator View = FModularTargetTestWorld::GetShooter(Weapons).GetController()->GetControlRotation().GetNormalized();
	return FVector2D(View.Pitch, View.Yaw);
}

void FModularWeaponRecoilSpec::TurnView(const UModularTestWeaponComponent& Weapons, double Up)
{
	AController& Controller = *FModularTargetTestWorld::GetShooter(Weapons).GetController();
	Controller.SetControlRotation(Controller.GetControlRotation() + FRotator(Up, 0.0, 0.0));
}

void FModularWeaponRecoilSpec::Define()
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

	Describe("View Kick", [this]()
	{
		It("turns the player's view up in its Kick Time, and brings its Recovery back in its Recovery Time", [this]()
		{
			const UModularTestWeaponComponent& Player = AddPlayer();
			Attack(Player);

			World->TickFor(0.025, 0.005f);
			TestEqual(TEXT("Halfway up"), GetView(Player).X, 1.0, 0.01);
			World->TickFor(0.025, 0.005f);
			TestEqual(TEXT("At the top"), GetView(Player).X, 2.0, 0.01);
			World->TickFor(0.15, 0.005f);
			TestEqual(TEXT("Halfway back"), GetView(Player).X, 1.5, 0.01);
			World->TickFor(1.0, 0.005f);
			TestEqual(TEXT("In the end"), GetView(Player).X, 1.0, 0.01);
			TestEqual(TEXT("To a side"), GetView(Player).Y, 0.0, 0.01);
		});

		It("stays at the top for its Recovery Delay, which each kick starts anew", [this]()
		{
			UModularWeaponDefinition& Rifle = World->MakeWeapon(TEXT("Rifle"));
			AddViewKick(Rifle).RecoveryDelay = 0.2f;
			const TArray<FModularStartingWeapon> Start = { World->MakeStart(Rifle) };

			const UModularTestWeaponComponent& Player = AddPlayer(Start);
			Attack(Player);
			World->TickFor(0.2, 0.005f);
			TestEqual(TEXT("Shortly before the end of the first delay"), GetView(Player).X, 2.0, 0.01);
			Attack(Player);
			World->TickFor(0.2, 0.005f);
			TestEqual(TEXT("After it, and before the end of the second one"), GetView(Player).X, 4.0, 0.01);
			World->TickFor(0.2, 0.005f);
			TestEqual(TEXT("Halfway back"), GetView(Player).X, 3.0, 0.01);
			World->TickFor(1.0, 0.005f);
			TestEqual(TEXT("In the end"), GetView(Player).X, 2.0, 0.01);

			const UModularTestWeaponComponent& Slow = AddPlayer(Start);
			Attack(Slow);
			World->TickFor(0.4, 0.4f);
			TestEqual(TEXT("Halfway back in one long frame"), GetView(Slow).X, 1.5, 0.01);
		});

		It("turns it to the left or the right by chance, as far as its Sideways at most", [this]()
		{
			UModularWeaponDefinition& Rifle = World->MakeWeapon(TEXT("Rifle"));
			UModularWeaponRecoil_ViewKick& Recoil = AddViewKick(Rifle, 0.0f);
			Recoil.Sideways = 1.0f;
			Recoil.Recovery = 0.0f;
			const UModularTestWeaponComponent& Player = AddPlayer({ World->MakeStart(Rifle) });

			double FarthestLeft = 0.0;
			double FarthestRight = 0.0;
			for (int32 Shot = 0; Shot < 100; ++Shot)
			{
				const double Before = GetView(Player).Y;
				Attack(Player);
				World->TickFor(0.1);
				FarthestLeft = FMath::Min(FarthestLeft, GetView(Player).Y - Before);
				FarthestRight = FMath::Max(FarthestRight, GetView(Player).Y - Before);
			}
			TestTrue(TEXT("The farthest of 100 to the left"), FMath::IsWithinInclusive(FarthestLeft, -1.001, -0.5));
			TestTrue(TEXT("The farthest of 100 to the right"), FMath::IsWithinInclusive(FarthestRight, 0.5, 1.001));
			TestEqual(TEXT("Up"), GetView(Player).X, 0.0, 0.01);
		});

		It("ends up where a designer expects after 100 shots, at any frame rate", [this]()
		{
			for (const float FramesPerSecond : { 20.0f, 60.0f, 144.0f })
			{
				const UModularTestWeaponComponent& Player = AddPlayer(0.5f);
				for (int32 Shot = 0; Shot < 100; ++Shot)
				{
					Attack(Player);
					World->TickFor(0.1, 1.0f / FramesPerSecond);
				}
				World->TickFor(1.0, 1.0f / FramesPerSecond);
				TestEqual(FString::Printf(TEXT("Half of 100 times 0.5, at %.0f frames a second"), FramesPerSecond), GetView(Player).X, 25.0, 0.01);
			}
		});

		It("loses nothing at a very high frame rate, where each step is tiny", [this]()
		{
			const UModularTestWeaponComponent& Player = AddPlayer(0.05f);
			for (int32 Shot = 0; Shot < 10; ++Shot)
			{
				Attack(Player);
				World->TickFor(0.05, 0.001f);
			}
			TestTrue(TEXT("It's higher while it shoots"), GetView(Player).X > 0.3);
			World->TickFor(1.0, 0.001f);
			TestEqual(TEXT("Half of 10 times 0.05"), GetView(Player).X, 0.25, 0.002);
		});

		It("is over in one long frame", [this]()
		{
			const UModularTestWeaponComponent& Player = AddPlayer();
			Attack(Player);
			World->TickFor(0.4, 0.4f);
			TestEqual(TEXT("After one of 0.4 seconds"), GetView(Player).X, 1.0, 0.01);
		});

		It("goes at once with times of 0", [this]()
		{
			UModularWeaponDefinition& Rifle = World->MakeWeapon(TEXT("Rifle"));
			UModularWeaponRecoil_ViewKick& Recoil = AddViewKick(Rifle);
			Recoil.KickTime = 0.0f;
			Recoil.RecoveryTime = 0.3f;
			const UModularTestWeaponComponent& Player = AddPlayer({ World->MakeStart(Rifle) });
			Attack(Player);
			World->TickFor(0.15, 0.15f);
			TestEqual(TEXT("Up at once, and halfway back"), GetView(Player).X, 1.5, 0.01);

			GetViewKick(World->GetWeapon(Player)).RecoveryTime = 0.0f;
			Attack(Player);
			World->TickFor(0.01);
			TestEqual(TEXT("Both at once: half of two shots"), GetView(Player).X, 2.0, 0.01);
		});

		It("starts the next kick from wherever the view is", [this]()
		{
			const UModularTestWeaponComponent& Player = AddPlayer();
			Attack(Player);
			World->TickFor(0.2);
			TestEqual(TEXT("Halfway back"), GetView(Player).X, 1.5, 0.01);

			Attack(Player);
			World->TickFor(0.05);
			TestEqual(TEXT("At the top of the next one"), GetView(Player).X, 3.5, 0.01);
			World->TickFor(1.0);
			TestEqual(TEXT("Half of both"), GetView(Player).X, 2.0, 0.01);
		});

		It("doesn't bring back what the player corrected already", [this]()
		{
			// How far the player turns the view themselves at the top, and where it is in the end.
			const TArray<TPair<double, double>> Turns = { { 0.0, 1.0 }, { -0.6, 1.0 }, { -1.0, 1.0 }, { -3.0, -1.0 }, { 1.0, 2.0 } };
			for (const TPair<double, double>& Turn : Turns)
			{
				const UModularTestWeaponComponent& Player = AddPlayer();
				Attack(Player);
				World->TickFor(0.05);
				TurnView(Player, Turn.Key);
				World->TickFor(1.0);
				TestEqual(FString::Printf(TEXT("Turned by %g"), Turn.Key), GetView(Player).X, Turn.Value, 0.01);
			}
		});

		It("comes back from as far as the view could go", [this]()
		{
			const UModularTestWeaponComponent& Player = AddPlayer();
			CastChecked<APlayerController>(World->GetShooter(Player).GetController())->PlayerCameraManager->ViewPitchMax = 45.0f;
			TurnView(Player, 44.0);
			World->TickFor(0.01);

			Attack(Player);
			World->TickFor(0.05);
			TestEqual(TEXT("As far as it goes"), GetView(Player).X, 45.0, 0.01);
			World->TickFor(1.0);
			TestEqual(TEXT("Half of that one degree"), GetView(Player).X, 44.5, 0.01);
		});

		It("forgets the rest once its weapon is put away", [this]()
		{
			for (const bool bPutAway : { false, true })
			{
				UModularTestWeaponComponent& Player = AddPlayer();
				Attack(Player);
				World->TickFor(0.05);
				if (bPutAway)
				{
					Player.PutAwayWeapon();
					World->TickFor(0.5);
					Player.SwitchToWeapon(&World->GetWeapon(Player));
				}
				World->TickFor(0.5);
				TestEqual(bPutAway ? TEXT("Put away and out again") : TEXT("Always out"), GetView(Player).X, bPutAway ? 2.0 : 1.0, 0.01);
			}
		});

		It("doesn't take the kicks of another weapon for turns of the player", [this]()
		{
			UModularWeaponDefinition& Left = World->MakeWeapon(TEXT("Left"));
			AddViewKick(Left);
			UModularWeaponDefinition& Right = World->MakeWeapon(TEXT("Right"));
			AddViewKick(Right);
			const UModularTestWeaponComponent& Player = AddPlayer({ World->MakeStart(Left), World->MakeStart(Right) });

			Attack(Player, 0);
			World->TickFor(0.1);
			Attack(Player, 1);
			World->TickFor(0.1);
			Attack(Player, 0);
			Attack(Player, 1);
			World->TickFor(1.0);
			TestEqual(TEXT("Half of all four"), GetView(Player).X, 4.0, 0.01);
		});

		It("goes by the tags of the user", [this]()
		{
			UModularWeaponDefinition& Rifle = World->MakeWeapon(TEXT("Rifle"));
			FModularTagMultiplier& Crouching = AddViewKick(Rifle).Multipliers.AddDefaulted_GetRef();
			Crouching.Tag = State_Crouching;
			Crouching.Multiplier = 0.5f;
			const UModularTestWeaponComponent& Player = AddPlayer({ World->MakeStart(Rifle) });

			Attack(Player);
			World->TickFor(0.05);
			TestEqual(TEXT("Standing"), GetView(Player).X, 2.0, 0.01);
			World->TickFor(1.0);

			Player.GetAbilitySystem()->AddLooseGameplayTag(State_Crouching);
			Attack(Player);
			World->TickFor(0.05);
			TestEqual(TEXT("Crouching, on top of what was left"), GetView(Player).X, 2.0, 0.01);
			World->TickFor(1.0);
			TestEqual(TEXT("Half of both"), GetView(Player).X, 1.5, 0.01);
		});

		It("leaves the aim of an AI alone, and of someone nobody controls", [this]()
		{
			UModularWeaponDefinition& Rifle = World->MakeWeapon(TEXT("Rifle"));
			UModularWeaponRecoil_ViewKick& OfTheAsset = AddViewKick(Rifle);
			const UModularTestWeaponComponent& Enemy = World->AddShooter({ World->MakeStart(Rifle) });
			World->AddAIController(Enemy);
			const UModularTestWeaponComponent& Nobody = World->AddShooter({ World->MakeStart(Rifle) });
			const UModularTestWeaponComponent& Player = AddPlayer({ World->MakeStart(Rifle) });
			for (const UModularTestWeaponComponent* User : { &Enemy, &Nobody, &Player })
			{
				Attack(*User);
				World->TickFor(0.05);
			}
			TestEqual(TEXT("An AI"), GetView(Enemy).X, 0.0);
			TestEqual(TEXT("A player"), GetView(Player).X, 2.0, 0.01);

			// Nobody has the asset itself. It mustn't crash.
			OfTheAsset.Kick(FModularAttack());
			OfTheAsset.OnTick(0.1f);
		});
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS
