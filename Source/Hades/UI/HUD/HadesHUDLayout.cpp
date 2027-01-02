#include "HadesHUDLayout.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Image.h"
#include "Engine/AssetManager.h"
#include "Engine/StreamableManager.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "TimerManager.h"
#include "Widgets/CommonActivatableWidgetContainer.h"

#if WITH_EDITOR
#include "Editor/WidgetCompilerLog.h"
#endif

#include "Hades/HadesGameplayTags.h"
#include "Hades/Inventory/HadesQuickSlotComponent.h"
#include "Hades/Player/HadesPlayerController.h"
#include "Hades/Player/HadesPlayerSettings.h"
#include "Hades/UI/HUD/HadesAmmoCounterWidget.h"

#include "InputAction.h"
#include "Layers/ModularUISubsystem.h"
#include "ModularUICursorSubsystem.h"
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
	if (InventoryScreenClass.IsNull())
	{
		CompileLog.Warning(LOCTEXT("NoInventoryScreenClass", "Inventory Screen Class, in Class Defaults, is empty, so the player can't open the inventory. Set it to the inventory screen, such as W_InventoryScreen."));
	}

	struct FKeyField
	{
		const UInputAction* InputAction;
		FText FieldName;
		FText Opens;
	};
	const FKeyField KeyFields[] =
	{
		{ PauseInputAction, LOCTEXT("PauseField", "Pause Input Action"), LOCTEXT("PauseOpens", "the pause menu") },
		{ InventoryInputAction, LOCTEXT("InventoryField", "Inventory Input Action"), LOCTEXT("InventoryOpens", "the inventory") },
		{ CraftingInputAction, LOCTEXT("CraftingField", "Crafting Input Action"), LOCTEXT("CraftingOpens", "the crafting tab") }
	};
	for (const FKeyField& Field : KeyFields)
	{
		if (!Field.InputAction)
		{
			CompileLog.Warning(FText::Format(LOCTEXT("NoInputAction", "{0}, in Class Defaults, is empty, so no key opens {1}. Set it to the input action that does."), Field.FieldName, Field.Opens));
		}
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

	LoadMenus();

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

	MenusHandle.Reset();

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

void UHadesHUDLayout::NativeOnActivated()
{
	Super::NativeOnActivated();

	// From here on it hears when this changes, but the level can have loaded behind another window. It asks at the world's next tick, as the
	// window of a game that has only just started isn't the active one before.
	GetWorld()->GetTimerManager().SetTimerForNextTick(FTimerDelegate::CreateWeakLambda(this, [this]()
	{
		const UModularUICursorSubsystem* Cursor = UModularUICursorSubsystem::Get(GetOwningLocalPlayer());
		if (IsActivated() && Cursor)
		{
			NativeOnGameWindowActiveChanged(Cursor->IsGameWindowActive());
		}
	}));
}

void UHadesHUDLayout::NativeOnGameWindowActiveChanged(bool bActive)
{
	Super::NativeOnGameWindowActiveChanged(bActive);

	// Every click into the editor takes the keyboard from a game that plays in it.
	if (!bActive && !GetWorld()->IsPlayInEditor())
	{
		OpenPauseMenu();
	}
}

void UHadesHUDLayout::NativeOnGamepadDisconnected()
{
	Super::NativeOnGamepadDisconnected();

	AHadesPlayerController* Player = GetOwningPlayer<AHadesPlayerController>();
	if (OpenPauseMenu() && Player)
	{
		Player->ShowNotice(LOCTEXT("GamepadDisconnected", "The controller is disconnected."));
	}
}

void UHadesHUDLayout::LoadMenus()
{
	TArray<FSoftObjectPath> Menus;
	for (const TSoftClassPtr<UCommonActivatableWidget>& MenuClass : { PauseMenuClass, InventoryScreenClass })
	{
		if (!MenuClass.IsNull())
		{
			Menus.Add(MenuClass.ToSoftObjectPath());
		}
	}
	MenusHandle = Menus.IsEmpty() ? nullptr : UAssetManager::GetStreamableManager().RequestAsyncLoad(Menus);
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
	if (ensure(!PauseMenuClass.IsNull()))
	{
		OpenPauseMenu();
	}
}

bool UHadesHUDLayout::OpenPauseMenu()
{
	UModularUISubsystem* UI = UModularUISubsystem::Get(GetOwningLocalPlayer());
	if (!UI || PauseMenuClass.IsNull() || bPauseMenuOpening || IsMenuOpen())
	{
		return false;
	}

	// Loaded, it's open as this returns. Until then, it can be asked for again, such as when the gamepad goes just after the window did.
	bPauseMenuOpening = true;
	UI->PushStreamedWidgetToLayer(HadesGameplayTags::UI_Layer_Menu, PauseMenuClass, /*bSuspendInput*/ true, /*InitFunc*/ {},
		[WeakThis = TWeakObjectPtr<ThisClass>(this)](UCommonActivatableWidget*)
		{
			if (ThisClass* HUD = WeakThis.Get())
			{
				HUD->bPauseMenuOpening = false;
			}
		});
	return true;
}

bool UHadesHUDLayout::IsMenuOpen() const
{
	// Every layer over the HUD's is for menus. One that's closing isn't open any more, though it still shows while it fades.
	const UModularUISubsystem* UI = UModularUISubsystem::Get(GetOwningLocalPlayer());
	for (const FGameplayTag& LayerTag : { HadesGameplayTags::UI_Layer_GameMenu.GetTag(), HadesGameplayTags::UI_Layer_Menu.GetTag(), HadesGameplayTags::UI_Layer_Modal.GetTag() })
	{
		const UCommonActivatableWidgetContainerBase* Layer = UI ? UI->GetLayer(LayerTag) : nullptr;
		const UCommonActivatableWidget* Menu = Layer ? Layer->GetActiveWidget() : nullptr;
		if (Menu && Menu->IsActivated())
		{
			return true;
		}
	}
	return false;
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
	if (!UI || InventoryScreenClass.IsNull() || IsMenuOpen())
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
