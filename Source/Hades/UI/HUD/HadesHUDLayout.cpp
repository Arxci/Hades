#include "HadesHUDLayout.h"

#include "Blueprint/WidgetTree.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"

#if WITH_EDITOR
#include "Editor/WidgetCompilerLog.h"
#endif

#include "Hades/HadesGameplayTags.h"
#include "Hades/Inventory/HadesQuickSlotComponent.h"
#include "Hades/Player/HadesPlayerSettings.h"

#include "InputAction.h"
#include "Layers/ModularUISubsystem.h"
#include "ModularUIPauseSubsystem.h"
#include "Widgets/InventoryScreenWidget.h"

#define LOCTEXT_NAMESPACE "HadesHUDLayout"

namespace
{
	/** A fade alone, at one pace: coming in, from From of the widget's full opacity, and going out, to nothing. */
	FModularUITransition MakeQuickSlotFade(float From, float Seconds)
	{
		FModularUITransition Fade;
		Fade.Duration = Seconds;
		Fade.Easing = EEasingFunc::Linear;
		Fade.bFade = true;
		Fade.FadeFrom = From;
		Fade.bSlide = false;
		Fade.bScale = false;
		return Fade;
	}
}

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

	UWidget* Group = BlueprintWidgetTree.FindWidget(GET_MEMBER_NAME_CHECKED(UHadesHUDLayout, QuickSlotGroup));
	if (!Group)
	{
		CompileLog.Warning(LOCTEXT("NoQuickSlotGroup", "The designer has no widget named QuickSlotGroup, so the HUD can't hide the quick slots during play, or show them when a quick slot's key is pressed: they stay as they're laid out. Name the panel that holds the quick slots QuickSlotGroup."));
	}
	else if (Group->GetRenderOpacity() <= 0.0f)
	{
		CompileLog.Warning(LOCTEXT("QuickSlotGroupUnseen", "QuickSlotGroup's Render Opacity is 0, so the quick slots never show: the HUD fades them up to the Render Opacity they have in the designer. Set it to 1, and leave hiding them to the HUD."));
	}
}
#endif

void UHadesHUDLayout::NativeOnInitialized()
{
	Super::NativeOnInitialized();

	RegisterInputAction(PauseInputAction, /*bDisplayInActionBar*/ false, FSimpleDelegate::CreateUObject(this, &ThisClass::HandlePauseAction));
	RegisterInputAction(InventoryInputAction, /*bDisplayInActionBar*/ false, FSimpleDelegate::CreateUObject(this, &ThisClass::HandleInventoryAction));
	RegisterInputAction(CraftingInputAction, /*bDisplayInActionBar*/ false, FSimpleDelegate::CreateUObject(this, &ThisClass::HandleCraftingAction));

	// As they're laid out in the designer is how the quick slots look shown. They start hidden, and never take the pointer.
	if (QuickSlotGroup)
	{
		QuickSlotGroup->SetVisibility(ESlateVisibility::HitTestInvisible);
		QuickSlotOpacity = QuickSlotGroup->GetRenderOpacity();
		QuickSlotPlayer.Init(QuickSlotGroup, nullptr);
		QuickSlotPlayer.PlayOut(MakeQuickSlotFade(0.0f, 0.0f));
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
		Settings->OnAlwaysShowQuickSlotsChanged.RemoveAll(this);
		Settings->OnAlwaysShowQuickSlotsChanged.AddUObject(this, &ThisClass::HandleAlwaysShowQuickSlotsChanged);
		bAlwaysShowQuickSlots = Settings->GetAlwaysShowQuickSlots();
	}

	// From the core ticker, which runs whether or not the HUD is drawn, and while the game is paused.
	FTSTicker::GetCoreTicker().RemoveTicker(QuickSlotTickHandle);
	QuickSlotTickHandle = FTSTicker::FDelegateHandle();
	if (QuickSlotGroup)
	{
		QuickSlotTickHandle = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateWeakLambda(this, [this](float DeltaTime)
		{
			return TickQuickSlots(DeltaTime);
		}));
	}
}

void UHadesHUDLayout::NativeDestruct()
{
	FTSTicker::GetCoreTicker().RemoveTicker(QuickSlotTickHandle);
	QuickSlotTickHandle = FTSTicker::FDelegateHandle();

	if (UHadesPlayerSettings* Settings = UHadesPlayerSettings::Get(GetOwningLocalPlayer()))
	{
		Settings->OnAlwaysShowQuickSlotsChanged.RemoveAll(this);
	}

	if (APlayerController* Player = GetOwningPlayer())
	{
		Player->OnPossessedPawnChanged.RemoveDynamic(this, &ThisClass::HandlePawnChanged);
	}
	HandlePawnChanged(nullptr, nullptr);

	Super::NativeDestruct();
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

	// What these slots show is noted afresh, from the ticker, once the pawn has begun play.
	bQuickSlotsNoted = false;
}

void UHadesHUDLayout::ShowQuickSlots()
{
	// Only asked for here. The ticker fades them in, and waits while the game is paused.
	bQuickSlotsWanted = true;
	QuickSlotStayLeft = QuickSlotStayTime;
}

void UHadesHUDLayout::HandleQuickSlotActivated(int32 SlotIndex, FInventoryItemHandle Item)
{
	// Any slot's key shows them, an empty slot's included.
	ShowQuickSlots();
}

void UHadesHUDLayout::HandleQuickSlotsChanged()
{
	// The component also reports changes the slots don't show, so only a change in what was noted counts. Before the first note, nothing
	// does: weapons carried into a level take their slots as it begins.
	if (bQuickSlotsNoted && NoteQuickSlots() && bShowQuickSlotsOnChange)
	{
		ShowQuickSlots();
	}
}

void UHadesHUDLayout::HandleAlwaysShowQuickSlotsChanged(bool bAlwaysShow)
{
	bAlwaysShowQuickSlots = bAlwaysShow;

	// Turned off, they stay for the stay time once more and then go, rather than vanishing at once.
	if (!bAlwaysShow)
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

bool UHadesHUDLayout::TickQuickSlots(float DeltaTime)
{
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

	// Paused, the HUD is hidden, so the fade and the stay time wait until play carries on.
	const UModularUIPauseSubsystem* Pause = UModularUIPauseSubsystem::Get(this);
	const UWorld* World = GetWorld();
	if ((Pause && Pause->IsPauseRequested()) || (World && World->IsPaused()))
	{
		return true;
	}

	const bool bWantIn = bAlwaysShowQuickSlots || bQuickSlotsWanted;
	if (bWantIn != bQuickSlotsIn)
	{
		bQuickSlotsIn = bWantIn;
		FadeQuickSlots(bWantIn);
	}

	// The stay time counts down once they have faded in, and they go when it runs out.
	const bool bFading = QuickSlotPlayer.Advance(DeltaTime);
	if (bQuickSlotsWanted && !bFading && !bAlwaysShowQuickSlots)
	{
		QuickSlotStayLeft -= DeltaTime;
		bQuickSlotsWanted = QuickSlotStayLeft > 0.0f;
	}
	return true;
}

void UHadesHUDLayout::FadeQuickSlots(bool bIn)
{
	if (!bIn)
	{
		// From however they look now, to nothing.
		QuickSlotPlayer.PlayOut(MakeQuickSlotFade(0.0f, QuickSlotFadeTime));
		return;
	}

	// The transition player always comes in from hidden. So it's told to come in from however shown they still are, in what's left of the
	// fade time: asked for while they fade out, they turn round where they are, and never blink.
	const float Opacity = QuickSlotGroup ? QuickSlotGroup->GetRenderOpacity() : 0.0f;
	const float Shown = QuickSlotOpacity > 0.0f ? FMath::Clamp(Opacity / QuickSlotOpacity, 0.0f, 1.0f) : 0.0f;
	QuickSlotPlayer.PlayIn(MakeQuickSlotFade(Shown, QuickSlotFadeTime * (1.0f - Shown)));
}

void UHadesHUDLayout::HandlePauseAction()
{
	UModularUISubsystem* UI = UModularUISubsystem::Get(GetOwningLocalPlayer());
	if (UI && ensure(!EscapeMenuClass.IsNull()))
	{
		UI->K2_PushStreamedWidgetToLayer(HadesGameplayTags::UI_Layer_Menu, EscapeMenuClass);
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
