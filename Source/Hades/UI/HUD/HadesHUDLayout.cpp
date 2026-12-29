#include "HadesHUDLayout.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Image.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"

#if WITH_EDITOR
#include "Editor/WidgetCompilerLog.h"
#endif

#include "Hades/HadesGameplayTags.h"
#include "Hades/Inventory/HadesQuickSlotComponent.h"
#include "Hades/Player/HadesPlayerSettings.h"
#include "Hades/UI/HUD/HadesAmmoCounterWidget.h"

#include "InputAction.h"
#include "Layers/ModularUISubsystem.h"
#include "Widgets/InventoryScreenWidget.h"
#include "Widgets/ModularAutoHideBox.h"

#define LOCTEXT_NAMESPACE "HadesHUDLayout"

UHadesHUDLayout::UHadesHUDLayout(const FObjectInitializer& ObjectInitializer) : Super(ObjectInitializer)
{
	InputConfig = EModularUIInputMode::GameAndMenu;
}

#if WITH_EDITOR
void UHadesHUDLayout::ValidateCompiledWidgetTree(const UWidgetTree& BlueprintWidgetTree, IWidgetCompilerLog& CompileLog) const
{
	Super::ValidateCompiledWidgetTree(BlueprintWidgetTree, CompileLog);

	// Only where the Blueprint has a designer of its own.
	if (!BlueprintWidgetTree.RootWidget)
	{
		return;
	}

	if (!BlueprintWidgetTree.FindWidget(GET_MEMBER_NAME_CHECKED(UHadesHUDLayout, QuickSlotBox)))
	{
		CompileLog.Warning(LOCTEXT("NoQuickSlotBox", "The designer has no Modular Auto Hide Box named QuickSlotBox, so the quick slots never hide, whatever the player's Quick Slots setting says. Put the quick slots into one."));
	}
	if (!BlueprintWidgetTree.FindWidget(GET_MEMBER_NAME_CHECKED(UHadesHUDLayout, AmmoCounterBox)))
	{
		CompileLog.Warning(LOCTEXT("NoAmmoCounterBox", "The designer has no Modular Auto Hide Box named AmmoCounterBox, so the ammo counter never hides, whatever the player's Ammo Counter setting says. Put the ammo counter into one."));
	}
	if (!BlueprintWidgetTree.FindWidget(GET_MEMBER_NAME_CHECKED(UHadesHUDLayout, AmmoCounter)))
	{
		CompileLog.Warning(LOCTEXT("NoAmmoCounter", "The designer has no Hades Ammo Counter Widget named AmmoCounter, so AmmoCounterBox never shows what's inside it. Put one into it, and name it AmmoCounter."));
	}
	if (!BlueprintWidgetTree.FindWidget(GET_MEMBER_NAME_CHECKED(UHadesHUDLayout, CenterDot)))
	{
		CompileLog.Warning(LOCTEXT("NoCenterDot", "The designer has no Image named CenterDot, so a player whose Center Dot setting is Always has no dot at all. Put one into the middle of the screen."));
	}
	if (PauseMenuClass.IsNull())
	{
		CompileLog.Warning(LOCTEXT("NoPauseMenuClass", "Pause Menu Class, in Class Defaults, is empty, so the player can't pause the game. Set it to the pause menu, such as W_PauseMenu."));
	}
}
#endif

void UHadesHUDLayout::NativeOnInitialized()
{
	Super::NativeOnInitialized();

	RegisterInputAction(PauseInputAction, /*bDisplayInActionBar*/ false, FSimpleDelegate::CreateUObject(this, &ThisClass::HandlePauseAction));
	RegisterInputAction(InventoryInputAction, /*bDisplayInActionBar*/ false, FSimpleDelegate::CreateUObject(this, &ThisClass::HandleInventoryAction));
	RegisterInputAction(CraftingInputAction, /*bDisplayInActionBar*/ false, FSimpleDelegate::CreateUObject(this, &ThisClass::HandleCraftingAction));

	// The quick slots never take the pointer.
	if (QuickSlotBox)
	{
		QuickSlotBox->SetVisibility(ESlateVisibility::HitTestInvisible);
	}
	if (AmmoCounter)
	{
		AmmoCounter->SetBox(AmmoCounterBox);
	}
	if (CenterDot)
	{
		CenterDotColor = CenterDot->GetColorAndOpacity();
	}
}

