#include "Widgets/InventoryItemWidget.h"

#include "Algo/AllOf.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Image.h"
#include "Components/OverlaySlot.h"
#include "Components/ProgressBar.h"
#include "Components/TextBlock.h"
#include "Engine/LocalPlayer.h"
#include "InputCoreTypes.h"

#include "InventorySubsystem.h"
#include "InventoryUISubsystem.h"
#include "InventoryWidgetHelpers.h"
#include "ModularUICursorSubsystem.h"
#include "ModularUIFocus.h"
#include "Widgets/InventoryCellWidget.h"
#include "Widgets/InventoryDragDropOperation.h"
#include "Widgets/InventoryGridWidget.h"
#include "Widgets/InventoryItemDetailsWidget.h"
#include "Widgets/InventorySlotWidget.h"

#if WITH_EDITOR
#include "Editor/WidgetCompilerLog.h"
#endif

void UInventoryItemWidget::PostLoad()
{
	Super::PostLoad();

	// The single meter came before Value Displays, which do all it did. A widget set up with it gets an entry that shows the same tag value
	// in the same Meter and Meter Text, and saves with it from then on, so nothing needs setting up again.
	if (MeterTag_DEPRECATED.IsValid())
	{
		FInventoryValueDisplay& Display = ValueDisplays.AddDefaulted_GetRef();
		Display.Source = EInventoryValueSource::TagValue;
		Display.Tag = MeterTag_DEPRECATED;
		Display.MaxTag = MeterMaxTag_DEPRECATED;
		Display.TextWidget = TEXT("MeterText");
		Display.Format = MeterFormat_DEPRECATED;
		Display.MeterWidget = TEXT("Meter");
		Display.bHideWhenFull = bHideFullMeter_DEPRECATED;
		Display.bTintByFullness = bTintMeter_DEPRECATED;
		Display.Colors = MeterColors_DEPRECATED;
		MeterTag_DEPRECATED = FGameplayTag();
	}

	// Count Format and Hide Count Of One came before Count Text followed Value Displays. A widget that changed them gets a Stack Count display
	// in Count Text that shows the count the same way, and saves with it from then on. One whose displays name Count Text already drops them,
	// as they did nothing there.
	const FName CountTextName = GET_MEMBER_NAME_CHECKED(UInventoryItemWidget, CountText);
	const bool bDisplaysNameCountText = ValueDisplays.ContainsByPredicate([&CountTextName](const FInventoryValueDisplay& Display)
	{
		return Display.TextWidget == CountTextName;
	});
	const TOptional<FInventoryValueDisplay> CountDisplay = InventoryWidgets::MakeCountDisplay(CountFormat_DEPRECATED.ToString(), bHideCountOfOne_DEPRECATED,
		bDisplaysNameCountText);
	if (CountDisplay.IsSet())
	{
		ValueDisplays.Add(CountDisplay.GetValue());
	}
	CountFormat_DEPRECATED = INVTEXT("{Count}");
	bHideCountOfOne_DEPRECATED = false;
}

void UInventoryItemWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();

	if (TagTint)
	{
		DefaultTagTint = TagTint->GetColorAndOpacity();
	}
	DefaultRenderOpacity = GetRenderOpacity();
	FindValueDisplayWidgets();
}

void UInventoryItemWidget::FindValueDisplayWidgets()
{
	// Each display's widgets are found once, with the colors the designer gave them, which a display that doesn't tint goes back to.
	ValueDisplayWidgets.Reset();
	bValueDisplaysShowCount = false;
	bReportsValueDisplays = GetClass()->IsFunctionImplementedInScript(GET_FUNCTION_NAME_CHECKED(UInventoryItemWidget, OnValueDisplayChanged));
	for (const FInventoryValueDisplay& Display : ValueDisplays)
	{
		FValueDisplayWidgets& Widgets = ValueDisplayWidgets.AddDefaulted_GetRef();
		UTextBlock* Text = Display.TextWidget.IsNone() ? nullptr : Cast<UTextBlock>(GetWidgetFromName(Display.TextWidget));
		UProgressBar* DisplayMeter = Display.MeterWidget.IsNone() ? nullptr : Cast<UProgressBar>(GetWidgetFromName(Display.MeterWidget));
		Widgets.Text = Text;
		Widgets.Meter = DisplayMeter;
		Widgets.Frame = Display.FrameWidget.IsNone() ? nullptr : GetWidgetFromName(Display.FrameWidget);
		if (Text)
		{
			Widgets.DefaultTextColor = Text->GetColorAndOpacity();
			bValueDisplaysShowCount |= Text == CountText;
		}
		if (DisplayMeter)
		{
			Widgets.DefaultMeterColor = DisplayMeter->GetFillColorAndOpacity();
		}
	}
}

void UInventoryItemWidget::NativeConstruct()
{
	Super::NativeConstruct();

	// Where it's drawn decides whether it's the item's own spot, which is hovered and fades while the item is held, or only shows it elsewhere,
	// such as in a shortcut slot. In a grid, Make Room leaves that spot empty while the held item is aimed there.
	bInGrid = ModularUI::FindEnclosing<UInventoryGridWidget>(*this) != nullptr;
	bInOwnSpot = bInGrid || ModularUI::FindEnclosing<UInventorySlotWidget>(*this) != nullptr;

	if (UInventoryUISubsystem* Interaction = GetInteraction())
	{
		Interaction->OnHeldItemChanged.AddUniqueDynamic(this, &ThisClass::HandleHeldItemChanged);
		Interaction->OnHoveredItemChanged.AddUniqueDynamic(this, &ThisClass::HandleHoveredItemChanged);
		Interaction->OnSelectedItemChanged.AddUniqueDynamic(this, &ThisClass::HandleSelectedItemChanged);
		Interaction->OnItemPutDown.AddUniqueDynamic(this, &ThisClass::HandleItemPutDown);
		Interaction->OnTargetChanged.AddUniqueDynamic(this, &ThisClass::HandleTargetChanged);
		HoveredItemHighlightHandle = Interaction->OnHoveredItemHighlightChanged.AddUObject(this, &ThisClass::HandleHoveredItemHighlightChanged);
	}
	Refresh();
	RefreshInteraction();

	if (bHeldItemShownPending)
	{
		bHeldItemShownPending = false;
		OnHeldItemShown();
	}
}

