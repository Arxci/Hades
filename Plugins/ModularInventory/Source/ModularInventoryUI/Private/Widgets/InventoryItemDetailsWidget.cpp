#include "Widgets/InventoryItemDetailsWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Image.h"
#include "Components/PanelWidget.h"
#include "Components/TextBlock.h"

#if WITH_EDITOR
#include "Editor/WidgetCompilerLog.h"
#endif

#include "Equipment/InventoryEquipmentComponent.h"
#include "InventorySubsystem.h"
#include "InventoryUISubsystem.h"
#include "InventoryWidgetHelpers.h"
#include "ModularInventory.h"
#include "Widgets/InventoryStatWidget.h"

#define LOCTEXT_NAMESPACE "InventoryItemDetailsWidget"

void UInventoryItemDetailsWidget::PostLoad()
{
	Super::PostLoad();

#if WITH_EDITORONLY_DATA
	// Keep Last Item became Always Show Highlight, one setting for every menu, so there's nothing to carry over: a panel that had it on is named,
	// once as its class loads, until it's saved again, which drops the old value.
	if (bKeepLastItem_DEPRECATED && HasAnyFlags(RF_ClassDefaultObject))
	{
		UE_LOG(LogInventory, Warning, TEXT("[Inventory UI] %s had Keep Last Item on. It's gone: the panel shows the held item, else the item the highlight is on, else nothing, and Always Show Highlight, in Project Settings > Plugins > Modular UI > Highlight, keeps the highlight on the last item while the pointer crosses gaps and empty space. Save the widget to stop this warning."),
			*GetPathNameSafe(GetClass()));
	}
#endif
}

#if WITH_EDITOR
void UInventoryItemDetailsWidget::ValidateCompiledWidgetTree(const UWidgetTree& BlueprintWidgetTree, IWidgetCompilerLog& CompileLog) const
{
	Super::ValidateCompiledWidgetTree(BlueprintWidgetTree, CompileLog);

	// Each list shows only in its own widget, so without it, it shows nothing, without a word as the game runs.
	const bool bHasStatPanel = BlueprintWidgetTree.FindWidget(GET_MEMBER_NAME_CHECKED(UInventoryItemDetailsWidget, StatPanel)) != nullptr;
	if (!Stats.IsEmpty() && (!StatClass || !bHasStatPanel))
	{
		CompileLog.Warning(LOCTEXT("StatsShownNowhere", "Stats lists tag values, but there's no Stat Class, or no panel named StatPanel, to make their rows in, so no stat shows. Set Stat Class, and name a panel StatPanel, such as a Vertical Box."));
	}
	if (!Traits.IsEmpty() && !BlueprintWidgetTree.FindWidget(GET_MEMBER_NAME_CHECKED(UInventoryItemDetailsWidget, TraitsText)))
	{
		CompileLog.Warning(LOCTEXT("TraitsShownNowhere", "Traits lists tags, but no Text Block is named TraitsText, so no trait shows. Name a Text Block TraitsText."));
	}
	if (!TagColors.IsEmpty() && !BlueprintWidgetTree.FindWidget(GET_MEMBER_NAME_CHECKED(UInventoryItemDetailsWidget, NameText)))
	{
		CompileLog.Warning(LOCTEXT("TagColorsShownNowhere", "Tag Colors colors Name Text, but no Text Block is named NameText, so the colors show nowhere. Name a Text Block NameText."));
	}
	if (bCompareWithEquipped && Stats.IsEmpty())
	{
		CompileLog.Note(LOCTEXT("CompareWithoutStats", "Compare With Equipped is on, but Stats is empty, so there's nothing to compare. Add the stats to compare, such as damage."));
	}

	// A stat widget placed in the designer shows a stat of the panel's item by itself, so one that could show nothing is named here.
	UInventoryStatWidget::ValidatePlacedStatWidgets(BlueprintWidgetTree, CompileLog);

	// The panel filled a Text Block named CountText before stat widgets did. One still there shows its designer text for every item.
	if (BlueprintWidgetTree.FindWidget(FName(TEXT("CountText"))))
	{
		CompileLog.Warning(LOCTEXT("CountTextNotFilled", "The designer has a widget named CountText, which the panel no longer fills, so it shows its designer text for every item. Show the count with an Inventory Stat Widget placed in the designer, its stat's Source set to Stack Count and its Count set to Stacks above one, and delete CountText, or rename it if a graph of your own fills it."));
	}
}

