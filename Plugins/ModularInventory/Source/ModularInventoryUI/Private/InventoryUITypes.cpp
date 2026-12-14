#include "InventoryUITypes.h"

#include "Algo/AllOf.h"

#include "Data/InventoryItemDefinition.h"
#include "InventorySubsystem.h"

FLinearColor FInventoryMeterColors::Pick(float Fraction) const
{
	if (Fraction <= LowFraction)
	{
		return Low;
	}
	if (Fraction >= FullFraction)
	{
		return Full;
	}
	if (!bBlend)
	{
		return Partly;
	}

	// Low to Partly over the first half of the way from Low Fraction to Full Fraction, then Partly to Full over the second.
	const float Alpha = FMath::Clamp((Fraction - LowFraction) / FMath::Max(FullFraction - LowFraction, UE_KINDA_SMALL_NUMBER), 0.0f, 1.0f);
	return Alpha < 0.5f ? FMath::Lerp(Low, Partly, Alpha * 2.0f) : FMath::Lerp(Partly, Full, (Alpha - 0.5f) * 2.0f);
}

bool FInventoryStatDisplay::Resolve(const UInventorySubsystem& Inventory, FInventoryItemHandle Item, int32 ShownCount, float& OutValue, float& OutMax) const
{
	OutValue = 0.0f;
	OutMax = 0.0f;
	const UInventoryItemDefinition* Definition = Inventory.GetItemDefinition(Item);
	if (!Definition || !Inventory.MatchesQuery(Item, ItemFilter))
	{
		return false;
	}

	switch (Source)
	{
	case EInventoryValueSource::TagValue:
		// With the bonuses of attachments and sockets, so a stat reads the same wherever it's shown.
		if (!Tag.IsValid() || !Inventory.HasTagValue(Item, Tag))
		{
			return false;
		}
		OutValue = Inventory.GetEffectiveTagValue(Item, Tag);
		OutMax = bShowMax ? Inventory.GetTagValueMax(Item, Tag, MaxTag) : 0.0f;
		break;
	case EInventoryValueSource::StackCount:
	{
		// As high as it stacks where it is, its container's stack bonuses counted.
		const int32 MaxStackSize = Inventory.GetMaxStackSize(Item);
		if (!ShowsCount(ShownCount, MaxStackSize))
		{
			return false;
		}
		OutValue = static_cast<float>(ShownCount);
		OutMax = bShowMax ? static_cast<float>(MaxStackSize) : 0.0f;
		break;
	}
	case EInventoryValueSource::Custom:
		return false;
	}

	return !IsHiddenAt(OutValue, OutMax);
}

bool FInventoryStatDisplay::ResolvePreview(const FInventoryItemPreview& Preview, float& OutValue, float& OutMax) const
{
	OutValue = 0.0f;
	OutMax = 0.0f;
	const UInventoryItemDefinition* Definition = Preview.Definition;
	if (!Definition || !Preview.Matches(ItemFilter))
	{
		return false;
	}

	switch (Source)
	{
	case EInventoryValueSource::TagValue:
		// Filled the way the registry fills an item's: the maximum is Max Tag's value, or else the value the definition starts Tag at.
		if (!Tag.IsValid() || !Preview.FindTagValue(Tag, OutValue))
		{
			return false;
		}
		if (bShowMax && (!MaxTag.IsValid() || !Preview.FindTagValue(MaxTag, OutMax)))
		{
			const FInventoryTagValue* Starting = Definition->FindTagValue(Tag);
			OutMax = Starting ? Starting->Value : 0.0f;
		}
		break;
	case EInventoryValueSource::StackCount:
	{
		const int32 MaxStackSize = Definition->GetMaxStackSize();
		if (!ShowsCount(Preview.Count, MaxStackSize))
		{
			return false;
		}
		OutValue = static_cast<float>(Preview.Count);
		OutMax = bShowMax ? static_cast<float>(MaxStackSize) : 0.0f;
		break;
	}
	case EInventoryValueSource::Custom:
		return false;
	}

	return !IsHiddenAt(OutValue, OutMax);
}