void UInventoryItemWidget::NativeDestruct()
{
	if (UInventoryUISubsystem* Interaction = GetInteraction())
	{
		Interaction->OnHeldItemChanged.RemoveDynamic(this, &ThisClass::HandleHeldItemChanged);
		Interaction->OnHoveredItemChanged.RemoveDynamic(this, &ThisClass::HandleHoveredItemChanged);
		Interaction->OnSelectedItemChanged.RemoveDynamic(this, &ThisClass::HandleSelectedItemChanged);
		Interaction->OnItemPutDown.RemoveDynamic(this, &ThisClass::HandleItemPutDown);
		Interaction->OnTargetChanged.RemoveDynamic(this, &ThisClass::HandleTargetChanged);
		Interaction->OnHoveredItemHighlightChanged.Remove(HoveredItemHighlightHandle);
	}
	HoveredItemHighlightHandle.Reset();
	InventoryWidgets::CancelLoad(IconHandle);
	ShownDefinition.Reset();
	ShownPreviewIcon.Reset();
	StopLongPress();

	Super::NativeDestruct();
}

// Content
void UInventoryItemWidget::SetItem(FInventoryItemHandle InItem)
{
	// A widget showing another item, such as one a grid takes from its pool, hasn't been moved aside for it.
	if (InItem != Item)
	{
		bMovedAside = false;
	}
	Item = InItem;
	bPreview = false;
	Refresh();

	// Pooled widgets get reused for other items, which may or may not be held or hovered.
	RefreshInteraction();
}

void UInventoryItemWidget::SetCellLayout(float InCellSize, float InCellGap, bool bInRotated, FIntPoint InMaxCells)
{
	CellSize = InCellSize;
	CellGap = FMath::Max(0.0f, InCellGap);
	bRotated = bInRotated;
	MaxCells = InMaxCells.ComponentMax(FIntPoint::ZeroValue);
	ApplyCellLayout();
}

void UInventoryItemWidget::ShowHeldItem(float InCellSize, float InCellGap)
{
	const UInventoryUISubsystem* Interaction = GetInteraction();
	bDragVisual = true;
	SetVisibility(ESlateVisibility::HitTestInvisible);
	SetCellLayout(InCellSize, InCellGap, Interaction && Interaction->IsHeldRotated());
	SetItem(Interaction ? Interaction->GetHeldItem() : FInventoryItemHandle());

	// Not as the held item moves from cell to cell. A drag visual is built only as the drag starts, so it waits until then.
	if (Item.IsSet() && Item != ShownHeldItem)
	{
		ShownHeldItem = Item;
		bHeldItemShownPending = true;
	}
	if (bHeldItemShownPending && GetCachedWidget().IsValid())
	{
		bHeldItemShownPending = false;
		OnHeldItemShown();
	}
}

void UInventoryItemWidget::HideHeldItem()
{
	ShownHeldItem = FInventoryItemHandle();
	bHeldItemShownPending = false;
	SetVisibility(ESlateVisibility::Collapsed);
}

void UInventoryItemWidget::ShowPreview(const FInventoryItemPreview& InPreview, float InCellSize, float InCellGap)
{
	Item = FInventoryItemHandle();
	Preview = InPreview;
	bPreview = true;
	CellSize = InCellSize;
	CellGap = FMath::Max(0.0f, InCellGap);
	bRotated = InPreview.bRotated;
	Refresh();

	if (bHovered != Preview.bHighlighted)
	{
		bHovered = Preview.bHighlighted;
		OnHoveredChanged(bHovered);
		RefreshHighlight();
		NativeOnInteractionChanged();
	}
}

const UInventoryItemDefinition* UInventoryItemWidget::GetDefinition() const
{
	if (bPreview)
	{
		return Preview.Definition;
	}

	const UInventorySubsystem* Inventory = UInventorySubsystem::Get(this);
	return Inventory ? Inventory->GetItemDefinition(Item) : nullptr;
}

int32 UInventoryItemWidget::GetCount() const
{
	if (bPreview)
	{
		return Preview.Count;
	}

	const UInventoryUISubsystem* Interaction = GetInteraction();
	if (bDragVisual && Interaction)
	{
		return Interaction->GetHeldCount();
	}

	// In its own spot, what's left while part of the stack is held.
	const UInventorySubsystem* Inventory = UInventorySubsystem::Get(this);
	const int32 ItemCount = Inventory ? Inventory->GetItemCount(Item) : 0;
	return InventoryWidgets::GetCountLeftInSpot(ItemCount, GetHeldCount());
}

int32 UInventoryItemWidget::GetHeldCount() const
{
	const UInventoryUISubsystem* Interaction = bPreview ? nullptr : GetInteraction();
	if (!Interaction)
	{
		return 0;
	}
	if (bDragVisual)
	{
		return Interaction->GetHeldCount();
	}
	return Item.IsSet() && Interaction->GetHeldItem() == Item ? Interaction->GetHeldCount() : 0;
}

