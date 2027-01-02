#pragma once

#include "CoreMinimal.h"

#include "Blueprint/UserWidget.h"
#include "Containers/Ticker.h"

#include "InventoryUITypes.h"

#include "InventoryStatWidget.generated.h"

class UProgressBar;
class UTextBlock;
struct FInventoryChangeSet;


/**
 * Shows one number of an item, as text, as a bar, or both: a tag value such as durability, a stack's count, or a number the game works out.
 *
 * Stats lists what it may show, in order. It shows the first that applies to its item, and is collapsed, with everything in it, for an item
 * none applies to. An item widget, a slot or list row, a shortcut widget, an equipped item widget and a details panel each give their item to
 * the stat widgets in their designer, so one placed there needs no wiring. Placed anywhere else, it gets its item from Set Item, or from Show
 * Item On Stat Widgets. It works its number out again each time the inventory reports a change to its item.
 *
 * A details panel also makes one for each row of its own Stats, from its Stat Class, and fills those itself. Their own Stats stay empty.
 */
UCLASS(Abstract, PrioritizeCategories = ("Inventory|Stat"))
class MODULARINVENTORYUI_API UInventoryStatWidget : public UUserWidget
{
	GENERATED_BODY()

public:
#if WITH_EDITOR
	virtual void ValidateCompiledWidgetTree(const UWidgetTree& BlueprintWidgetTree, class IWidgetCompilerLog& CompileLog) const override;
	virtual void ValidateCompiledDefaults(class IWidgetCompilerLog& CompileLog) const override;

	/**
	 * Says, as a Blueprint compiles, which of a list of stats can never show: a Tag Value stat with no Tag, a Custom stat where Stat Widget
	 * Class has nothing to work its number out, and, where only the first stat that applies shows, one listed after a stat that applies to
	 * every item. List Name is what the messages call the list, such as Stats.
	 */
	static void ValidateStats(const TArray<FInventoryStatDisplay>& InStats, UClass* StatWidgetClass, bool bFirstThatAppliesShows, const FText& ListName, class IWidgetCompilerLog& CompileLog);

	/**
	 * For the compile checks of a widget that gives its item to the stat widgets in its designer: says which of the ones placed there show
	 * nothing as they're set there, such as one whose Stats is empty.
	 */
	static void ValidatePlacedStatWidgets(const UWidgetTree& BlueprintWidgetTree, class IWidgetCompilerLog& CompileLog);
#endif

	/**
	 * Shows the first of Stats that applies to the item, and works it out again each time the inventory reports a change to the item. An
	 * unset item shows nothing. The widgets that show an item give theirs to the stat widgets in their designer, so this is for a stat widget
	 * placed anywhere else, such as on a HUD.
	 */
	UFUNCTION(BlueprintCallable, Category = "Inventory|Stat")
	void SetItem(FInventoryItemHandle InItem);

	/** The item it was last given, unset while it shows a preview. A row made by a details panel has the panel's item. */
	UFUNCTION(BlueprintPure, Category = "Inventory|Stat")
	FInventoryItemHandle GetItem() const { return Item; }

	/**
	 * As Set Item, with how many of the item a Stack Count stat counts instead of the whole stack, such as what's left in its spot while part
	 * of the stack is held. Whoever gives a count gives it again each time it changes.
	 */
	void SetItemAndCount(FInventoryItemHandle InItem, int32 Count);

	/** Shows the first of Stats that applies to a preview: a definition with a count and tag values, and no item. Set Item shows an item again. */
	void ShowPreview(const FInventoryItemPreview& InPreview);

	/** The preview shown, or null while it shows an item. For a C++ subclass's Resolve Custom Value. */
	const FInventoryItemPreview* GetPreview() const { return bPreview ? &Preview : nullptr; }

	/**
	 * For a list that makes a stat widget for each stat, as a details panel does for its rows: whether Display shows for the item, and if so,
	 * fills this widget with it. Count is how many of the item a Stack Count stat counts. With Compared Item set, a Tag Value stat also shows
	 * how it differs from that item's. The widget keeps the item, for Get Item, and leaves its own Stats alone from then on.
	 */
	bool ShowStatOfItem(const FInventoryStatDisplay& Display, FInventoryItemHandle InItem, int32 Count, FInventoryItemHandle ComparedItem);

	/**
	 * Fills the widget with a stat and its numbers, whatever its own Stats say, until it's next given an item with Set Item. Max 0 is none.
	 * With bCompare, it also shows how Value differs from Compared Value.
	 */
	UFUNCTION(BlueprintCallable, Category = "Inventory|Stat")
	void SetStat(const FInventoryStatDisplay& Display, float Value, float Max, bool bCompare, float ComparedValue);

	/** Whether Stats lists anything: a widget that shows a stat of its item by itself, rather than a row that its list fills. */
	bool HasStats() const { return !Stats.IsEmpty(); }

	/**
	 * Gives an item to every stat widget in Host's designer, and in the user widgets placed there, at any depth. It doesn't look inside a
	 * widget that gives its own item to its stat widgets, such as an item widget, and it leaves alone a stat widget filled with Set Stat.
	 * With Count, a Stack Count stat counts that many instead of the whole stack.
	 */
	static void ShowItemIn(const UUserWidget& Host, FInventoryItemHandle InItem);
	static void ShowItemIn(const UUserWidget& Host, FInventoryItemHandle InItem, int32 Count);

	/** As Show Item In, for a preview. */
	static void ShowPreviewIn(const UUserWidget& Host, const FInventoryItemPreview& InPreview);

protected:
	//~ Begin UUserWidget Interface
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;
	//~ End UUserWidget Interface

	/**
	 * Works out a stat whose Source is Custom: its number, and what's full, Max 0 for none. Return false to leave the stat out. Display's Tag
	 * says which number, so one function serves several, such as a number counted from other items in the inventory, or one read from a
	 * fragment. The item is Get Item. Max counts only while the stat's Show Max is on. False by default.
	 */
	UFUNCTION(BlueprintNativeEvent, Category = "Inventory|Stat")
	bool ResolveCustomValue(const FInventoryStatDisplay& Display, float& OutValue, float& OutMax) const;

	/**
	 * The widget was filled: it started showing a stat, or the stat's number or what's full changed. A row of a details panel gets it each time
	 * the panel fills it. Update what the base doesn't, such as a meter that isn't a Progress Bar. Difference is 0 when not comparing.
	 */
	UFUNCTION(BlueprintImplementableEvent, Category = "Inventory|Stat")
	void OnStatChanged(const FInventoryStatDisplay& Display, float Value, float Max, bool bCompare, float Difference);

