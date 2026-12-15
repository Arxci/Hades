#pragma once

#include "CoreMinimal.h"

/**
 * What the Icon Studio decides without the editor: which items its list shows and in what order, which item a key moves to, and what
 * state an item's icon is in. Kept apart from the window so they can be tested.
 */
namespace InventoryIconStudio
{
	/** The words of Text in lower case, split at spaces, as a search box's text is read. */
	TArray<FString> SplitWords(const FString& Text);

	/** Whether Name contains every one of Words, ignoring case. Every name does when there are no words. */
	bool MatchesWords(const FString& Name, TConstArrayView<FString> Words);

	/**
	 * The indices of the Names that contain every one of Words and that Allowed allows, in the order of Names. Allowed is empty to allow
	 * every name, or holds a value for each name.
	 */
	TArray<int32> FilterNames(TConstArrayView<FString> Names, TConstArrayView<FString> Words, TConstArrayView<bool> Allowed);

	/** The list's order: by name, ignoring case, then by path, for names that differ only in case. */
	bool IsBefore(const FString& NameA, const FString& PathA, const FString& NameB, const FString& PathB);

	/**
	 * The row Delta rows from Current in a list of Count rows. Past either end it goes round to the other end when bWrap, else it stops
	 * at the end. It's the first row when Current isn't one of the list's, and INDEX_NONE when the list is empty.
	 */
	int32 StepIndex(int32 Current, int32 Count, int32 Delta, bool bWrap);

	/** What an item's icon texture is. */
	enum class EIconKind : uint8
	{
		/** Not known yet: the texture is still loading. */
		Unknown,

		/** The item has no icon. */
		None,

		/** A texture the generator didn't make. */
		HandMade,

		/** A texture the generator made, which keeps the settings it was made with. */
		Generated
	};

	/** What the studio knows of an item, to tell what state its icon is in. */
	struct FItemFacts
	{
		bool bExists = false;

		/** Its cosmetics have a World Mesh to render. */
		bool bHasMesh = false;

		EIconKind Icon = EIconKind::Unknown;

		/** The studio holds settings for the item: it has shown the item in this editor session. */
		bool bHasDraft = false;

		/** The studio's settings are those the item's generated icon was made with. */
		bool bMatchesSaved = false;

		/** The studio's settings are those the item had when the studio first showed it. */
		bool bMatchesStart = true;
	};

	enum class EItemState : uint8
	{
		/** Its icon is still loading. */
		Unknown,

		/** The item no longer exists. */
		Gone,

		/** The item has no World Mesh to render, or no cosmetics to have one. */
		NoMesh,

		/** The item has no icon yet. */
		NotGenerated,

		/** The item's icon is hand-made. */
		HandMade,

		/** The item's generated icon was made with the studio's settings for it. */
		UpToDate,

		/**
		 * The studio's settings for the item aren't those its generated icon was made with. For an item without a generated icon, they
		 * aren't those it started with.
		 */
		Changed
	};

	EItemState GetItemState(const FItemFacts& Facts);

	/** The mark beside an item in the studio's list. */
	enum class EItemMarker : uint8
	{
		None,

		/** A dot: changes that aren't generated yet. */
		Changed,

		/** A ring: no icon yet. */
		NoIcon
	};

	EItemMarker GetItemMarker(EItemState State, EIconKind Icon);

	/**
	 * The cells Compare makes room for on both sides: each way, the larger of the two icons' cells. Drawn with room for these, a cell is
	 * the same size beside the other icon as in it.
	 */
	FIntPoint GetCompareFitCells(FIntPoint ReferenceCells, FIntPoint ItemCells);

	/**
	 * Where an icon of Cells is drawn in an area of AreaSize: centered, with every cell the same size, and as large as it can be with room
	 * for FitCells. False when there are no cells or no room.
	 */
	bool GetCellRect(const FVector2D& AreaSize, FIntPoint Cells, FIntPoint FitCells, FVector2D& OutPosition, FVector2D& OutSize);

	/** The In Inventory view's grid: its size, and the top-left cell of each icon on it. */
	struct FGridLayout
	{
		FIntPoint GridSize = FIntPoint(3, 3);
		FIntPoint ItemCell = FIntPoint(1, 1);

		/** Where the reference is, while comparing. INDEX_NONE each way without one. */
		FIntPoint ReferenceCell = FIntPoint(INDEX_NONE, INDEX_NONE);
	};

	/** The grid for one item: one empty cell all round it. */
	FGridLayout MakeItemGrid(FIntPoint ItemCells);

	/** The grid for Compare: the reference, one empty cell, then the item, both at the top, with one empty cell all round. */
	FGridLayout MakeCompareGrid(FIntPoint ReferenceCells, FIntPoint ItemCells);
}
