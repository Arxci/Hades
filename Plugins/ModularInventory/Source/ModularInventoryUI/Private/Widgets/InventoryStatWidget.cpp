#include "Widgets/InventoryStatWidget.h"

#include "Blueprint/WidgetTree.h"
#include "Components/ProgressBar.h"
#include "Components/TextBlock.h"
#include "UObject/ObjectKey.h"

#if WITH_EDITOR
#include "Editor/WidgetCompilerLog.h"
#endif

#include "InventorySubsystem.h"
#include "ModularInventory.h"
#include "ModularUIFocus.h"
#include "Widgets/InventoryEquippedItemWidget.h"
#include "Widgets/InventoryItemDetailsWidget.h"
#include "Widgets/InventoryItemWidget.h"
#include "Widgets/InventoryShortcutMenuWidget.h"
#include "Widgets/InventoryShortcutWidget.h"
#include "Widgets/InventorySlotWidget.h"

#define LOCTEXT_NAMESPACE "InventoryStatWidget"

namespace
{
	/** Whether the widget gives its item to the stat widgets in its designer, so that those are its own to fill. */
	bool GivesItemToStatWidgets(const UWidget& Widget)
	{
		return Widget.IsA<UInventoryItemWidget>() || Widget.IsA<UInventorySlotWidget>() || Widget.IsA<UInventoryShortcutWidget>()
			|| Widget.IsA<UInventoryShortcutMenuEntry>() || Widget.IsA<UInventoryEquippedItemWidget>() || Widget.IsA<UInventoryItemDetailsWidget>();
	}

	/**
	 * Every stat widget among Host's widgets and inside the user widgets among them, at any depth, but for the ones inside a widget that gives
	 * its own item to its stat widgets, which are that widget's to fill.
	 */
	void ForEachStatWidgetIn(const UUserWidget& Host, TFunctionRef<void(UInventoryStatWidget&)> Callback)
	{
		if (!Host.WidgetTree)
		{
			return;
		}

		Host.WidgetTree->ForEachWidget([&Callback](UWidget* Widget)
		{
			if (UInventoryStatWidget* StatWidget = Cast<UInventoryStatWidget>(Widget))
			{
				Callback(*StatWidget);
			}
			else if (const UUserWidget* Group = Cast<UUserWidget>(Widget))
			{
				if (!GivesItemToStatWidgets(*Group))
				{
					ForEachStatWidgetIn(*Group, Callback);
				}
			}
		});
	}
}

#if WITH_EDITOR
void UInventoryStatWidget::ValidateCompiledWidgetTree(const UWidgetTree& BlueprintWidgetTree, IWidgetCompilerLog& CompileLog) const
{
	Super::ValidateCompiledWidgetTree(BlueprintWidgetTree, CompileLog);

	// Only where the Blueprint has a designer of its own: one made from another stat widget's Blueprint shows that one's designer, which was
	// checked as it compiled.
	if (!BlueprintWidgetTree.RootWidget)
	{
		return;
	}

	// A stat shows only in the named widgets, or through the event, so without any of them it shows nowhere, without a word as the game runs.
	const bool bHasValueText = BlueprintWidgetTree.FindWidget(GET_MEMBER_NAME_CHECKED(UInventoryStatWidget, ValueText)) != nullptr;
	const bool bHasLabelText = BlueprintWidgetTree.FindWidget(GET_MEMBER_NAME_CHECKED(UInventoryStatWidget, LabelText)) != nullptr;
	const bool bHasDifferenceText = BlueprintWidgetTree.FindWidget(GET_MEMBER_NAME_CHECKED(UInventoryStatWidget, DifferenceText)) != nullptr;
	const bool bHasBar = BlueprintWidgetTree.FindWidget(GET_MEMBER_NAME_CHECKED(UInventoryStatWidget, Bar)) != nullptr;
	const bool bHasEvent = GetClass()->IsFunctionImplementedInScript(GET_FUNCTION_NAME_CHECKED(UInventoryStatWidget, OnStatChanged));
	if (!bHasValueText && !bHasLabelText && !bHasDifferenceText && !bHasBar && !bHasEvent)
	{
		// A Blueprint made from a game's own stat widget class, which may show the stat in C++, gets a note rather than a warning.
		const FText Message = LOCTEXT("StatShownNowhere", "The designer has no Text Block named ValueText, LabelText or DifferenceText and no Progress Bar named Bar, and On Stat Changed isn't used, so the widget shows nothing of a stat. Name a Text Block ValueText for the number, or a Progress Bar Bar for a meter.");
		if (GetParentNativeClass(GetClass()) == UInventoryStatWidget::StaticClass())
		{
			CompileLog.Warning(Message);
		}
		else
		{
			CompileLog.Note(Message);
		}
		return;
	}

	// Bar shows only a stat with a maximum, so where it's all there is, a stat without one shows nothing.
	if (bHasBar && !bHasValueText && !bHasLabelText && !bHasEvent)
	{
		for (int32 Index = 0; Index < Stats.Num(); ++Index)
		{
			if (!Stats[Index].bShowMax)
			{
				CompileLog.Warning(FText::Format(LOCTEXT("BarWithoutMax", "Stats [{0}] has Show Max off, and Bar, the only widget in the designer that shows a stat, shows only a stat with a maximum, so nothing shows for it. Turn its Show Max on, or name a Text Block ValueText for the number."),
					FText::AsNumber(Index)));
			}
		}
	}
}

