#include "Icons/InventoryIconStudioHelpers.h"

TArray<FString> InventoryIconStudio::SplitWords(const FString& Text)
{
	TArray<FString> Words;
	Text.ToLower().ParseIntoArrayWS(Words);
	return Words;
}

bool InventoryIconStudio::MatchesWords(const FString& Name, TConstArrayView<FString> Words)
{
	for (const FString& Word : Words)
	{
		if (!Name.Contains(Word, ESearchCase::IgnoreCase))
		{
			return false;
		}
	}
	return true;
}

TArray<int32> InventoryIconStudio::FilterNames(TConstArrayView<FString> Names, TConstArrayView<FString> Words, TConstArrayView<bool> Allowed)
{
	TArray<int32> Found;
	for (int32 Index = 0; Index < Names.Num(); ++Index)
	{
		const bool bAllowed = Allowed.Num() == 0 || (Index < Allowed.Num() && Allowed[Index]);
		if (bAllowed && MatchesWords(Names[Index], Words))
		{
			Found.Add(Index);
		}
	}
	return Found;
}

bool InventoryIconStudio::IsBefore(const FString& NameA, const FString& PathA, const FString& NameB, const FString& PathB)
{
	const FString LowerA = NameA.ToLower();
	const FString LowerB = NameB.ToLower();
	if (LowerA != LowerB)
	{
		return LowerA < LowerB;
	}
	return PathA.ToLower() < PathB.ToLower();
}

int32 InventoryIconStudio::StepIndex(int32 Current, int32 Count, int32 Delta, bool bWrap)
{
	if (Count <= 0)
	{
		return INDEX_NONE;
	}
	if (Current < 0 || Current >= Count)
	{
		return 0;
	}
	if (bWrap)
	{
		// The remainder of a negative number is negative, so the count is added before the last remainder.
		return ((Current + Delta) % Count + Count) % Count;
	}
	return FMath::Clamp(Current + Delta, 0, Count - 1);
}

InventoryIconStudio::EItemState InventoryIconStudio::GetItemState(const FItemFacts& Facts)
{
	if (!Facts.bExists)
	{
		return EItemState::Gone;
	}
	if (!Facts.bHasMesh)
	{
		return EItemState::NoMesh;
	}

	switch (Facts.Icon)
	{
	case EIconKind::Generated:
		return Facts.bHasDraft && !Facts.bMatchesSaved ? EItemState::Changed : EItemState::UpToDate;
	case EIconKind::None:
	case EIconKind::HandMade:
		// No generated icon keeps settings to compare with, so the studio's are compared with those the item started with.
		if (Facts.bHasDraft && !Facts.bMatchesStart)
		{
			return EItemState::Changed;
		}
		return Facts.Icon == EIconKind::None ? EItemState::NotGenerated : EItemState::HandMade;
	case EIconKind::Unknown:
	default:
		return EItemState::Unknown;
	}
}

InventoryIconStudio::EItemMarker InventoryIconStudio::GetItemMarker(EItemState State, EIconKind Icon)
{
	if (State == EItemState::Changed)
	{
		return EItemMarker::Changed;
	}
	if (State == EItemState::NotGenerated || (State == EItemState::NoMesh && Icon == EIconKind::None))
	{
		return EItemMarker::NoIcon;
	}
	return EItemMarker::None;
}

FIntPoint InventoryIconStudio::GetCompareFitCells(FIntPoint ReferenceCells, FIntPoint ItemCells)
{
	return FIntPoint(FMath::Max(ReferenceCells.X, ItemCells.X), FMath::Max(ReferenceCells.Y, ItemCells.Y));
}

bool InventoryIconStudio::GetCellRect(const FVector2D& AreaSize, FIntPoint Cells, FIntPoint FitCells, FVector2D& OutPosition, FVector2D& OutSize)
{
	const FIntPoint Fit(FMath::Max(FitCells.X, Cells.X), FMath::Max(FitCells.Y, Cells.Y));
	if (Cells.X <= 0 || Cells.Y <= 0 || AreaSize.X <= 0.0 || AreaSize.Y <= 0.0)
	{
		return false;
	}

	const double CellSize = FMath::Min(AreaSize.X / Fit.X, AreaSize.Y / Fit.Y);
	OutSize = FVector2D(Cells.X * CellSize, Cells.Y * CellSize);
	OutPosition = (AreaSize - OutSize) * 0.5;
	return true;
}

InventoryIconStudio::FGridLayout InventoryIconStudio::MakeItemGrid(FIntPoint ItemCells)
{
	FGridLayout Layout;
	Layout.GridSize = ItemCells + FIntPoint(2, 2);
	Layout.ItemCell = FIntPoint(1, 1);
	return Layout;
}

InventoryIconStudio::FGridLayout InventoryIconStudio::MakeCompareGrid(FIntPoint ReferenceCells, FIntPoint ItemCells)
{
	FGridLayout Layout;
	Layout.ReferenceCell = FIntPoint(1, 1);
	Layout.ItemCell = FIntPoint(1 + ReferenceCells.X + 1, 1);
	Layout.GridSize = FIntPoint(Layout.ItemCell.X + ItemCells.X + 1, FMath::Max(ReferenceCells.Y, ItemCells.Y) + 2);
	return Layout;
}
