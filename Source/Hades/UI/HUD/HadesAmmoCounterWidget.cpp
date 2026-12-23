#include "HadesAmmoCounterWidget.h"

#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "Blueprint/WidgetTree.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"

#if WITH_EDITOR
#include "Editor/WidgetCompilerLog.h"
#endif

#include "Hades/HadesGameplayTags.h"
#include "Hades/Inventory/HadesInventoryComponent.h"
#include "Hades/Player/HadesPlayerSettings.h"

#include "Equipment/InventoryEquipmentComponent.h"
#include "ModularUIPauseSubsystem.h"
#include "ModularWeaponsTags.h"

#define LOCTEXT_NAMESPACE "HadesAmmoCounterWidget"

namespace
{
	/** A fade alone, at one pace: coming in, from From of the counter's full opacity, and going out, to nothing. */
	FModularUITransition MakeAmmoCounterFade(float From, float Seconds)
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

	// As it looks in the designer is how the counter looks shown. It starts hidden, and never takes the pointer.
	SetVisibility(ESlateVisibility::HitTestInvisible);
	CounterOpacity = GetRenderOpacity();
	CounterPlayer.Init(this, nullptr);
	CounterPlayer.PlayOut(MakeAmmoCounterFade(0.0f, 0.0f));
}

void UHadesAmmoCounterWidget::NativeConstruct()
{
	Super::NativeConstruct();

	if (UHadesPlayerSettings* Settings = UHadesPlayerSettings::Get(GetOwningLocalPlayer()))
	{
		Settings->OnAlwaysShowAmmoCounterChanged.RemoveAll(this);
		Settings->OnAlwaysShowAmmoCounterChanged.AddUObject(this, &ThisClass::HandleAlwaysShowChanged);
		bAlwaysShowCounter = Settings->GetAlwaysShowAmmoCounter();
	}

	// From the core ticker, which runs whether or not the HUD is drawn, and while the game is paused.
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
		Settings->OnAlwaysShowAmmoCounterChanged.RemoveAll(this);
	}

	Super::NativeDestruct();
}

void UHadesAmmoCounterWidget::ShowCounter()
{
	// Only asked for here. The ticker fades it in, and waits while the game is paused.
	bCounterWanted = true;
	CounterStayLeft = StayTime;
}

void UHadesAmmoCounterWidget::SetKeepShown(bool bKeep)
{
	if (bKeepShown == bKeep)
	{
		return;
	}
	bKeepShown = bKeep;

	// Turned off, it stays for the stay time once more and then goes, rather than vanishing at once.
	if (!bKeep)
	{
		ShowCounter();
	}
}

void UHadesAmmoCounterWidget::HandleAlwaysShowChanged(bool bAlwaysShow)
{
	bAlwaysShowCounter = bAlwaysShow;

	// Turned off, it stays for the stay time once more and then goes, rather than vanishing at once.
	if (!bAlwaysShow)
	{
		ShowCounter();
	}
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
	}

	// The inventory reports every change, so only a change in what was noted counts, and only a gun has rounds to show. Before the first note,
	// nothing does: a gun carried into a level is in hand as the level begins.
	if (bGunNoted && NoteGun() && NotedGun.IsSet())
	{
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

	// The aim ends, so it stays for the stay time once more and then goes, rather than vanishing at once.
	if (!bAiming)
	{
		ShowCounter();
	}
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
		}
	}

	// Paused, the HUD is hidden, so the fade and the stay time wait until play carries on.
	const UModularUIPauseSubsystem* Pause = UModularUIPauseSubsystem::Get(this);
	const UWorld* World = GetWorld();
	if ((Pause && Pause->IsPauseRequested()) || (World && World->IsPaused()))
	{
		return true;
	}

	// Only a gun in hand has rounds to count.
	NoteAim();
	const bool bWantIn = NotedGun.IsSet() && (bAlwaysShowCounter || bKeepShown || bAiming || bCounterWanted);
	if (bWantIn != bCounterIn)
	{
		bCounterIn = bWantIn;
		FadeCounter(bWantIn);
	}
	else if (!bCounterIn && !NotedGun.IsSet())
	{
		// The gun went while the counter was fading out. Its numbers are gone already, so the rest of it goes at once too.
		CounterPlayer.Finish();
	}

	// The stay time counts down once the counter has faded in, and it goes when that runs out.
	const bool bFading = CounterPlayer.Advance(DeltaTime);
	if (bCounterWanted && !bFading && !bKeepShown && !bAiming && !bAlwaysShowCounter)
	{
		CounterStayLeft -= DeltaTime;
		bCounterWanted = CounterStayLeft > 0.0f;
	}
	return true;
}

void UHadesAmmoCounterWidget::FadeCounter(bool bIn)
{
	if (!bIn)
	{
		// From however it looks now, to nothing. With no gun in hand its numbers are gone already, so the rest of it goes at once too.
		CounterPlayer.PlayOut(MakeAmmoCounterFade(0.0f, NotedGun.IsSet() ? FadeTime : 0.0f));
		return;
	}

	// The transition player always comes in from hidden. So it's told to come in from however shown the counter still is, in what's left of
	// the fade time: asked for while it fades out, it turns round where it is, and never blinks.
	const float Shown = CounterOpacity > 0.0f ? FMath::Clamp(GetRenderOpacity() / CounterOpacity, 0.0f, 1.0f) : 0.0f;
	CounterPlayer.PlayIn(MakeAmmoCounterFade(Shown, FadeTime * (1.0f - Shown)));
}

#undef LOCTEXT_NAMESPACE