void UInventoryItemDetailsWidget::ValidateCompiledDefaults(IWidgetCompilerLog& CompileLog) const
{
	Super::ValidateCompiledDefaults(CompileLog);

	// A stat that can never show would just leave its row out, without a word. Every stat that applies gets a row, so none hides another.
	UInventoryStatWidget::ValidateStats(Stats, StatClass.Get(), /*bFirstThatAppliesShows*/ false, LOCTEXT("StatsListName", "Stats"), CompileLog);
	if (StatClass && GetDefault<UInventoryStatWidget>(StatClass)->HasStats())
	{
		CompileLog.Note(LOCTEXT("StatClassWithStats", "Stat Class has a Stats list of its own, which the panel's rows don't use: the panel fills each row from the panel's Stats. Empty the Stats of the Stat Class widget, or make the rows from a stat widget whose Stats is empty."));
	}

#if WITH_EDITORONLY_DATA
	if (bKeepLastItem_DEPRECATED)
	{
		CompileLog.Warning(LOCTEXT("KeepLastItemGone", "Keep Last Item was on, and it's gone: the panel shows the held item, else the item the highlight is on, else nothing, such as while the highlight is on an empty spot. Always Show Highlight, in Project Settings > Plugins > Modular UI > Highlight, keeps the highlight, and the panel with it, on the last item while the pointer crosses gaps and empty space. Save the widget to stop this warning."));
	}
#endif
}
#endif

void UInventoryItemDetailsWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();

	if (NameText)
	{
		DefaultNameColor = NameText->GetColorAndOpacity();
	}
}

void UInventoryItemDetailsWidget::NativeConstruct()
{
	Super::NativeConstruct();

	RegistryListener.Bind(this, FOnInventoryRegistryChanged::FDelegate::CreateUObject(this, &ThisClass::HandleRegistryChanged));

	UInventoryUISubsystem* Interaction = UInventoryUISubsystem::Get(GetOwningLocalPlayer());
	if (bFollowHoveredItem && Interaction)
	{
		Interaction->OnHoveredItemChanged.AddUniqueDynamic(this, &ThisClass::HandleHoveredItemChanged);
		Interaction->OnHeldItemChanged.AddUniqueDynamic(this, &ThisClass::FollowInteraction);
		FollowInteraction();
	}

	Equipment = bCompareWithEquipped ? UInventoryEquipmentComponent::FindEquipmentComponent(GetOwningPlayerPawn()) : nullptr;
	if (UInventoryEquipmentComponent* EquipmentComponent = Equipment.Get())
	{
		EquipmentComponent->OnItemEquipped.AddUniqueDynamic(this, &ThisClass::HandleEquipmentChanged);
		EquipmentComponent->OnItemUnequipped.AddUniqueDynamic(this, &ThisClass::HandleEquipmentChanged);
	}
	Refresh();
}

void UInventoryItemDetailsWidget::NativeDestruct()
{
	RegistryListener.Unbind();
	if (UInventoryUISubsystem* Interaction = UInventoryUISubsystem::Get(GetOwningLocalPlayer()))
	{
		Interaction->OnHoveredItemChanged.RemoveDynamic(this, &ThisClass::HandleHoveredItemChanged);
		Interaction->OnHeldItemChanged.RemoveDynamic(this, &ThisClass::FollowInteraction);
	}
	if (UInventoryEquipmentComponent* EquipmentComponent = Equipment.Get())
	{
		EquipmentComponent->OnItemEquipped.RemoveDynamic(this, &ThisClass::HandleEquipmentChanged);
		EquipmentComponent->OnItemUnequipped.RemoveDynamic(this, &ThisClass::HandleEquipmentChanged);
	}
	Equipment.Reset();
	InventoryWidgets::CancelLoad(IconHandle);

	Super::NativeDestruct();
}

void UInventoryItemDetailsWidget::SetItem(FInventoryItemHandle InItem)
{
	Item = InItem;
	Refresh();
}

void UInventoryItemDetailsWidget::HandleHoveredItemChanged(FInventoryItemHandle HoveredItem)
{
	FollowInteraction();
}

void UInventoryItemDetailsWidget::FollowInteraction()
{
	// The held item, else the item the highlight is on, else nothing: the panel shows what the player is on, as long as the highlight does.
	const UInventoryUISubsystem* Interaction = UInventoryUISubsystem::Get(GetOwningLocalPlayer());
	SetItem(!Interaction ? FInventoryItemHandle() : Interaction->IsHolding() ? Interaction->GetHeldItem() : Interaction->GetHoveredItem());
}

void UInventoryItemDetailsWidget::HandleEquipmentChanged(FInventoryItemHandle EquippedItem, FGameplayTag EquipSlot)
{
	Refresh();
}

void UInventoryItemDetailsWidget::HandleRegistryChanged(const FInventoryChangeSet& Changes)
{
	// A row's Custom number may be worked out from other items, and the row is the panel's to fill, so with one listed, any change may move
	// it. Every other number is the item's own, or the compared item's.
	const bool bAnyChangeCounts = StatPanel && StatClass && Item.IsSet()
		&& Stats.ContainsByPredicate([](const FInventoryStatDisplay& Stat) { return Stat.MayChangeWithOtherItems(); });
	if (bAnyChangeCounts || Changes.Items.Contains(Item) || (ComparedItem.IsSet() && Changes.Items.Contains(ComparedItem)))
	{
		Refresh();
	}
}