void UInventoryItemWidget::Refresh()
{
	// Widgets made in the designer, such as a grid's preview, aren't initialized as in game, so they find them here.
	if (ValueDisplayWidgets.Num() != ValueDisplays.Num())
	{
		FindValueDisplayWidgets();
	}

	const UInventoryItemDefinition* Definition = GetDefinition();
	UTexture2D* PreviewIcon = bPreview ? Preview.Icon.Get() : nullptr;
	if (Definition != ShownDefinition.Get() || PreviewIcon != ShownPreviewIcon.Get())
	{
		ShownDefinition = Definition;
		ShownPreviewIcon = PreviewIcon;
		if (PreviewIcon && Icon)
		{
			// A preview's own icon is there already, so it's shown at once, the way the definition's is once it has loaded.
			InventoryWidgets::CancelLoad(IconHandle);
			Icon->SetBrushFromTexture(PreviewIcon, /*bMatchSize*/ true);
			Icon->SetVisibility(ESlateVisibility::HitTestInvisible);
		}
		else
		{
			InventoryWidgets::ShowIcon(Icon, Definition, IconHandle);
		}
	}
	ApplyCellLayout();

	if (NameText)
	{
		NameText->SetText(Definition ? Definition->DisplayName : FText::GetEmpty());
	}
	if (CountText && !bValueDisplaysShowCount)
	{
		// While no Value Display names it, it shows a stack's count, a count of one included, with no setup. A Stack Count display in it
		// changes how.
		const int32 Count = GetCount();
		const bool bShowCount = Definition && Definition->GetMaxStackSize() > 1;
		CountText->SetText(FText::AsNumber(Count));
		CountText->SetVisibility(bShowCount ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	}
	if (DetailsTooltip)
	{
		DetailsTooltip->SetItem(Item);
	}
	RefreshValueDisplays();
	RefreshTagTint();
	RefreshHighlight();

	NativeOnItemChanged();
	OnItemChanged();
}

void UInventoryItemWidget::RefreshValueDisplays()
{
	if (ValueDisplays.IsEmpty())
	{
		return;
	}

	// A pooled widget may now show another item, whose displays report afresh.
	const UInventoryItemDefinition* ShownDefinitionNow = GetDefinition();
	if (Item != ReportedItem || ShownDefinitionNow != ReportedDefinition.Get())
	{
		ReportedItem = Item;
		ReportedDefinition = ShownDefinitionNow;
		for (FValueDisplayWidgets& Widgets : ValueDisplayWidgets)
		{
			Widgets.bReported = false;
		}
	}

	// Each named widget shows the first display that applies to the item, and each group only its first display that applies. A widget
	// no shown display claims is collapsed.
	struct FValueReport
	{
		int32 Index;
		bool bShown;
		float Value;
		float Max;
	};
	TArray<FValueReport, TInlineAllocator<8>> Reports;
	TSet<const UWidget*> Claimed;
	TSet<UWidget*> Named;
	TSet<FName> ShownGroups;
	for (int32 Index = 0; Index < ValueDisplays.Num() && ValueDisplayWidgets.IsValidIndex(Index); ++Index)
	{
		const FInventoryValueDisplay& Display = ValueDisplays[Index];
		const FValueDisplayWidgets& Widgets = ValueDisplayWidgets[Index];
		UTextBlock* Text = Widgets.Text.Get();
		UProgressBar* DisplayMeter = Widgets.Meter.Get();
		UWidget* Frame = Widgets.Frame.Get();
		for (UWidget* Widget : { static_cast<UWidget*>(Text), static_cast<UWidget*>(DisplayMeter), Frame })
		{
			if (Widget)
			{
				Named.Add(Widget);
			}
		}

		float Value = 0.0f;
		float Max = 0.0f;
		const bool bGroupTaken = !Display.Group.IsNone() && ShownGroups.Contains(Display.Group);
		const bool bShown = !bGroupTaken && ResolveValueDisplay(Display, Value, Max);
		Reports.Add({ Index, bShown, bShown ? Value : 0.0f, bShown ? Max : 0.0f });
		if (!bShown)
		{
			continue;
		}
		if (!Display.Group.IsNone())
		{
			ShownGroups.Add(Display.Group);
		}

		// Without a maximum, nothing says how full it is, so it's neither tinted nor filled.
		const bool bHasMax = Max > 0.0f;
		const float Fraction = bHasMax ? FMath::Clamp(Value / Max, 0.0f, 1.0f) : 0.0f;
		const bool bTint = Display.bTintByFullness && bHasMax;
		if (Text && !Claimed.Contains(Text))
		{
			Claimed.Add(Text);
			Text->SetText(Display.FormatText(Value, Max));
			Text->SetColorAndOpacity(bTint ? FSlateColor(Display.Colors.Pick(Fraction)) : Widgets.DefaultTextColor);
			Text->SetVisibility(ESlateVisibility::HitTestInvisible);
		}
		if (DisplayMeter && !Claimed.Contains(DisplayMeter))
		{
			Claimed.Add(DisplayMeter);
			DisplayMeter->SetPercent(bHasMax ? Fraction : 1.0f);
			DisplayMeter->SetFillColorAndOpacity(bTint ? Display.Colors.Pick(Fraction) : Widgets.DefaultMeterColor);
			DisplayMeter->SetVisibility(ESlateVisibility::HitTestInvisible);
		}
		if (Frame && !Claimed.Contains(Frame))
		{
			Claimed.Add(Frame);
			Frame->SetVisibility(ESlateVisibility::HitTestInvisible);
		}
	}

	for (UWidget* Widget : Named)
	{
		if (!Claimed.Contains(Widget))
		{
			Widget->SetVisibility(ESlateVisibility::Collapsed);
		}
	}

	// Once every widget shows what it will, so what the event does goes on top.
	for (const FValueReport& Report : Reports)
	{
		ReportValueDisplay(Report.Index, Report.bShown, Report.Value, Report.Max);
	}
}

void UInventoryItemWidget::ReportValueDisplay(int32 Index, bool bShown, float Value, float Max)
{
	if (!ValueDisplays.IsValidIndex(Index) || !ValueDisplayWidgets.IsValidIndex(Index))
	{
		return;
	}

	FValueDisplayWidgets& Widgets = ValueDisplayWidgets[Index];
	const bool bChanged = !Widgets.bReported || Widgets.bReportedShown != bShown || Widgets.ReportedValue != Value || Widgets.ReportedMax != Max;
	if (!bChanged)
	{
		return;
	}
	Widgets.bReported = true;
	Widgets.bReportedShown = bShown;
	Widgets.ReportedValue = Value;
	Widgets.ReportedMax = Max;

	const float Fraction = Max > 0.0f ? FMath::Clamp(Value / Max, 0.0f, 1.0f) : 0.0f;
	NativeOnValueDisplayChanged(Index, ValueDisplays[Index], bShown, Value, Max, Fraction);
	if (bReportsValueDisplays)
	{
		OnValueDisplayChanged(Index, ValueDisplays[Index], bShown, Value, Max, Fraction);
	}
}

bool UInventoryItemWidget::ResolveValueDisplay(const FInventoryValueDisplay& Display, float& OutValue, float& OutMax) const
{
	OutValue = 0.0f;
	OutMax = 0.0f;
	const UInventoryItemDefinition* Definition = GetDefinition();
	if (!Definition)
	{
		return false;
	}

	// A real item's numbers come from the inventory, the same way as anywhere else they're shown.
	const FInventoryItemPreview* Shown = GetPreview();
	if (!Shown && Display.Source != EInventoryValueSource::Custom)
	{
		const UInventorySubsystem* Inventory = UInventorySubsystem::Get(this);
		return Inventory && Display.Resolve(*Inventory, Item, GetCount(), OutValue, OutMax);
	}
	if (!MatchesShownItem(Display.ItemFilter))
	{
		return false;
	}

	switch (Display.Source)
	{
	case EInventoryValueSource::Custom:
		if (!ResolveCustomValue(Display, OutValue, OutMax))
		{
			return false;
		}
		break;
	case EInventoryValueSource::StackCount:
	{
		// A preview has no item, so its numbers come from the preview and its definition, filled the way the registry fills an item's.
		const int32 Count = GetCount();
		const int32 MaxStackSize = Definition->GetMaxStackSize();
		if (MaxStackSize <= 1 || (Display.bHideSingle && Count <= 1))
		{
			return false;
		}
		OutValue = static_cast<float>(Count);
		OutMax = static_cast<float>(MaxStackSize);
		break;
	}
	case EInventoryValueSource::TagValue:
		if (!Shown || !Display.Tag.IsValid() || !Shown->FindTagValue(Display.Tag, OutValue))
		{
			return false;
		}
		if (!Display.MaxTag.IsValid() || !Shown->FindTagValue(Display.MaxTag, OutMax))
		{
			const FInventoryTagValue* Starting = Definition->FindTagValue(Display.Tag);
			OutMax = Starting ? Starting->Value : 0.0f;
		}
		break;
	}

	return !Display.IsHiddenAt(OutValue, OutMax);
}

bool UInventoryItemWidget::ResolveCustomValue_Implementation(const FInventoryValueDisplay& Display, float& OutValue, float& OutMax) const
{
	OutValue = 0.0f;
	OutMax = 0.0f;
	return false;
}

bool UInventoryItemWidget::MatchesShownItem(const FInventoryItemQuery& Filter) const
{
	if (Filter.IsEmpty())
	{
		return true;
	}

	const FInventoryItemPreview* Shown = GetPreview();
	if (!Shown)
	{
		const UInventorySubsystem* Inventory = UInventorySubsystem::Get(this);
		return Inventory && Inventory->MatchesQuery(Item, Filter);
	}

	const UInventoryItemDefinition* Definition = Shown->Definition;
	if (!Definition)
	{
		return false;
	}
	const bool bDefinitionMatches = Filter.Definitions.IsEmpty() || Filter.Definitions.ContainsByPredicate([Definition](const TObjectPtr<UInventoryItemDefinition>& Each)
	{
		return Each.Get() == Definition;
	});
	return bDefinitionMatches
		&& InventoryTags::PassesQuery(Filter.TagQuery, Definition->Tags)
		&& Algo::AllOf(Filter.ValueConditions, [Shown](const FInventoryTagValueCondition& Condition)
		{
			float Value = 0.0f;
			Shown->FindTagValue(Condition.Tag, Value);
			return Condition.Test(Value);
		});
}

#if WITH_EDITOR
void UInventoryItemWidget::ValidateCompiledWidgetTree(const UWidgetTree& BlueprintWidgetTree, IWidgetCompilerLog& CompileLog) const
{
	Super::ValidateCompiledWidgetTree(BlueprintWidgetTree, CompileLog);

	// A name that's misspelt, or names the wrong kind of widget, would otherwise just show nothing.
	auto CheckNamed = [&BlueprintWidgetTree, &CompileLog](int32 Index, FName Name, const UClass* Expected, const TCHAR* Field)
	{
		if (Name.IsNone())
		{
			return;
		}
		const UWidget* Found = BlueprintWidgetTree.FindWidget(Name);
		if (!Found)
		{
			CompileLog.Warning(FText::Format(NSLOCTEXT("InventoryItemWidget", "MissingValueWidget", "Value Displays {0}: {1} names {2}, but the designer has no widget by that name."),
				FText::AsNumber(Index), FText::FromString(Field), FText::FromName(Name)));
		}
		else if (Expected && !Found->IsA(Expected))
		{
			CompileLog.Warning(FText::Format(NSLOCTEXT("InventoryItemWidget", "WrongValueWidget", "Value Displays {0}: {1} names {2}, which is a {3}, not a {4}."),
				FText::AsNumber(Index), FText::FromString(Field), FText::FromName(Name), Found->GetClass()->GetDisplayNameText(), Expected->GetDisplayNameText()));
		}
	};

	for (int32 Index = 0; Index < ValueDisplays.Num(); ++Index)
	{
		const FInventoryValueDisplay& Display = ValueDisplays[Index];
		CheckNamed(Index, Display.TextWidget, UTextBlock::StaticClass(), TEXT("Text Widget"));
		CheckNamed(Index, Display.MeterWidget, UProgressBar::StaticClass(), TEXT("Meter Widget"));
		CheckNamed(Index, Display.FrameWidget, nullptr, TEXT("Frame Widget"));
		if (Display.Source == EInventoryValueSource::TagValue && !Display.Tag.IsValid())
		{
			CompileLog.Warning(FText::Format(NSLOCTEXT("InventoryItemWidget", "NoValueTag", "Value Displays {0} shows a Tag Value but has no Tag, so it never shows."), FText::AsNumber(Index)));
		}
	}

	// Once a display names Count Text, Count Text shows only what the displays show there, so without a Stack Count display among them, stacks
	// show no count. A new display names it by default.
	const FName CountTextName = GET_MEMBER_NAME_CHECKED(UInventoryItemWidget, CountText);
	const UWidget* CountTextWidget = BlueprintWidgetTree.FindWidget(CountTextName);
	int32 FirstInCountText = INDEX_NONE;
	bool bStackCountInCountText = false;
	for (int32 Index = 0; Index < ValueDisplays.Num(); ++Index)
	{
		if (ValueDisplays[Index].TextWidget == CountTextName)
		{
			FirstInCountText = FirstInCountText == INDEX_NONE ? Index : FirstInCountText;
			bStackCountInCountText |= ValueDisplays[Index].Source == EInventoryValueSource::StackCount;
		}
	}
	if (CountTextWidget && CountTextWidget->IsA<UTextBlock>() && FirstInCountText != INDEX_NONE && !bStackCountInCountText)
	{
		CompileLog.Warning(FText::Format(NSLOCTEXT("InventoryItemWidget", "CountTextWithoutStackCount", "Value Displays {0} shows in Count Text, so Count Text shows only what Value Displays show there, and stacks show no count. Add a Stack Count display in Count Text, in the same Group after it, or set this one's Text Widget to another Text Block, or None."),
			FText::AsNumber(FirstInCountText)));
	}

	// Tag Colors color Tag Tint alone, so without one they'd color nothing, without a word. Only where the Blueprint has a designer of its
	// own: one made from another item widget's Blueprint shows that one's designer, which was checked as it compiled.
	const UWidget* TagTintWidget = BlueprintWidgetTree.FindWidget(GET_MEMBER_NAME_CHECKED(UInventoryItemWidget, TagTint));
	if (TagColors.Num() > 0 && BlueprintWidgetTree.RootWidget && !(TagTintWidget && TagTintWidget->IsA<UImage>()))
	{
		CompileLog.Warning(NSLOCTEXT("InventoryItemWidget", "TagColorsWithoutTagTint", "Tag Colors has entries, but the designer has no Image named TagTint, so they color nothing. Add an Image named TagTint, such as a border around the icon, or empty Tag Colors."));
	}

	// The item acted on and the item the player is on can show at once, such as while another item is chosen for one.
	if (bHighlightWhenSelected && BlueprintWidgetTree.FindWidget(GET_MEMBER_NAME_CHECKED(UInventoryItemWidget, SelectedMarker)))
	{
		CompileLog.Note(NSLOCTEXT("InventoryItemWidget", "SelectedMarkerWithHighlight", "The widget has a Selected Marker, and Highlight When Selected is on, so the item acted on shows Highlight as well, the same look as the item the player points at or steps to. Untick Highlight When Selected, so the two never look alike."));
	}
}
#endif

void UInventoryItemWidget::RefreshTagTint()
{
	if (!TagTint)
	{
		return;
	}

	FGameplayTagContainer ItemTags;
	if (const FInventoryItemPreview* Shown = GetPreview())
	{
		ItemTags = Shown->Definition ? Shown->Definition->Tags : FGameplayTagContainer();
	}
	else if (const UInventorySubsystem* Inventory = UInventorySubsystem::Get(this))
	{
		ItemTags = Inventory->GetEffectiveItemTags(Item);
	}
	const FLinearColor* TagColor = InventoryWidgets::FindTagColor(TagColors, ItemTags);
	TagTint->SetColorAndOpacity(TagColor ? *TagColor : DefaultTagTint);
}

void UInventoryItemWidget::ApplyCellLayout()
{
	if (!Icon || CellSize <= 0.0f)
	{
		return;
	}

	// The icon has the shape of the item's cells, so it's never stretched. The widget covers the cells and the gaps between them, turned, up to
	// Max Cells. Without an item it's one cell, so a slot that empties goes back to a cell's size rather than keeping its last item's.
	const UInventoryItemDefinition* Definition = GetDefinition();
	const InventoryWidgets::FItemCellLayout Layout = InventoryWidgets::GetItemCellLayout(Definition ? Definition->Size : FIntPoint::ZeroValue, MaxCells,
		CellSize, CellGap, bRotated);

	// Laid out unturned in the middle of the widget, then turned around its center, so it covers the item's turned cells.
	const FVector2f Overhang = FVector2f(Layout.Area - Layout.IconSize) * 0.5f;
	Icon->SetDesiredSizeOverride(Layout.IconSize);
	Icon->SetRenderTransformAngle(bRotated ? 90.0f : 0.0f);

	// An icon with nothing to show keeps its space, so the widget still has the size of its cells.
	if (Icon->GetVisibility() == ESlateVisibility::Collapsed)
	{
		Icon->SetVisibility(ESlateVisibility::Hidden);
	}

	// The Overlay has the turned size and would squeeze the unturned icon into it, so the icon may hang over its edges; with gaps, the
	// padding also centers it on the widget.
	if (UOverlaySlot* IconSlot = Cast<UOverlaySlot>(Icon->Slot))
	{
		IconSlot->SetPadding(FMargin(Overhang.X, Overhang.Y));
	}
}

// Held and hovered
UInventoryUISubsystem* UInventoryItemWidget::GetInteraction() const
{
	return UInventoryUISubsystem::Get(GetOwningLocalPlayer());
}

void UInventoryItemWidget::HandleHeldItemChanged()
{
	// A widget standing in for the held item, such as a drag visual, follows the hold: turned as it's turned, and gone once nothing is held,
	// such as after a right-click or a gamepad's B puts the item back mid-drag.
	const UInventoryUISubsystem* Interaction = GetInteraction();
	if (bDragVisual && Interaction && Interaction->IsHolding())
	{
		bRotated = Interaction->IsHeldRotated();
		Refresh();
	}
	else if (bDragVisual)
	{
		HideHeldItem();
	}
	RefreshInteraction();
}

void UInventoryItemWidget::HandleHoveredItemChanged(FInventoryItemHandle HoveredItem)
{
	RefreshInteraction();
}

void UInventoryItemWidget::HandleSelectedItemChanged(FInventoryItemHandle SelectedItem)
{
	RefreshInteraction();
}

void UInventoryItemWidget::HandleItemPutDown(FInventoryItemHandle PutDownItem, EInventoryHoldEvent Event)
{
	// Only where the item now is, not on what stands in for the held item.
	if (!bDragVisual && !bPreview && Item.IsSet() && PutDownItem == Item)
	{
		OnPutDown(Event);
	}
}

void UInventoryItemWidget::HandleTargetChanged()
{
	// Where the held item is aimed decides only how its own spot shows, with Make Room, so the other items' widgets have nothing to do.
	const UInventoryUISubsystem* Interaction = GetInteraction();
	if (Interaction && Item.IsSet() && Interaction->GetHeldItem() == Item)
	{
		RefreshInteraction();
	}
}

void UInventoryItemWidget::HandleHoveredItemHighlightChanged()
{
	// Only the hovered item's widget in its own spot can light or go out, so the others have nothing to do.
	const UInventoryUISubsystem* Interaction = GetInteraction();
	if (bHovered || (bInOwnSpot && Interaction && Item.IsSet() && Interaction->GetHoveredItem() == Item))
	{
		RefreshInteraction();
	}
}

void UInventoryItemWidget::SetMovedAside(bool bInMovedAside)
{
	bMovedAside = bInMovedAside;
	OnMovedAside(bMovedAside);
	NativeOnInteractionChanged();
}

void UInventoryItemWidget::RefreshInteraction()
{
	// A preview keeps the look it was given.
	if (bPreview)
	{
		return;
	}

	// A drag visual stands in for the held item, so it is never held or hovered itself.
	const UInventoryUISubsystem* Interaction = bDragVisual || !Item.IsSet() ? nullptr : GetInteraction();

	// Held whole, the item in its own spot, in a grid, slot or list entry, fades as Left Behind Opacity says; anywhere else, such as a shortcut
	// slot, it only shows the item, as it is. With only part of the stack held, the spot shows what's left, as it is. With Make Room, its spot in
	// a grid is empty while the held item is aimed at that grid, whatever Left Behind Opacity says, as the items in its way may move into it.
	// Where it's drawn is only known once it's constructed, so the fade is worked out each time and set as it changes.
	bool bChanged = false;
	const UInventorySubsystem* Inventory = UInventorySubsystem::Get(this);
	const int32 HeldNow = Interaction && Interaction->GetHeldItem() == Item ? Interaction->GetHeldCount() : 0;
	const int32 ItemCount = Inventory ? Inventory->GetItemCount(Item) : 0;
	const bool bNowHeld = HeldNow > 0 && HeldNow >= ItemCount;
	const bool bNowPartlyHeld = HeldNow > 0 && !bNowHeld;
	const bool bSpotLeftToMakeRoom = bNowHeld && bInGrid && Inventory && Interaction->GetStyle().PutOnAnotherItem == EInventoryPutOnItem::MakeRoom
		&& Interaction->GetTargetContainer() == Inventory->GetItemContainer(Item);
	const float SpotOpacity = !bNowHeld || !bInOwnSpot ? 1.0f : bSpotLeftToMakeRoom ? 0.0f : LeftBehindOpacity;
	if (SpotOpacity != ShownSpotOpacity)
	{
		ShownSpotOpacity = SpotOpacity;
		SetRenderOpacity(DefaultRenderOpacity * SpotOpacity);
	}
	if (bNowHeld != bHeld)
	{
		bHeld = bNowHeld;
		bChanged = true;
		OnHeldChanged(bHeld);
	}

	// What's left changed, such as after a split: Count Text and Value Displays show it.
	if (bNowPartlyHeld != bPartlyHeld || (bNowPartlyHeld && HeldNow != ShownHeldCount))
	{
		bPartlyHeld = bNowPartlyHeld;
		ShownHeldCount = bNowPartlyHeld ? HeldNow : 0;
		bChanged = true;
		Refresh();
	}

	// The item the highlight is on: the hovered item, while the highlight is on its spot. Only its own spot, in a grid, slot or list entry, is
	// hovered; a widget that only shows the item elsewhere, such as a shortcut slot or an equipped item's display, isn't, so the hover lights the
	// item in one place. The hovered item can stay while the highlight is somewhere else, such as on this item's menu, or while keyboard focus is
	// outside the game, for details panels, but the hover doesn't light it then. While something is held, its preview shows where it goes, and a
	// drag sends no hover events to keep this up to date.
	const bool bNowHovered = bInOwnSpot && Interaction && !Interaction->IsHolding() && Interaction->IsHoveredItemHighlighted()
		&& Interaction->GetHoveredItem() == Item;
	if (bNowHovered != bHovered)
	{
		bHovered = bNowHovered;
		bChanged = true;
		OnHoveredChanged(bHovered);
	}

	const bool bNowSelected = Interaction && Interaction->GetSelectedItem() == Item;
	if (bNowSelected != bSelected)
	{
		bSelected = bNowSelected;
		bChanged = true;
		OnSelectedChanged(bSelected);
	}

	if (bChanged)
	{
		RefreshHighlight();
		NativeOnInteractionChanged();
	}
}

void UInventoryItemWidget::SetHoverShownByOwner(bool bOwnerShows)
{
	if (bOwnerShows != bHoverShownByOwner)
	{
		bHoverShownByOwner = bOwnerShows;
		RefreshHighlight();
	}
}

void UInventoryItemWidget::RefreshHighlight()
{
	// Hidden, not collapsed, so nothing moves. A drag visual stands in for the held item, so it's never highlighted itself.
	if (Background)
	{
		Background->SetVisibility(bDragVisual ? ESlateVisibility::Hidden : ESlateVisibility::HitTestInvisible);
	}

	// A preview drawn lit is hovered, and shows the highlight whatever lights it in game. A slot that shows the highlight itself keeps the
	// hover from lighting its item too.
	const bool bLitByHover = bHovered && ((bHighlightWhenHovered && !bHoverShownByOwner) || bPreview);
	const bool bLitBySelection = bSelected && bHighlightWhenSelected;
	const bool bNowHighlighted = !bDragVisual && (bLitByHover || bLitBySelection);
	if (Highlight)
	{
		Highlight->SetVisibility(bNowHighlighted ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Hidden);
	}

	// The item acted on, in a look of its own, whatever Highlight shows.
	if (SelectedMarker)
	{
		SelectedMarker->SetVisibility(bSelected && !bDragVisual ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Hidden);
	}
	if (bNowHighlighted != bHighlighted)
	{
		bHighlighted = bNowHighlighted;
		OnHighlightChanged(bHighlighted);
	}
}

// Mouse
FReply UInventoryItemWidget::NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	const bool bLeft = InMouseEvent.GetEffectingButton() == EKeys::LeftMouseButton;
	const bool bRight = InMouseEvent.GetEffectingButton() == EKeys::RightMouseButton;
	if (bDragVisual || (!bLeft && !bRight))
	{
		return Super::NativeOnMouseButtonDown(InGeometry, InMouseEvent);
	}

	FReply Reply = FReply::Unhandled();
	if (bLeft)
	{
		// A touch is a left press too, and held long enough, it's a long press.
		bPressed = true;
		bLongPressed = false;
		if (InMouseEvent.IsTouchEvent())
		{
			StartLongPress(InMouseEvent);
		}
		Reply = FReply::Handled().DetectDrag(TakeWidget(), EKeys::LeftMouseButton);
	}
	else if (RightClick(InMouseEvent))
	{
		Reply = FReply::Handled();
	}

	// Items take no focus, so Slate would give the press's focus to whatever around the item does, never a cell, and keys would then go on
	// from there. The cell under the press takes it instead, as the mouse's focus: the highlight is where the player pressed, as Modular UI's
	// highlight rule says, even under a pointer that hasn't moved.
	if (Reply.IsEventHandled())
	{
		if (UInventoryCellWidget* Cell = FindCellAt(InMouseEvent.GetScreenSpacePosition()))
		{
			Reply.SetUserFocus(Cell->TakeWidget(), EFocusCause::Mouse);
		}
	}
	return Reply;
}