void UInventoryStatWidget::ValidateCompiledDefaults(IWidgetCompilerLog& CompileLog) const
{
	Super::ValidateCompiledDefaults(CompileLog);

	ValidateStats(Stats, GetClass(), /*bFirstThatAppliesShows*/ true, LOCTEXT("OwnStats", "Stats"), CompileLog);
}

void UInventoryStatWidget::ValidateStats(const TArray<FInventoryStatDisplay>& InStats, UClass* StatWidgetClass, bool bFirstThatAppliesShows, const FText& ListName, IWidgetCompilerLog& CompileLog)
{
	// A Custom number is worked out in the stat widget's Resolve Custom Value. A game's own stat widget class may do that in C++, which
	// nothing here can see, so only a Blueprint made straight from the plugin's class is known to have nothing.
	const bool bWorksOutCustom = !StatWidgetClass
		|| StatWidgetClass->IsFunctionImplementedInScript(GET_FUNCTION_NAME_CHECKED(UInventoryStatWidget, ResolveCustomValue))
		|| GetParentNativeClass(StatWidgetClass) != UInventoryStatWidget::StaticClass();

	int32 EveryItemIndex = INDEX_NONE;
	for (int32 Index = 0; Index < InStats.Num(); ++Index)
	{
		const FInventoryStatDisplay& Stat = InStats[Index];
		if (EveryItemIndex != INDEX_NONE)
		{
			CompileLog.Note(FText::Format(LOCTEXT("StatNeverReached", "{0} [{1}] can never show: only the first stat that applies to an item shows, and {0} [{2}], before it, applies to every item. Move it before that one, or remove it."),
				ListName, FText::AsNumber(Index), FText::AsNumber(EveryItemIndex)));
			continue;
		}

		if (Stat.Source == EInventoryValueSource::TagValue && !Stat.Tag.IsValid())
		{
			CompileLog.Warning(FText::Format(LOCTEXT("StatWithoutTag", "{0} [{1}] has Source Tag Value and no Tag, so it never shows. Set its Tag, or remove it."),
				ListName, FText::AsNumber(Index)));
		}
		if (Stat.Source == EInventoryValueSource::Custom && !bWorksOutCustom)
		{
			CompileLog.Note(FText::Format(LOCTEXT("CustomWithoutResolver", "{0} [{1}] has Source Custom, and the stat widget's Blueprint doesn't override Resolve Custom Value, which works a Custom number out, so it never shows. Override Resolve Custom Value in the stat widget's Blueprint, under Functions > Override, or pick another Source."),
				ListName, FText::AsNumber(Index)));
		}
		if (bFirstThatAppliesShows && Stat.ShowsForEveryItem())
		{
			EveryItemIndex = Index;
		}
	}
}

