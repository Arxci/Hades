#pragma once

#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "Engine/LocalPlayer.h"
#include "GameFramework/PlayerController.h"
#include "Misc/AutomationTest.h"
#include "Tests/AutomationCommon.h"
#include "UObject/StrongObjectPtr.h"
#include "UObject/UnrealType.h"

#include "Hades/Player/HadesPlayerSettings.h"
#include "Hades/Player/HadesPlayerSettingsSubsystem.h"

/** A small world with a player on this machine, for tests of what the player sees. Whatever holds on to the world, such as a widget, goes before it. */
template<typename ControllerType>
class THadesTestPlayer
{
public:
	explicit THadesTestPlayer(FAutomationTestBase& InTest) : Test(InTest)
	{
		verify(World.CreateTestWorld(EWorldType::Game) && World.BeginPlayInTestWorld());

		// The game counts the player among its own, and through the viewport the player finds the game. Common UI binds actions only for one who does.
		UGameInstance* Game = GetWorld().GetGameInstance();
		UGameViewportClient* Viewport = NewObject<UGameViewportClient>(GEngine);
		Viewport->Init(GEngine->GetWorldContextFromWorldChecked(&GetWorld()), Game);
		// Of the class that the project's settings name, as the game makes its players. The UI manager takes no other one.
		LocalPlayer.Reset(NewObject<ULocalPlayer>(GEngine, GEngine->LocalPlayerClass));
		Game->AddLocalPlayer(LocalPlayer.Get(), PLATFORMUSERID_NONE);
		LocalPlayer->ViewportClient = Viewport;
		Settings = NewObject<UHadesPlayerSettings>(LocalPlayer.Get());
		FindFProperty<FObjectProperty>(UHadesPlayerSettingsSubsystem::StaticClass(), TEXT("Settings"))
			->SetObjectPropertyValue_InContainer(LocalPlayer->GetSubsystem<UHadesPlayerSettingsSubsystem>(), Settings);

		// Nothing shows in the viewport, so the controller's tick, which reads input from there, stays off.
		Controller = GetWorld().SpawnActor<ControllerType>();
		Controller->SetActorTickEnabled(false);
		Controller->SetPlayer(LocalPlayer.Get());
	}

	~THadesTestPlayer()
	{
		GetWorld().GetGameInstance()->RemoveLocalPlayer(LocalPlayer.Get());
		LocalPlayer.Reset();
		World.DestroyTestWorld(true);
		World.ForwardErrorMessages(&Test);
	}
	UE_NONCOPYABLE(THadesTestPlayer);

	UWorld& GetWorld() const { return *World.GetTestWorld(); }
	ULocalPlayer& GetLocalPlayer() const { return *LocalPlayer; }

	/** Lets one frame of the game pass. */
	void PassFrame() { World.TickTestWorld(1.0f / 60.0f); }

	ControllerType* Controller = nullptr;

	/** The player's settings. They have nowhere to save to, so tests never touch the settings of whoever runs them. */
	UHadesPlayerSettings* Settings = nullptr;

private:
	FAutomationTestBase& Test;
	FTestWorldWrapper World;
	TStrongObjectPtr<ULocalPlayer> LocalPlayer;
};

#endif // WITH_DEV_AUTOMATION_TESTS
