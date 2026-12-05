#pragma once

#include "CoreMinimal.h"

#include "Engine/DeveloperSettings.h"

#include "InventoryEditorSettings.generated.h"

class UInventoryGridWidget;
class UInventoryIconStyle;


/**
 * How the Modular Inventory editor tools name assets, and what every generated icon shares: its size, where it's saved, and the style
 * icons use unless their item picks another. How icons look is in Icon Style assets. Saved to DefaultEditor.ini, so the whole team
 * shares them.
 */
UCLASS(config = Editor, defaultconfig, meta = (DisplayName = "Modular Inventory"))
class UInventoryEditorSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	UInventoryEditorSettings();

	/** Opens this page in Project Settings. */
	static void Open();

	/** The name without any of the prefixes and suffixes below: SM_Lantern, T_Lantern_Icon and DA_Lantern_Cosmetics all give Lantern. */
	FString GetBaseName(const FString& AssetName) const;
	FString MakeItemName(const FString& BaseName) const { return ItemPrefix + BaseName; }
	FString MakeCosmeticsName(const FString& BaseName) const { return CosmeticsPrefix + BaseName + CosmeticsSuffix; }
	FString MakeIconName(const FString& BaseName) const { return IconPrefix + BaseName + IconSuffix; }

	UPROPERTY(config, EditAnywhere, Category = "Naming")
	FString ItemPrefix;

	UPROPERTY(config, EditAnywhere, Category = "Naming")
	FString CosmeticsPrefix;

	UPROPERTY(config, EditAnywhere, Category = "Naming")
	FString CosmeticsSuffix;

	UPROPERTY(config, EditAnywhere, Category = "Naming")
	FString IconPrefix;

	UPROPERTY(config, EditAnywhere, Category = "Naming")
	FString IconSuffix;

	/** Also dropped when naming items after meshes and textures. */
	UPROPERTY(config, EditAnywhere, Category = "Naming")
	TArray<FString> SourcePrefixes;

	/**
	 * Renaming or moving an item definition renames or moves its cosmetics and icon with it, when they're named after it and sit where the
	 * tools put them: the cosmetics beside the item, the icon beside the cosmetics or in Icon Folder below them. Others are left alone.
	 */
	UPROPERTY(config, EditAnywhere, Category = "Naming")
	bool bRenameItemAssets = true;

	/**
	 * The look of every generated icon whose item doesn't pick a style of its own in the Icon Studio. Empty gives them the built-in look:
	 * a plain render in full color, with no shadow. Generate the icons again after changing this.
	 */
	UPROPERTY(config, EditAnywhere, Category = "Icons")
	TSoftObjectPtr<UInventoryIconStyle> DefaultIconStyle;

	/** Icons are this many pixels per grid cell: a 1x3 item gets a 128x384 icon. Generate the icons again after changing this. */
	UPROPERTY(config, EditAnywhere, Category = "Icons", meta = (ClampMin = "16", ClampMax = "1024"))
	int32 PixelsPerCell = 128;

	/** Renders this many times larger and shrinks the result, for smooth edges. */
	UPROPERTY(config, EditAnywhere, Category = "Icons", meta = (ClampMin = "1", ClampMax = "4"))
	int32 Supersampling = 2;

	/**
	 * Where new icons are saved: a folder next to the cosmetics, such as Icons, or a full path, such as /Game/UI/Icons. Empty saves them
	 * beside the cosmetics. Icons that already exist stay where they are when this changes.
	 */
	UPROPERTY(config, EditAnywhere, Category = "Icons")
	FString IconFolder;

	/** Create Inventory Item renders an icon for items made from a mesh alone. */
	UPROPERTY(config, EditAnywhere, Category = "Icons")
	bool bGenerateIconsForNewItems = true;

	/**
	 * The grid widget the Icon Studio's In Inventory view draws the icon in, so you see it the way your inventory shows it: your own
	 * Blueprint of Inventory Grid Widget. Empty draws it on a plain grid instead. Changes no icon.
	 */
	UPROPERTY(config, EditAnywhere, Category = "Icons")
	TSoftClassPtr<UInventoryGridWidget> InventoryPreviewWidget;
};
