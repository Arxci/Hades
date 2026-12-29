#include "HadesHintComponent.h"

#include "GameFramework/Controller.h"
#include "GameFramework/Pawn.h"

#include "Hades/Hades.h"
#include "Hades/HadesGameplayTags.h"
#include "Hades/Inventory/HadesHealing.h"
#include "Hades/Inventory/HadesInventoryComponent.h"

#include "Data/InventoryItemDefinition.h"
#include "Hints/ModularHint.h"
#include "InventorySubsystem.h"

UHadesHintComponent::UHadesHintComponent(const FObjectInitializer& ObjectInitializer) : Super(ObjectInitializer)
{
	NoHintsWhile.AddTag(HadesGameplayTags::Status_Health_Empty);
}

UHadesHintComponent* UHadesHintComponent::FindHintComponent(const APawn* Pawn)
{
	return Pawn ? Cast<UHadesHintComponent>(Get(Pawn->GetController())) : nullptr;
}

const APawn* UHadesHintComponent::GetPawn() const
{
	const AController* Controller = Cast<AController>(GetOwner());
	return Controller ? Controller->GetPawn() : nullptr;
}

const UModularHint* UHadesHintComponent::FindHealHint() const
{
	const TObjectPtr<const UModularHint>* Found = Hints.FindByPredicate([](const UModularHint* Hint)
	{
		return Hint && Hint->ShowWhile.MustHaveTags.HasTagExact(HadesGameplayTags::Hint_CanHeal);
	});
	return Found ? Found->Get() : nullptr;
}

void UHadesHintComponent::BeginPlay()
{
	Super::BeginPlay();

	UE_CLOG(!FindHealHint(), LogHadesUI, Warning, TEXT("[Hints] None of the Hints of %s has %s in its Show While, so nothing teaches the player the key that heals. Add the hint for it to Hints."),
		*GetNameSafe(GetOwner()), *HadesGameplayTags::Hint_CanHeal.GetTag().ToString());
}

void UHadesHintComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	// Before the hints get their turn, so the heal hint always names what the key would use as it shows.
	const UInventorySubsystem* InventorySubsystem = UInventorySubsystem::Get(this);
	const FHadesHealingItems Healing = FHadesHealingItems::Find(GetPawn());
	HealItem = InventorySubsystem && Healing.Choice.IsSet() ? InventorySubsystem->GetItemDefinition(Healing.Choice) : nullptr;
	const UModularHint* HealHint = HealItem.IsValid() ? FindHealHint() : nullptr;
	if (HealHint)
	{
		SetHintText(*HealHint, TEXT("Item"), HealItem->DisplayName);
	}

	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
}

void UHadesHintComponent::AddPlayerTags_Implementation(FGameplayTagContainer& Tags) const
{
	Super::AddPlayerTags_Implementation(Tags);

	// Without a hero, such as after a fall out of the level, it's as if they were dead.
	const APawn* Pawn = GetPawn();
	if (!Pawn)
	{
		Tags.AddTag(HadesGameplayTags::Status_Health_Empty);
	}
	if (HealItem.IsValid())
	{
		Tags.AddTag(HadesGameplayTags::Hint_CanHeal);
	}

	const UHadesInventoryComponent* Inventory = Cast<UHadesInventoryComponent>(UInventoryComponent::FindInventoryComponent(Pawn));
	if (!Inventory)
	{
		return;
	}
	if (const FInventoryItemHandle Item = Inventory->GetItemInHand(); Inventory->IsGun(Item))
	{
		const int32 Loaded = Inventory->GetLoadedRounds(Item);
		if (Loaded > 0)
		{
			Tags.AddTag(HadesGameplayTags::Hint_GunInHand);
		}
		if (Loaded <= Inventory->GetCapacity(Item) * FewRoundsFraction && Inventory->GetSpareRounds(Item) != 0)
		{
			Tags.AddTag(HadesGameplayTags::Hint_FewRounds);
		}
	}
	if (Inventory->GetLightSource().IsSet() && !Inventory->IsLightSourceOn())
	{
		Tags.AddTag(HadesGameplayTags::Hint_LightOff);
	}
}

void UHadesHintComponent::ShowHealHint()
{
	// Asked for only while it can show: a hit at full health is no reason to log that it can't.
	const UModularHint* HealHint = FindHealHint();
	if (HealHint && IsItsMoment(*HealHint))
	{
		ShowHint(*HealHint);
	}
}
