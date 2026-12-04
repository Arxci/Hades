#pragma once

#include "CoreMinimal.h"

#include "Blueprint/UserWidget.h"
#include "Engine/StreamableManager.h"

#include "InventoryTypes.h"
#include "InventoryUITypes.h"

#include "InventoryItemDetailsWidget.generated.h"

class UImage;
class UInventoryEquipmentComponent;
class UInventoryItemDefinition;
class UInventoryStatWidget;
class UInventorySubsystem;
class UPanelWidget;
class UTextBlock;
struct FInventoryChangeSet;


/**
 * An item's name, description, traits and stats: a tooltip, or a panel that follows the item the highlight is on.
 * Stats are tag values listed as rows in Stat Panel, and can show how the item compares with what's equipped. Traits are tags named in
 * words, such as Two-Handed or Quest Item, listed in Traits Text.
 */
UCLASS(Abstract)
class MODULARINVENTORYUI_API UInventoryItemDetailsWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	//~ Begin UObject Interface
	virtual void PostLoad() override;
	//~ End UObject Interface

#if WITH_EDITOR
	virtual void ValidateCompiledWidgetTree(const UWidgetTree& BlueprintWidgetTree, class IWidgetCompilerLog& CompileLog) const override;
	virtual void ValidateCompiledDefaults(class IWidgetCompilerLog& CompileLog) const override;
#endif

	UFUNCTION(BlueprintCallable, Category = "Inventory|Details")
	void SetItem(FInventoryItemHandle InItem);

	UFUNCTION(BlueprintPure, Category = "Inventory|Details")
	FInventoryItemHandle GetItem() const { return Item; }

protected:
	//~ Begin UUserWidget Interface
	virtual void NativeOnInitialized() override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;
	//~ End UUserWidget Interface

	/** The item, or its state, changed. Fill in what the base doesn't here, such as stats from fragments. */
	UFUNCTION(BlueprintImplementableEvent, Category = "Inventory|Details")
	void OnItemChanged();

	/**
	 * Shows the held item while one is held, with the held part's count while part of a stack is held, else the hovered item, the one the
	 * highlight is on, else nothing, such as while the highlight is on an empty spot. With Always Show Highlight on (Project Settings > Plugins >
	 * Modular UI > Highlight), the highlight, and so this panel, stays on the last item while the pointer crosses gaps and empty space; off, the
	 * panel empties then. Leave off for tooltips, which show the whole stack.
	 */
	UPROPERTY(EditAnywhere, Category = "Inventory|Details")
	bool bFollowHoveredItem = false;

	/** Hidden rather than collapsed, so it keeps its size and nothing around it moves. */
	UPROPERTY(EditAnywhere, Category = "Inventory|Details")
	bool bHideWithoutItem = true;

	/** What Count Text says. {Count} is the stack's count, such as x{Count} for x2. */
	UPROPERTY(EditAnywhere, Category = "Inventory|Details")
	FText CountFormat = INVTEXT("{Count}");

	/**
	 * Colors Name Text by the item's tags, such as its rarity: the first entry whose tag the item has, a child tag of it counting too. Without
	 * one, Name Text keeps its own color. Without a Name Text in the designer, they color nothing.
	 */
	UPROPERTY(EditAnywhere, Category = "Inventory|Details", meta = (TitleProperty = "Tag"))
	TArray<FInventoryTagColor> TagColors;

	/**
	 * The tag values listed in Stat Panel, in order, such as damage and durability: a Stat Class row for each one the item has. Each value
	 * includes the bonuses of the item's attachments and sockets, such as a scope's. Needs a Stat Class and a Stat Panel.
	 */
	UPROPERTY(EditAnywhere, Category = "Inventory|Details|Stats", meta = (TitleProperty = "Label"))
	TArray<FInventoryStatDisplay> Stats;

	/** The row made in Stat Panel for each stat the item has: its label, value, bar and comparison. */
	UPROPERTY(EditAnywhere, Category = "Inventory|Details|Stats")
	TSubclassOf<UInventoryStatWidget> StatClass;

	/** Each stat also shows how much better or worse the item is than the one equipped where it would go, such as the weapon in hand. */
	UPROPERTY(EditAnywhere, Category = "Inventory|Details|Stats")
	bool bCompareWithEquipped = false;

	/**
	 * Tags listed by name in Traits Text, in this order, such as Two-Handed, Quest Item or Silenced. Each item lists those among its
	 * effective tags, so traits its attachments and neighbouring sockets grant are listed too. Needs a Traits Text.
	 */
	UPROPERTY(EditAnywhere, Category = "Inventory|Details|Traits", meta = (TitleProperty = "Label"))
	TArray<FInventoryTagLabel> Traits;

	/** Goes between the traits in Traits Text, such as a comma, or a line break (Shift+Enter) to list one per line. */
	UPROPERTY(EditAnywhere, Category = "Inventory|Details|Traits", meta = (MultiLine = "true"))
	FText TraitSeparator = INVTEXT(", ");

	UPROPERTY(BlueprintReadOnly, Category = "Inventory|Details", meta = (BindWidgetOptional))
	TObjectPtr<UImage> Icon;

	UPROPERTY(BlueprintReadOnly, Category = "Inventory|Details", meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> NameText;

	/** The item definition's Category, such as Weapon or Potion. Collapsed for items without one. */
	UPROPERTY(BlueprintReadOnly, Category = "Inventory|Details", meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> CategoryText;

	UPROPERTY(BlueprintReadOnly, Category = "Inventory|Details", meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> DescriptionText;

	/** The item's Traits, by name, with Trait Separator between them. Collapsed for items with none. */
	UPROPERTY(BlueprintReadOnly, Category = "Inventory|Details", meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> TraitsText;

	/** Collapsed for single items. */
	UPROPERTY(BlueprintReadOnly, Category = "Inventory|Details", meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> CountText;

	/** Gets a Stat Class row for each stat the item has, such as a Vertical Box. */
	UPROPERTY(BlueprintReadOnly, Category = "Inventory|Details", meta = (BindWidgetOptional))
	TObjectPtr<UPanelWidget> StatPanel;

private:
	UFUNCTION()
	void HandleHoveredItemChanged(FInventoryItemHandle HoveredItem);

	UFUNCTION()
	void FollowInteraction();

	UFUNCTION()
	void HandleEquipmentChanged(FInventoryItemHandle EquippedItem, FGameplayTag EquipSlot);

	void HandleRegistryChanged(const FInventoryChangeSet& Changes);
	void Refresh();
	void RefreshStats(const UInventorySubsystem* Inventory);

	FInventoryItemHandle Item;
	FInventoryItemHandle ComparedItem;
	FSlateColor DefaultNameColor;
	TWeakObjectPtr<const UInventoryItemDefinition> ShownDefinition;
	TWeakObjectPtr<UInventoryEquipmentComponent> Equipment;
	TSharedPtr<FStreamableHandle> IconHandle;
	FInventoryRegistryListener RegistryListener;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UInventoryStatWidget>> StatRows;

#if WITH_EDITORONLY_DATA
	// Replaced by Project Settings > Plugins > Modular UI > Highlight > Always Show Highlight, which keeps the highlight, and the panel with it,
	// on the last item. Loaded only so a panel that had it on is warned about.
	UPROPERTY()
	bool bKeepLastItem_DEPRECATED = false;
#endif
};
