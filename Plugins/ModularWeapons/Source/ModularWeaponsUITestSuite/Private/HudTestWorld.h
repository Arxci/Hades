#pragma once

#include "CoreMinimal.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Blueprint/UserWidget.h"
#include "Engine/GameViewportClient.h"
#include "Engine/LocalPlayer.h"
#include "GameFramework/PlayerController.h"
#include "GameplayTagContainer.h"
#include "Tests/AutomationCommon.h"
#include "UObject/StrongObjectPtr.h"

#include "HudTestTypes.h"

class SVirtualWindow;
class UModularWeaponDefinition;


/**
 * A world with a player, and a screen of 1920 by 1080 pixels. No one sees that screen, but what's on it is laid out, ticked and painted as on any
 * other. The player looks through no camera until Show View, which widgets take for one that shows 90 degrees from left to right.
 * The world and the screen move on apart, so that a test decides about both.
 * A test with such a world fails when a log of the plugin warns about something the test doesn't expect.
 */
class FHudTestWorld
{
public:
	/** Seconds from one frame to the next. */
	static constexpr float FrameTime = 0.02f;

	explicit FHudTestWorld(FAutomationTestBase& InTest);
	~FHudTestWorld();

	UE_NONCOPYABLE(FHudTestWorld);

	UWorld& GetWorld() const;

	// Time.
	/** Moves the world on by one frame. */
	void RunFrame();

	/** Moves the world on, such as by 0.5 for half a second. */
	void Run(float Seconds);

	void SetPaused(bool bPaused);

	// Who is there.
	/** Someone with an ability system and a Weapon Component. Set Up is for what they have before play begins, such as Starting Weapons. */
	AHudTestPawn& SpawnPawn(TFunctionRef<void(AHudTestPawn&)> SetUp = [](AHudTestPawn&) {});

	/** Someone with an ability system, who gets a Weapon Component later or never. */
	AHudTestPawn& SpawnPawnWithoutWeapons();

	/** The player takes over a pawn, or lets go of the one they have. */
	void Possess(APawn* Pawn);

	/** The player takes over a new pawn that goes by the ability system on the player state. */
	AHudTestPawn& PossessPawnOfPlayerState();

	AHudTestTarget& SpawnTarget();

	// Weapons. Each takes half a second to come out, and as long to be put away.
	/** A weapon whose attack is free. Its shots stray by so many degrees. */
	UModularWeaponDefinition* MakeWeapon(const TCHAR* Name, float SpreadDegrees = 0.0f);

	/** A gun with a magazine, which is full as the gun is equipped. A reload takes half a second. */
	UModularWeaponDefinition* MakeGun(const TCHAR* Name, int32 MagazineSize, FGameplayTag Ammo);

	/** A weapon without a magazine, whose attack takes its ammo straight from what the user carries. */
	UModularWeaponDefinition* MakeBow(const TCHAR* Name, FGameplayTag Ammo);

	/** A weapon hits someone at once. Part is where, such as their head, or nothing for a hit without a place, such as a blast's. */
	void LandHit(UModularWeapon* Weapon, AActor& HitActor, UPrimitiveComponent* Part, float Amount = 25.0f, EModularHitType CountsAs = EModularHitType::Damage, bool bUseHitZones = true);

	// The screen.
	/** A widget of the player. It isn't on the screen yet. */
	template <typename T>
	T& MakeWidget()
	{
		T* Widget = CreateWidget<T>(Player, T::StaticClass());
		check(Widget);
		Widgets.Emplace(Widget);
		return *Widget;
	}

	/** Puts a widget over the whole screen. Layout Scale is how many pixels one pixel of the designer is, such as 2 on a screen twice as high. */
	void AddToScreen(UUserWidget& Widget, float LayoutScale = 1.0f);

	void RemoveFromScreen(UUserWidget& Widget);

	/** Lays out, ticks and paints what's on the screen, for a frame that took so many seconds. */
	void Paint(float DeltaTime = FrameTime);

	/** The player looks through a camera that shows so many degrees from left to right. Part Of Screen is how much of it is theirs, such as half in a split screen. */
	void ShowView(float DegreesAcross, const FVector2D& PartOfScreen = FVector2D(1.0, 1.0));

private:
	/** A pawn that hasn't begun play yet. */
	AHudTestPawn& StartSpawning(bool bWithAbilitySystem);

	struct FWidgetOnScreen
	{
		TWeakObjectPtr<UUserWidget> Widget;
		TSharedPtr<SVirtualWindow> Window;
	};

	FAutomationTestBase& Test;
	FTestWorldWrapper Wrapper;

	APlayerController* Player = nullptr;
	AHudTestPlayerState* PlayerState = nullptr;
	TStrongObjectPtr<ULocalPlayer> LocalPlayer;

	/** Only there once the player looks through a camera. */
	TSharedPtr<FViewport> Viewport;
	TStrongObjectPtr<UGameViewportClient> ViewportClient;

	TArray<TStrongObjectPtr<UObject>> Assets;
	TArray<TStrongObjectPtr<UUserWidget>> Widgets;
	TArray<FWidgetOnScreen> Screen;
};

#endif