void UInventoryStatWidget::ValidatePlacedStatWidgets(const UWidgetTree& BlueprintWidgetTree, IWidgetCompilerLog& CompileLog)
{
	TArray<UWidget*> Placed;
	if (UWidget* Root = BlueprintWidgetTree.RootWidget.Get())
	{
		Placed.Add(Root);
		UWidgetTree::ForWidgetAndChildren(Root, [&Placed](UWidget* Widget)
		{
			Placed.Add(Widget);
		});
	}

	// Stats can be set on each placed stat widget, where the stat widget's own Blueprint can't see them.
	for (const UWidget* Widget : Placed)
	{
		const UInventoryStatWidget* StatWidget = Cast<UInventoryStatWidget>(Widget);
		if (!StatWidget)
		{
			continue;
		}

		const FText WidgetName = FText::FromName(StatWidget->GetFName());
		if (StatWidget->Stats.IsEmpty())
		{
			// A note, not a warning: a graph may fill it with Set Stat instead, which nothing here can see.
			CompileLog.Note(FText::Format(LOCTEXT("PlacedWithoutStats", "{0} is an Inventory Stat Widget with an empty Stats list, so it shows nothing of this widget's item. Add what it shows to its Stats, on {0} here or in its own Class Defaults. If a graph fills it with Set Stat, it can stay empty."),
				WidgetName));
			continue;
		}
		ValidateStats(StatWidget->Stats, StatWidget->GetClass(), /*bFirstThatAppliesShows*/ true, FText::Format(LOCTEXT("PlacedStats", "{0}'s Stats"), WidgetName), CompileLog);
	}
}
#endif

void UInventoryStatWidget::NativeConstruct()
{
	Super::NativeConstruct();

	RegistryListener.Bind(this, FOnInventoryRegistryChanged::FDelegate::CreateUObject(this, &ThisClass::HandleRegistryChanged));

	// Its item may have changed while the widget wasn't drawn. Before it's given one, it has nothing to show.
	RefreshFromStats();

	// Whether something gives it an item where it's placed can't be told as its Blueprint compiles, so it's checked once everything around it
	// has been made, and has had its turn to give it one.
	FTSTicker::GetCoreTicker().RemoveTicker(GivenCheckHandle);
	GivenCheckHandle = FTSTicker::FDelegateHandle();
	if (!Stats.IsEmpty() && !bGivenSubject && !bFilledFromOutside)
	{
		GivenCheckHandle = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateWeakLambda(this, [this](float)
		{
			GivenCheckHandle = FTSTicker::FDelegateHandle();
			WarnIfGivenNothing();
			return false;
		}));
	}
}

void UInventoryStatWidget::NativeDestruct()
{
	RegistryListener.Unbind();
	FTSTicker::GetCoreTicker().RemoveTicker(GivenCheckHandle);
	GivenCheckHandle = FTSTicker::FDelegateHandle();

	Super::NativeDestruct();
}

void UInventoryStatWidget::SetItem(FInventoryItemHandle InItem)
{
	ShowSubject(InItem, INDEX_NONE);
}

void UInventoryStatWidget::SetItemAndCount(FInventoryItemHandle InItem, int32 Count)
{
	// A count that's the stack's own isn't kept, so the widget goes on following the stack as it changes. One that differs is, such as what's
	// left of a stack while part of it is held, and whoever gave it gives it again each time it changes.
	const UInventorySubsystem* Inventory = UInventorySubsystem::Get(this);
	ShowSubject(InItem, Inventory && Inventory->GetItemCount(InItem) == Count ? INDEX_NONE : Count);
}

void UInventoryStatWidget::ShowSubject(FInventoryItemHandle InItem, int32 InCount)
{
	// Another item's stat is reported afresh, even at the same number, as a pooled widget's is.
	if (!bGivenSubject || bFilledFromOutside || bPreview || InItem != Item)
	{
		bReported = false;
	}
	bGivenSubject = true;
	bFilledFromOutside = false;
	bPreview = false;
	Item = InItem;
	CountGiven = InCount;
	RefreshFromStats();
}

