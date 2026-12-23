#include "HudTestWorld.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "AbilitySystemComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/PrimitiveComponent.h"
#include "DummyViewport.h"
#include "Engine/Engine.h"
#include "Engine/HitResult.h"
#include "Engine/World.h"
#include "GameFramework/WorldSettings.h"
#include "Input/HittestGrid.h"
#include "Misc/AutomationTest.h"
#include "Rendering/DrawElements.h"
#include "Styling/WidgetStyle.h"
#include "Types/PaintArgs.h"
#include "UObject/Package.h"
#include "Widgets/Layout/SDPIScaler.h"
#include "Widgets/SVirtualWindow.h"

#include "Actions/ModularWeaponAction.h"
#include "ModularWeaponDefinition.h"
#include "ModularWeaponsLibrary.h"
#include "Parts/ModularWeaponCost.h"
#include "Parts/ModularWeaponTrigger.h"


namespace
{
	constexpr float ScreenWidth = 1920.0f;
	constexpr float ScreenHeight = 1080.0f;

	/** As large as the screen, with nothing in it. */
	class FHudTestViewport : public FDummyViewport
	{
	public:
		FHudTestViewport() : FDummyViewport(nullptr)
		{
			SizeX = FMath::TruncToInt32(ScreenWidth);
			SizeY = FMath::TruncToInt32(ScreenHeight);
		}
	};

	/** Makes each attack of a weapon take a round. */
	UModularWeaponCost_Ammo& AddAmmoCost(UModularWeaponDefinition& Weapon)
	{
		UModularWeaponAction_Attack* Attack = CastChecked<UModularWeaponAction_Attack>(Weapon.Actions[0]);
		UModularWeaponCost_Ammo* Cost = NewObject<UModularWeaponCost_Ammo>(Attack);
		Attack->Costs.Add(Cost);
		return *Cost;
	}
}


FHudTestWorld::FHudTestWorld(FAutomationTestBase& InTest)
	: Test(InTest)
{
	verify(Wrapper.CreateTestWorld(EWorldType::Game) && Wrapper.BeginPlayInTestWorld());

	// Only a player at this computer can have widgets. This one has no viewport, so the controller's tick, which reads input from there, stays off.
	LocalPlayer = TStrongObjectPtr<ULocalPlayer>(NewObject<ULocalPlayer>(GEngine));
	Player = GetWorld().SpawnActor<APlayerController>();
	Player->Player = LocalPlayer.Get();
	LocalPlayer->PlayerController = Player;
	Player->SetActorTickEnabled(false);

	// Without a player state, Unreal would destroy the controller along with its pawn.
	PlayerState = GetWorld().SpawnActor<AHudTestPlayerState>();
	PlayerState->SetOwner(Player);
	Player->PlayerState = PlayerState;
}

FHudTestWorld::~FHudTestWorld()
{
	// The widgets hold on to the world, so they go first.
	Screen.Empty();
	Widgets.Empty();
	Player->Player = nullptr;
	LocalPlayer->PlayerController = nullptr;
	LocalPlayer->ViewportClient = nullptr;
	if (ViewportClient)
	{
		ViewportClient->Viewport = nullptr;
	}

	Wrapper.DestroyTestWorld(true);
	Wrapper.ForwardErrorMessages(&Test);

	FAutomationTestExecutionInfo Results;
	Test.GetExecutionInfo(Results);
	for (const FAutomationExecutionEntry& Entry : Results.GetEntries())
	{
		if (Entry.Event.Type == EAutomationEventType::Warning && Entry.Event.Message.StartsWith(TEXT("LogModular")))
		{
			Test.AddError(FString::Printf(TEXT("A warning this test doesn't expect: %s"), *Entry.Event.Message));
		}
	}
}

UWorld& FHudTestWorld::GetWorld() const
{
	return *Wrapper.GetTestWorld();
}

void FHudTestWorld::RunFrame()
{
	// Timers run once for each number, and a widget can tell by it which hits are of one frame.
	++GFrameCounter;
	Wrapper.TickTestWorld(FrameTime);
}

void FHudTestWorld::Run(float Seconds)
{
	for (int32 Frames = FMath::RoundToInt32(Seconds / FrameTime); Frames > 0; --Frames)
	{
		RunFrame();
	}
}

void FHudTestWorld::SetPaused(bool bPaused)
{
	GetWorld().GetWorldSettings()->SetPauserPlayerState(bPaused ? PlayerState : nullptr);
}

AHudTestPawn& FHudTestWorld::SpawnPawn(TFunctionRef<void(AHudTestPawn&)> SetUp)
{
	AHudTestPawn& Pawn = StartSpawning(true);
	Pawn.AddWeaponComponent();
	SetUp(Pawn);
	Pawn.FinishSpawning(FTransform::Identity);
	return Pawn;
}

AHudTestPawn& FHudTestWorld::SpawnPawnWithoutWeapons()
{
	AHudTestPawn& Pawn = StartSpawning(true);
	Pawn.FinishSpawning(FTransform::Identity);
	return Pawn;
}

void FHudTestWorld::Possess(APawn* Pawn)
{
	if (Pawn)
	{
		Player->Possess(Pawn);
	}
	else
	{
		Player->UnPossess();
	}
}

AHudTestPawn& FHudTestWorld::PossessPawnOfPlayerState()
{
	AHudTestPawn& Pawn = StartSpawning(false);
	Pawn.AddWeaponComponent();
	Pawn.FinishSpawning(FTransform::Identity);
	Possess(&Pawn);

	// A game does this once the pawn has its player state.
	Pawn.AbilitySystem = PlayerState->AbilitySystem;
	Pawn.AbilitySystem->InitAbilityActorInfo(PlayerState, &Pawn);
	Pawn.Weapons->InitializeWithAbilitySystem(Pawn.AbilitySystem);
	return Pawn;
}

AHudTestTarget& FHudTestWorld::SpawnTarget()
{
	return *GetWorld().SpawnActor<AHudTestTarget>();
}

UModularWeaponDefinition* FHudTestWorld::MakeWeapon(const TCHAR* Name, float SpreadDegrees)
{
	const FName UniqueName = MakeUniqueObjectName(GetTransientPackage(), UModularWeaponDefinition::StaticClass(), FName(Name));
	UModularWeaponDefinition* Weapon = NewObject<UModularWeaponDefinition>(GetTransientPackage(), UniqueName);
	Assets.Emplace(Weapon);
	Weapon->Draw.Time = 0.5f;
	Weapon->PutAway.Time = 0.5f;

	UModularWeaponAction_Attack* Attack = NewObject<UModularWeaponAction_Attack>(Weapon);
	Attack->Trigger = NewObject<UModularWeaponTrigger_Press>(Attack);
	Attack->Spread.Angle = SpreadDegrees;
	Weapon->Actions.Add(Attack);
	return Weapon;
}

UModularWeaponDefinition* FHudTestWorld::MakeGun(const TCHAR* Name, int32 MagazineSize, FGameplayTag Ammo)
{
	UModularWeaponDefinition* Gun = MakeWeapon(Name);
	FModularWeaponMagazine& Magazine = Gun->Magazines.AddDefaulted_GetRef();
	Magazine.Rounds = HudTestTags::Rounds;
	Magazine.Size = static_cast<float>(MagazineSize);
	Magazine.Ammo = Ammo;
	AddAmmoCost(*Gun);

	UModularWeaponAction_Reload* Reload = NewObject<UModularWeaponAction_Reload>(Gun);
	Reload->Animation.Time = 0.5f;
	Gun->Actions.Add(Reload);
	return Gun;
}

UModularWeaponDefinition* FHudTestWorld::MakeBow(const TCHAR* Name, FGameplayTag Ammo)
{
	UModularWeaponDefinition* Bow = MakeWeapon(Name);
	UModularWeaponCost_Ammo& Cost = AddAmmoCost(*Bow);
	Cost.From = EModularAmmoSource::SpareAmmo;
	Cost.Ammo = Ammo;
	return Bow;
}

void FHudTestWorld::LandHit(UModularWeapon* Weapon, AActor& HitActor, UPrimitiveComponent* Part, float Amount, EModularHitType CountsAs, bool bUseHitZones)
{
	FHitResult HitResult(&HitActor, Part, HitActor.GetActorLocation(), FVector::UpVector);
	HitResult.bBlockingHit = true;

	FModularWeaponHitEffect HitEffect;
	HitEffect.Amount = Amount;
	HitEffect.CountsAs = CountsAs;
	HitEffect.Who = EModularHitWho::Anyone;
	HitEffect.bUseHitZones = bUseHitZones;

	UModularWeaponsLibrary::ApplyWeaponHits(Weapon, { HitResult }, { HitEffect });
}

void FHudTestWorld::AddToScreen(UUserWidget& Widget, float LayoutScale)
{
	FWidgetOnScreen& OnScreen = Screen.AddDefaulted_GetRef();
	OnScreen.Widget = &Widget;
	OnScreen.Window = SNew(SVirtualWindow).Size(FVector2D(ScreenWidth, ScreenHeight));
	OnScreen.Window->SetContent(
		SNew(SDPIScaler)
		.DPIScale(LayoutScale)
		[
			Widget.TakeWidget()
		]);
}

void FHudTestWorld::RemoveFromScreen(UUserWidget& Widget)
{
	Screen.RemoveAll([&Widget](const FWidgetOnScreen& OnScreen) { return OnScreen.Widget == &Widget; });
}

void FHudTestWorld::Paint(float DeltaTime)
{
	++UHudTestPart::ScreenPaints;
	const FVector2D ScreenSize(ScreenWidth, ScreenHeight);
	for (const FWidgetOnScreen& OnScreen : Screen)
	{
		// In the order Unreal does it for a window that it paints into a texture. Each widget ticks as it's painted, before what's in it is laid out.
		OnScreen.Window->SlatePrepass(1.0f);

		FHittestGrid HittestGrid;
		HittestGrid.SetHittestArea(FVector2D::ZeroVector, ScreenSize);
		const FPaintArgs PaintArgs(nullptr, HittestGrid, FVector2D::ZeroVector, FPlatformTime::Seconds(), DeltaTime);
		FSlateWindowElementList Elements(OnScreen.Window);
		OnScreen.Window->Paint(PaintArgs, FGeometry::MakeRoot(ScreenSize, FSlateLayoutTransform(1.0f)), FSlateRect(0.0f, 0.0f, ScreenWidth, ScreenHeight), Elements, 0,
			FWidgetStyle(), true);
	}
}

void FHudTestWorld::ShowView(float DegreesAcross, const FVector2D& PartOfScreen)
{
	if (!ViewportClient)
	{
		Viewport = MakeShared<FHudTestViewport>();
		ViewportClient = TStrongObjectPtr<UGameViewportClient>(NewObject<UGameViewportClient>(GEngine));
		ViewportClient->Viewport = Viewport.Get();
		LocalPlayer->ViewportClient = ViewportClient.Get();
	}
	LocalPlayer->Size = PartOfScreen;
	LocalPlayer->AspectRatioAxisConstraint = AspectRatio_MaintainXFOV;
	Player->PlayerCameraManager->SetFOV(DegreesAcross);
}

AHudTestPawn& FHudTestWorld::StartSpawning(bool bWithAbilitySystem)
{
	AHudTestPawn* Pawn = GetWorld().SpawnActorDeferred<AHudTestPawn>(AHudTestPawn::StaticClass(), FTransform::Identity);
	if (bWithAbilitySystem)
	{
		Pawn->AbilitySystem = NewObject<UAbilitySystemComponent>(Pawn, TEXT("AbilitySystem"));
		Pawn->AbilitySystem->RegisterComponent();
	}
	return *Pawn;
}

#endif