FReply UInventoryItemWidget::NativeOnMouseButtonUp(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	// A click needs the press to have been here too, and the mouse leaving the item forgets the press. A press that turned into a drag
	// ends on the drop target instead, and a release whose press began elsewhere does nothing, such as at the end of a drag whose item
	// was put back with a right-click.
	if (!bDragVisual && InMouseEvent.GetEffectingButton() == EKeys::LeftMouseButton)
	{
		StopLongPress();
		if (bPressed)
		{
			bPressed = false;
			Click(InMouseEvent);
		}
		return FReply::Handled();
	}
	return Super::NativeOnMouseButtonUp(InGeometry, InMouseEvent);
}

FReply UInventoryItemWidget::NativeOnMouseButtonDoubleClick(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	if (!bDragVisual && InMouseEvent.GetEffectingButton() == EKeys::LeftMouseButton && DoubleClick(InMouseEvent))
	{
		return FReply::Handled();
	}

	// Otherwise the second click is a press like the first.
	return NativeOnMouseButtonDown(InGeometry, InMouseEvent);
}

bool UInventoryItemWidget::DoubleClick(const FPointerEvent& MouseEvent)
{
	const UInventorySubsystem* Inventory = UInventorySubsystem::Get(this);
	UInventoryUISubsystem* Interaction = GetInteraction();
	const EInventoryItemPress Press = Interaction ? Interaction->GetStyle().DoubleClick : EInventoryItemPress::None;
	if (bDragVisual || !Inventory || !Interaction || !Item.IsSet() || Press == EInventoryItemPress::None)
	{
		return false;
	}

	// The first click may have picked the item up, as Left Click says. The double-click is what was meant, so that's undone first.
	bPressed = false;
	if (Interaction->GetHeldItem() == Item)
	{
		Interaction->CancelHold();
	}
	Interaction->PressPlacement(Inventory->GetItemContainer(Item), GetPlacementAt(MouseEvent.GetScreenSpacePosition()), Press);
	return true;
}

void UInventoryItemWidget::Click(const FPointerEvent& MouseEvent)
{
	const UInventorySubsystem* Inventory = UInventorySubsystem::Get(this);
	UInventoryUISubsystem* Interaction = GetInteraction();
	if (bDragVisual || !Inventory || !Interaction)
	{
		return;
	}

	// With a gamepad, the press is its Accept, which Common UI turns into a left press at the focused cell, reaching the item drawn over it. A
	// real mouse press would have made the player point before reaching here.
	const UModularUICursorSubsystem* CursorSubsystem = UModularUICursorSubsystem::Get(GetOwningLocalPlayer());
	const bool bGamepad = CursorSubsystem && CursorSubsystem->GetNavigationInput() == EModularNavigationInput::Gamepad;
	const bool bTransfer = !bGamepad && MouseEvent.IsShiftDown() && Interaction->GetStyle().bShiftClickTransfers && Interaction->GetTransferContainer().IsSet();
	if (bTransfer)
	{
		Interaction->TransferItem(Item);
	}
	else
	{
		const EInventoryItemPress Press = InventoryWidgets::GetLeftPress(Interaction->GetStyle(), bGamepad);
		Interaction->PressPlacement(Inventory->GetItemContainer(Item), GetPlacementAt(MouseEvent.GetScreenSpacePosition()), Press);
	}
}

bool UInventoryItemWidget::RightClick(const FPointerEvent& MouseEvent)
{
	// While an item is held, the style can make a right-click put it back or turn it instead. The screen does that, anywhere on it.
	const UInventorySubsystem* Inventory = UInventorySubsystem::Get(this);
	UInventoryUISubsystem* Interaction = GetInteraction();
	if (bDragVisual || !Inventory || !Interaction || (Interaction->IsHolding() && Interaction->GetStyle().HeldRightClick != EInventoryHeldRightClick::AsUsual))
	{
		return false;
	}

	switch (Interaction->GetStyle().RightClick)
	{
	case EInventoryItemPress::OpenItemMenu:
		Interaction->RequestItemMenu(Item);
		return true;
	case EInventoryItemPress::PickUp:
		Interaction->PressPlacement(Inventory->GetItemContainer(Item), GetPlacementAt(MouseEvent.GetScreenSpacePosition()), EInventoryItemPress::PickUp);
		return true;
	case EInventoryItemPress::DefaultAction:
		Interaction->RequestDefaultAction(Item);
		return true;
	case EInventoryItemPress::None:
		break;
	}
	return false;
}

void UInventoryItemWidget::NativeOnMouseEnter(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	Super::NativeOnMouseEnter(InGeometry, InMouseEvent);
	if (bDragVisual)
	{
		return;
	}

	if (MouseTooltipClass && !DetailsTooltip)
	{
		DetailsTooltip = CreateWidget<UInventoryItemDetailsWidget>(this, MouseTooltipClass);
		SetToolTip(DetailsTooltip);
	}
	if (DetailsTooltip)
	{
		DetailsTooltip->SetItem(Item);
	}

	// The pointer moving onto the item gives the highlight to the cell under it, or its slot, which makes it the hovered item, as Modular UI's
	// highlight rule says: not the item itself, so nothing appearing under a still pointer takes the highlight.
}

