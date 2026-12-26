#include "Hades/UI/HUD/HadesHUDLayout.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Blueprint/WidgetTree.h"
#include "Components/Image.h"
#include "Components/Overlay.h"
#include "Engine/Engine.h"
#include "Engine/LocalPlayer.h"
#include "GameFramework/PlayerController.h"
#include "Misc/AutomationTest.h"
#include "Tests/AutomationCommon.h"
#include "UObject/StrongObjectPtr.h"
#include "UObject/UnrealType.h"

#include "Hades/Player/HadesPlayerSettings.h"
#include "Hades/Player/HadesPlayerSettingsSubsystem.h"
#include "Hades/UI/HUD/HadesAmmoCounterWidget.h"
#include "Hades/UI/HUD/HadesCrosshairWidget.h"

#include "Widgets/ModularAutoHideBox.h"

BEGIN_DEFINE_SPEC(FHadesHUDSpec, "Hades.HUD", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
	TUniquePtr<FTestWorldWrapper> World;
	TStrongObjectPtr<ULocalPlayer> LocalPlayer;
	APlayerController* Player = nullptr;

	/** What the HUD goes by. They have nowhere to save to, so these tests never touch the settings of whoever runs them. */
	UHadesPlayerSettings* Settings = nullptr;

	TStrongObjectPtr<UHadesHUDLayout> HUD;
	UModularAutoHideBox* QuickSlotBox = nullptr;
	UModularAutoHideBox* AmmoCounterBox = nullptr;
	UHadesAmmoCounterWidget* AmmoCounter = nullptr;
	UHadesCrosshairWidget* Crosshair = nullptr;
	UImage* CenterDot = nullptr;
	TSharedPtr<SWidget> Screen;

	/** Places a widget, as the designer does: one with the name of a property of the HUD is what the HUD finds there. */
	template<typename WidgetType>
	WidgetType* Place(UPanelWidget& Parent, FName Name)
	{
		// Some of the classes are only meant for a Blueprint to be made of them, so they're abstract.
		FScopedAllowAbstractClassAllocation AllowAbstract;
		WidgetType* Widget = NewObject<WidgetType>(HUD->WidgetTree, Name);
		Parent.AddChild(Widget);
		if (const FObjectProperty* Property = FindFProperty<FObjectProperty>(UHadesHUDLayout::StaticClass(), Name))
		{
			Property->SetObjectPropertyValue_InContainer(HUD.Get(), Widget);
		}
		return Widget;
	}

	void PutOnScreen()
	{
		HUD->Initialize();
		Screen = HUD->TakeWidget();
	}

	/** Whether a box shows what's in it. One that still fades it out does, and it ticks for as long. */
	static bool IsThere(const UModularAutoHideBox& Box)
	{
		return Box.IsShown() || Box.GetCachedWidget()->GetCanTick();
	}

	/** Lets a box that begins to show come in all the way. */
	static void LetComeIn(const UModularAutoHideBox& Box)
	{
		Box.GetCachedWidget()->Tick(FGeometry(), 0.0, 1.0f);
	}
END_DEFINE_SPEC(FHadesHUDSpec)

void FHadesHUDSpec::Define()
{
	BeforeEach([this]()
	{
		World = MakeUnique<FTestWorldWrapper>();
		if (!TestTrue(TEXT("The test has a world"), World->CreateTestWorld(EWorldType::Game) && World->BeginPlayInTestWorld()))
		{
			return;
		}

		LocalPlayer.Reset(NewObject<ULocalPlayer>(GEngine));
		LocalPlayer->PlayerAdded(nullptr, PLATFORMUSERID_NONE);
		Settings = NewObject<UHadesPlayerSettings>(LocalPlayer.Get());
		FindFProperty<FObjectProperty>(UHadesPlayerSettingsSubsystem::StaticClass(), TEXT("Settings"))
			->SetObjectPropertyValue_InContainer(LocalPlayer->GetSubsystem<UHadesPlayerSettingsSubsystem>(), Settings);

		// It has no viewport, so the controller's tick, which reads input from there, stays off.
		Player = World->GetTestWorld()->SpawnActor<APlayerController>();
		Player->SetActorTickEnabled(false);
		Player->Player = LocalPlayer.Get();
		LocalPlayer->PlayerController = Player;

		{
			FScopedAllowAbstractClassAllocation AllowAbstract;
			HUD.Reset(NewObject<UHadesHUDLayout>(World->GetTestWorld()));
		}
		HUD->SetPlayerContext(FLocalPlayerContext(Player));
		HUD->WidgetTree = NewObject<UWidgetTree>(HUD.Get());
		UOverlay* Root = NewObject<UOverlay>(HUD->WidgetTree);
		HUD->WidgetTree->RootWidget = Root;
		QuickSlotBox = Place<UModularAutoHideBox>(*Root, TEXT("QuickSlotBox"));
		AmmoCounterBox = Place<UModularAutoHideBox>(*Root, TEXT("AmmoCounterBox"));
		AmmoCounter = Place<UHadesAmmoCounterWidget>(*AmmoCounterBox, TEXT("AmmoCounter"));
		Crosshair = Place<UHadesCrosshairWidget>(*Root, TEXT("Crosshair"));
		CenterDot = Place<UImage>(*Root, TEXT("CenterDot"));
	});

	AfterEach([this]()
	{
		// The widgets hold on to the world, so they go first.
		Screen.Reset();
		HUD.Reset();
		Player->Player = nullptr;
		LocalPlayer->PlayerController = nullptr;
		LocalPlayer->PlayerRemoved();
		LocalPlayer.Reset();
		World->DestroyTestWorld(true);
		World->ForwardErrorMessages(this);
		World.Reset();
	});

	It("tints the crosshair and the center dot with the player's color", [this]()
	{
		const FLinearColor Placed(0.5f, 0.25f, 1.0f, 0.75f);
		Crosshair->SetColorAndOpacity(Placed);
		CenterDot->SetColorAndOpacity(Placed);
		Settings->SetCrosshairColor(EHadesCrosshairColor::Green);
		PutOnScreen();
		const FLinearColor Green = UHadesPlayerSettings::FindCrosshairColor(EHadesCrosshairColor::Green) * Placed;
		TestEqual(TEXT("The crosshair"), Crosshair->GetColorAndOpacity(), Green);
		TestEqual(TEXT("The center dot"), CenterDot->GetColorAndOpacity(), Green);

		Settings->SetCrosshairColor(EHadesCrosshairColor::Pink);
		const FLinearColor Pink = UHadesPlayerSettings::FindCrosshairColor(EHadesCrosshairColor::Pink) * Placed;
		TestEqual(TEXT("The crosshair once the player picks another"), Crosshair->GetColorAndOpacity(), Pink);
		TestEqual(TEXT("The center dot once the player picks another"), CenterDot->GetColorAndOpacity(), Pink);
	});

	It("has a crosshair and a center dot only for a player who wants them", [this]()
	{
		PutOnScreen();
		TestTrue(TEXT("The crosshair at first"), Crosshair->IsVisible());
		TestFalse(TEXT("The center dot at first"), CenterDot->IsVisible());

		Settings->SetCrosshair(EHadesCrosshair::Off);
		Settings->SetCenterDot(EHadesCenterDot::Always);
		Settings->SetCrosshairSize(1.5f);
		TestFalse(TEXT("The crosshair once it's off"), Crosshair->IsVisible());
		TestTrue(TEXT("The center dot once it's always on"), CenterDot->IsVisible());
		TestEqual(TEXT("How many times its size the dot has"), CenterDot->GetRenderTransform().Scale, FVector2D(1.5));
	});

	It("never shows the quick slots to a player who turned them off", [this]()
	{
		PutOnScreen();
		HUD->ShowQuickSlots();
		LetComeIn(*QuickSlotBox);
		TestTrue(TEXT("They're there for one who didn't"), IsThere(*QuickSlotBox));

		Settings->SetQuickSlots(EHadesHUDVisibility::Off);
		TestFalse(TEXT("They're there right after they were turned off"), IsThere(*QuickSlotBox));
		HUD->ShowQuickSlots();
		TestFalse(TEXT("They're there when something shows them"), IsThere(*QuickSlotBox));

		Settings->SetQuickSlots(EHadesHUDVisibility::Always);
		TestTrue(TEXT("They're there once they're always on"), IsThere(*QuickSlotBox));
	});

	It("takes the ammo counter away at once when no gun is in hand", [this]()
	{
		PutOnScreen();
		AmmoCounterBox->Show();
		LetComeIn(*AmmoCounterBox);
		TestTrue(TEXT("Its box shows"), IsThere(*AmmoCounterBox));

		// It looks at the gun again whenever something about it changes, such as this.
		AmmoCounter->SetKeepShown(true);
		TestFalse(TEXT("Its box shows after the counter looked for a gun"), IsThere(*AmmoCounterBox));

		AmmoCounter->ShowCounter();
		TestFalse(TEXT("Its box shows when something shows the counter"), IsThere(*AmmoCounterBox));
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS
