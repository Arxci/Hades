#include "HadesAmmoCounterWidget.h"

#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "Blueprint/WidgetTree.h"
#include "GameFramework/Actor.h"

#if WITH_EDITOR
#include "Editor/WidgetCompilerLog.h"
#endif

#include "Hades/HadesGameplayTags.h"
#include "Hades/Inventory/HadesInventoryComponent.h"
#include "Hades/Player/HadesPlayerSettings.h"

#include "Equipment/InventoryEquipmentComponent.h"
#include "ModularWeaponsTags.h"
#include "Widgets/ModularAutoHideBox.h"

#define LOCTEXT_NAMESPACE "HadesAmmoCounterWidget"

UHadesAmmoCounterWidget::UHadesAmmoCounterWidget(const FObjectInitializer& ObjectInitializer) : Super(ObjectInitializer)
{
	// Whatever is in hand: the right hand first, then the left, as the inventory component's Get Item In Hand reads them.
	Slots = { FGameplayTag(HadesGameplayTags::Equipment_Slot_Hand_Right), FGameplayTag(HadesGameplayTags::Equipment_Slot_Hand_Left) };
}

#if WITH_EDITOR
void UHadesAmmoCounterWidget::ValidateCompiledWidgetTree(const UWidgetTree& BlueprintWidgetTree, IWidgetCompilerLog& CompileLog) const
{
	Super::ValidateCompiledWidgetTree(BlueprintWidgetTree, CompileLog);

	// Everything placed in the designer. A Blueprint made from another counter's Blueprint has no designer of its own: that one's was checked
	// as it compiled.
	TArray<UWidget*> Placed;
	if (UWidget* Root = BlueprintWidgetTree.RootWidget.Get())
	{
		Placed.Add(Root);
		UWidgetTree::ForWidgetAndChildren(Root, [&Placed](UWidget* Widget)
		{
			Placed.Add(Widget);
		});
	}
	if (Placed.IsEmpty())
	{
		return;
	}

	// The counter's numbers are stat widgets placed in the designer, so without one it shows no number. One placed inside another widget
	// placed here can't be seen from here, so any other user widget in the designer is taken to hold one.
	const bool bMayShowNumber = Placed.ContainsByPredicate([](const UWidget* Widget) { return Widget && Widget->IsA<UUserWidget>(); });
	if (!bMayShowNumber)
	{
		CompileLog.Warning(LOCTEXT("NoStatWidget", "The designer has no Inventory Stat Widget, so the counter shows no number. Place a stat widget whose Stats has a Tag Value stat for Item.Stat.Rounds, for the rounds in the gun, and a Hades Stat Widget whose Stats has a Custom stat for Item.Stat.SpareRounds, for the rounds left to load it with."));
	}
}
#endif

void UHadesAmmoCounterWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();

	// It never takes the pointer.
	SetVisibility(ESlateVisibility::HitTestInvisible);
}

void UHadesAmmoCounterWidget::NativeConstruct()
{
	Super::NativeConstruct();

	if (UHadesPlayerSettings* Settings = UHadesPlayerSettings::Get(GetOwningLocalPlayer()))
	{
		Settings->OnChanged.RemoveAll(this);
		Settings->OnChanged.AddUObject(this, &ThisClass::UpdateBox);
	}
	UpdateBox();

	FTSTicker::GetCoreTicker().RemoveTicker(CounterTickHandle);
	CounterTickHandle = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateWeakLambda(this, [this](float DeltaTime)
	{
		return TickCounter(DeltaTime);
	}));
}

void UHadesAmmoCounterWidget::NativeDestruct()
{
	FTSTicker::GetCoreTicker().RemoveTicker(CounterTickHandle);
	CounterTickHandle = FTSTicker::FDelegateHandle();

	if (UHadesPlayerSettings* Settings = UHadesPlayerSettings::Get(GetOwningLocalPlayer()))
	{
		Settings->OnChanged.RemoveAll(this);
	}

	Super::NativeDestruct();
}

void UHadesAmmoCounterWidget::SetBox(UModularAutoHideBox* NewBox)
{
	Box = NewBox;
	UpdateBox();
}

void UHadesAmmoCounterWidget::ShowCounter()
{
	if (Box && CanShow())
	{
		Box->Show();
	}
}

