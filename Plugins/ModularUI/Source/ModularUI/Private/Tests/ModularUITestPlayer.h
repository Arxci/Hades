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

/** A small world with the first player on the machine, who has the keyboard. Whatever holds on to the world, such as a widget, goes before it. */
class FModularUITestPlayer
{
public:
	explicit FModularUITestPlayer(FAutomationTestBase& InTest) : Test(InTest)
	{
		verify(World.CreateTestWorld(EWorldType::Game) && World.BeginPlayInTestWorld());

		// The game counts the player among its own, and through the viewport the player finds the game.
		UGameInstance* Game = GetWorld().GetGameInstance();
		UGameViewportClient* Viewport = NewObject<UGameViewportClient>(GEngine);
		Viewport->Init(GEngine->GetWorldContextFromWorldChecked(&GetWorld()), Game);
		LocalPlayer.Reset(NewObject<ULocalPlayer>(GEngine));
		Game->AddLocalPlayer(LocalPlayer.Get(), FPlatformUserId::CreateFromInternalId(0));
		LocalPlayer->ViewportClient = Viewport;

		// Nothing shows in the viewport, so the controller's tick, which reads input from there, stays off.
		Controller = GetWorld().SpawnActor<APlayerController>();
		Controller->SetActorTickEnabled(false);
		Controller->SetPlayer(LocalPlayer.Get());
	}

	~FModularUITestPlayer()
	{
		GetWorld().GetGameInstance()->RemoveLocalPlayer(LocalPlayer.Get());
		LocalPlayer.Reset();
		World.DestroyTestWorld(true);
		World.ForwardErrorMessages(&Test);
	}
	UE_NONCOPYABLE(FModularUITestPlayer);

	UWorld& GetWorld() const { return *World.GetTestWorld(); }
	ULocalPlayer& GetLocalPlayer() const { return *LocalPlayer; }

	APlayerController* Controller = nullptr;

private:
	FAutomationTestBase& Test;
	FTestWorldWrapper World;
	TStrongObjectPtr<ULocalPlayer> LocalPlayer;
};

#endif // WITH_DEV_AUTOMATION_TESTS