void UHadesHUDLayout::NativeConstruct()
{
	Super::NativeConstruct();

	if (APlayerController* Player = GetOwningPlayer())
	{
		Player->OnPossessedPawnChanged.AddUniqueDynamic(this, &ThisClass::HandlePawnChanged);
	}
	HandlePawnChanged(nullptr, GetOwningPlayerPawn());

	if (UHadesPlayerSettings* Settings = UHadesPlayerSettings::Get(GetOwningLocalPlayer()))
	{
		Settings->OnChanged.RemoveAll(this);
		Settings->OnChanged.AddUObject(this, &ThisClass::FollowSettings);
	}
	FollowSettings();
}

void UHadesHUDLayout::NativeDestruct()
{
	if (UHadesPlayerSettings* Settings = UHadesPlayerSettings::Get(GetOwningLocalPlayer()))
	{
		Settings->OnChanged.RemoveAll(this);
	}

	if (APlayerController* Player = GetOwningPlayer())
	{
		Player->OnPossessedPawnChanged.RemoveDynamic(this, &ThisClass::HandlePawnChanged);
	}
	HandlePawnChanged(nullptr, nullptr);

	Super::NativeDestruct();
}

void UHadesHUDLayout::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);

	// First noted once the pawn has begun play: by the next frame its weapons have taken their slots, so they don't count as a change.
	if (!bQuickSlotsNoted)
	{
		const UHadesQuickSlotComponent* Current = QuickSlots.Get();
		const AActor* SlotOwner = Current ? Current->GetOwner() : nullptr;
		if (SlotOwner && SlotOwner->HasActorBegunPlay())
		{
			NoteQuickSlots();
			bQuickSlotsNoted = true;
		}
	}
}

void UHadesHUDLayout::HandlePawnChanged(APawn* OldPawn, APawn* NewPawn)
{
	if (UHadesQuickSlotComponent* Previous = QuickSlots.Get())
	{
		Previous->OnShortcutActivated.RemoveDynamic(this, &ThisClass::HandleQuickSlotActivated);
		Previous->OnShortcutsChanged.RemoveDynamic(this, &ThisClass::HandleQuickSlotsChanged);
	}

	QuickSlots = NewPawn ? NewPawn->FindComponentByClass<UHadesQuickSlotComponent>() : nullptr;
	if (UHadesQuickSlotComponent* Current = QuickSlots.Get())
	{
		Current->OnShortcutActivated.AddUniqueDynamic(this, &ThisClass::HandleQuickSlotActivated);
		Current->OnShortcutsChanged.AddUniqueDynamic(this, &ThisClass::HandleQuickSlotsChanged);
	}

	// What these slots show is noted afresh, as the HUD ticks, once the pawn has begun play.
	bQuickSlotsNoted = false;
	UpdateQuickSlotBox();
}

void UHadesHUDLayout::ShowQuickSlots()
{
	const UHadesPlayerSettings* Settings = UHadesPlayerSettings::Get(GetOwningLocalPlayer());
	const bool bOff = Settings && Settings->GetQuickSlots() == EHadesHUDVisibility::Off;
	if (QuickSlotBox && !bOff && HasQuickSlotItem())
	{
		QuickSlotBox->Show();
	}
}

bool UHadesHUDLayout::HasQuickSlotItem() const
{
	const UHadesQuickSlotComponent* Current = QuickSlots.Get();
	return Current && Current->GetSlotItems().ContainsByPredicate([](const FInventoryItemHandle& Item) { return Item.IsSet(); });
}