void UInventoryItemDetailsWidget::Refresh()
{
	const UInventorySubsystem* Inventory = UInventorySubsystem::Get(this);
	const UInventoryItemDefinition* Definition = Inventory ? Inventory->GetItemDefinition(Item) : nullptr;

	// Following the interaction, the panel describes what's in hand: the held part's count while part of a stack is held, as the held item
	// shows it. A tooltip describes the item where it lies, the whole stack.
	const UInventoryUISubsystem* Interaction = bFollowHoveredItem ? UInventoryUISubsystem::Get(GetOwningLocalPlayer()) : nullptr;
	const bool bShowsHeld = Interaction && Interaction->IsHolding() && Interaction->GetHeldItem() == Item;
	const int32 Count = !Inventory ? 0 : bShowsHeld ? Interaction->GetHeldCount() : Inventory->GetItemCount(Item);

	if (Definition != ShownDefinition.Get())
	{
		ShownDefinition = Definition;
		InventoryWidgets::ShowIcon(Icon, Definition, IconHandle);
	}
	if (NameText)
	{
		NameText->SetText(Definition ? Definition->DisplayName : FText::GetEmpty());
	}
	if (NameText && !TagColors.IsEmpty())
	{
		const FLinearColor* TagColor = Inventory ? InventoryWidgets::FindTagColor(TagColors, Inventory->GetEffectiveItemTags(Item)) : nullptr;
		NameText->SetColorAndOpacity(TagColor ? FSlateColor(*TagColor) : DefaultNameColor);
	}
	if (CategoryText)
	{
		const FText ItemCategory = Definition ? Definition->Category : FText::GetEmpty();
		CategoryText->SetText(ItemCategory);
		CategoryText->SetVisibility(ItemCategory.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
	}
	if (DescriptionText)
	{
		DescriptionText->SetText(Definition ? Definition->Description : FText::GetEmpty());
	}
	if (TraitsText)
	{
		// Effective tags, so a trait an attachment or a neighbour's socket grants is listed too.
		const FGameplayTagContainer ItemTags = Inventory ? Inventory->GetEffectiveItemTags(Item) : FGameplayTagContainer();
		TArray<FText> ShownTraits;
		for (const FInventoryTagLabel& Trait : Traits)
		{
			if (Trait.Tag.IsValid() && ItemTags.HasTag(Trait.Tag))
			{
				ShownTraits.Add(Trait.Label);
			}
		}
		TraitsText->SetText(FText::Join(TraitSeparator, ShownTraits));
		TraitsText->SetVisibility(ShownTraits.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
	}
	RefreshStats(Inventory, Count);
	if (bHideWithoutItem)
	{
		SetVisibility(Definition ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Hidden);
	}

	OnItemChanged();
}

void UInventoryItemDetailsWidget::RefreshStats(const UInventorySubsystem* Inventory, int32 Count)
{
	const UInventoryEquipmentComponent* EquipmentComponent = Equipment.Get();
	ComparedItem = EquipmentComponent ? EquipmentComponent->FindEquippedItemFor(Item) : FInventoryItemHandle();

	// Stat widgets placed in the designer show the panel's item by themselves, each from its own Stats, with the count the panel shows.
	UInventoryStatWidget::ShowItemIn(*this, Item, Count);
	if (!StatPanel || !StatClass)
	{
		return;
	}

	// Rows are kept and reused, and the ones left over are collapsed.
	int32 NumShown = 0;
	for (const FInventoryStatDisplay& Stat : Stats)
	{
		// Whether a stat applies to the item is known before a row is made for it, but for a Custom number, which is the row's to work out.
		float Value = 0.0f;
		float Max = 0.0f;
		const bool bRowDecides = Stat.Source == EInventoryValueSource::Custom;
		if (!Inventory || (!bRowDecides && !Stat.Resolve(*Inventory, Item, Count, Value, Max)))
		{
			continue;
		}
		if (!StatRows.IsValidIndex(NumShown))
		{
			UInventoryStatWidget* NewRow = CreateWidget<UInventoryStatWidget>(this, StatClass);
			if (!NewRow)
			{
				break;
			}
			StatPanel->AddChild(NewRow);
			StatRows.Add(NewRow);
		}

		// The row works the stat out for the item and fills itself with it, compared with the equipped item's. A row that leaves a Custom stat
		// out is the next stat's, or is collapsed with the ones left over.
		UInventoryStatWidget* Row = StatRows[NumShown];
		Row->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
		if (Row->ShowStatOfItem(Stat, Item, Count, ComparedItem))
		{
			++NumShown;
		}
	}
	for (int32 Index = NumShown; Index < StatRows.Num(); ++Index)
	{
		StatRows[Index]->SetVisibility(ESlateVisibility::Collapsed);
	}
}

#undef LOCTEXT_NAMESPACE