	UPROPERTY(BlueprintReadOnly, Category = "Inventory|Stat", meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> LabelText;

	/** The value in the stat's Format, or else the value, or the value out of its maximum in Max Format. Tinted with the stat's Tint By Fullness. */
	UPROPERTY(BlueprintReadOnly, Category = "Inventory|Stat", meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> ValueText;

	/** How much better or worse the item is than the one compared, such as +4, in Better Color or Worse Color. Collapsed when they're the same. */
	UPROPERTY(BlueprintReadOnly, Category = "Inventory|Stat", meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> DifferenceText;

	/** Filled to the value out of its maximum, and tinted with the stat's Tint By Fullness. Collapsed for stats without a maximum. */
	UPROPERTY(BlueprintReadOnly, Category = "Inventory|Stat", meta = (BindWidgetOptional))
	TObjectPtr<UProgressBar> Bar;

	/**
	 * What the widget may show, in order: it shows the first that applies to its item, so one spot shows whichever number an item has, such as
	 * its charges, or else its stack's count. Leave it empty for a widget that something else fills: a row of a details panel, which the panel
	 * fills from its own Stats, or a widget filled with Set Stat.
	 */
	UPROPERTY(EditAnywhere, Category = "Inventory|Stat", meta = (TitleProperty = "{Source} {Tag}"))
	TArray<FInventoryStatDisplay> Stats;

	/**
	 * With nothing to show, the widget is hidden and keeps its room, so what's beside it stays where it is, such as a column of numbers in a
	 * list's rows. Off, it's collapsed and takes no room. For a widget with Stats: a details panel collapses the rows it doesn't use.
	 */
	UPROPERTY(EditAnywhere, Category = "Inventory|Stat")
	bool bKeepSpaceWhenEmpty = false;

	/** Value Text for stats with a maximum and no Format of their own. {Value} and {Max} are the numbers. */
	UPROPERTY(EditAnywhere, Category = "Inventory|Stat")
	FText MaxFormat = NSLOCTEXT("InventoryStatWidget", "MaxFormat", "{Value} / {Max}");

	/** Difference Text's color when the item is better than the one equipped, with the details widget's Compare With Equipped. */
	UPROPERTY(EditAnywhere, Category = "Inventory|Stat")
	FLinearColor BetterColor = FLinearColor(FColor(140, 193, 82));

	/** Difference Text's color when the item is worse than the one equipped, with the details widget's Compare With Equipped. */
	UPROPERTY(EditAnywhere, Category = "Inventory|Stat")
	FLinearColor WorseColor = FLinearColor(FColor(217, 83, 79));

private:
	/** Starts showing an item, counting In Count of it for a Stack Count stat, or with INDEX_NONE, its whole stack as it changes. */
	void ShowSubject(FInventoryItemHandle InItem, int32 InCount);

	/** Shows the first of Stats that applies to what the widget was given, or nothing. On Stat Changed fires only when what shows changed. */
	void RefreshFromStats();

	/** Whether Display shows for what the widget was given, and if so, its number and what's full, Max 0 for no maximum. */
	bool ResolveStat(const FInventoryStatDisplay& Display, float& OutValue, float& OutMax) const;

	/** Fills the named widgets with a stat, and with Report, tells On Stat Changed. */
	void FillStat(const FInventoryStatDisplay& Display, float Value, float Max, bool bCompare, float ComparedValue, bool bReport = true);

	/** Colors Value Text and Bar by how full the stat is, with its Tint By Fullness, and gives them back the designer's colors without. */
	void TintByFullness(const FInventoryStatDisplay& Display, float Value, float Max);

	void HandleRegistryChanged(const FInventoryChangeSet& Changes);

	/** Says once, in the log, that a widget with Stats was given no item where it's placed, as no compile check can tell. */
	void WarnIfGivenNothing() const;

	FInventoryItemHandle Item;

	UPROPERTY(Transient)
	FInventoryItemPreview Preview;

	/** How many of the item a Stack Count stat counts, or INDEX_NONE for its whole stack, as the inventory has it. */
	int32 CountGiven = INDEX_NONE;

	/** An item, an unset one included, or a preview was given, so there's something to work Stats out for. */
	bool bGivenSubject = false;
	bool bPreview = false;

	/** Filled with Set Stat, or as a list's row, so its own Stats are left alone until Set Item. */
	bool bFilledFromOutside = false;

	/** What Stats last showed, so that the named widgets and On Stat Changed only hear of a change. */
	bool bReported = false;
	bool bReportedShown = false;
	int32 ReportedIndex = INDEX_NONE;
	float ReportedValue = 0.0f;
	float ReportedMax = 0.0f;

	/** The designer's colors of Value Text and Bar, kept from the moment a stat first tints them, to go back to for a stat that doesn't. */
	bool bValueTextTinted = false;
	bool bBarTinted = false;
	FSlateColor DesignerValueTextColor;
	FLinearColor DesignerBarColor = FLinearColor::White;

	FInventoryRegistryListener RegistryListener;
	FTSTicker::FDelegateHandle GivenCheckHandle;
};