void UInventoryItemWidget::NativeOnMouseLeave(const FPointerEvent& InMouseEvent)
{
	Super::NativeOnMouseLeave(InMouseEvent);

	// A click needs the press and the release on the item. Whether the item stays hovered is the highlight's to say, as it moves.
	bPressed = false;
	StopLongPress();
}

void UInventoryItemWidget::NativeOnDragDetected(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent, UDragDropOperation*& OutOperation)
{
	bPressed = false;
	StopLongPress();

	// The finger already did a long press, such as opening the item's menu, so moving it now picks nothing up.
	if (bLongPressed)
	{
		bLongPressed = false;
		return;
	}
	OutOperation = BeginMouseDrag(InMouseEvent);
}

void UInventoryItemWidget::StartLongPress(const FPointerEvent& TouchEvent)
{
	StopLongPress();
	const UInventoryUISubsystem* Interaction = GetInteraction();
	if (bDragVisual || !Interaction || Interaction->GetStyle().LongPress == EInventoryItemPress::None)
	{
		return;
	}

	const FVector2D Position = TouchEvent.GetScreenSpacePosition();
	const float Delay = FMath::Max(0.1f, Interaction->GetStyle().LongPressTime);
	LongPressHandle = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateWeakLambda(this, [this, Position](float)
	{
		LongPressHandle = FTSTicker::FDelegateHandle();
		HandleLongPress(Position);
		return false;
	}), Delay);
}

void UInventoryItemWidget::StopLongPress()
{
	FTSTicker::GetCoreTicker().RemoveTicker(LongPressHandle);
	LongPressHandle = FTSTicker::FDelegateHandle();
}

void UInventoryItemWidget::HandleLongPress(const FVector2D& ScreenPosition)
{
	// Only while the finger is still on the item and hasn't started a drag.
	const UInventorySubsystem* Inventory = UInventorySubsystem::Get(this);
	UInventoryUISubsystem* Interaction = GetInteraction();
	if (!bPressed || !Inventory || !Interaction || !Item.IsSet())
	{
		return;
	}

	bPressed = false;
	bLongPressed = true;
	Interaction->PressPlacement(Inventory->GetItemContainer(Item), GetPlacementAt(ScreenPosition), Interaction->GetStyle().LongPress);
}

UInventoryDragDropOperation* UInventoryItemWidget::BeginMouseDrag(const FPointerEvent& MouseEvent)
{
	// While an item is held, such as part of this stack after a split, the drag carries it, whichever item it starts on.
	const UInventoryUISubsystem* Interaction = GetInteraction();
	if (Interaction && Interaction->IsHolding())
	{
		return BeginDrag(0);
	}
	return BeginDrag(MouseEvent.IsShiftDown() ? FMath::Max(1, GetCount() / 2) : 0);
}