void UInventoryStatWidget::ShowPreview(const FInventoryItemPreview& InPreview)
{
	bReported = false;
	bGivenSubject = true;
	bFilledFromOutside = false;
	bPreview = true;
	Item = FInventoryItemHandle();
	CountGiven = INDEX_NONE;
	Preview = InPreview;
	RefreshFromStats();
}

bool UInventoryStatWidget::ShowStatOfItem(const FInventoryStatDisplay& Display, FInventoryItemHandle InItem, int32 Count, FInventoryItemHandle ComparedItem)
{
	// Filled from its list's stats, so its own Stats are left alone. It keeps the item, for Get Item and for Resolve Custom Value.
	bGivenSubject = true;
	bFilledFromOutside = true;
	bPreview = false;
	Item = InItem;
	CountGiven = Count;

	float Value = 0.0f;
	float Max = 0.0f;
	if (!ResolveStat(Display, Value, Max))
	{
		return false;
	}

	// Only a tag value is compared, with the other item's value of the same tag.
	const UInventorySubsystem* Inventory = UInventorySubsystem::Get(this);
	const bool bCompare = Inventory && ComparedItem.IsSet() && Display.Source == EInventoryValueSource::TagValue;
	FillStat(Display, Value, Max, bCompare, bCompare ? Inventory->GetEffectiveTagValue(ComparedItem, Display.Tag) : 0.0f);
	return true;
}

void UInventoryStatWidget::SetStat(const FInventoryStatDisplay& Display, float Value, float Max, bool bCompare, float ComparedValue)
{
	// Told what to show, so what its own Stats would show is left alone until it's given an item again.
	bFilledFromOutside = true;
	FillStat(Display, Value, Max, bCompare, ComparedValue);
}

void UInventoryStatWidget::ShowItemIn(const UUserWidget& Host, FInventoryItemHandle InItem)
{
	ForEachStatWidgetIn(Host, [InItem](UInventoryStatWidget& StatWidget)
	{
		if (!StatWidget.bFilledFromOutside)
		{
			StatWidget.SetItem(InItem);
		}
	});
}

void UInventoryStatWidget::ShowItemIn(const UUserWidget& Host, FInventoryItemHandle InItem, int32 Count)
{
	ForEachStatWidgetIn(Host, [InItem, Count](UInventoryStatWidget& StatWidget)
	{
		if (!StatWidget.bFilledFromOutside)
		{
			StatWidget.SetItemAndCount(InItem, Count);
		}
	});
}

void UInventoryStatWidget::ShowPreviewIn(const UUserWidget& Host, const FInventoryItemPreview& InPreview)
{
	ForEachStatWidgetIn(Host, [&InPreview](UInventoryStatWidget& StatWidget)
	{
		if (!StatWidget.bFilledFromOutside)
		{
			StatWidget.ShowPreview(InPreview);
		}
	});
}

