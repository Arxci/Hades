#pragma once

#include "CoreMinimal.h"

#include "Icons/InventoryIconRecipe.h"

class FInventoryIconRenderer;
class UInventoryIconStyle;
class UInventoryItemDefinition;
class UStaticMesh;
class UTexture2D;

namespace InventoryIcons
{
	/** An item, and the framing and look to generate its icon with, such as the Icon Studio's settings for it. */
	struct FInventoryIconEdit
	{
		UInventoryItemDefinition* Item = nullptr;
		FInventoryIconFraming Framing;
		FInventoryIconItemLook Look;
	};

	/**
	 * Renders an icon from each item's World Mesh: icons made here are rendered again with their own framing and look, missing icons are
	 * created, and hand-made icons are left alone. Skipped items are listed in the Message Log.
	 */
	void GenerateIcons(TConstArrayView<UInventoryItemDefinition*> Items);

	/**
	 * Generate Icons for every item in the project whose generated icon uses Style, so a changed style shows on all of them. Null is the
	 * built-in look: the icons with no style of their own, while the project has no Default Icon Style. Returns the items it was given to
	 * generate, so their changed assets can be saved.
	 */
	TArray<UInventoryItemDefinition*> GenerateIconsUsingStyle(const UInventoryIconStyle* Style);

	/**
	 * Generates each item's icon with the framing and look it comes with, rather than those its icon was made with, in one progress
	 * dialog: the Icon Studio's Generate All. Like Generate Icon, it replaces a hand-made icon with a new texture. Items that couldn't be
	 * generated are listed in the Message Log. Returns how many were generated.
	 */
	int32 GenerateEditedIcons(TConstArrayView<FInventoryIconEdit> Edits);

	/** Renders the item's icon with Framing and Look and writes it to its texture. Makes a new texture when the item has none, or a hand-made one. */
	bool GenerateIcon(UInventoryItemDefinition& Item, const FInventoryIconFraming& Framing, const FInventoryIconItemLook& Look, FInventoryIconRenderer& Renderer, FText& OutError);

	/** The framing kept with the item's generated icon, or the default framing for its mesh. */
	FInventoryIconFraming GetFraming(const UInventoryItemDefinition& Item);
	FInventoryIconFraming MakeDefaultFraming(const UStaticMesh& Mesh, FIntPoint Cells, const UInventoryIconStyle& Style);

	/** What the item's generated icon has of its own besides its framing, such as its style. Nothing, for an item without one. */
	FInventoryIconItemLook GetItemLook(const UInventoryItemDefinition& Item);

	/** The style asset an icon with Look is made with: its own, or else the project's Default Icon Style. Null when it has neither, so it gets the built-in look. */
	UInventoryIconStyle* FindStyle(const FInventoryIconItemLook& Look);

	/** Style, or the built-in look when it's null: a style with every value at its default. */
	const UInventoryIconStyle& GetStyleOrBuiltIn(const UInventoryIconStyle* Style);

	/** The number that picks the pattern a style's Wear and Grain draw on the item's icon: always the same for the same item name, on any machine. */
	uint32 MakeSeed(const UInventoryItemDefinition& Item);

	UStaticMesh* LoadWorldMesh(const UInventoryItemDefinition& Item);
	UTexture2D* LoadIcon(const UInventoryItemDefinition& Item);

	/** Null for textures the generator didn't make. */
	UInventoryIconRecipe* FindRecipe(UTexture2D* Icon);

	/** The item's size in cells, and at least one each way. */
	FIntPoint GetCells(const UInventoryItemDefinition& Item);

	/** The item's cells times Pixels Per Cell. */
	FIntPoint GetIconSize(const UInventoryItemDefinition& Item);

	/** Whether the texture has the same shape as the cells, so widgets show it unstretched. */
	bool MatchesCells(const UTexture2D& Icon, FIntPoint Cells);
}