UInventoryDragDropOperation* UInventoryItemWidget::BeginDrag(int32 Count)
{
	UInventoryUISubsystem* Interaction = GetInteraction();
	const UInventorySubsystem* Inventory = UInventorySubsystem::Get(this);
	if (bDragVisual || !Interaction || !Inventory)
	{
		return nullptr;
	}

	// One item in hand: while an item is held, the drag carries it and picks nothing else up, so a press that wobbles while putting it down never
	// swaps it for this one. Otherwise this item is held, by its cell under the cursor.
	const bool bCarriesHeld = Interaction->IsHolding();
	if (!bCarriesHeld && !Interaction->CanBeginHold(Item))
	{
		return nullptr;
	}

	// Aimed at the cell under the cursor first: the cell an item picked up now is held by, drawn where it lies until the cursor moves on.
	const FVector2D CursorPosition = GetCursorPosition();
	const bool bFromGrid = CellSize > 0.0f;
	if (bFromGrid)
	{
		Interaction->SetTarget(Inventory->GetItemContainer(Item), GetPlacementAt(CursorPosition));
	}

	// Marked as the drag's before anything hears of the hold, so no grid draws it on its cells beside the drag visual.
	if (!Interaction->BeginDragHold(Item, Count))
	{
		return nullptr;
	}

	UInventoryDragDropOperation* Operation = NewObject<UInventoryDragDropOperation>();
	Operation->Interaction = Interaction;
	Operation->Pivot = EDragPivot::CenterCenter;

	// With Snap Held Item, grids draw the held item on its cells themselves. Otherwise a drag visual carries it under the cursor.
	const bool bVisual = !Interaction->GetStyle().bSnapHeldItem;
	const float VisualCellSize = bFromGrid ? CellSize : DragCellSize;
	const float VisualCellGap = bFromGrid ? CellGap : 0.0f;
	if (bVisual)
	{
		UInventoryItemWidget* Visual = CreateWidget<UInventoryItemWidget>(GetOwningPlayer(), DragVisualClass ? DragVisualClass.Get() : GetClass());
		if (Visual)
		{
			Visual->ShowHeldItem(VisualCellSize, VisualCellGap);
			Operation->DefaultDragVisual = Visual;
		}

		// From a grid, the cursor keeps the spot of the held item it grabbed, as the item lands by its cell under the cursor: where the press was
		// for an item picked up now, and the middle of the cell it's held by for one held already, which may be another item of another size.
		if (bFromGrid)
		{
			const FGeometry& Geometry = GetCachedGeometry();
			const FVector2D Size = Geometry.GetLocalSize();
			const FVector2D Grabbed = Geometry.AbsoluteToLocal(CursorPosition);
			Operation->Pivot = EDragPivot::TopLeft;
			Operation->Offset = !bCarriesHeld && Size.X > 0.0 && Size.Y > 0.0
				? -(Grabbed / Size).ClampAxes(0.0, 1.0)
				: InventoryWidgets::GetGrabOffset(Interaction->GetHeldGrabCell(), Interaction->GetHeldSize(), VisualCellSize, VisualCellGap);
		}
	}

	// The drag follows the hold from here: its visual's grab point through turns, and how it ends.
	Operation->FollowHold(GetOwningLocalPlayer(), bVisual && bFromGrid ? VisualCellSize : 0.0f, VisualCellGap);
	return Operation;
}

FInventoryPlacement UInventoryItemWidget::GetPlacementAt(const FVector2D& ScreenPosition) const
{
	const UInventorySubsystem* Inventory = UInventorySubsystem::Get(this);
	FInventoryPlacement ItemPlacement = Inventory ? Inventory->GetItemPlacement(Item) : FInventoryPlacement();
	const UInventoryItemDefinition* Definition = GetDefinition();
	if (!Definition || CellSize <= 0.0f || bDragVisual)
	{
		return ItemPlacement;
	}

	// While an item is held, the cell at the point is the grid's own, as the pointer aims the held item there: an item moved aside to make room
	// for it, or still gliding to new cells, is drawn away from its own cells, so a press on it gives focus to the cell the pointer is on, where
	// the held item is already aimed, rather than moving the aim. Over a locked cell, which takes no focus, or in a grid without cells, it counts
	// from where the item is drawn: its own cells, or its spot while it's moved aside.
	const UInventoryUISubsystem* Interaction = bInGrid ? GetInteraction() : nullptr;
	if (Interaction && Interaction->IsHolding())
	{
		const UInventoryGridWidget* Grid = ModularUI::FindEnclosing<UInventoryGridWidget>(*this);
		const UInventoryCellWidget* GridCell = Grid ? Grid->GetCellAt(ScreenPosition) : nullptr;
		if (GridCell && GridCell->GetIsEnabled())
		{
			return GridCell->GetPlacement();
		}

		FInventoryItemMove PlannedMove;
		if (bMovedAside && Interaction->FindTargetMove(Item, PlannedMove))
		{
			ItemPlacement = PlannedMove.Placement;
		}
	}

	const FVector2D Local = GetCachedGeometry().AbsoluteToLocal(ScreenPosition);
	const FIntPoint LastCell = Definition->GetSize(bRotated) - FIntPoint(1, 1);
	const FIntPoint Offset = InventoryWidgets::GetCellAt(Local, CellSize, CellGap).ComponentMax(FIntPoint::ZeroValue).ComponentMin(LastCell);
	return FInventoryPlacement::AtCell(ItemPlacement.Cell + Offset);
}

FVector2D UInventoryItemWidget::GetCursorPosition() const
{
	const UModularUICursorSubsystem* CursorSubsystem = UModularUICursorSubsystem::Get(GetOwningLocalPlayer());
	return CursorSubsystem ? CursorSubsystem->GetCursorPosition().Get(FVector2D::ZeroVector) : FVector2D::ZeroVector;
}

UInventoryCellWidget* UInventoryItemWidget::FindCellAt(const FVector2D& ScreenPosition) const
{
	// A grid's items are drawn over its cells, not in them.
	if (CellSize > 0.0f)
	{
		if (const UInventoryGridWidget* Grid = ModularUI::FindEnclosing<UInventoryGridWidget>(*this))
		{
			return Grid->GetCellWidget(GetPlacementAt(ScreenPosition).Cell);
		}
	}
	return ModularUI::FindEnclosing<UInventoryCellWidget>(*this);
}