void UInventoryStatWidget::RefreshFromStats()
{
	// A widget without Stats, or one filled from outside, shows what it's told and nothing else.
	if (Stats.IsEmpty() || bFilledFromOutside)
	{
		return;
	}

	// In a designer, only a preview is worked out, such as on a grid's designer preview. Without one, the widget stays as it was left there,
	// to be seen and laid out, rather than collapsing for the item it doesn't have yet.
	if (IsDesignTime() && !bPreview)
	{
		return;
	}

	// The first stat that applies shows, so one spot shows whichever number an item has.
	int32 ShownIndex = INDEX_NONE;
	float Value = 0.0f;
	float Max = 0.0f;
	for (int32 Index = 0; bGivenSubject && Index < Stats.Num(); ++Index)
	{
		if (ResolveStat(Stats[Index], Value, Max))
		{
			ShownIndex = Index;
			break;
		}
	}

	const bool bShown = ShownIndex != INDEX_NONE;
	if (!bShown)
	{
		Value = 0.0f;
		Max = 0.0f;
	}
	// The named widgets are filled every time, as a Text Block with a text style takes its style's color back whenever it's drawn afresh, such
	// as when its screen opens again. Only On Stat Changed waits for a change.
	const bool bChanged = !bReported || bReportedShown != bShown || ReportedIndex != ShownIndex || ReportedValue != Value || ReportedMax != Max;
	bReported = true;
	bReportedShown = bShown;
	ReportedIndex = ShownIndex;
	ReportedValue = Value;
	ReportedMax = Max;

	// With nothing to show, everything in the widget goes with it, such as a patch behind the number. It never takes the pointer from what
	// it's drawn over.
	if (bShown)
	{
		FillStat(Stats[ShownIndex], Value, Max, /*bCompare*/ false, 0.0f, /*bReport*/ bChanged);
		SetVisibility(ESlateVisibility::HitTestInvisible);
	}
	else
	{
		SetVisibility(bKeepSpaceWhenEmpty ? ESlateVisibility::Hidden : ESlateVisibility::Collapsed);
	}
}

bool UInventoryStatWidget::ResolveStat(const FInventoryStatDisplay& Display, float& OutValue, float& OutMax) const
{
	OutValue = 0.0f;
	OutMax = 0.0f;
	const UInventorySubsystem* Inventory = bPreview ? nullptr : UInventorySubsystem::Get(this);
	if (Display.Source != EInventoryValueSource::Custom)
	{
		if (bPreview)
		{
			return Display.ResolvePreview(Preview, OutValue, OutMax);
		}
		return Inventory && Display.Resolve(*Inventory, Item, CountGiven != INDEX_NONE ? CountGiven : Inventory->GetItemCount(Item), OutValue, OutMax);
	}

	// A Custom number is the game's to work out, for an item, or a preview, that passes the stat's Item Filter.
	const bool bApplies = bPreview
		? Preview.Definition && Preview.Matches(Display.ItemFilter)
		: Inventory && Inventory->GetItemDefinition(Item) && Inventory->MatchesQuery(Item, Display.ItemFilter);
	if (!bApplies || !ResolveCustomValue(Display, OutValue, OutMax))
	{
		OutValue = 0.0f;
		OutMax = 0.0f;
		return false;
	}

	// Whether the stat has a maximum is the stat's Show Max to say, for a Custom number as for any other.
	if (!Display.bShowMax)
	{
		OutMax = 0.0f;
	}
	return !Display.IsHiddenAt(OutValue, OutMax);
}

bool UInventoryStatWidget::ResolveCustomValue_Implementation(const FInventoryStatDisplay& Display, float& OutValue, float& OutMax) const
{
	OutValue = 0.0f;
	OutMax = 0.0f;
	return false;
}

void UInventoryStatWidget::FillStat(const FInventoryStatDisplay& Display, float Value, float Max, bool bCompare, float ComparedValue, bool bReport)
{
	if (LabelText)
	{
		LabelText->SetText(Display.Label);
	}
	if (ValueText)
	{
		// The stat's own Format, such as {Value}%, or else this widget's: the value, or Max Format with a maximum.
		ValueText->SetText(Display.FormatText(Value, Max, MaxFormat));
	}
	if (Bar)
	{
		Bar->SetVisibility(Max > 0.0f ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
		Bar->SetPercent(Max > 0.0f ? FMath::Clamp(Value / Max, 0.0f, 1.0f) : 0.0f);
	}
	TintByFullness(Display, Value, Max);

	// A difference too small to show at this many digits would read as +0.
	const int32 Digits = FMath::Clamp(Display.FractionalDigits, 0, 3);
	const float Difference = bCompare ? Value - ComparedValue : 0.0f;
	const bool bDiffers = FMath::Abs(Difference) >= 0.5f * FMath::Pow(10.0f, -static_cast<float>(Digits));
	if (DifferenceText)
	{
		DifferenceText->SetVisibility(bDiffers ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
		if (bDiffers)
		{
			// Halves round away from zero, as the value's own do.
			FNumberFormattingOptions DifferenceFormat;
			DifferenceFormat.SetMinimumFractionalDigits(0).SetMaximumFractionalDigits(Digits).SetRoundingMode(ERoundingMode::HalfFromZero);
			DifferenceFormat.SetAlwaysSign(true);
			const bool bBetter = (Difference > 0.0f) != Display.bLowerIsBetter;
			DifferenceText->SetText(FText::AsNumber(Difference, &DifferenceFormat));
			DifferenceText->SetColorAndOpacity(FSlateColor(bBetter ? BetterColor : WorseColor));
		}
	}

	if (bReport)
	{
		OnStatChanged(Display, Value, Max, bCompare, Difference);
	}
}

void UInventoryStatWidget::TintByFullness(const FInventoryStatDisplay& Display, float Value, float Max)
{
	// Without a maximum, nothing says how full the stat is, so it isn't tinted. The designer's colors are kept as a stat first tints over
	// them, and only a widget that was tinted is given them back, so a widget no stat ever tints is never touched.
	const bool bTint = Display.bTintByFullness && Max > 0.0f;
	const FLinearColor Tint = bTint ? Display.Colors.Pick(FMath::Clamp(Value / Max, 0.0f, 1.0f)) : FLinearColor::White;
	if (ValueText && (bTint || bValueTextTinted))
	{
		if (!bValueTextTinted)
		{
			DesignerValueTextColor = ValueText->GetColorAndOpacity();
		}
		ValueText->SetColorAndOpacity(bTint ? FSlateColor(Tint) : DesignerValueTextColor);
		bValueTextTinted = bTint;
	}
	if (Bar && (bTint || bBarTinted))
	{
		if (!bBarTinted)
		{
			DesignerBarColor = Bar->GetFillColorAndOpacity();
		}
		Bar->SetFillColorAndOpacity(bTint ? Tint : DesignerBarColor);
		bBarTinted = bTint;
	}
}

void UInventoryStatWidget::HandleRegistryChanged(const FInventoryChangeSet& Changes)
{
	// A row is filled again by its list, and a preview has no item that could change.
	if (Stats.IsEmpty() || !bGivenSubject || bFilledFromOutside || bPreview)
	{
		return;
	}

	// A Custom number may be worked out from other items, so any change may move it. Every other number is the item's own.
	const bool bAnyChangeCounts = Stats.ContainsByPredicate([](const FInventoryStatDisplay& Stat) { return Stat.MayChangeWithOtherItems(); });
	if (bAnyChangeCounts || Changes.Items.Contains(Item))
	{
		RefreshFromStats();
	}
}

void UInventoryStatWidget::WarnIfGivenNothing() const
{
	if (Stats.IsEmpty() || bGivenSubject || bFilledFromOutside)
	{
		return;
	}

	// A widget around it that gives its item to its stat widgets gives it one as soon as it has one to show.
	for (const UWidget* Current = ModularUI::GetEnclosingWidget(*this); Current; Current = ModularUI::GetEnclosingWidget(*Current))
	{
		if (GivesItemToStatWidgets(*Current))
		{
			return;
		}
	}

	// Once for each stat widget class, as a widget placed in many places would otherwise fill the log.
	static TSet<FObjectKey> Warned;
	bool bAlreadyWarned = false;
	Warned.Add(FObjectKey(GetClass()), &bAlreadyWarned);
	if (!bAlreadyWarned)
	{
		UE_LOG(LogInventory, Warning, TEXT("[Inventory UI] %s lists Stats to show, but nothing has given it an item, so it shows nothing. It isn't inside an item widget, a slot, a shortcut widget, a shortcut menu's entry, an equipped item widget or a details panel, which give their item to the stat widgets in their designer. Give it one with Set Item, or with Show Item On Stat Widgets on the widget it's placed in, as that widget is constructed: an unset item will do until there's one to show."),
			*GetPathNameSafe(this));
	}
}

#undef LOCTEXT_NAMESPACE