void UHadesHUDLayout::UpdateQuickSlotBox()
{
	const UHadesPlayerSettings* Settings = UHadesPlayerSettings::Get(GetOwningLocalPlayer());
	if (!QuickSlotBox || !Settings)
	{
		return;
	}

	if (Settings->GetQuickSlots() == EHadesHUDVisibility::Off || !HasQuickSlotItem())
	{
		QuickSlotBox->Hide(/*bAtOnce*/ true);
	}
	else
	{
		QuickSlotBox->SetKeepShown(Settings->GetQuickSlots() == EHadesHUDVisibility::Always);
	}
}

void UHadesHUDLayout::FollowSettings()
{
	const UHadesPlayerSettings* Settings = UHadesPlayerSettings::Get(GetOwningLocalPlayer());
	if (!Settings)
	{
		return;
	}

	UpdateQuickSlotBox();

	if (CenterDot)
	{
		CenterDot->SetVisibility(Settings->GetCenterDot() == EHadesCenterDot::Always ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
		CenterDot->SetColorAndOpacity(UHadesPlayerSettings::FindCrosshairColor(Settings->GetCrosshairColor()) * CenterDotColor);
		CenterDot->SetRenderScale(FVector2D(Settings->GetCrosshairSize()));
	}
}

void UHadesHUDLayout::HandleQuickSlotActivated(int32 SlotIndex, FInventoryItemHandle Item)
{
	// Any slot's key shows them, an empty slot's included.
	ShowQuickSlots();
}

void UHadesHUDLayout::HandleQuickSlotsChanged()
{
	UpdateQuickSlotBox();

	// The component also reports changes the slots don't show, so only a change in what was noted counts. Before the first note, nothing
	// does: weapons carried into a level take their slots as it begins.
	if (bQuickSlotsNoted && NoteQuickSlots() && bShowQuickSlotsOnChange)
	{
		ShowQuickSlots();
	}
}

bool UHadesHUDLayout::NoteQuickSlots()
{
	const UHadesQuickSlotComponent* Current = QuickSlots.Get();
	TArray<FInventoryItemHandle> SlotItems = Current ? Current->GetSlotItems() : TArray<FInventoryItemHandle>();
	const int32 SlotInHand = Current ? Current->GetSlotInHand() : INDEX_NONE;

	const bool bChanged = SlotItems != NotedSlotItems || SlotInHand != NotedSlotInHand;
	NotedSlotItems = MoveTemp(SlotItems);
	NotedSlotInHand = SlotInHand;
	return bChanged;
}

void UHadesHUDLayout::HandlePauseAction()
{
	UModularUISubsystem* UI = UModularUISubsystem::Get(GetOwningLocalPlayer());
	if (UI && ensure(!PauseMenuClass.IsNull()))
	{
		UI->K2_PushStreamedWidgetToLayer(HadesGameplayTags::UI_Layer_Menu, PauseMenuClass);
	}
}

void UHadesHUDLayout::HandleInventoryAction()
{
	OpenInventory(NAME_None);
}

void UHadesHUDLayout::HandleCraftingAction()
{
	OpenInventory(CraftingTab);
}

void UHadesHUDLayout::OpenInventory(FName TabId)
{
	UModularUISubsystem* UI = UModularUISubsystem::Get(GetOwningLocalPlayer());
	if (!UI || InventoryScreenClass.IsNull())
	{
		return;
	}

	// Told its tab as it's pushed, before it shows, so it opens there rather than switching to it once open.
	UI->PushStreamedWidgetToLayer(HadesGameplayTags::UI_Layer_GameMenu, InventoryScreenClass, /*bSuspendInput*/ true, [TabId](UCommonActivatableWidget& Widget)
	{
		UInventoryScreenWidget* Screen = Cast<UInventoryScreenWidget>(&Widget);
		if (Screen && !TabId.IsNone())
		{
			Screen->SetStartTab(TabId);
		}
	});
}

#undef LOCTEXT_NAMESPACE