void UHadesAmmoCounterWidget::SetKeepShown(bool bKeep)
{
	bKeepShown = bKeep;
	UpdateBox();
}

void UHadesAmmoCounterWidget::UpdateBox()
{
	if (Box && CanShow())
	{
		const UHadesPlayerSettings* Settings = UHadesPlayerSettings::Get(GetOwningLocalPlayer());
		const bool bAlways = Settings && Settings->GetAmmoCounter() == EHadesHUDVisibility::Always;
		Box->SetKeepShown(bAlways || bKeepShown || bAiming);
	}
	else if (Box)
	{
		// Without a gun its numbers are gone already, so the rest of it goes at once too.
		Box->Hide(/*bAtOnce*/ true);
	}
}

bool UHadesAmmoCounterWidget::CanShow() const
{
	const UHadesPlayerSettings* Settings = UHadesPlayerSettings::Get(GetOwningLocalPlayer());
	return NotedGun.IsSet() && !(Settings && Settings->GetAmmoCounter() == EHadesHUDVisibility::Off);
}

void UHadesAmmoCounterWidget::NativeOnRefresh(FInventoryItemHandle Item)
{
	Super::NativeOnRefresh(Item);

	// Another pawn's gun is noted afresh, from the ticker, once that pawn has begun play.
	UInventoryEquipmentComponent* Worn = GetEquipmentComponent();
	if (Worn != NotedEquipment.Get())
	{
		NotedEquipment = Worn;
		NotedGun = FInventoryItemHandle();
		bGunNoted = false;
		UpdateBox();
	}

	// The inventory reports every change, so only a change in what was noted counts. Before the first note, nothing does: a gun carried into a
	// level is in hand as the level begins.
	if (bGunNoted && NoteGun())
	{
		UpdateBox();
		ShowCounter();
	}
}

bool UHadesAmmoCounterWidget::ShouldRefreshFor(const FInventoryChangeSet& Changes) const
{
	// The rounds left for the gun are counted from other items, so any change in the inventory may move them.
	return true;
}

bool UHadesAmmoCounterWidget::NoteGun()
{
	// The item in hand as the widget shows it, when it's a gun. Anything else in hand counts as no gun.
	const UInventoryEquipmentComponent* Worn = GetEquipmentComponent();
	const UHadesInventoryComponent* Inventory = Worn ? Cast<UHadesInventoryComponent>(UInventoryComponent::FindInventoryComponent(Worn->GetOwner())) : nullptr;
	const FInventoryItemHandle InHand = GetShownItem();
	const bool bGunInHand = Inventory && Inventory->IsGun(InHand);
	const FInventoryItemHandle Gun = bGunInHand ? InHand : FInventoryItemHandle();
	const int32 Loaded = bGunInHand ? Inventory->GetLoadedRounds(Gun) : 0;
	const int32 Spare = bGunInHand ? Inventory->GetSpareRounds(Gun) : 0;

	const bool bChanged = Gun != NotedGun || Loaded != NotedLoaded || Spare != NotedSpare;
	NotedGun = Gun;
	NotedLoaded = Loaded;
	NotedSpare = Spare;
	return bChanged;
}

void UHadesAmmoCounterWidget::NoteAim()
{
	const UInventoryEquipmentComponent* Worn = GetEquipmentComponent();
	const UAbilitySystemComponent* AbilitySystem = Worn ? UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Worn->GetOwner()) : nullptr;
	const bool bNowAiming = AbilitySystem && AbilitySystem->HasMatchingGameplayTag(ModularWeaponsTags::Weapon_Action_Aim);
	if (bAiming == bNowAiming)
	{
		return;
	}
	bAiming = bNowAiming;
	UpdateBox();
}

bool UHadesAmmoCounterWidget::TickCounter(float DeltaTime)
{
	// First noted once the pawn has begun play: by then a gun it carries into the level is in hand, so that doesn't count as a change.
	if (!bGunNoted)
	{
		const UInventoryEquipmentComponent* Worn = GetEquipmentComponent();
		const AActor* Holder = Worn ? Worn->GetOwner() : nullptr;
		if (Holder && Holder->HasActorBegunPlay())
		{
			NoteGun();
			bGunNoted = true;
			UpdateBox();
		}
	}

	NoteAim();
	return true;
}

#undef LOCTEXT_NAMESPACE
