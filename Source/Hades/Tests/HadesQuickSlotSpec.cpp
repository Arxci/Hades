#include "Hades/UI/Inventory/HadesQuickSlotWidget.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Blueprint/WidgetTree.h"
#include "Misc/AutomationTest.h"
#include "UObject/StrongObjectPtr.h"
#include "UObject/UnrealType.h"

#include "Hades/Inventory/HadesQuickSlotComponent.h"
#include "Hades/Tests/HadesTestHero.h"
#include "Hades/Tests/HadesTestPlayer.h"

#include "InventorySubsystem.h"
#include "Widgets/InventoryShortcutMenuWidget.h"

BEGIN_DEFINE_SPEC(FHadesQuickSlotSpec, "Hades.QuickSlots", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
	TUniquePtr<THadesTestPlayer<APlayerController>> Player;
	TUniquePtr<FHadesTestHero> Hero;
	UHadesQuickSlotComponent* QuickSlots = nullptr;

	TStrongObjectPtr<UUserWidget> Shown;
	TSharedPtr<SWidget> Screen;

	/** What shows the first quick slot. It's only meant for a Blueprint to be made of it, so it's abstract. */
	static UHadesQuickSlotWidget* MakeRow(UObject& Outer)
	{
		FScopedAllowAbstractClassAllocation AllowAbstract;
		return NewObject<UHadesQuickSlotWidget>(&Outer);
	}

	void Show(UUserWidget& Widget)
	{
		Shown.Reset(&Widget);
		Widget.SetPlayerContext(FLocalPlayerContext(Player->Controller));
		Widget.Initialize();
		Screen = Widget.TakeWidget();
	}

	/** Puts a weapon into the hero's bag, which takes the first free quick slot. */
	FInventoryItemHandle GiveWeapon() { return Hero->Give(*Hero->MakeItem(HadesGameplayTags::Equipment_Slot_Hand_Right)); }
END_DEFINE_SPEC(FHadesQuickSlotSpec)

void FHadesQuickSlotSpec::Define()
{
	BeforeEach([this]()
	{
		Player = MakeUnique<THadesTestPlayer<APlayerController>>(*this);
		Hero = MakeUnique<FHadesTestHero>(*this, *Player->Controller);
		QuickSlots = NewObject<UHadesQuickSlotComponent>(Hero->Character);
		QuickSlots->RegisterComponent();
	});

	AfterEach([this]()
	{
		// The widgets hold on to the world, so they go first.
		Screen.Reset();
		Shown.Reset();
		QuickSlots = nullptr;
		Hero.Reset();
		Player.Reset();
	});

	It("has a row on the HUD while there's a weapon on it, lit while the weapon is in hand", [this]()
	{
		UHadesQuickSlotWidget* Row = MakeRow(Player->GetWorld());
		Show(*Row);
		TestFalse(TEXT("It's there while the slot is empty"), Row->IsVisible());

		const FInventoryItemHandle Weapon = GiveWeapon();
		TestTrue(TEXT("It's there with a weapon on the slot"), Row->IsVisible());
		TestFalse(TEXT("It's lit before the weapon is drawn"), Row->IsHighlighted());
		Hero->Equip(Weapon, HadesGameplayTags::Equipment_Slot_Hand_Right);
		TestTrue(TEXT("It's lit while the weapon is in hand"), Row->IsHighlighted());

		UInventorySubsystem::Get(&Player->GetWorld())->RemoveItem(Weapon);
		TestFalse(TEXT("It's there once the weapon is gone"), Row->IsVisible());
		TestFalse(TEXT("It's lit once the weapon is gone"), Row->IsHighlighted());
	});

	It("always has a row in the quick slot menu, which the menu lights, not the weapon in hand", [this]()
	{
		UInventoryShortcutMenuEntry* Entry = nullptr;
		{
			FScopedAllowAbstractClassAllocation AllowAbstract;
			Entry = NewObject<UInventoryShortcutMenuEntry>(&Player->GetWorld());
		}
		Entry->WidgetTree = NewObject<UWidgetTree>(Entry);
		UHadesQuickSlotWidget* Row = MakeRow(*Entry->WidgetTree);
		Entry->WidgetTree->RootWidget = Row;
		FindFProperty<FObjectProperty>(Entry->GetClass(), TEXT("ShortcutWidget"))->SetObjectPropertyValue_InContainer(Entry, Row);
		Show(*Entry);
		Entry->SetShortcutSlot(QuickSlots, 0);
		TestTrue(TEXT("It's there while the slot is empty"), Row->IsVisible());

		Hero->Equip(GiveWeapon(), HadesGameplayTags::Equipment_Slot_Hand_Right);
		Entry->SetShortcutSlot(QuickSlots, 0);
		TestTrue(TEXT("It's there with a weapon on the slot"), Row->IsVisible());
		TestFalse(TEXT("It's lit for the weapon in hand"), Row->IsHighlighted());
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS
