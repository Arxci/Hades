#include "InventoryItemWeapon.h"

#include "Components/MeshComponent.h"
#include "GameFramework/Actor.h"

#include "Actions/ModularWeaponAction.h"
#include "Data/InventoryItemDefinition.h"
#include "Equipment/InventoryEquipmentComponent.h"
#include "InventoryRegistry.h"
#include "InventorySubsystem.h"
#include "ModularWeaponDefinition.h"
#include "ModularWeaponRules.h"
#include "Parts/ModularWeaponCost.h"

#include "InventoryWeaponNumbers.h"

namespace
{
	/** What a list of tag values adds to a stat. */
	float SumOf(const TArray<FInventoryTagValue>& TagValues, const FGameplayTag& Stat)
	{
		float Sum = 0.0f;
		for (const FInventoryTagValue& TagValue : TagValues)
		{
			Sum += TagValue.Tag == Stat ? TagValue.Value : 0.0f;
		}
		return Sum;
	}

	/** Such as "+5 from the attachment DA_Barrel". */
	FString DescribeAdded(float Added, const FString& From)
	{
		return FString::Printf(TEXT("%s%s from %s"), Added > 0.0f ? TEXT("+") : TEXT(""), *FString::SanitizeFloat(Added), *From);
	}
}


void UInventoryItemWeapon::SetItem(FInventoryItemHandle InItem, UInventorySubsystem* InSubsystem, UInventoryEquipmentComponent* InEquipment)
{
	Item = InItem;
	Subsystem = InSubsystem;
	Equipment = InEquipment;
}

FInventoryRegistry* UInventoryItemWeapon::FindRegistry() const
{
	UInventorySubsystem* InventorySubsystem = Subsystem.Get();
	return InventorySubsystem && InventorySubsystem->GetRegistry().IsValid(Item) ? &InventorySubsystem->GetRegistry() : nullptr;
}

bool UInventoryItemWeapon::UpdateLevel()
{
	const FInventoryRegistry* Registry = FindRegistry();
	const int32 OldLevel = Level;
	Level = Registry ? InventoryWeaponNumbers::GetLevel(*Registry, Item) : OldLevel;
	return Level != OldLevel;
}

FGameplayTagContainer UInventoryItemWeapon::GetWeaponTags() const
{
	const FInventoryRegistry* Registry = FindRegistry();
	FGameplayTagContainer Tags = Super::GetWeaponTags();
	Tags.AppendTags(Registry ? Registry->GetEffectiveTags(Item) : LastTags);
	return Tags;
}

float UInventoryItemWeapon::GetWeaponValue(FGameplayTag Value) const
{
	const FInventoryRegistry* Registry = FindRegistry();
	if (Registry && Registry->HasTagValue(Item, Value))
	{
		return ModularWeaponRules::ClampKeptValue(Registry->GetTagValue(Item, Value));
	}

	// What it started with, or had last.
	return Super::GetWeaponValue(Value);
}

void UInventoryItemWeapon::SetWeaponValue(FGameplayTag Value, float NewValue)
{
	FInventoryRegistry* Registry = FindRegistry();
	if (!Registry || !Value.IsValid())
	{
		Super::SetWeaponValue(Value, NewValue);
		return;
	}

	// The Weapon Component hears of it from the inventory, as of everything else that changes the item.
	Registry->SetTagValue(Item, Value, ModularWeaponRules::ClampKeptValue(NewValue));
}

void UInventoryItemWeapon::InitializeValues()
{
	const FInventoryRegistry* Registry = FindRegistry();
	for (const FModularWeaponMagazine& Magazine : Definition->Magazines)
	{
		if (Registry && Magazine.Rounds.IsValid() && !Registry->HasTagValue(Item, Magazine.Rounds))
		{
			// Kept from now on, so a larger magazine later brings no rounds of its own.
			Values.Add(Magazine.Rounds, InventoryWeaponNumbers::GetFirstValue(*Registry, Item, *Definition, Magazine.Rounds));
		}
	}
}

void UInventoryItemWeapon::WriteFirstValues()
{
	FInventoryRegistry* Registry = FindRegistry();
	if (!Registry || Registry->GetMaxStackSize(Item) > 1)
	{
		// One that stacks gets a number of its own as it changes. Two with different numbers no longer go on one stack.
		return;
	}

	// Copied, as whoever hears of the change can change them.
	const TMap<FGameplayTag, float> FirstValues = Values;
	Registry->RunTransaction([this, Registry, &FirstValues]()
	{
		for (const TPair<FGameplayTag, float>& FirstValue : FirstValues)
		{
			if (!Registry->HasTagValue(Item, FirstValue.Key))
			{
				Registry->SetTagValue(Item, FirstValue.Key, FirstValue.Value);
			}
		}
		return EInventoryError::None;
	});
}

TOptional<float> UInventoryItemWeapon::FindStat(FGameplayTag Stat) const
{
	if (const FInventoryRegistry* Registry = FindRegistry())
	{
		return Definition ? InventoryWeaponNumbers::FindStat(*Registry, Item, *Definition, Stat) : TOptional<float>();
	}
	const float* Last = LastStats.Find(Stat);
	return Last ? TOptional<float>(*Last) : Super::FindStat(Stat);
}

void UInventoryItemWeapon::ExplainStat(FGameplayTag Stat, TArray<FString>& OutLines) const
{
	const FInventoryRegistry* Registry = FindRegistry();
	if (!Registry)
	{
		if (const float* Last = LastStats.Find(Stat))
		{
			OutLines.Add(FString::Printf(TEXT("%s from the item, as it was when the last one was used up"), *FString::SanitizeFloat(*Last)));
		}
		else
		{
			Super::ExplainStat(Stat, OutLines);
		}
		return;
	}

	TArray<FString> AddedLines;
	float FromAttachments = 0.0f;
	for (const FInventoryItemHandle& Attachment : Registry->GetAttachments(Item))
	{
		const UInventoryItemDefinition* Attached = Registry->FindItem(Attachment)->Definition;
		const float Added = SumOf(Attached->AttachmentValueModifiers, Stat);
		if (Added != 0.0f)
		{
			AddedLines.Add(DescribeAdded(Added, FString::Printf(TEXT("the attachment %s"), *GetNameSafe(Attached))));
		}
		FromAttachments += Added;
	}

	// What is left of the whole number comes from the sockets of the items next to it in a grid.
	const float FromSockets = Registry->GetEffectiveTagValue(Item, Stat) - Registry->GetTagValue(Item, Stat) - FromAttachments;
	if (!FMath::IsNearlyZero(FromSockets))
	{
		TArray<FString> Names;
		for (const FInventoryItemHandle& Source : Registry->GetSocketSources(Item))
		{
			const UInventoryItemDefinition* Neighbor = Registry->FindItem(Source)->Definition;
			if (Neighbor->Sockets.ContainsByPredicate([&Stat](const FInventoryItemSocket& Socket) { return SumOf(Socket.ValueModifiers, Stat) != 0.0f; }))
			{
				Names.AddUnique(GetNameSafe(Neighbor));
			}
		}
		AddedLines.Add(DescribeAdded(FromSockets, FString::Printf(TEXT("the sockets of %s, next to it in the inventory"), *FString::Join(Names, TEXT(" and ")))));
	}

	const int32 NumLines = OutLines.Num();
	if (Registry->HasTagValue(Item, Stat))
	{
		OutLines.Add(FString::Printf(TEXT("%s from the item %s"), *FString::SanitizeFloat(Registry->GetTagValue(Item, Stat)), *GetNameSafe(Registry->FindItem(Item)->Definition)));
	}
	else
	{
		Super::ExplainStat(Stat, OutLines);
	}
	if (OutLines.Num() == NumLines && !AddedLines.IsEmpty())
	{
		OutLines.Add(TEXT("1 to start with, as neither the item nor the Stats of the weapon asset have it"));
	}
	OutLines.Append(AddedLines);
}

void UInventoryItemWeapon::GatherMeshes(TArray<UMeshComponent*>& OutMeshes) const
{
	const UInventoryEquipmentComponent* EquipmentComponent = Equipment.Get();
	for (UObject* Piece : EquipmentComponent ? EquipmentComponent->GetSpawnedPieces(Item) : TArray<UObject*>())
	{
		// Something else can have destroyed it.
		if (!IsValid(Piece))
		{
			continue;
		}
		if (UMeshComponent* Mesh = Cast<UMeshComponent>(Piece))
		{
			OutMeshes.Add(Mesh);
		}
		else if (const AActor* Actor = Cast<AActor>(Piece))
		{
			Actor->ForEachComponent<UMeshComponent>(true, [&OutMeshes](UMeshComponent* PieceMesh) { OutMeshes.Add(PieceMesh); });
		}
	}

	Super::GatherMeshes(OutMeshes);
}

bool UInventoryItemWeapon::IsReadyToDraw() const
{
	// The item's pieces load on their own, and it can come out only once they are there. An item without any is there at once.
	const UInventoryEquipmentComponent* EquipmentComponent = Equipment.Get();
	const FInventoryEquippedItem* Entry = EquipmentComponent ? EquipmentComponent->GetEquippedEntries().FindByPredicate([this](const FInventoryEquippedItem& Other) { return Other.Item == Item; }) : nullptr;
	return Entry && Entry->bCosmeticsApplied && Super::IsReadyToDraw();
}

bool UInventoryItemWeapon::UseUpOne()
{
	FInventoryRegistry* Registry = FindRegistry();
	if (!Registry || bUsedUp)
	{
		return false;
	}

	if (Registry->FindItem(Item)->Count > 1)
	{
		Registry->RunTransaction([this, Registry]()
		{
			Registry->RemoveItem(Item, 1);
			RenewBrokenValues(*Registry);
			return EInventoryError::None;
		});
		return true;
	}

	// The last one. Everyone hears that the item is gone before this returns, and its attack goes on after that.
	RememberItem();
	bUsedUp = true;
	Registry->RemoveItem(Item);
	return true;
}

void UInventoryItemWeapon::RememberItem()
{
	const FInventoryRegistry& Registry = *FindRegistry();
	LastTags = Registry.GetEffectiveTags(Item);

	FGameplayTagContainer Stats;
	Definition->GatherStats(Stats);
	for (const FInventoryTagValue& TagValue : Registry.GetEffectiveTagValues(Item))
	{
		Stats.AddTag(TagValue.Tag);
		if (Registry.HasTagValue(Item, TagValue.Tag))
		{
			Values.Add(TagValue.Tag, ModularWeaponRules::ClampKeptValue(Registry.GetTagValue(Item, TagValue.Tag)));
		}
	}
	for (const FGameplayTag& Stat : Stats)
	{
		const TOptional<float> Number = FindStat(Stat);
		if (Number.IsSet())
		{
			LastStats.Add(Stat, *Number);
		}
	}
}

void UInventoryItemWeapon::RenewBrokenValues(FInventoryRegistry& Registry) const
{
	for (const UModularWeaponAction* Action : Actions)
	{
		const UModularWeaponAction_Attack* Attack = Cast<UModularWeaponAction_Attack>(Action);
		if (!Attack)
		{
			continue;
		}
		for (const UModularWeaponCost* Cost : Attack->Costs)
		{
			const UModularWeaponCost_WeaponValue* ValueCost = Cast<UModularWeaponCost_WeaponValue>(Cost);
			if (ValueCost && ValueCost->WhenEmpty == EModularValueCostEmpty::Breaks && GetWeaponValue(ValueCost->Value) <= 0.0f)
			{
				Registry.RemoveTagValue(Item, ValueCost->Value);
			}
		}
	}
}