bool FInventoryStatDisplay::ShowsCount(int32 ShownCount, int32 MaxStackSize) const
{
	if (CountRule == EInventoryStatCount::EveryItem)
	{
		return true;
	}

	// An item that can't stack has no count to show, and Stacks Above One leaves a single item out as well.
	return MaxStackSize > 1 && (CountRule == EInventoryStatCount::ItemsThatStack || ShownCount > 1);
}

bool FInventoryStatDisplay::IsHiddenAt(float Value, float Max) const
{
	return (bHideWhenZero && FMath::IsNearlyZero(Value)) || (bHideWhenFull && Max > 0.0f && Value >= Max);
}

bool FInventoryStatDisplay::ShowsForEveryItem() const
{
	return Source == EInventoryValueSource::StackCount && CountRule == EInventoryStatCount::EveryItem && ItemFilter.IsEmpty() && !(bShowMax && bHideWhenFull);
}

bool FInventoryStatDisplay::MayChangeWithOtherItems() const
{
	return Source == EInventoryValueSource::Custom;
}

FText FInventoryStatDisplay::FormatText(float Value, float Max, const FText& MaxFormat) const
{
	// Halves round away from zero, so one value reads the same wherever it's shown.
	FNumberFormattingOptions NumberFormat;
	NumberFormat.SetMinimumFractionalDigits(0).SetMaximumFractionalDigits(FMath::Clamp(FractionalDigits, 0, 3)).SetRoundingMode(ERoundingMode::HalfFromZero);
	const FText ValueAsText = FText::AsNumber(Value, &NumberFormat);
	const FText MaxAsText = FText::AsNumber(Max, &NumberFormat);

	// The stat's own Format, such as {Value}%, or else the stat widget's: the value, or Max Format with a maximum.
	if (!Format.IsEmpty())
	{
		const int32 Percent = Max > 0.0f ? FMath::RoundToInt(FMath::Clamp(Value / Max, 0.0f, 1.0f) * 100.0f) : 0;
		return FText::FormatNamed(Format, TEXT("Value"), ValueAsText, TEXT("Max"), MaxAsText, TEXT("Percent"), FText::AsNumber(Percent));
	}
	return Max > 0.0f ? FText::FormatNamed(MaxFormat, TEXT("Value"), ValueAsText, TEXT("Max"), MaxAsText) : ValueAsText;
}

bool FInventoryItemPreview::FindTagValue(const FGameplayTag& Tag, float& OutValue) const
{
	const FInventoryTagValue* Found = TagValues.FindByPredicate([&Tag](const FInventoryTagValue& TagValue) { return TagValue.Tag == Tag; });
	if (!Found && Definition)
	{
		Found = Definition->FindTagValue(Tag);
	}
	OutValue = Found ? Found->Value : 0.0f;
	return Found != nullptr;
}

bool FInventoryItemPreview::Matches(const FInventoryItemQuery& Filter) const
{
	if (Filter.IsEmpty())
	{
		return true;
	}

	const UInventoryItemDefinition* Shown = Definition;
	if (!Shown)
	{
		return false;
	}
	const bool bDefinitionMatches = Filter.Definitions.IsEmpty() || Filter.Definitions.ContainsByPredicate([Shown](const TObjectPtr<UInventoryItemDefinition>& Each)
	{
		return Each.Get() == Shown;
	});
	return bDefinitionMatches
		&& InventoryTags::PassesQuery(Filter.TagQuery, Shown->Tags)
		&& Algo::AllOf(Filter.ValueConditions, [this](const FInventoryTagValueCondition& Condition)
		{
			float Value = 0.0f;
			FindTagValue(Condition.Tag, Value);
			return Condition.Test(Value);
		});
}

void FInventoryRegistryListener::Bind(const UObject* WorldContextObject, FOnInventoryRegistryChanged::FDelegate&& Delegate)
{
	Unbind();
	if (UInventorySubsystem* Found = UInventorySubsystem::Get(WorldContextObject))
	{
		Subsystem = Found;
		Handle = Found->GetRegistry().OnChanged.Add(MoveTemp(Delegate));
	}
}

void FInventoryRegistryListener::Unbind()
{
	if (UInventorySubsystem* Found = Subsystem.Get())
	{
		Found->GetRegistry().OnChanged.Remove(Handle);
	}
	Subsystem.Reset();
	Handle.Reset();
}
