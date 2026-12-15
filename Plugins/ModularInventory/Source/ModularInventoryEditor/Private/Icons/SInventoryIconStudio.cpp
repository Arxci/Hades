#include "Icons/SInventoryIconStudio.h"

#include "AssetRegistry/AssetRegistryModule.h"
#include "AssetToolsModule.h"
#include "ContentBrowserModule.h"
#include "CoreGlobals.h"
#include "Editor.h"
#include "Engine/AssetManager.h"
#include "Engine/StaticMesh.h"
#include "Engine/StreamableManager.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "FileHelpers.h"
#include "Framework/Application/SlateApplication.h"
#include "Framework/Docking/TabManager.h"
#include "IAssetTools.h"
#include "IContentBrowserSingleton.h"
#include "IDetailsView.h"
#include "InputCoreTypes.h"
#include "Misc/ConfigCacheIni.h"
#include "Modules/ModuleManager.h"
#include "PropertyEditorModule.h"
#include "Rendering/DrawElements.h"
#include "ScopedTransaction.h"
#include "Styling/AppStyle.h"
#include "Styling/CoreStyle.h"
#include "Styling/StyleColors.h"
#include "Subsystems/AssetEditorSubsystem.h"
#include "TextureResource.h"
#include "UObject/Package.h"
#include "Widgets/Docking/SDockTab.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SSearchBox.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScaleBox.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/Layout/SSplitter.h"
#include "Widgets/Layout/SWidgetSwitcher.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SLeafWidget.h"
#include "Widgets/SNullWidget.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

#include "Assets/InventoryAssetFactories.h"
#include "Data/InventoryItemCosmetics.h"
#include "Data/InventoryItemDefinition.h"
#include "Icons/InventoryIconGenerator.h"
#include "Icons/InventoryIconStyle.h"
#include "InventoryEditorSettings.h"
#include "InventoryEditorStyle.h"
#include "InventoryEditorUI.h"
#include "ModularInventoryEditor.h"
#include "Widgets/InventoryGridWidget.h"

#define LOCTEXT_NAMESPACE "InventoryIconStudio"

namespace InventoryIconStudio
{
	using InventoryEditorUI::WhiteBrush;

	FName TabName()
	{
		static const FName Name(TEXT("ModularInventoryIconStudio"));
		return Name;
	}

	/** Where the studio remembers how it was left: per project and per user, with the editor's other window settings. */
	const TCHAR* const ConfigSection = TEXT("ModularInventoryIconStudio");

	/** The studio in the tab, while it's open. */
	TWeakPtr<SInventoryIconStudio> OpenStudio;

	/** The cells of the In Inventory view's grid, in pixels, when the project has no grid widget to draw them with. */
	constexpr float PlainCellSize = 64.0f;

	/** How far a drag turns the mesh at a time while Shift is held, in degrees. */
	constexpr double RotationSnap = 15.0;

	/** How long after the wheel last turned its zooming still counts as the same step to undo, in seconds. */
	constexpr double ZoomUndoDelay = 0.4;

	/** How often the list asks the Asset Registry whether items were added, removed or renamed, in seconds. */
	constexpr float ListRefreshPeriod = 2.0f;

	/** How often the list works out the state of its items' icons, in seconds. The item shown has its state worked out every frame. */
	constexpr double ListStatesPeriod = 0.25;

	/** How many rows Page Up and Page Down move through the list while a row has the keyboard. */
	constexpr int32 ListPageRows = 10;

	/** How many names a tooltip lists before it says how many more there are. */
	constexpr int32 MaxNamesInTooltip = 10;

	/** How many frames the preview says it's preparing a mesh before it takes the mesh's pictures, which keeps the editor waiting. */
	constexpr int32 PrepareFrameCount = 2;

	/**
	 * The studio's settings for one item's icon, kept for the editor session: those being edited, and those the item had when the studio
	 * first showed it, to compare with for an item without a generated icon. Plain values, so they outlive the studio and what it edits.
	 */
	struct FDraft
	{
		FInventoryIconFraming Framing;
		FInventoryIconItemLook Look;
		FInventoryIconFraming StartFraming;
		FInventoryIconItemLook StartLook;
	};

	/** The settings of every item the studio has shown this editor session, by item. */
	TMap<FObjectKey, FDraft> Drafts;

	/** The assets the studio changed, for Save: the icon textures and cosmetics it generated, and the styles edited under the Style tab. */
	TArray<TWeakObjectPtr<UObject>> ChangedAssets;

	/**
	 * The item pinned as Compare's reference, with the settings it had when it was pinned. Kept for the editor session like the settings
	 * being edited, so it stays while other items are shown and while the studio is closed. Nothing's pinned while Item is null.
	 */
	struct FPin
	{
		TWeakObjectPtr<UInventoryItemDefinition> Item;
		FInventoryIconFraming Framing;
		FInventoryIconItemLook Look;
	};
	FPin Pin;

	DECLARE_DELEGATE_ThreeParams(FOnIconDragged, FVector2D /*Delta*/, bool /*bMove*/, bool /*bSnap*/);
	DECLARE_DELEGATE_OneParam(FOnIconZoomed, float /*WheelDelta*/);
	DECLARE_DELEGATE_OneParam(FOnIconPicked, FVector2D /*Position*/);
	DECLARE_DELEGATE_RetVal_OneParam(FReply, FOnIconKey, const FKeyEvent& /*KeyEvent*/);

	/**
	 * Draws the icon as large as it fits, on a backdrop. While Cells and FitCells are both set, the icon fills Cells, with each cell the
	 * size it has when there's room for FitCells, so two previews side by side draw a cell the same size. Drags are reported as fractions
	 * of the icon's size, so they feel the same at any size, and a click while picking as a place on the icon: 0 at its left and top, 1 at
	 * its right and bottom. A drag lasts for as long as it has the mouse captured. Keys reach it once it has been clicked, so typing in a
	 * field never sets one off, and only while something listens for them.
	 */
	class SIconPreview : public SLeafWidget
	{
	public:
		SLATE_BEGIN_ARGS(SIconPreview)
			: _Cells(FIntPoint::ZeroValue)
			, _FitCells(FIntPoint::ZeroValue)
		{}
			SLATE_ATTRIBUTE(const FSlateBrush*, Brush)
			SLATE_ATTRIBUTE(FLinearColor, BackdropColor)
			SLATE_ATTRIBUTE(bool, IsPicking)
			SLATE_ATTRIBUTE(FIntPoint, Cells)
			SLATE_ATTRIBUTE(FIntPoint, FitCells)
			SLATE_EVENT(FSimpleDelegate, OnDragStarted)
			SLATE_EVENT(FOnIconDragged, OnDragged)
			SLATE_EVENT(FSimpleDelegate, OnDragEnded)
			SLATE_EVENT(FOnIconZoomed, OnZoomed)
			SLATE_EVENT(FOnIconPicked, OnPicked)
			SLATE_EVENT(FOnIconKey, OnKeyPressed)
			SLATE_EVENT(FOnIconKey, OnKeyReleased)
		SLATE_END_ARGS()

		void Construct(const FArguments& InArgs)
		{
			Brush = InArgs._Brush;
			BackdropColor = InArgs._BackdropColor;
			IsPicking = InArgs._IsPicking;
			Cells = InArgs._Cells;
			FitCells = InArgs._FitCells;
			OnDragStarted = InArgs._OnDragStarted;
			OnDragged = InArgs._OnDragged;
			OnDragEnded = InArgs._OnDragEnded;
			OnZoomed = InArgs._OnZoomed;
			OnPicked = InArgs._OnPicked;
			OnKeyPressed = InArgs._OnKeyPressed;
			OnKeyReleased = InArgs._OnKeyReleased;
		}

		virtual FVector2D ComputeDesiredSize(float LayoutScaleMultiplier) const override
		{
			return FVector2D(256.0, 256.0);
		}

		virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
			FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override
		{
			FSlateDrawElement::MakeBox(OutDrawElements, LayerId, AllottedGeometry.ToPaintGeometry(), WhiteBrush(), ESlateDrawEffect::None, FLinearColor(0.015f, 0.015f, 0.015f));

			const FSlateBrush* Icon = Brush.Get();
			FVector2D Position;
			FVector2D Size;
			if (!GetIconRect(AllottedGeometry, Icon, Position, Size))
			{
				return LayerId;
			}

			const FPaintGeometry IconGeometry = AllottedGeometry.ToPaintGeometry(Size, FSlateLayoutTransform(Position));
			FSlateDrawElement::MakeBox(OutDrawElements, LayerId + 1, IconGeometry, WhiteBrush(), ESlateDrawEffect::None, BackdropColor.Get());
			FSlateDrawElement::MakeBox(OutDrawElements, LayerId + 2, IconGeometry, Icon);
			return LayerId + 2;
		}

		virtual bool SupportsKeyboardFocus() const override
		{
			// The reference beside the preview while comparing does nothing with keys, so it never takes the keyboard from the preview.
			return OnKeyPressed.IsBound();
		}

		virtual FReply OnMouseButtonDown(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent) override
		{
			const FKey Button = MouseEvent.GetEffectingButton();
			if (IsPicking.Get())
			{
				FVector2D Position;
				FVector2D Size;
				if (Button == EKeys::LeftMouseButton && GetIconRect(MyGeometry, Brush.Get(), Position, Size))
				{
					const FVector2D Pointer = MyGeometry.AbsoluteToLocal(MouseEvent.GetScreenSpacePosition());
					OnPicked.ExecuteIfBound((Pointer - Position) / Size);
				}
				return FReply::Handled().SetUserFocus(SharedThis(this), EFocusCause::Mouse);
			}

			if (Button == EKeys::LeftMouseButton || Button == EKeys::RightMouseButton)
			{
				// With one button down already, the drag goes on.
				if (!HasMouseCapture())
				{
					OnDragStarted.ExecuteIfBound();
				}
				return FReply::Handled().CaptureMouse(SharedThis(this)).SetUserFocus(SharedThis(this), EFocusCause::Mouse);
			}
			return FReply::Unhandled();
		}

		virtual FReply OnMouseButtonUp(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent) override
		{
			if (!HasMouseCapture())
			{
				return FReply::Unhandled();
			}
			OnDragEnded.ExecuteIfBound();
			return FReply::Handled().ReleaseMouseCapture();
		}

		virtual FReply OnMouseMove(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent) override
		{
			FVector2D Position;
			FVector2D Size;
			if (!HasMouseCapture() || !GetIconRect(MyGeometry, Brush.Get(), Position, Size))
			{
				return FReply::Unhandled();
			}

			const FVector2D Delta = FVector2D(MouseEvent.GetCursorDelta()) / MyGeometry.Scale / Size;
			OnDragged.ExecuteIfBound(Delta, MouseEvent.IsMouseButtonDown(EKeys::RightMouseButton), MouseEvent.IsShiftDown());
			return FReply::Handled();
		}

		virtual FReply OnMouseWheel(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent) override
		{
			if (!IsPicking.Get())
			{
				OnZoomed.ExecuteIfBound(MouseEvent.GetWheelDelta());
			}
			return FReply::Handled();
		}

		virtual FCursorReply OnCursorQuery(const FGeometry& MyGeometry, const FPointerEvent& CursorEvent) const override
		{
			if (IsPicking.Get())
			{
				return FCursorReply::Cursor(EMouseCursor::EyeDropper);
			}
			return FCursorReply::Cursor(HasMouseCapture() ? EMouseCursor::GrabHandClosed : EMouseCursor::GrabHand);
		}

		virtual FReply OnKeyDown(const FGeometry& MyGeometry, const FKeyEvent& InKeyEvent) override
		{
			return OnKeyPressed.IsBound() ? OnKeyPressed.Execute(InKeyEvent) : FReply::Unhandled();
		}

		virtual FReply OnKeyUp(const FGeometry& MyGeometry, const FKeyEvent& InKeyEvent) override
		{
			return OnKeyReleased.IsBound() ? OnKeyReleased.Execute(InKeyEvent) : FReply::Unhandled();
		}

	private:
		/** Centered, and as large as fits, or as Cells and FitCells say. False until there's an icon to show. */
		bool GetIconRect(const FGeometry& Geometry, const FSlateBrush* Icon, FVector2D& OutPosition, FVector2D& OutSize) const
		{
			if (!Icon || !Icon->GetResourceObject())
			{
				return false;
			}

			const FVector2D Area(Geometry.GetLocalSize());
			const FIntPoint IconCells = Cells.Get();
			const FIntPoint SharedCells = FitCells.Get();
			if (IconCells.X > 0 && IconCells.Y > 0 && SharedCells.X > 0 && SharedCells.Y > 0)
			{
				return GetCellRect(Area, IconCells, SharedCells, OutPosition, OutSize);
			}

			const FVector2D ImageSize(Icon->GetImageSize());
			if (ImageSize.X <= 0.0 || ImageSize.Y <= 0.0)
			{
				return false;
			}

			OutSize = ImageSize * FMath::Min(Area.X / ImageSize.X, Area.Y / ImageSize.Y);
			OutPosition = (Area - OutSize) * 0.5;
			return true;
		}

		TAttribute<const FSlateBrush*> Brush;
		TAttribute<FLinearColor> BackdropColor;
		TAttribute<bool> IsPicking;
		TAttribute<FIntPoint> Cells;
		TAttribute<FIntPoint> FitCells;
		FSimpleDelegate OnDragStarted;
		FOnIconDragged OnDragged;
		FSimpleDelegate OnDragEnded;
		FOnIconZoomed OnZoomed;
		FOnIconPicked OnPicked;
		FOnIconKey OnKeyPressed;
		FOnIconKey OnKeyReleased;
	};

	/** An icon on the plain grid: what draws it, its top-left cell, and how many cells it fills. */
	struct FPlainGridIcon
	{
		const FSlateBrush* Brush = nullptr;
		FIntPoint Cell = FIntPoint(1, 1);
		FIntPoint Cells = FIntPoint(1, 1);
	};

	/** The In Inventory view's grid for a project without a grid widget of its own: flat cells, with each icon over its item's cells. */
	class SPlainGrid : public SLeafWidget
	{
	public:
		SLATE_BEGIN_ARGS(SPlainGrid)
			: _GridSize(3, 3)
		{}
			SLATE_ARGUMENT(FIntPoint, GridSize)
			SLATE_ARGUMENT(TArray<FPlainGridIcon>, Icons)
			SLATE_ATTRIBUTE(FLinearColor, CellColor)
		SLATE_END_ARGS()

		void Construct(const FArguments& InArgs)
		{
			GridSize = InArgs._GridSize;
			Icons = InArgs._Icons;
			CellColor = InArgs._CellColor;
		}

		virtual FVector2D ComputeDesiredSize(float LayoutScaleMultiplier) const override
		{
			return FVector2D(GridSize) * PlainCellSize;
		}

		virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
			FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override
		{
			const FLinearColor Color = CellColor.Get();

			// The lines between the cells are what shows of a box behind them all: lighter than dark cells, darker than light ones.
			const bool bDarkCells = (Color.R + Color.G + Color.B) / 3.0f < 0.05f;
			const FLinearColor LineColor = bDarkCells
				? FLinearColor(Color.R + 0.035f, Color.G + 0.035f, Color.B + 0.035f)
				: FLinearColor(Color.R * 0.5f, Color.G * 0.5f, Color.B * 0.5f);
			FSlateDrawElement::MakeBox(OutDrawElements, LayerId, AllottedGeometry.ToPaintGeometry(), WhiteBrush(), ESlateDrawEffect::None, LineColor);

			// A pixel left free on each side of a cell lets them show.
			const FVector2D CellExtent(PlainCellSize - 2.0, PlainCellSize - 2.0);
			for (int32 Y = 0; Y < GridSize.Y; ++Y)
			{
				for (int32 X = 0; X < GridSize.X; ++X)
				{
					const FVector2D Position(X * PlainCellSize + 1.0, Y * PlainCellSize + 1.0);
					FSlateDrawElement::MakeBox(OutDrawElements, LayerId + 1, AllottedGeometry.ToPaintGeometry(CellExtent, FSlateLayoutTransform(Position)), WhiteBrush(), ESlateDrawEffect::None, Color);
				}
			}

			for (const FPlainGridIcon& Icon : Icons)
			{
				if (Icon.Brush && Icon.Brush->GetResourceObject())
				{
					const FVector2D Position = FVector2D(Icon.Cell) * PlainCellSize;
					const FVector2D Extent = FVector2D(Icon.Cells) * PlainCellSize;
					FSlateDrawElement::MakeBox(OutDrawElements, LayerId + 2, AllottedGeometry.ToPaintGeometry(Extent, FSlateLayoutTransform(Position)), Icon.Brush);
				}
			}
			return LayerId + 2;
		}

	private:
		FIntPoint GridSize = FIntPoint(3, 3);
		TArray<FPlainGridIcon> Icons;
		TAttribute<FLinearColor> CellColor;
	};

	/** Puts Pixels in Texture, which is made anew when it isn't Size, and has Brush draw it. */
	void ShowPixels(TStrongObjectPtr<UTexture2D>& Texture, FSlateBrush& Brush, FIntPoint Size, const TArray<FColor>& Pixels)
	{
		if (!Texture || Texture->GetSizeX() != Size.X || Texture->GetSizeY() != Size.Y)
		{
			Texture.Reset(UTexture2D::CreateTransient(Size.X, Size.Y, PF_B8G8R8A8));
			Brush.ImageSize = FVector2D(Size);
		}

		FTexture2DMipMap& Mip = Texture->GetPlatformData()->Mips[0];
		FMemory::Memcpy(Mip.BulkData.Lock(LOCK_READ_WRITE), Pixels.GetData(), Pixels.Num() * sizeof(FColor));
		Mip.BulkData.Unlock();
		Texture->UpdateResource();
		Brush.SetResourceObject(Texture.Get());
	}

	/** Which old pixels along one axis a new pixel is averaged from, and how much each counts. */
	struct FShrinkSpan
	{
		int32 First = 0;
		TArray<float> Weights;
	};

	TArray<FShrinkSpan> MakeShrinkSpans(int32 OldLength, int32 NewLength)
	{
		TArray<FShrinkSpan> Spans;
		Spans.Reserve(NewLength);
		const double Step = static_cast<double>(OldLength) / NewLength;
		for (int32 Index = 0; Index < NewLength; ++Index)
		{
			const double Start = Index * Step;
			const double End = (Index + 1) * Step;

			// Neither is negative, so the casts round down. A new pixel that ends on a boundary doesn't reach the old pixel after it.
			FShrinkSpan& Span = Spans.AddDefaulted_GetRef();
			Span.First = FMath::Min(static_cast<int32>(Start), OldLength - 1);
			int32 Last = static_cast<int32>(End);
			if (static_cast<double>(Last) >= End)
			{
				--Last;
			}
			Last = FMath::Clamp(Last, Span.First, OldLength - 1);

			for (int32 Old = Span.First; Old <= Last; ++Old)
			{
				const double Covered = FMath::Min(End, static_cast<double>(Old + 1)) - FMath::Max(Start, static_cast<double>(Old));
				Span.Weights.Add(static_cast<float>(FMath::Max(Covered, 0.0) / Step));
			}
		}
		return Spans;
	}

	/**
	 * Shrinks an icon to NewSize by averaging the pixels each new pixel covers, in linear color and each channel on its own, which is how
	 * the smaller copies inside an icon's texture are made. So it shows what a widget drawing the saved icon that small shows.
	 */
	TArray<FColor> ShrinkIcon(const TArray<FColor>& Pixels, FIntPoint Size, FIntPoint NewSize)
	{
		const TArray<FShrinkSpan> Columns = MakeShrinkSpans(Size.X, NewSize.X);
		const TArray<FShrinkSpan> Rows = MakeShrinkSpans(Size.Y, NewSize.Y);

		TArray<FLinearColor> Linear;
		Linear.Reserve(Pixels.Num());
		for (const FColor& Pixel : Pixels)
		{
			Linear.Add(FLinearColor::FromSRGBColor(Pixel));
		}

		TArray<FColor> Shrunk;
		Shrunk.Reserve(NewSize.X * NewSize.Y);
		for (const FShrinkSpan& Row : Rows)
		{
			for (const FShrinkSpan& Column : Columns)
			{
				FLinearColor Sum(0.0f, 0.0f, 0.0f, 0.0f);
				for (int32 Y = 0; Y < Row.Weights.Num(); ++Y)
				{
					for (int32 X = 0; X < Column.Weights.Num(); ++X)
					{
						Sum += Linear[(Row.First + Y) * Size.X + Column.First + X] * (Row.Weights[Y] * Column.Weights[X]);
					}
				}
				Shrunk.Add(Sum.ToFColor(true));
			}
		}
		return Shrunk;
	}

	/**
	 * Shows Pixels, an icon of Size, in Texture the way a grid with cells of CellSize draws an icon of Cells: shrunk to that size as the
	 * saved icon's smaller copies are, or as it is when the grid draws it no smaller. Brush draws nothing while there are no pixels.
	 */
	void ShowOnGrid(TStrongObjectPtr<UTexture2D>& Texture, FSlateBrush& Brush, const TArray<FColor>& Pixels, FIntPoint Size, FIntPoint Cells, float CellSize)
	{
		if (Pixels.IsEmpty() || Pixels.Num() != Size.X * Size.Y)
		{
			Brush.SetResourceObject(nullptr);
			return;
		}

		const FIntPoint DrawnSize(FMath::RoundToInt(Cells.X * CellSize), FMath::RoundToInt(Cells.Y * CellSize));
		const bool bShrink = DrawnSize.X > 0 && DrawnSize.Y > 0 && DrawnSize.X < Size.X && DrawnSize.Y < Size.Y;
		if (bShrink)
		{
			ShowPixels(Texture, Brush, DrawnSize, ShrinkIcon(Pixels, Size, DrawnSize));
		}
		else
		{
			ShowPixels(Texture, Brush, Size, Pixels);
		}
	}

	double SnapAngle(double Angle)
	{
		return FMath::RoundToInt(static_cast<float>(Angle / RotationSnap)) * RotationSnap;
	}

	FRotator SnapRotation(const FRotator& Rotation)
	{
		return FRotator(SnapAngle(Rotation.Pitch), SnapAngle(Rotation.Yaw), SnapAngle(Rotation.Roll));
	}

	/** Only these of the project's settings change how an icon looks, or how the studio shows it, so only they are in the Project section. */
	bool IsShownInProjectSection(const FPropertyAndParent& PropertyAndParent)
	{
		const FName Name = PropertyAndParent.Property.GetFName();
		return Name == GET_MEMBER_NAME_CHECKED(UInventoryEditorSettings, DefaultIconStyle)
			|| Name == GET_MEMBER_NAME_CHECKED(UInventoryEditorSettings, PixelsPerCell)
			|| Name == GET_MEMBER_NAME_CHECKED(UInventoryEditorSettings, Supersampling)
			|| Name == GET_MEMBER_NAME_CHECKED(UInventoryEditorSettings, InventoryPreviewWidget);
	}

	TSharedRef<IDetailsView> MakeDetailsView()
	{
		FDetailsViewArgs DetailsArgs;
		DetailsArgs.bAllowSearch = false;
		DetailsArgs.bHideSelectionTip = true;
		DetailsArgs.NameAreaSettings = FDetailsViewArgs::HideNameArea;
		return FModuleManager::LoadModuleChecked<FPropertyEditorModule>("PropertyEditor").CreateDetailView(DetailsArgs);
	}

	/** An item's icon in the list: fitted, unstretched, on a dark tile. The tile is empty while the item has no icon, or until it has loaded. */
	class SItemThumbnail : public SLeafWidget
	{
	public:
		SLATE_BEGIN_ARGS(SItemThumbnail) {}
			SLATE_ATTRIBUTE(UTexture2D*, Icon)
		SLATE_END_ARGS()

		void Construct(const FArguments& InArgs)
		{
			Icon = InArgs._Icon;
		}

		virtual FVector2D ComputeDesiredSize(float LayoutScaleMultiplier) const override
		{
			return FVector2D(Extent, Extent);
		}

		virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
			FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override
		{
			FSlateDrawElement::MakeBox(OutDrawElements, LayerId, AllottedGeometry.ToPaintGeometry(), InventoryEditorUI::RoundedBrush(), ESlateDrawEffect::None, FLinearColor(0.012f, 0.012f, 0.012f));

			// The texture's own size gives its shape, which is the item's cells' when it was generated.
			UTexture2D* Texture = Icon.Get();
			const FVector2D SourceSize = Texture
				? FVector2D(static_cast<double>(Texture->Source.GetSizeX()), static_cast<double>(Texture->Source.GetSizeY()))
				: FVector2D::ZeroVector;
			if (SourceSize.X <= 0.0 || SourceSize.Y <= 0.0)
			{
				IconBrush.SetResourceObject(nullptr);
				return LayerId;
			}

			// Fitted inside a margin, so the tile shows all round it.
			const FVector2D Area(AllottedGeometry.GetLocalSize());
			const FVector2D Room = Area - FVector2D(2.0 * Margin, 2.0 * Margin);
			const FVector2D Size = SourceSize * FMath::Max(FMath::Min(Room.X / SourceSize.X, Room.Y / SourceSize.Y), 0.0);
			const FVector2D Position = (Area - Size) * 0.5;

			// Set again every time it's drawn rather than kept, as the icon can be replaced or deleted in between.
			IconBrush.SetResourceObject(Texture);
			FSlateDrawElement::MakeBox(OutDrawElements, LayerId + 1, AllottedGeometry.ToPaintGeometry(Size, FSlateLayoutTransform(Position)), &IconBrush);
			return LayerId + 1;
		}

	private:
		static constexpr double Extent = 32.0;
		static constexpr double Margin = 2.0;

		TAttribute<UTexture2D*> Icon;
		mutable FSlateBrush IconBrush;
	};

	/** What the footer says of the state of an item's icon, and the list's tooltips, in a few words. */
	FText GetStateText(EItemState State)
	{
		switch (State)
		{
		case EItemState::Gone:
			return LOCTEXT("StateGone", "Item no longer exists");
		case EItemState::NoMesh:
			return LOCTEXT("StateNoMesh", "No World Mesh");
		case EItemState::NotGenerated:
			return LOCTEXT("StateNotGenerated", "Not generated yet");
		case EItemState::HandMade:
			return LOCTEXT("StateHandMade", "Hand-made icon");
		case EItemState::UpToDate:
			return LOCTEXT("StateUpToDate", "Up to date");
		case EItemState::Changed:
			return LOCTEXT("StateChanged", "Changes not generated");
		default:
			return LOCTEXT("StateUnknown", "Loading\u2026");
		}
	}

	/** The dot beside the state in the footer: filled in the state's color, a ring for an item without a generated icon, or none. */
	const FSlateBrush* GetStateBrush(EItemState State)
	{
		switch (State)
		{
		case EItemState::Changed:
		case EItemState::UpToDate:
		case EItemState::NoMesh:
		case EItemState::Gone:
			return InventoryEditorUI::DotBrush();
		case EItemState::NotGenerated:
		case EItemState::HandMade:
			return InventoryEditorUI::HollowDotBrush();
		default:
			return InventoryEditorUI::NoBrush();
		}
	}

	FSlateColor GetStateColor(EItemState State)
	{
		switch (State)
		{
		case EItemState::Changed:
			return FSlateColor(InventoryEditorUI::Blue());
		case EItemState::UpToDate:
			return FSlateColor(InventoryEditorUI::Green());
		case EItemState::NoMesh:
		case EItemState::Gone:
			return FSlateColor(InventoryEditorUI::Amber());
		default:
			// The ring keeps the color of its own outline.
			return FSlateColor(FLinearColor::White);
		}
	}

	/** The mark beside an item in the list: a blue dot for changes that aren't generated, a ring for no icon yet, or none. */
	const FSlateBrush* GetMarkerBrush(EItemMarker Marker)
	{
		switch (Marker)
		{
		case EItemMarker::Changed:
			return InventoryEditorUI::DotBrush();
		case EItemMarker::NoIcon:
			return InventoryEditorUI::HollowDotBrush();
		default:
			return InventoryEditorUI::NoBrush();
		}
	}

	FSlateColor GetMarkerColor(EItemMarker Marker)
	{
		return Marker == EItemMarker::Changed ? FSlateColor(InventoryEditorUI::Blue()) : FSlateColor(FLinearColor::White);
	}

	/** Names for a tooltip: the first few, then how many more. */
	FText ListNames(const TArray<FString>& Names)
	{
		TArray<FString> Listed;
		for (int32 Index = 0; Index < Names.Num() && Index < MaxNamesInTooltip; ++Index)
		{
			Listed.Add(Names[Index]);
		}

		const FText Joined = FText::FromString(FString::Join(Listed, TEXT(", ")));
		const int32 More = Names.Num() - Listed.Num();
		return More > 0 ? FText::Format(LOCTEXT("NamesAndMore", "{0} and {1} more"), Joined, More) : Joined;
	}

	/**
	 * Loads Paths in the background, keeping them loaded for as long as the handle returned is kept, and calls OnLoaded once they're in.
	 * OnLoaded is called before this returns when they're loaded already.
	 */
	template <typename FunctorType>
	TSharedPtr<FStreamableHandle> LoadInBackground(const TArray<FSoftObjectPath>& Paths, FunctorType OnLoaded)
	{
		if (!UAssetManager::IsInitialized())
		{
			// Without the asset manager there's nothing to load them in the background with, so they're loaded at once.
			for (const FSoftObjectPath& Path : Paths)
			{
				Path.TryLoad();
			}
			OnLoaded();
			return nullptr;
		}
		return UAssetManager::GetStreamableManager().RequestAsyncLoad(Paths, FStreamableDelegate::CreateLambda(MoveTemp(OnLoaded)));
	}

	/** The tools that change assets wait while the game is playing in the editor. */
	bool IsNotPlaying()
	{
		return !GEditor || GEditor->PlayWorld == nullptr;
	}

	TSharedRef<SDockTab> SpawnTab(const FSpawnTabArgs& Args)
	{
		const TSharedRef<SInventoryIconStudio> Studio = SNew(SInventoryIconStudio);
		OpenStudio = Studio;
		return SNew(SDockTab)
			.TabRole(ETabRole::NomadTab)
			.Label(LOCTEXT("TabLabel", "Icon Studio"))
			[
				Studio
			];
	}
}

// Tab
void SInventoryIconStudio::RegisterTab()
{
	FGlobalTabmanager::Get()->RegisterNomadTabSpawner(InventoryIconStudio::TabName(), FOnSpawnTab::CreateStatic(&InventoryIconStudio::SpawnTab))
		.SetDisplayName(LOCTEXT("TabTitle", "Icon Studio"))
		.SetTooltipText(LOCTEXT("TabTooltip", "Frames, styles and generates item icons, for every item in the project. The Modular Inventory menu and Edit Item Icon open it."))
		.SetIcon(FSlateIcon(FInventoryEditorStyle::GetStyleSetName(), "ModularInventory.GenerateIcons"))
		.SetMenuType(ETabSpawnerMenuType::Hidden);

	// Room for the list, the preview and the settings side by side when the tab first opens in a window of its own.
	FTabManager::RegisterDefaultTabWindowSize(FTabId(InventoryIconStudio::TabName()), FVector2D(1280.0, 800.0));
}

void SInventoryIconStudio::UnregisterTab()
{
	if (FSlateApplication::IsInitialized())
	{
		FGlobalTabmanager::Get()->UnregisterNomadTabSpawner(InventoryIconStudio::TabName());
		FTabManager::UnregisterDefaultTabWindowSize(FTabId(InventoryIconStudio::TabName()));
	}

	// What the studio kept for the editor session goes with it.
	InventoryIconStudio::Drafts.Empty();
	InventoryIconStudio::ChangedAssets.Empty();
	InventoryIconStudio::Pin = InventoryIconStudio::FPin();
}

void SInventoryIconStudio::Open(TConstArrayView<UInventoryItemDefinition*> Items)
{
	FGlobalTabmanager::Get()->TryInvokeTab(FTabId(InventoryIconStudio::TabName()));
	const TSharedPtr<SInventoryIconStudio> Studio = InventoryIconStudio::OpenStudio.Pin();
	if (Studio.IsValid())
	{
		Studio->OpenOn(Items);

		// So the preview's keys can work without a click on it first.
		Studio->bFocusPreview = true;
	}
}

// Construction
void SInventoryIconStudio::Construct(const FArguments& InArgs)
{
	Renderer = MakeUnique<FInventoryIconRenderer>();

	UInventoryEditorSettings* Settings = GetMutableDefault<UInventoryEditorSettings>();
	SettingsChangedHandle = Settings->OnSettingChanged().AddSP(this, &SInventoryIconStudio::HandleSettingsChanged);
	FCoreUObjectDelegates::OnObjectPropertyChanged.AddSP(this, &SInventoryIconStudio::HandleObjectPropertyChanged);
	FCoreUObjectDelegates::OnObjectsReplaced.AddSP(this, &SInventoryIconStudio::HandleObjectsReplaced);

	ItemDetails = InventoryIconStudio::MakeDetailsView();

	// The built-in look is shown, but it isn't an asset, so there's nothing to edit.
	StyleDetails = InventoryIconStudio::MakeDetailsView();
	StyleDetails->SetIsPropertyEditingEnabledDelegate(FIsPropertyEditingEnabled::CreateSP(this, &SInventoryIconStudio::HasStyleAsset));

	ProjectDetails = InventoryIconStudio::MakeDetailsView();
	ProjectDetails->SetIsPropertyVisibleDelegate(FIsPropertyVisible::CreateStatic(&InventoryIconStudio::IsShownInProjectSection));
	ProjectDetails->OnFinishedChangingProperties().AddSP(this, &SInventoryIconStudio::HandleProjectSettingsEdited);
	ProjectDetails->SetObject(Settings);

	// The view, backdrop and tab it was left with, before the widgets that show them are made.
	LoadRememberedState();

	// Each column keeps a width it's usable at, and clips what doesn't fit, so neither the header nor a column runs into another.
	ChildSlot
	[
		SNew(SVerticalBox)
		+ SVerticalBox::Slot()
		.AutoHeight()
		[
			InventoryEditorUI::MakeHeader(LOCTEXT("Subtitle", "Icon Studio"), MakeHeaderActions())
		]
		+ SVerticalBox::Slot()
		.FillHeight(1.0f)
		[
			SNew(SSplitter)
			.Orientation(Orient_Horizontal)
			+ SSplitter::Slot()
			.Value(0.20f)
			.MinSize(180.0f)
			[
				MakeListColumn()
			]
			+ SSplitter::Slot()
			.Value(0.46f)
			.MinSize(400.0f)
			[
				MakePreviewColumn()
			]
			+ SSplitter::Slot()
			.Value(0.34f)
			.MinSize(340.0f)
			[
				MakeSettingsColumn()
			]
		]
	];

	RefreshList();
	RegisterActiveTimer(InventoryIconStudio::ListRefreshPeriod, FWidgetActiveTimerDelegate::CreateSP(this, &SInventoryIconStudio::HandleListTimer));
	RefreshStyle();
}

SInventoryIconStudio::~SInventoryIconStudio()
{
	FCoreUObjectDelegates::OnObjectPropertyChanged.RemoveAll(this);
	FCoreUObjectDelegates::OnObjectsReplaced.RemoveAll(this);
	if (UObjectInitialized())
	{
		GetMutableDefault<UInventoryEditorSettings>()->OnSettingChanged().Remove(SettingsChangedHandle);

		// The settings being edited outlive the studio, for when it's opened again.
		SyncDrafts();
	}

	// The grid's widget goes before the world it was made in.
	if (GridHost.IsValid())
	{
		GridHost->SetContent(SNullWidget::NullWidget);
	}
	GridWidget.Reset();
}

TSharedRef<SWidget> SInventoryIconStudio::MakeHeaderActions()
{
	return SNew(SHorizontalBox)
		+ SHorizontalBox::Slot()
		.AutoWidth()
		.VAlign(VAlign_Center)
		.Padding(0.0f, 0.0f, 4.0f, 0.0f)
		[
			InventoryEditorUI::MakeFlatButton(
				TAttribute<FText>::Create(TAttribute<FText>::FGetter::CreateSP(this, &SInventoryIconStudio::GetSaveText)),
				TAttribute<FText>::Create(TAttribute<FText>::FGetter::CreateSP(this, &SInventoryIconStudio::GetSaveTooltip)),
				FOnClicked::CreateSP(this, &SInventoryIconStudio::HandleSaveClicked),
				TAttribute<bool>::Create(TAttribute<bool>::FGetter::CreateSP(this, &SInventoryIconStudio::HasUnsavedAssets)))
		]
		+ SHorizontalBox::Slot()
		.AutoWidth()
		.VAlign(VAlign_Center)
		.Padding(0.0f, 0.0f, 10.0f, 0.0f)
		[
			InventoryEditorUI::MakeFlatButton(
				LOCTEXT("Browse", "Browse"),
				LOCTEXT("BrowseTooltip", "Shows the item in the Content Browser."),
				FOnClicked::CreateSP(this, &SInventoryIconStudio::HandleBrowseClicked),
				TAttribute<bool>::Create(TAttribute<bool>::FGetter::CreateSP(this, &SInventoryIconStudio::HasItem)))
		]
		+ SHorizontalBox::Slot()
		.AutoWidth()
		.VAlign(VAlign_Center)
		[
			SNew(SBox)
			.WidthOverride(240.0f)
			[
				SAssignNew(SearchBox, SSearchBox)
				.HintText(LOCTEXT("SearchHint", "Search items"))
				.ToolTipText(LOCTEXT("SearchTooltip", "Lists only the items whose names have every word you type, in any order. Enter shows the first."))
				.OnTextChanged(this, &SInventoryIconStudio::HandleSearchChanged)
				.OnTextCommitted(this, &SInventoryIconStudio::HandleSearchCommitted)
			]
		];
}

TSharedRef<SWidget> SInventoryIconStudio::MakeListColumn()
{
	return SNew(SBorder)
		.BorderImage(InventoryEditorUI::WhiteBrush())
		.BorderBackgroundColor(FStyleColors::Panel)
		.Padding(FMargin(8.0f, 10.0f))
		.Clipping(EWidgetClipping::ClipToBounds)
		[
			SNew(SVerticalBox)

			// What's listed, out of how many.
			+ SVerticalBox::Slot()
			.AutoHeight()
			.Padding(8.0f, 0.0f, 4.0f, 8.0f)
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot()
				.FillWidth(1.0f)
				.VAlign(VAlign_Center)
				[
					InventoryEditorUI::MakeSidebarLabel(LOCTEXT("ItemsLabel", "ITEMS"))
				]
				+ SHorizontalBox::Slot()
				.AutoWidth()
				.VAlign(VAlign_Center)
				[
					SNew(STextBlock)
					.Text(this, &SInventoryIconStudio::GetListCountText)
					.Font(FCoreStyle::GetDefaultFontStyle(TEXT("Regular"), 8))
					.ColorAndOpacity(FSlateColor::UseSubduedForeground())
				]
			]

			// While the studio was opened on several items, only they are listed.
			+ SVerticalBox::Slot()
			.AutoHeight()
			.Padding(0.0f, 0.0f, 0.0f, 6.0f)
			[
				SNew(SButton)
				.ButtonStyle(&InventoryEditorUI::FlatButtonStyle())
				.ContentPadding(FMargin(8.0f, 3.0f))
				.ToolTipText(LOCTEXT("OpenedItemsTooltip", "Only the items the studio was opened on are listed. Click to list every item again."))
				.Visibility_Lambda([this]() { return OpenedPaths.IsEmpty() ? EVisibility::Collapsed : EVisibility::Visible; })
				.OnClicked(this, &SInventoryIconStudio::HandleClearOpenedClicked)
				[
					SNew(STextBlock)
					.Text(this, &SInventoryIconStudio::GetOpenedText)
					.Font(FCoreStyle::GetDefaultFontStyle(TEXT("Regular"), 9))
				]
			]

			// The items, or why there are none.
			+ SVerticalBox::Slot()
			.FillHeight(1.0f)
			[
				SAssignNew(ListScroll, SScrollBox)
				.AnimateWheelScrolling(false)
				.AllowOverscroll(EAllowOverscroll::No)
				+ SScrollBox::Slot()
				[
					SAssignNew(ListArea, SBox)
				]
				+ SScrollBox::Slot()
				.Padding(8.0f)
				[
					SNew(STextBlock)
					.Text(this, &SInventoryIconStudio::GetEmptyListText)
					.Font(FCoreStyle::GetDefaultFontStyle(TEXT("Regular"), 9))
					.ColorAndOpacity(FSlateColor::UseSubduedForeground())
					.AutoWrapText(true)
					.Visibility_Lambda([this]() { return ShownItems.IsEmpty() ? EVisibility::HitTestInvisible : EVisibility::Collapsed; })
				]
			]

			// Items with changes that aren't generated yet, wherever they are in the list.
			+ SVerticalBox::Slot()
			.AutoHeight()
			.Padding(0.0f, 8.0f, 0.0f, 0.0f)
			[
				SNew(SHorizontalBox)
				.Visibility_Lambda([this]() { return ChangedCount > 0 ? EVisibility::Visible : EVisibility::Collapsed; })
				+ SHorizontalBox::Slot()
				.FillWidth(1.0f)
				.VAlign(VAlign_Center)
				.Padding(8.0f, 0.0f, 8.0f, 0.0f)
				[
					SNew(STextBlock)
					.Text(this, &SInventoryIconStudio::GetChangedCountText)
					.Font(FCoreStyle::GetDefaultFontStyle(TEXT("Regular"), 9))
					.ColorAndOpacity(FSlateColor::UseSubduedForeground())
					.OverflowPolicy(ETextOverflowPolicy::Ellipsis)
				]
				+ SHorizontalBox::Slot()
				.AutoWidth()
				.VAlign(VAlign_Center)
				[
					InventoryEditorUI::MakeFlatButton(
						LOCTEXT("GenerateAll", "Generate All"),
						TAttribute<FText>::Create(TAttribute<FText>::FGetter::CreateSP(this, &SInventoryIconStudio::GetGenerateAllTooltip)),
						FOnClicked::CreateSP(this, &SInventoryIconStudio::HandleGenerateAllClicked),
						TAttribute<bool>::Create(TAttribute<bool>::FGetter::CreateStatic(&InventoryIconStudio::IsNotPlaying)))
				]
			]
		];
}

TSharedRef<SWidget> SInventoryIconStudio::MakeListRow(const TSharedRef<FListItem>& Row)
{
	return InventoryEditorUI::MakeSidebarRow(
		TAttribute<bool>::Create(TAttribute<bool>::FGetter::CreateSP(this, &SInventoryIconStudio::IsShownListItem, Row)),
		TAttribute<FText>::Create(TAttribute<FText>::FGetter::CreateSP(this, &SInventoryIconStudio::GetListItemTooltip, Row)),
		FOnClicked::CreateSP(this, &SInventoryIconStudio::HandleListItemClicked, Row),
		SNew(SHorizontalBox)
		+ SHorizontalBox::Slot()
		.AutoWidth()
		.VAlign(VAlign_Center)
		.Padding(8.0f, 4.0f, 0.0f, 4.0f)
		[
			SNew(InventoryIconStudio::SItemThumbnail)
			.Icon_Lambda([Row]() -> UTexture2D*
			{
				const UInventoryItemDefinition* Item = Row->Item.Get();
				const UInventoryItemCosmetics* Cosmetics = Item ? Item->Cosmetics.Get() : nullptr;
				return Cosmetics ? Cosmetics->Icon.Get() : nullptr;
			})
		]
		+ SHorizontalBox::Slot()
		.FillWidth(1.0f)
		.VAlign(VAlign_Center)
		.Padding(8.0f, 4.0f, 4.0f, 4.0f)
		[
			SNew(STextBlock)
			.Text(FText::FromString(Row->Name))
			.Font_Lambda([this, Row]() { return FCoreStyle::GetDefaultFontStyle(IsShownListItem(Row) ? TEXT("Bold") : TEXT("Regular"), 10); })
			.OverflowPolicy(ETextOverflowPolicy::Ellipsis)
		]
		+ SHorizontalBox::Slot()
		.AutoWidth()
		.VAlign(VAlign_Center)
		.Padding(0.0f, 0.0f, 8.0f, 0.0f)
		[
			SNew(SBox)
			.WidthOverride(8.0f)
			.HeightOverride(8.0f)
			[
				SNew(SImage)
				.Image_Lambda([Row]() { return InventoryIconStudio::GetMarkerBrush(InventoryIconStudio::GetItemMarker(Row->State, Row->Icon)); })
				.ColorAndOpacity_Lambda([Row]() { return InventoryIconStudio::GetMarkerColor(InventoryIconStudio::GetItemMarker(Row->State, Row->Icon)); })
			]
		]);
}

TSharedRef<SWidget> SInventoryIconStudio::MakePreviewColumn()
{
	// Room for the reference's side, and the gap after it, while the Icon view shows the reference and the item side by side.
	auto SideBySideVisibility = [this]() { return bCompare && View == EView::Icon ? EVisibility::HitTestInvisible : EVisibility::Collapsed; };

	return SNew(SBorder)
		.BorderImage(InventoryEditorUI::WhiteBrush())
		.BorderBackgroundColor(FStyleColors::Recessed)
		.Padding(0.0f)
		.Clipping(EWidgetClipping::ClipToBounds)
		[
			SNew(SVerticalBox)

			// Which item, and how the preview shows it.
			+ SVerticalBox::Slot()
			.AutoHeight()
			.Padding(12.0f, 8.0f, 12.0f, 0.0f)
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot()
				.FillWidth(1.0f)
				.VAlign(VAlign_Center)
				.Padding(0.0f, 0.0f, 12.0f, 0.0f)
				[
					SNew(STextBlock)
					.Text(this, &SInventoryIconStudio::GetItemText)
					.ToolTipText(TAttribute<FText>::Create(TAttribute<FText>::FGetter::CreateSP(this, &SInventoryIconStudio::GetItemPathText)))
					.Font(FCoreStyle::GetDefaultFontStyle(TEXT("Bold"), 12))
					.OverflowPolicy(ETextOverflowPolicy::Ellipsis)
				]
				+ SHorizontalBox::Slot()
				.AutoWidth()
				.VAlign(VAlign_Bottom)
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot()
					.AutoWidth()
					.Padding(0.0f, 0.0f, 2.0f, 0.0f)
					[
						MakeViewTab(EView::Icon, LOCTEXT("IconView", "Icon"), LOCTEXT("IconViewTooltip", "The icon as large as it fits, to frame it: drag, right-drag and scroll here."))
					]
					+ SHorizontalBox::Slot()
					.AutoWidth()
					[
						MakeViewTab(EView::InInventory, LOCTEXT("InventoryView", "In Inventory"), LOCTEXT("InventoryViewTooltip", "The icon on a grid, at the size an inventory draws it: on the project settings' Inventory Preview Widget, or on a plain grid while that's empty."))
					]
				]

				// A toggle in the look of the view tabs, as it changes what both views show.
				+ SHorizontalBox::Slot()
				.AutoWidth()
				.VAlign(VAlign_Bottom)
				.Padding(12.0f, 0.0f, 0.0f, 0.0f)
				[
					InventoryEditorUI::MakeTab(LOCTEXT("Compare", "Compare"),
						LOCTEXT("CompareTooltip", "Shows a reference beside this item, at the same scale per cell: the item's saved icon, or an item you pin. In the In Inventory view, both go on the grid. No icon changes."),
						FStyleColors::AccentBlue,
						TAttribute<bool>::Create(TAttribute<bool>::FGetter::CreateLambda([this]() { return bCompare; })),
						FOnClicked::CreateSP(this, &SInventoryIconStudio::HandleCompareClicked))
				]
				+ SHorizontalBox::Slot()
				.AutoWidth()
				.VAlign(VAlign_Center)
				.Padding(12.0f, 0.0f, 0.0f, 0.0f)
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot()
					.AutoWidth()
					.Padding(2.0f, 0.0f)
					[
						MakeBackdropSwatch(EBackdrop::Dark, LOCTEXT("DarkBackdropTooltip", "Dark backdrop: shows the icon on a dark tile. Only the preview changes, never the icon."))
					]
					+ SHorizontalBox::Slot()
					.AutoWidth()
					.Padding(2.0f, 0.0f)
					[
						MakeBackdropSwatch(EBackdrop::Grey, LOCTEXT("GreyBackdropTooltip", "Grey backdrop: shows the icon on a grey tile, where dark edges and light ones both show. Only the preview changes, never the icon."))
					]
					+ SHorizontalBox::Slot()
					.AutoWidth()
					.Padding(2.0f, 0.0f)
					[
						MakeBackdropSwatch(EBackdrop::Light, LOCTEXT("LightBackdropTooltip", "Light backdrop: shows the icon on a light tile. Only the preview changes, never the icon."))
					]
				]
			]

			// The preview, and what's missing when there's nothing to show.
			+ SVerticalBox::Slot()
			.FillHeight(1.0f)
			.Padding(12.0f)
			[
				SNew(SOverlay)
				+ SOverlay::Slot()
				[
					SNew(SWidgetSwitcher)
					.WidgetIndex_Lambda([this]() { return View == EView::Icon ? 0 : 1; })
					+ SWidgetSwitcher::Slot()
					[
						MakeIconView()
					]
					+ SWidgetSwitcher::Slot()
					[
						SNew(SBorder)
						.BorderImage(InventoryEditorUI::WhiteBrush())
						.BorderBackgroundColor(FSlateColor(FLinearColor(0.015f, 0.015f, 0.015f)))
						.Padding(8.0f)
						.Visibility(EVisibility::HitTestInvisible)
						[
							SNew(SScaleBox)
							.Stretch(EStretch::ScaleToFit)
							.StretchDirection(EStretchDirection::DownOnly)
							.HAlign(HAlign_Center)
							.VAlign(VAlign_Center)
							[
								SAssignNew(GridHost, SBox)
							]
						]
					]
				]

				// Only the button takes the mouse, so the preview under the message still does. While the Icon view compares, the message
				// is over the item's side, as it's about the item.
				+ SOverlay::Slot()
				[
					SNew(SHorizontalBox)
					.Visibility(EVisibility::SelfHitTestInvisible)
					+ SHorizontalBox::Slot()
					.FillWidth(1.0f)
					[
						SNew(SBox)
						.Visibility_Lambda(SideBySideVisibility)
					]
					+ SHorizontalBox::Slot()
					.AutoWidth()
					[
						SNew(SBox)
						.WidthOverride(12.0f)
						.Visibility_Lambda(SideBySideVisibility)
					]
					+ SHorizontalBox::Slot()
					.FillWidth(1.0f)
					.VAlign(VAlign_Center)
					.Padding(16.0f)
					[
						SNew(SVerticalBox)
						.Visibility_Lambda([this]() { return GetMessageVisibility(); })
						+ SVerticalBox::Slot()
						.AutoHeight()
						[
							SNew(STextBlock)
							.Text(this, &SInventoryIconStudio::GetMessageText)
							.Font(FCoreStyle::GetDefaultFontStyle(TEXT("Regular"), 10))
							.ColorAndOpacity(FSlateColor::UseSubduedForeground())
							.AutoWrapText(true)
							.Justification(ETextJustify::Center)
							.Visibility(EVisibility::HitTestInvisible)
						]
						+ SVerticalBox::Slot()
						.AutoHeight()
						.HAlign(HAlign_Center)
						.Padding(0.0f, 8.0f, 0.0f, 0.0f)
						[
							InventoryEditorUI::MakeFlatButton(
								TAttribute<FText>::Create(TAttribute<FText>::FGetter::CreateSP(this, &SInventoryIconStudio::GetMessageActionText)),
								TAttribute<FText>::Create(TAttribute<FText>::FGetter::CreateLambda([this]()
								{
									const UInventoryItemDefinition* Item = GetItem();
									return Item && !Item->Cosmetics
										? LOCTEXT("OpenItemTooltip", "Opens the item, to give it cosmetics with a World Mesh.")
										: LOCTEXT("OpenCosmeticsTooltip", "Opens the item's cosmetics, to set its World Mesh.");
								})),
								FOnClicked::CreateSP(this, &SInventoryIconStudio::HandleMessageActionClicked),
								true,
								TAttribute<EVisibility>::Create(TAttribute<EVisibility>::FGetter::CreateSP(this, &SInventoryIconStudio::GetMessageActionVisibility)))
						]
					]
				]
			]

			// How to frame it, or what the view shows.
			+ SVerticalBox::Slot()
			.AutoHeight()
			.Padding(12.0f, 0.0f, 12.0f, 8.0f)
			[
				SNew(STextBlock)
				.Text(this, &SInventoryIconStudio::GetHintText)
				.ToolTipText(TAttribute<FText>::Create(TAttribute<FText>::FGetter::CreateSP(this, &SInventoryIconStudio::GetHintTooltip)))
				.Font(FCoreStyle::GetDefaultFontStyle(TEXT("Regular"), 9))
				.ColorAndOpacity(this, &SInventoryIconStudio::GetHintColor)
				.OverflowPolicy(ETextOverflowPolicy::Ellipsis)
			]

			// The state of the item's icon, and what writes it.
			+ SVerticalBox::Slot()
			.AutoHeight()
			[
				SNew(SBorder)
				.BorderImage(InventoryEditorUI::WhiteBrush())
				.BorderBackgroundColor(FStyleColors::Header)
				.Padding(FMargin(12.0f, 8.0f))
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot()
					.FillWidth(1.0f)
					.VAlign(VAlign_Center)
					[
						SNew(SHorizontalBox)
						.ToolTipText(TAttribute<FText>::Create(TAttribute<FText>::FGetter::CreateSP(this, &SInventoryIconStudio::GetStatusTooltip)))
						+ SHorizontalBox::Slot()
						.AutoWidth()
						.VAlign(VAlign_Center)
						.Padding(0.0f, 0.0f, 6.0f, 0.0f)
						[
							SNew(SBox)
							.WidthOverride(8.0f)
							.HeightOverride(8.0f)
							[
								SNew(SImage)
								.Image_Lambda([this]() { return InventoryIconStudio::GetStateBrush(ShownState); })
								.ColorAndOpacity_Lambda([this]() { return InventoryIconStudio::GetStateColor(ShownState); })
							]
						]
						+ SHorizontalBox::Slot()
						.FillWidth(1.0f)
						.VAlign(VAlign_Center)
						[
							SNew(STextBlock)
							.Text(this, &SInventoryIconStudio::GetStatusText)
							.Font(FCoreStyle::GetDefaultFontStyle(TEXT("Regular"), 10))
							.OverflowPolicy(ETextOverflowPolicy::Ellipsis)
						]
					]
					+ SHorizontalBox::Slot()
					.AutoWidth()
					.VAlign(VAlign_Center)
					.Padding(8.0f, 0.0f, 4.0f, 0.0f)
					[
						InventoryEditorUI::MakeFlatButton(
							LOCTEXT("Revert", "Revert"),
							LOCTEXT("RevertTooltip", "Puts everything under This Item back to what the item's generated icon was made with, or, for an item without one, to what it had when the studio first showed it. Ctrl+Z undoes it."),
							FOnClicked::CreateSP(this, &SInventoryIconStudio::HandleRevertClicked),
							TAttribute<bool>::Create(TAttribute<bool>::FGetter::CreateSP(this, &SInventoryIconStudio::CanRevert)))
					]
					+ SHorizontalBox::Slot()
					.AutoWidth()
					.VAlign(VAlign_Center)
					[
						SNew(SButton)
						.ButtonStyle(FAppStyle::Get(), "PrimaryButton")
						.Text(LOCTEXT("Generate", "Generate Icon"))
						.ToolTipText(LOCTEXT("GenerateTooltip", "Renders this item's icon as the preview shows it and writes it to the item's icon texture, with everything under This Item. Enter does too, once the preview has been clicked. Save keeps the new icon."))
						.IsEnabled(this, &SInventoryIconStudio::HasMesh)
						.OnClicked(this, &SInventoryIconStudio::HandleGenerateClicked)
					]
				]
			]
		];
}

TSharedRef<SWidget> SInventoryIconStudio::MakeIconView()
{
	// While comparing, the reference is on the left and the item on the right, each under a caption of one height, so both have the same
	// room. Both make room for the larger of the two icons, so a cell is the same size on both sides.
	auto CompareVisibility = [this]() { return bCompare ? EVisibility::Visible : EVisibility::Collapsed; };
	const FSlateFontInfo CaptionFont = FCoreStyle::GetDefaultFontStyle(TEXT("Bold"), 8);
	const float CaptionHeight = 28.0f;

	return SNew(SHorizontalBox)

		// The reference: the item pinned, or else the item's saved icon. Only to look at, so the mouse and the keys stay with the item.
		+ SHorizontalBox::Slot()
		.FillWidth(1.0f)
		[
			SNew(SVerticalBox)
			.Visibility_Lambda(CompareVisibility)
			+ SVerticalBox::Slot()
			.AutoHeight()
			[
				SNew(SBox)
				.HeightOverride(CaptionHeight)
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot()
					.FillWidth(1.0f)
					.VAlign(VAlign_Center)
					.Padding(0.0f, 0.0f, 8.0f, 0.0f)
					[
						SNew(STextBlock)
						.Text(this, &SInventoryIconStudio::GetReferenceCaption)
						.ToolTipText(TAttribute<FText>::Create(TAttribute<FText>::FGetter::CreateSP(this, &SInventoryIconStudio::GetReferenceCaptionTooltip)))
						.Font(CaptionFont)
						.ColorAndOpacity(FSlateColor::UseSubduedForeground())
						.OverflowPolicy(ETextOverflowPolicy::Ellipsis)
					]
					+ SHorizontalBox::Slot()
					.AutoWidth()
					.VAlign(VAlign_Center)
					.Padding(0.0f, 0.0f, 2.0f, 0.0f)
					[
						InventoryEditorUI::MakeFlatButton(
							LOCTEXT("Restore", "Restore"),
							LOCTEXT("RestoreTooltip", "Puts this item's settings back to those it had when you pinned it. Ctrl+Z undoes it."),
							FOnClicked::CreateSP(this, &SInventoryIconStudio::HandleRestoreClicked),
							TAttribute<bool>::Create(TAttribute<bool>::FGetter::CreateSP(this, &SInventoryIconStudio::CanRestore)),
							TAttribute<EVisibility>::Create(TAttribute<EVisibility>::FGetter::CreateLambda([this]()
							{
								const UInventoryItemDefinition* PinnedItem = GetPinnedItem();
								return PinnedItem && PinnedItem == GetItem() ? EVisibility::Visible : EVisibility::Collapsed;
							})))
					]
					+ SHorizontalBox::Slot()
					.AutoWidth()
					.VAlign(VAlign_Center)
					[
						InventoryEditorUI::MakeFlatButton(
							LOCTEXT("Unpin", "Unpin"),
							LOCTEXT("UnpinTooltip", "Goes back to comparing each item with its saved icon."),
							FOnClicked::CreateSP(this, &SInventoryIconStudio::HandleUnpinClicked),
							true,
							TAttribute<EVisibility>::Create(TAttribute<EVisibility>::FGetter::CreateLambda([this]() { return HasPin() ? EVisibility::Visible : EVisibility::Collapsed; })))
					]
				]
			]
			+ SVerticalBox::Slot()
			.FillHeight(1.0f)
			[
				SNew(SOverlay)
				+ SOverlay::Slot()
				[
					SNew(InventoryIconStudio::SIconPreview)
					.Visibility(EVisibility::HitTestInvisible)
					.Brush(this, &SInventoryIconStudio::GetReferenceBrush)
					.BackdropColor(this, &SInventoryIconStudio::GetBackdropColor)
					.Cells(this, &SInventoryIconStudio::GetReferenceCells)
					.FitCells(this, &SInventoryIconStudio::GetFitCells)
				]
				+ SOverlay::Slot()
				.VAlign(VAlign_Center)
				.Padding(16.0f)
				[
					SNew(STextBlock)
					.Text(this, &SInventoryIconStudio::GetReferenceMessage)
					.Font(FCoreStyle::GetDefaultFontStyle(TEXT("Regular"), 10))
					.ColorAndOpacity(FSlateColor::UseSubduedForeground())
					.AutoWrapText(true)
					.Justification(ETextJustify::Center)
					.Visibility(EVisibility::HitTestInvisible)
				]
			]
		]
		+ SHorizontalBox::Slot()
		.AutoWidth()
		[
			SNew(SBox)
			.WidthOverride(12.0f)
			.Visibility_Lambda(CompareVisibility)
		]

		// The item, as Generate Icon would make it, which the mouse and the keys frame.
		+ SHorizontalBox::Slot()
		.FillWidth(1.0f)
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot()
			.AutoHeight()
			[
				SNew(SBox)
				.HeightOverride(CaptionHeight)
				.Visibility_Lambda(CompareVisibility)
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot()
					.FillWidth(1.0f)
					.VAlign(VAlign_Center)
					.Padding(0.0f, 0.0f, 8.0f, 0.0f)
					[
						SNew(STextBlock)
						.Text(this, &SInventoryIconStudio::GetCurrentCaption)
						.ToolTipText(LOCTEXT("CurrentCaptionTooltip", "This item with its settings here, as Generate Icon would make it."))
						.Font(CaptionFont)
						.ColorAndOpacity(FSlateColor::UseSubduedForeground())
						.OverflowPolicy(ETextOverflowPolicy::Ellipsis)
					]
					+ SHorizontalBox::Slot()
					.AutoWidth()
					.VAlign(VAlign_Center)
					[
						InventoryEditorUI::MakeFlatButton(
							LOCTEXT("Pin", "Pin"),
							LOCTEXT("PinTooltip", "Makes this item, with its settings as they are now, the reference on the left. It stays while you show other items, so you can match them to it. Pin again to replace it."),
							FOnClicked::CreateSP(this, &SInventoryIconStudio::HandlePinClicked),
							TAttribute<bool>::Create(TAttribute<bool>::FGetter::CreateSP(this, &SInventoryIconStudio::HasMesh)))
					]
				]
			]
			+ SVerticalBox::Slot()
			.FillHeight(1.0f)
			[
				SNew(SOverlay)
				+ SOverlay::Slot()
				[
					SAssignNew(Preview, InventoryIconStudio::SIconPreview)
					.Brush(this, &SInventoryIconStudio::GetPreviewBrush)
					.BackdropColor(this, &SInventoryIconStudio::GetBackdropColor)
					.IsPicking_Lambda([this]() { return bPickingColor; })
					.Cells(this, &SInventoryIconStudio::GetPreviewCells)
					.FitCells(this, &SInventoryIconStudio::GetFitCells)
					.OnDragStarted(this, &SInventoryIconStudio::HandleDragStarted)
					.OnDragged(this, &SInventoryIconStudio::HandleDragged)
					.OnDragEnded(this, &SInventoryIconStudio::HandleDragEnded)
					.OnZoomed(this, &SInventoryIconStudio::HandleZoomed)
					.OnPicked(this, &SInventoryIconStudio::HandlePicked)
					.OnKeyPressed(this, &SInventoryIconStudio::HandleKeyDown)
					.OnKeyReleased(this, &SInventoryIconStudio::HandleKeyUp)
				]

				// Says what the preview shows while C is held.
				+ SOverlay::Slot()
				.HAlign(HAlign_Left)
				.VAlign(VAlign_Top)
				.Padding(8.0f)
				[
					SNew(STextBlock)
					.Text(this, &SInventoryIconStudio::GetReferenceLabel)
					.Font(FCoreStyle::GetDefaultFontStyle(TEXT("Bold"), 10))
					.Visibility_Lambda([this]() { return bComparing && GetReferenceBrush() ? EVisibility::HitTestInvisible : EVisibility::Collapsed; })
				]
			]
		];
}

TSharedRef<SWidget> SInventoryIconStudio::MakeSettingsColumn()
{
	return SNew(SBorder)
		.BorderImage(InventoryEditorUI::WhiteBrush())
		.BorderBackgroundColor(FStyleColors::Panel)
		.Padding(0.0f)
		.Clipping(EWidgetClipping::ClipToBounds)
		[
			SNew(SVerticalBox)

			// One tab for each reach: this item's icon, every icon of the style, every generated icon.
			+ SVerticalBox::Slot()
			.AutoHeight()
			[
				SNew(SBorder)
				.BorderImage(InventoryEditorUI::WhiteBrush())
				.BorderBackgroundColor(FStyleColors::Header)
				.Padding(FMargin(8.0f, 6.0f, 8.0f, 0.0f))
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot()
					.AutoWidth()
					.Padding(0.0f, 0.0f, 2.0f, 0.0f)
					[
						MakeSettingsTab(ETab::Item, LOCTEXT("ItemTab", "This Item"),
							LOCTEXT("ItemTabTooltip", "This item's icon alone: its framing, its style, its saturation and the colors it keeps. The studio keeps these until the editor closes, and Generate Icon writes them to the icon."),
							FSlateColor(InventoryEditorUI::Blue()))
					]
					+ SHorizontalBox::Slot()
					.AutoWidth()
					.Padding(0.0f, 0.0f, 2.0f, 0.0f)
					[
						MakeSettingsTab(ETab::Style, TAttribute<FText>::Create(TAttribute<FText>::FGetter::CreateSP(this, &SInventoryIconStudio::GetStyleTabLabel)),
							LOCTEXT("StyleTabTooltip", "The style asset itself, which every icon that uses it shares. A change here is a change to the asset: * on the tab means it isn't saved yet, and Save saves it."),
							FSlateColor(InventoryEditorUI::Amber()))
					]
					+ SHorizontalBox::Slot()
					.AutoWidth()
					[
						MakeSettingsTab(ETab::Project, LOCTEXT("ProjectTab", "Project"),
							LOCTEXT("ProjectTabTooltip", "The project's icon settings, which every generated icon shares. They're saved to Config/DefaultEditor.ini as you edit."),
							FSlateColor(InventoryEditorUI::Purple()))
					]
				]
			]
			+ SVerticalBox::Slot()
			.FillHeight(1.0f)
			[
				SNew(SWidgetSwitcher)
				.WidgetIndex_Lambda([this]() { return static_cast<int32>(Tab); })
				+ SWidgetSwitcher::Slot()
				[
					MakeItemPanel()
				]
				+ SWidgetSwitcher::Slot()
				[
					MakeStylePanel()
				]
				+ SWidgetSwitcher::Slot()
				[
					MakeProjectPanel()
				]
			]
		];
}

TSharedRef<SWidget> SInventoryIconStudio::MakeItemPanel()
{
	return SNew(SVerticalBox)
		+ SVerticalBox::Slot()
		.AutoHeight()
		.Padding(12.0f, 10.0f, 12.0f, 0.0f)
		[
			SNew(STextBlock)
			.Text(this, &SInventoryIconStudio::GetItemReachText)
			.Font(FCoreStyle::GetDefaultFontStyle(TEXT("Regular"), 9))
			.ColorAndOpacity(FSlateColor::UseSubduedForeground())
			.AutoWrapText(true)
		]
		+ SVerticalBox::Slot()
		.AutoHeight()
		.Padding(8.0f, 6.0f, 8.0f, 6.0f)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot()
			.AutoWidth()
			.Padding(0.0f, 0.0f, 2.0f, 0.0f)
			[
				InventoryEditorUI::MakeFlatButton(
					LOCTEXT("ResetFraming", "Reset Framing"),
					LOCTEXT("ResetFramingTooltip", "Puts the mesh back the way a new icon frames it: turned by the style's Default Rotation, fitted and centered. Changes this item only. F does too, once the preview has been clicked."),
					FOnClicked::CreateSP(this, &SInventoryIconStudio::HandleResetFramingClicked),
					TAttribute<bool>::Create(TAttribute<bool>::FGetter::CreateSP(this, &SInventoryIconStudio::HasMesh)))
			]
			+ SHorizontalBox::Slot()
			.AutoWidth()
			.Padding(0.0f, 0.0f, 2.0f, 0.0f)
			[
				InventoryEditorUI::MakeFlatButton(
					LOCTEXT("Rotate", "Rotate 90\u00B0"),
					LOCTEXT("RotateTooltip", "Turns the mesh a quarter of the way round in the picture, to stand a long item up or lay it down. Changes this item only. R does too, once the preview has been clicked."),
					FOnClicked::CreateSP(this, &SInventoryIconStudio::HandleRotateClicked),
					TAttribute<bool>::Create(TAttribute<bool>::FGetter::CreateSP(this, &SInventoryIconStudio::HasMesh)))
			]
			+ SHorizontalBox::Slot()
			.AutoWidth()
			[
				InventoryEditorUI::MakeFlatButton(
					TAttribute<FText>::Create(TAttribute<FText>::FGetter::CreateLambda([this]()
					{
						return bPickingColor ? LOCTEXT("CancelPick", "Cancel Pick") : LOCTEXT("PickColor", "Pick Kept Color");
					})),
					LOCTEXT("PickColorTooltip", "Then click a color on the mesh, such as a colored label: this item's icon keeps that color while the style, or this item's Saturation, takes the color out of the rest. It's added to Kept Colors below. The preview shows the mesh's own colors until you click."),
					FOnClicked::CreateSP(this, &SInventoryIconStudio::HandlePickColorClicked),
					TAttribute<bool>::Create(TAttribute<bool>::FGetter::CreateSP(this, &SInventoryIconStudio::HasMesh)))
			]
		]
		+ SVerticalBox::Slot()
		.FillHeight(1.0f)
		[
			ItemDetails.ToSharedRef()
		];
}

TSharedRef<SWidget> SInventoryIconStudio::MakeStylePanel()
{
	return SNew(SVerticalBox)

		// Which style, and how far it reaches.
		+ SVerticalBox::Slot()
		.AutoHeight()
		.Padding(12.0f, 10.0f, 12.0f, 0.0f)
		[
			SNew(STextBlock)
			.Text(this, &SInventoryIconStudio::GetStyleNameText)
			.Font(FCoreStyle::GetDefaultFontStyle(TEXT("Bold"), 11))
			.OverflowPolicy(ETextOverflowPolicy::Ellipsis)
		]
		+ SVerticalBox::Slot()
		.AutoHeight()
		.Padding(12.0f, 2.0f, 12.0f, 0.0f)
		[
			SNew(STextBlock)
			.Text(this, &SInventoryIconStudio::GetStyleUseText)
			.Font(FCoreStyle::GetDefaultFontStyle(TEXT("Regular"), 9))
			.ColorAndOpacity(FSlateColor::UseSubduedForeground())
			.OverflowPolicy(ETextOverflowPolicy::Ellipsis)
			.Visibility_Lambda([this]() { return HasStyleAsset() ? EVisibility::HitTestInvisible : EVisibility::Collapsed; })
		]
		+ SVerticalBox::Slot()
		.AutoHeight()
		.Padding(12.0f, 4.0f, 12.0f, 0.0f)
		[
			SNew(STextBlock)
			.Text(this, &SInventoryIconStudio::GetStyleReachText)
			.Font(FCoreStyle::GetDefaultFontStyle(TEXT("Regular"), 9))
			.ColorAndOpacity(FSlateColor::UseSubduedForeground())
			.AutoWrapText(true)
		]
		+ SVerticalBox::Slot()
		.AutoHeight()
		.Padding(8.0f, 6.0f, 8.0f, 6.0f)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot()
			.AutoWidth()
			.Padding(0.0f, 0.0f, 2.0f, 0.0f)
			[
				InventoryEditorUI::MakeFlatButton(
					LOCTEXT("CreateStyle", "Create Icon Style..."),
					LOCTEXT("CreateStyleTooltip", "Makes an Icon Style asset where you choose, and makes it the project's Default Icon Style, so every icon without a style of its own uses it. It starts out looking like the built-in look."),
					FOnClicked::CreateSP(this, &SInventoryIconStudio::HandleCreateStyleClicked),
					true,
					TAttribute<EVisibility>::Create(TAttribute<EVisibility>::FGetter::CreateLambda([this]() { return HasStyleAsset() ? EVisibility::Collapsed : EVisibility::Visible; })))
			]
			+ SHorizontalBox::Slot()
			.AutoWidth()
			.Padding(0.0f, 0.0f, 2.0f, 0.0f)
			[
				InventoryEditorUI::MakeFlatButton(
					LOCTEXT("UpdateIcons", "Update Icons"),
					LOCTEXT("UpdateIconsTooltip", "Generates again every icon in the project that uses this style, each with its own saved framing, so they all show the style as it is now. Hand-made icons are left alone. Not while the game is playing in the editor."),
					FOnClicked::CreateSP(this, &SInventoryIconStudio::HandleUpdateStyleIconsClicked),
					TAttribute<bool>::Create(TAttribute<bool>::FGetter::CreateStatic(&InventoryIconStudio::IsNotPlaying)))
			]
			+ SHorizontalBox::Slot()
			.AutoWidth()
			[
				InventoryEditorUI::MakeFlatButton(
					LOCTEXT("BrowseStyle", "Browse"),
					LOCTEXT("BrowseStyleTooltip", "Shows the style in the Content Browser."),
					FOnClicked::CreateSP(this, &SInventoryIconStudio::HandleBrowseStyleClicked),
					true,
					TAttribute<EVisibility>::Create(TAttribute<EVisibility>::FGetter::CreateLambda([this]() { return HasStyleAsset() ? EVisibility::Visible : EVisibility::Collapsed; })))
			]
		]
		+ SVerticalBox::Slot()
		.FillHeight(1.0f)
		[
			StyleDetails.ToSharedRef()
		];
}

TSharedRef<SWidget> SInventoryIconStudio::MakeProjectPanel()
{
	return SNew(SVerticalBox)
		+ SVerticalBox::Slot()
		.AutoHeight()
		.Padding(12.0f, 10.0f, 12.0f, 0.0f)
		[
			SNew(STextBlock)
			.Text(LOCTEXT("ProjectReach", "Changes every generated icon, once they're generated again. Saved to Config/DefaultEditor.ini as you edit."))
			.Font(FCoreStyle::GetDefaultFontStyle(TEXT("Regular"), 9))
			.ColorAndOpacity(FSlateColor::UseSubduedForeground())
			.AutoWrapText(true)
		]
		+ SVerticalBox::Slot()
		.AutoHeight()
		.HAlign(HAlign_Left)
		.Padding(8.0f, 6.0f, 8.0f, 6.0f)
		[
			InventoryEditorUI::MakeFlatButton(
				LOCTEXT("AllSettings", "All Settings..."),
				LOCTEXT("AllSettingsTooltip", "Opens Project Settings > Plugins > Modular Inventory, which also has where icons are saved and how assets are named."),
				FOnClicked::CreateLambda([]()
				{
					UInventoryEditorSettings::Open();
					return FReply::Handled();
				}))
		]
		+ SVerticalBox::Slot()
		.FillHeight(1.0f)
		[
			ProjectDetails.ToSharedRef()
		];
}

TSharedRef<SWidget> SInventoryIconStudio::MakeViewTab(EView Choice, const FText& Label, const FText& Tooltip)
{
	return InventoryEditorUI::MakeTab(Label, Tooltip, FStyleColors::AccentBlue,
		TAttribute<bool>::Create(TAttribute<bool>::FGetter::CreateSP(this, &SInventoryIconStudio::IsView, Choice)),
		FOnClicked::CreateSP(this, &SInventoryIconStudio::HandleViewClicked, Choice));
}

TSharedRef<SWidget> SInventoryIconStudio::MakeSettingsTab(ETab Choice, const TAttribute<FText>& Label, const FText& Tooltip, const FSlateColor& Color)
{
	return InventoryEditorUI::MakeTab(Label, Tooltip, Color,
		TAttribute<bool>::Create(TAttribute<bool>::FGetter::CreateSP(this, &SInventoryIconStudio::IsTab, Choice)),
		FOnClicked::CreateSP(this, &SInventoryIconStudio::HandleTabClicked, Choice));
}

TSharedRef<SWidget> SInventoryIconStudio::MakeBackdropSwatch(EBackdrop Choice, const FText& Tooltip)
{
	// The chosen swatch has a ring in the accent color, with a dark gap between the ring and the swatch.
	return SNew(SButton)
		.ButtonStyle(&InventoryEditorUI::FlatButtonStyle())
		.ContentPadding(FMargin(2.0f))
		.ToolTipText(Tooltip)
		.OnClicked(this, &SInventoryIconStudio::HandleBackdropClicked, Choice)
		[
			SNew(SBorder)
			.BorderImage_Lambda([this, Choice]() { return Backdrop == Choice ? InventoryEditorUI::RoundedBrush() : InventoryEditorUI::NoBrush(); })
			.BorderBackgroundColor(FStyleColors::AccentBlue)
			.Padding(2.0f)
			[
				SNew(SBorder)
				.BorderImage(InventoryEditorUI::RoundedBrush())
				.BorderBackgroundColor(FStyleColors::Recessed)
				.Padding(1.0f)
				[
					SNew(SBox)
					.WidthOverride(14.0f)
					.HeightOverride(14.0f)
					[
						SNew(SBorder)
						.BorderImage(InventoryEditorUI::RoundedBrush())
						.BorderBackgroundColor(FSlateColor(GetBackdropColorFor(Choice)))
					]
				]
			]
		];
}

// The list
void SInventoryIconStudio::RefreshList()
{
	IAssetRegistry& AssetRegistry = IAssetRegistry::GetChecked();
	bFindingItems = AssetRegistry.IsLoadingAssets();

	TArray<FAssetData> Assets;
	AssetRegistry.GetAssetsByClass(UInventoryItemDefinition::StaticClass()->GetClassPathName(), Assets, true);

	// An item that was renamed is the same object under another path: the item shown, and the opened items, follow it there.
	if (UInventoryItemDefinition* Item = GetItem())
	{
		ShownPath = FSoftObjectPath(Item);
	}
	for (const TSharedRef<FListItem>& Row : AllItems)
	{
		UInventoryItemDefinition* Item = Row->Item.Get();
		if (Item && OpenedPaths.Contains(Row->Path))
		{
			const FSoftObjectPath Current(Item);
			if (Current != Row->Path)
			{
				OpenedPaths.Remove(Row->Path);
				OpenedPaths.Add(Current);
			}
		}
	}

	// Rows already made are kept, with what's loaded for them. Paths are unique, so the same number of rows and no new one is the same list.
	TMap<FSoftObjectPath, TSharedRef<FListItem>> Existing;
	for (const TSharedRef<FListItem>& Row : AllItems)
	{
		Existing.Add(Row->Path, Row);
	}

	bool bChanged = Assets.Num() != AllItems.Num();
	TArray<TSharedRef<FListItem>> Rows;
	Rows.Reserve(Assets.Num());
	for (const FAssetData& Asset : Assets)
	{
		const FSoftObjectPath Path(Asset.GetObjectPathString());
		if (const TSharedRef<FListItem>* Found = Existing.Find(Path))
		{
			Rows.Add(*Found);
			continue;
		}

		bChanged = true;
		const TSharedRef<FListItem> Row = MakeShared<FListItem>();
		Row->Path = Path;
		Row->Name = Asset.AssetName.ToString();
		Row->PackageName = Asset.PackageName.ToString();
		Rows.Add(Row);
	}
	if (!bChanged)
	{
		return;
	}

	Rows.Sort([](const TSharedRef<FListItem>& A, const TSharedRef<FListItem>& B)
	{
		return InventoryIconStudio::IsBefore(A->Name, A->Path.ToString(), B->Name, B->Path.ToString());
	});
	AllItems = MoveTemp(Rows);

	BuildRows();
	RebuildList();
	LoadListItems();
	NextListStatesTime = 0.0;
	ShowRememberedItem();
}

EActiveTimerReturnType SInventoryIconStudio::HandleListTimer(double InCurrentTime, float InDeltaTime)
{
	RefreshList();
	return EActiveTimerReturnType::Continue;
}

void SInventoryIconStudio::BuildRows()
{
	RowWidgets.Reset();

	// Every row is made once, and shown or collapsed as the search changes, so searching doesn't make them again.
	const TSharedRef<SVerticalBox> Rows = SNew(SVerticalBox);
	for (const TSharedRef<FListItem>& Row : AllItems)
	{
		const TSharedRef<SWidget> RowWidget = MakeListRow(Row);
		RowWidgets.Add(Row->Path, RowWidget);
		Rows->AddSlot()
			.AutoHeight()
			.Padding(0.0f, 1.0f)
			[
				SNew(SBox)
				.Visibility_Lambda([Row]() { return Row->bListed ? EVisibility::Visible : EVisibility::Collapsed; })
				[
					RowWidget
				]
			];
	}
	ListArea->SetContent(Rows);
}

void SInventoryIconStudio::RebuildList()
{
	TArray<FString> Names;
	TArray<bool> Allowed;
	Names.Reserve(AllItems.Num());
	for (const TSharedRef<FListItem>& Row : AllItems)
	{
		Names.Add(Row->Name);
		Row->bListed = false;

		// Every item is allowed while the studio wasn't opened on several.
		if (!OpenedPaths.IsEmpty())
		{
			Allowed.Add(OpenedPaths.Contains(Row->Path));
		}
	}

	ShownItems.Reset();
	for (const int32 Index : InventoryIconStudio::FilterNames(Names, SearchWords, Allowed))
	{
		AllItems[Index]->bListed = true;
		ShownItems.Add(AllItems[Index]);
	}
}

void SInventoryIconStudio::LoadListItems()
{
	TArray<TSharedRef<FListItem>> Batch;
	TArray<FSoftObjectPath> Paths;
	for (const TSharedRef<FListItem>& Row : AllItems)
	{
		if (!Row->bItemRequested)
		{
			Row->bItemRequested = true;
			Batch.Add(Row);
			Paths.Add(Row->Path);
		}
	}
	if (Batch.IsEmpty())
	{
		return;
	}

	const TWeakPtr<SInventoryIconStudio> WeakStudio = SharedThis(this);
	LoadHandles.Add(InventoryIconStudio::LoadInBackground(Paths, [WeakStudio, Batch]()
	{
		if (const TSharedPtr<SInventoryIconStudio> Studio = WeakStudio.Pin())
		{
			Studio->HandleItemsLoaded(Batch);
		}
	}));
}

void SInventoryIconStudio::LoadListIcons()
{
	TArray<TSharedRef<FListItem>> Batch;
	TArray<FSoftObjectPath> Icons;
	for (const TSharedRef<FListItem>& Row : AllItems)
	{
		const UInventoryItemDefinition* Item = Row->Item.Get();
		const UInventoryItemCosmetics* Cosmetics = Item ? Item->Cosmetics.Get() : nullptr;
		if (!Cosmetics)
		{
			continue;
		}

		// Asked for again once the item's icon is another texture, such as the one Generate Icon made for an item that had none.
		const FSoftObjectPath Icon = Cosmetics->Icon.ToSoftObjectPath();
		if (Icon == Row->RequestedIcon)
		{
			continue;
		}
		Row->RequestedIcon = Icon;
		Row->bIconLoaded = Icon.IsNull() || Cosmetics->Icon.Get() != nullptr;
		if (!Row->bIconLoaded)
		{
			Batch.Add(Row);
			Icons.Add(Icon);
		}
	}
	if (Batch.IsEmpty())
	{
		return;
	}

	const TWeakPtr<SInventoryIconStudio> WeakStudio = SharedThis(this);
	LoadHandles.Add(InventoryIconStudio::LoadInBackground(Icons, [WeakStudio, Batch, Icons]()
	{
		if (const TSharedPtr<SInventoryIconStudio> Studio = WeakStudio.Pin())
		{
			Studio->HandleIconsLoaded(Batch, Icons);
		}
	}));
}

void SInventoryIconStudio::HandleItemsLoaded(const TArray<TSharedRef<FListItem>>& Rows)
{
	for (const TSharedRef<FListItem>& Row : Rows)
	{
		Row->bItemLoaded = true;
		if (!Row->Item.IsValid())
		{
			Row->Item = Cast<UInventoryItemDefinition>(Row->Path.ResolveObject());
		}
	}
	LoadListIcons();
	NextListStatesTime = 0.0;
}

void SInventoryIconStudio::HandleIconsLoaded(const TArray<TSharedRef<FListItem>>& Rows, const TArray<FSoftObjectPath>& Icons)
{
	for (int32 Index = 0; Index < Rows.Num() && Index < Icons.Num(); ++Index)
	{
		// Unless the item has had another icon asked for since.
		if (Rows[Index]->RequestedIcon == Icons[Index])
		{
			Rows[Index]->bIconLoaded = true;
		}
	}
	NextListStatesTime = 0.0;
}

void SInventoryIconStudio::RefreshListStates()
{
	// What has loaded no longer needs its handle: the editor keeps loaded assets, and a handle kept would have the editor ask for a
	// Force Delete to delete the item.
	LoadHandles.RemoveAll([](const TSharedPtr<FStreamableHandle>& Handle) { return !Handle.IsValid() || !Handle->IsLoadingInProgress(); });
	LoadListIcons();

	ChangedCount = 0;
	StyleUses.Reset();
	bListStatesKnown = !bFindingItems;
	for (const TSharedRef<FListItem>& Row : AllItems)
	{
		RefreshListState(*Row);
		if (Row->State == InventoryIconStudio::EItemState::Changed)
		{
			++ChangedCount;
		}
		if (Row->State == InventoryIconStudio::EItemState::Unknown)
		{
			bListStatesKnown = false;
		}
		if (!Row->IconStyle.IsNull())
		{
			++StyleUses.FindOrAdd(Row->IconStyle);
		}
	}
}

void SInventoryIconStudio::RefreshListState(FListItem& Row) const
{
	Row.IconStyle.Reset();
	const UInventoryItemDefinition* Item = Row.Item.Get();
	if (!Item)
	{
		Row.Icon = InventoryIconStudio::EIconKind::Unknown;
		Row.State = Row.bItemLoaded ? InventoryIconStudio::EItemState::Gone : InventoryIconStudio::EItemState::Unknown;
		return;
	}

	const UInventoryItemCosmetics* Cosmetics = Item->Cosmetics.Get();
	const bool bIconLoaded = Row.bIconLoaded && Cosmetics && Cosmetics->Icon.ToSoftObjectPath() == Row.RequestedIcon;
	const InventoryIconStudio::FItemFacts Facts = MakeFacts(Item, bIconLoaded);
	Row.Icon = Facts.Icon;

	// The item shown has its state worked out every frame, so its row and the footer never disagree.
	Row.State = Item == GetItem() ? ShownState : InventoryIconStudio::GetItemState(Facts);

	if (Facts.Icon == InventoryIconStudio::EIconKind::Generated)
	{
		// The style its generated icon uses: its own, else the project's default.
		const UInventoryIconRecipe* Saved = InventoryIcons::FindRecipe(Cosmetics->Icon.Get());
		const FSoftObjectPath Own = Saved ? Saved->Look.Style.ToSoftObjectPath() : FSoftObjectPath();
		Row.IconStyle = Own.IsNull() ? GetDefault<UInventoryEditorSettings>()->DefaultIconStyle.ToSoftObjectPath() : Own;
	}
}

TSharedPtr<SInventoryIconStudio::FListItem> SInventoryIconStudio::FindListItem(const FSoftObjectPath& Path) const
{
	const TSharedRef<FListItem>* Found = AllItems.FindByPredicate([&Path](const TSharedRef<FListItem>& Row) { return Row->Path == Path; });
	return Found ? TSharedPtr<FListItem>(*Found) : TSharedPtr<FListItem>();
}

int32 SInventoryIconStudio::FindShownIndex() const
{
	return ShownItems.IndexOfByPredicate([this](const TSharedRef<FListItem>& Row) { return IsShownListItem(Row); });
}

void SInventoryIconStudio::StepThroughList(int32 Delta, bool bWrap, bool bFocusRow)
{
	const int32 Index = InventoryIconStudio::StepIndex(FindShownIndex(), ShownItems.Num(), Delta, bWrap);
	if (Index != INDEX_NONE)
	{
		ShowListRow(Index, bFocusRow);
	}
}

void SInventoryIconStudio::ShowListRow(int32 Index, bool bFocusRow)
{
	if (ShownItems.IsValidIndex(Index))
	{
		ShowListItem(ShownItems[Index]);
		FocusShownRow(bFocusRow);
	}
}

void SInventoryIconStudio::ShowListItem(const TSharedRef<FListItem>& Row)
{
	bItemRequested = true;
	RememberedItem.Reset();

	// Loaded at once when it isn't yet, as it's about to be shown.
	UInventoryItemDefinition* Item = Row->Item.Get();
	if (!Item)
	{
		Item = Cast<UInventoryItemDefinition>(Row->Path.TryLoad());
		Row->Item = Item;
	}
	ShowItem(Item);

	// Said after ShowItem, so a row whose item couldn't be loaded is still the one shown, as no longer existing.
	ShownPath = Row->Path;
}

void SInventoryIconStudio::FocusShownRow(bool bFocus)
{
	const int32 Index = FindShownIndex();
	if (Index == INDEX_NONE || !ListScroll.IsValid())
	{
		return;
	}

	const TSharedRef<SWidget>* RowWidget = RowWidgets.Find(ShownItems[Index]->Path);
	if (!RowWidget)
	{
		return;
	}
	ListScroll->ScrollDescendantIntoView(*RowWidget, false, EDescendantScrollDestination::IntoView, 4.0f);
	if (bFocus)
	{
		FSlateApplication::Get().SetKeyboardFocus(*RowWidget, EFocusCause::SetDirectly);
	}
}

void SInventoryIconStudio::ClearSearch()
{
	SearchText = FText::GetEmpty();
	SearchWords.Reset();
	if (SearchBox.IsValid())
	{
		SearchBox->SetText(FText::GetEmpty());
	}
}

void SInventoryIconStudio::ShowRememberedItem()
{
	// Not before the studio is on screen, so the row can be scrolled to, and never over an item something asked for.
	if (bFirstTick || bItemRequested || RememberedItem.IsNull())
	{
		return;
	}

	const TSharedPtr<FListItem> Row = FindListItem(RememberedItem);
	if (Row.IsValid())
	{
		RememberedItem.Reset();
		ShowListItem(Row.ToSharedRef());
		FocusShownRow(false);
	}
}

FReply SInventoryIconStudio::OnPreviewKeyDown(const FGeometry& MyGeometry, const FKeyEvent& InKeyEvent)
{
	// The list's keys, while a row has the keyboard. They're taken before the row sees them, as a button takes the arrow keys to move
	// the keyboard to the widget beside it.
	bool bInList = false;
	for (const TPair<FSoftObjectPath, TSharedRef<SWidget>>& RowWidget : RowWidgets)
	{
		if (RowWidget.Value->HasKeyboardFocus())
		{
			bInList = true;
			break;
		}
	}
	const bool bModified = InKeyEvent.IsControlDown() || InKeyEvent.IsAltDown() || InKeyEvent.IsCommandDown();
	if (bInList && !bModified && !ShownItems.IsEmpty())
	{
		const FKey Key = InKeyEvent.GetKey();
		int32 Delta = 0;
		if (Key == EKeys::Up)
		{
			Delta = -1;
		}
		else if (Key == EKeys::Down)
		{
			Delta = 1;
		}
		else if (Key == EKeys::PageUp)
		{
			Delta = -InventoryIconStudio::ListPageRows;
		}
		else if (Key == EKeys::PageDown)
		{
			Delta = InventoryIconStudio::ListPageRows;
		}

		if (Delta != 0)
		{
			StepThroughList(Delta, false, true);
			return FReply::Handled();
		}
		if (Key == EKeys::Home)
		{
			ShowListRow(0, true);
			return FReply::Handled();
		}
		if (Key == EKeys::End)
		{
			ShowListRow(ShownItems.Num() - 1, true);
			return FReply::Handled();
		}
	}
	return SCompoundWidget::OnPreviewKeyDown(MyGeometry, InKeyEvent);
}

FReply SInventoryIconStudio::OnKeyDown(const FGeometry& MyGeometry, const FKeyEvent& InKeyEvent)
{
	// Save, from wherever the keyboard is in the studio, unless what has it used the key. Taken even with nothing to save, so the
	// editor's own Ctrl+S doesn't save something else.
	if (InKeyEvent.GetKey() == EKeys::S && InKeyEvent.IsControlDown() && !InKeyEvent.IsAltDown() && !InKeyEvent.IsShiftDown())
	{
		return HandleSaveClicked();
	}
	return SCompoundWidget::OnKeyDown(MyGeometry, InKeyEvent);
}

// The item shown
void SInventoryIconStudio::OpenOn(TConstArrayView<UInventoryItemDefinition*> Items)
{
	TArray<UInventoryItemDefinition*> Unique;
	for (UInventoryItemDefinition* Item : Items)
	{
		if (Item)
		{
			Unique.AddUnique(Item);
		}
	}
	if (Unique.IsEmpty())
	{
		// Opened from the menu: it goes on showing what it shows, or what it showed last.
		return;
	}

	bItemRequested = true;
	RememberedItem.Reset();

	// With several, only they are listed until that's cleared. With one, it's shown among every item.
	OpenedPaths.Reset();
	if (Unique.Num() > 1)
	{
		for (UInventoryItemDefinition* Item : Unique)
		{
			OpenedPaths.Add(FSoftObjectPath(Item));
		}
	}

	// The search is cleared, so the items asked for are listed, and an item made since the list last looked is in it.
	ClearSearch();
	RefreshList();
	RebuildList();
	ShowItem(Unique[0]);
	FocusShownRow(false);
}

void SInventoryIconStudio::ShowItem(UInventoryItemDefinition* Item)
{
	// What was being done to the item shown until now is over.
	EndGesture();
	bPickingColor = false;
	bComparing = false;

	const bool bOtherItem = !Item || Item != ShownItem.Get();
	ShownItem = Item;
	ShownKey = FObjectKey(Item);
	if (Item)
	{
		ShownPath = FSoftObjectPath(Item);
	}

	if (bOtherItem)
	{
		ItemDetails->SetObject(Item ? FindOrMakeRecipe(*Item) : nullptr);

		// Nothing of the item shown before stays on screen while this one's preview is made.
		PreviewPixels.Reset();
		PreviewBrush.SetResourceObject(nullptr);
		PreviewItem.Reset();
		bInventoryIconChanged = true;
	}

	RefreshItemAssets();
	RefreshStyle();
	RememberState();
}

UInventoryItemDefinition* SInventoryIconStudio::GetItem() const
{
	return ShownItem.Get();
}

UInventoryIconRecipe* SInventoryIconStudio::GetRecipe() const
{
	if (!GetItem())
	{
		return nullptr;
	}
	const TStrongObjectPtr<UInventoryIconRecipe>* Recipe = Recipes.Find(ShownKey);
	return Recipe ? Recipe->Get() : nullptr;
}

UInventoryIconRecipe* SInventoryIconStudio::FindOrMakeRecipe(UInventoryItemDefinition& Item)
{
	const FObjectKey Key(&Item);
	if (const TStrongObjectPtr<UInventoryIconRecipe>* Existing = Recipes.Find(Key))
	{
		if (Existing->IsValid())
		{
			return Existing->Get();
		}
	}

	// Transactional, so that changes to it can be undone.
	UInventoryIconRecipe* Recipe = NewObject<UInventoryIconRecipe>(GetTransientPackage(), NAME_None, RF_Transient | RF_Transactional);
	if (const InventoryIconStudio::FDraft* Draft = InventoryIconStudio::Drafts.Find(Key))
	{
		// What was being edited for the item before the studio was closed, or opened on other items.
		Recipe->Framing = Draft->Framing;
		Recipe->Look = Draft->Look;
	}
	else
	{
		InventoryIconStudio::FDraft& NewDraft = InventoryIconStudio::Drafts.Add(Key);
		NewDraft.Framing = InventoryIcons::GetFraming(Item);
		NewDraft.Look = InventoryIcons::GetItemLook(Item);
		NewDraft.StartFraming = NewDraft.Framing;
		NewDraft.StartLook = NewDraft.Look;
		Recipe->Framing = NewDraft.Framing;
		Recipe->Look = NewDraft.Look;
	}

	Recipes.Add(Key, TStrongObjectPtr<UInventoryIconRecipe>(Recipe));
	return Recipe;
}

void SInventoryIconStudio::SyncDrafts() const
{
	for (const TPair<FObjectKey, TStrongObjectPtr<UInventoryIconRecipe>>& Pair : Recipes)
	{
		const UInventoryIconRecipe* Recipe = Pair.Value.Get();
		if (!Recipe)
		{
			continue;
		}

		InventoryIconStudio::FDraft* Draft = InventoryIconStudio::Drafts.Find(Pair.Key);
		if (!Draft)
		{
			// Only when the session's settings were cleared while the studio was open: it starts again from what it has.
			Draft = &InventoryIconStudio::Drafts.Add(Pair.Key);
			Draft->StartFraming = Recipe->Framing;
			Draft->StartLook = Recipe->Look;
		}

		// Compared first, as copying the look copies its kept colors.
		if (!(Draft->Framing == Recipe->Framing))
		{
			Draft->Framing = Recipe->Framing;
		}
		if (!(Draft->Look == Recipe->Look))
		{
			Draft->Look = Recipe->Look;
		}
	}
}

void SInventoryIconStudio::RefreshItemAssets()
{
	// Asked for once a tick rather than by everything that draws, as looking for an asset that's missing is slow.
	const UInventoryItemDefinition* Item = GetItem();
	ItemMesh = Item && GetRecipe() ? InventoryIcons::LoadWorldMesh(*Item) : nullptr;
	ItemIcon = Item ? InventoryIcons::LoadIcon(*Item) : nullptr;
}

const UInventoryIconRecipe* SInventoryIconStudio::FindSavedRecipe() const
{
	return InventoryIcons::FindRecipe(ItemIcon.Get());
}

InventoryIconStudio::FItemFacts SInventoryIconStudio::MakeFacts(const UInventoryItemDefinition* Item, bool bIconLoaded) const
{
	InventoryIconStudio::FItemFacts Facts;
	Facts.bExists = Item != nullptr;
	if (!Item)
	{
		return Facts;
	}

	const UInventoryItemCosmetics* Cosmetics = Item->Cosmetics.Get();
	Facts.bHasMesh = Cosmetics && !Cosmetics->WorldMesh.IsNull();

	// Only an icon that's loaded is asked what it is, so working out the state never waits for one to load.
	const UInventoryIconRecipe* Saved = nullptr;
	if (!Cosmetics || Cosmetics->Icon.IsNull())
	{
		Facts.Icon = InventoryIconStudio::EIconKind::None;
	}
	else if (UTexture2D* Icon = Cosmetics->Icon.Get())
	{
		Saved = InventoryIcons::FindRecipe(Icon);
		Facts.Icon = Saved ? InventoryIconStudio::EIconKind::Generated : InventoryIconStudio::EIconKind::HandMade;
	}
	else
	{
		// Loading it has finished and there's still no texture, such as one that was deleted: the item has no icon to show.
		Facts.Icon = bIconLoaded ? InventoryIconStudio::EIconKind::None : InventoryIconStudio::EIconKind::Unknown;
	}

	if (const InventoryIconStudio::FDraft* Draft = InventoryIconStudio::Drafts.Find(FObjectKey(Item)))
	{
		Facts.bHasDraft = true;
		Facts.bMatchesSaved = Saved && Draft->Framing == Saved->Framing && Draft->Look == Saved->Look;
		Facts.bMatchesStart = Draft->Framing == Draft->StartFraming && Draft->Look == Draft->StartLook;
	}
	return Facts;
}

// Style
void SInventoryIconStudio::RefreshStyle()
{
	const UInventoryIconRecipe* Recipe = GetRecipe();
	const UInventoryEditorSettings* Settings = GetDefault<UInventoryEditorSettings>();
	const FSoftObjectPath ItemPath = Recipe ? Recipe->Look.Style.ToSoftObjectPath() : FSoftObjectPath();
	const FSoftObjectPath ProjectPath = Settings->DefaultIconStyle.ToSoftObjectPath();

	// The style that's loaded already, which costs nothing to ask for. It differs from the one in use when that one has gone, such as
	// deleted, and when one that was missing has turned up.
	UInventoryIconStyle* Loaded = Recipe ? Recipe->Look.Style.Get() : nullptr;
	if (!Loaded)
	{
		Loaded = Settings->DefaultIconStyle.Get();
	}

	// Looked for only when something says the answer has changed, as loading a style that's missing is slow, every frame.
	const bool bLost = bHadStyle && !Style.IsValid();
	if (bStyleFound && ItemPath == StyleItemPath && ProjectPath == StyleProjectPath && Loaded == Style.Get() && !bLost)
	{
		return;
	}

	bStyleFound = true;
	StyleItemPath = ItemPath;
	StyleProjectPath = ProjectPath;
	Style = InventoryIcons::FindStyle(Recipe ? Recipe->Look : FInventoryIconItemLook());
	bHadStyle = Style.IsValid();

	// The built-in look is shown as the values every style starts with.
	UInventoryIconStyle* Shown = Style.IsValid() ? Style.Get() : GetMutableDefault<UInventoryIconStyle>();
	StyleDetails->SetObject(Shown);
}

const UInventoryIconStyle& SInventoryIconStudio::GetStyle() const
{
	return InventoryIcons::GetStyleOrBuiltIn(Style.Get());
}

// Preview
void SInventoryIconStudio::Tick(const FGeometry& AllottedGeometry, const double InCurrentTime, const float InDeltaTime)
{
	SCompoundWidget::Tick(AllottedGeometry, InCurrentTime, InDeltaTime);

	// The item it showed when it was last open, once it's on screen, unless something has asked for another.
	if (bFirstTick)
	{
		bFirstTick = false;
		ShowRememberedItem();
	}

	// A run of the wheel is over once the wheel has been still for a moment, or the mouse has left the preview for something else to edit.
	if (Gesture == EGesture::Zoom && (InCurrentTime >= ZoomEndTime || !(Preview.IsValid() && Preview->IsHovered())))
	{
		EndGesture();
	}

	// A drag that lost the mouse without its button coming up over the preview, such as to another window, is over all the same.
	if (Gesture == EGesture::Drag && !(Preview.IsValid() && Preview->HasMouseCapture()))
	{
		EndGesture();
	}

	if (bFocusPreview)
	{
		bFocusPreview = false;
		if (View == EView::Icon && Preview.IsValid())
		{
			FSlateApplication::Get().SetKeyboardFocus(Preview, EFocusCause::SetDirectly);
		}
	}
	if (bComparing && !(Preview.IsValid() && Preview->HasKeyboardFocus()))
	{
		bComparing = false;
	}

	// Kept for the editor session as they change, so neither closing the studio nor showing another item loses them.
	SyncDrafts();
	RefreshStyle();
	RefreshItemAssets();

	// The state of the item shown, every frame, for the footer and its row in the list.
	UInventoryItemDefinition* Definition = GetItem();
	if (Definition)
	{
		InventoryIconStudio::FItemFacts Facts = MakeFacts(Definition, true);

		// A World Mesh that's set but can't be loaded is no mesh to render.
		Facts.bHasMesh = HasMesh();
		ShownState = InventoryIconStudio::GetItemState(Facts);
	}
	else
	{
		ShownState = ShownPath.IsNull() ? InventoryIconStudio::EItemState::Unknown : InventoryIconStudio::EItemState::Gone;
	}

	if (InCurrentTime >= NextListStatesTime)
	{
		NextListStatesTime = InCurrentTime + InventoryIconStudio::ListStatesPeriod;
		RefreshListStates();
	}

	const UInventoryIconRecipe* Recipe = GetRecipe();
	UStaticMesh* Mesh = ItemMesh.Get();
	const FIntPoint Size = Definition ? InventoryIcons::GetIconSize(*Definition) : FIntPoint::ZeroValue;
	const uint32 Seed = Definition ? InventoryIcons::MakeSeed(*Definition) : 0u;
	const UInventoryIconStyle& CurrentStyle = GetStyle();

	// While picking, the mesh's own colors; while it's dragged, a quicker picture.
	EInventoryIconRender Mode = EInventoryIconRender::Final;
	if (bPickingColor)
	{
		Mode = EInventoryIconRender::Unstyled;
	}
	else if (Gesture == EGesture::Drag)
	{
		Mode = EInventoryIconRender::Draft;
	}

	// A mesh that has changed has its pictures taken again once there's one to show. The seed changes when the item is renamed.
	const bool bItemChanged = Definition != PreviewItem.Get() || Mesh != PreviewMesh.Get() || Size != PreviewSize || Seed != PreviewSeed;
	const bool bLookChanged = Recipe && !(Recipe->Framing == PreviewFraming && Recipe->Look == PreviewLook);
	const bool bStyleChanged = &CurrentStyle != PreviewStyle.Get() || CurrentStyle.GetChangeCount() != PreviewStyleChange;
	if (bSettingsChanged || (bMeshChanged && Mesh) || bItemChanged || Mode != PreviewMode || bLookChanged || bStyleChanged)
	{
		// The first pictures of a mesh keep the editor waiting while its shaders compile and its textures stream in, so the preview says
		// what it's preparing for a few frames first, rather than look as if the editor had hung.
		const bool bNewMesh = Mesh && Renderer->GetMesh() != Mesh;
		if (bNewMesh && PreparingMesh.Get() != Mesh)
		{
			PreparingMesh = Mesh;
			PrepareFrames = InventoryIconStudio::PrepareFrameCount;
		}

		if (bNewMesh && PrepareFrames > 0)
		{
			--PrepareFrames;
		}
		else
		{
			PreparingMesh.Reset();
			RenderPreview(Definition, Mesh, Size, Seed, Mode);
		}
	}

	// The saved icon, for comparing. Generating gives the same texture another size when the item's size has changed.
	UTexture2D* SavedIcon = ItemIcon.Get();
	const FIntPoint IconSize = SavedIcon ? FIntPoint(SavedIcon->GetSizeX(), SavedIcon->GetSizeY()) : FIntPoint::ZeroValue;
	if (SavedBrush.GetResourceObject() != SavedIcon || IconSize != SavedSize)
	{
		SavedSize = IconSize;
		SavedBrush.SetResourceObject(SavedIcon);
		SavedBrush.ImageSize = FVector2D(IconSize.X, IconSize.Y);
	}

	// The pinned item's picture, while Compare or C shows it.
	RefreshPinnedPicture();

	if (View == EView::InInventory)
	{
		RefreshInventoryView(Definition);
	}
}

void SInventoryIconStudio::RenderPreview(UInventoryItemDefinition* Definition, UStaticMesh* Mesh, FIntPoint Size, uint32 Seed, EInventoryIconRender Mode)
{
	const UInventoryIconRecipe* Recipe = GetRecipe();
	const UInventoryIconStyle& CurrentStyle = GetStyle();

	PreviewItem = Definition;
	PreviewMesh = Mesh;
	PreviewStyle = &CurrentStyle;
	PreviewStyleChange = CurrentStyle.GetChangeCount();
	PreviewSize = Size;
	PreviewSeed = Seed;
	PreviewFraming = Recipe ? Recipe->Framing : FInventoryIconFraming();
	PreviewLook = Recipe ? Recipe->Look : FInventoryIconItemLook();
	PreviewMode = Mode;
	bSettingsChanged = false;

	// Without a mesh to show, one that has changed stays noted until there is one.
	if (Mesh && (Renderer->GetMesh() != Mesh || bMeshChanged))
	{
		Renderer->SetMesh(Mesh);
		bMeshChanged = false;
	}

	PreviewPixels.Reset();
	if (Mesh && Definition)
	{
		PreviewPixels = Renderer->Render(PreviewFraming, PreviewLook, CurrentStyle, Size, Seed, Mode);
	}
	bInventoryIconChanged = true;

	if (PreviewPixels.IsEmpty())
	{
		PreviewBrush.SetResourceObject(nullptr);
		return;
	}
	InventoryIconStudio::ShowPixels(PreviewTexture, PreviewBrush, Size, PreviewPixels);
}

// In Inventory view
UClass* SInventoryIconStudio::FindGridClass()
{
	const TSoftClassPtr<UInventoryGridWidget>& Wanted = GetDefault<UInventoryEditorSettings>()->InventoryPreviewWidget;
	UClass* Class = Wanted.Get();
	if (!Class && !Wanted.IsNull() && Wanted.ToSoftObjectPath() != MissingGridClass)
	{
		Class = Wanted.LoadSynchronous();
		if (!Class)
		{
			MissingGridClass = Wanted.ToSoftObjectPath();
		}
	}

	// A widget Blueprint that has just been compiled leaves its old class behind, which nothing should be made from.
	const bool bUsable = Class && !Class->HasAnyClassFlags(CLASS_Abstract | CLASS_Deprecated | CLASS_NewerVersionExists);
	return bUsable ? Class : nullptr;
}

UInventoryGridWidget* SInventoryIconStudio::MakeGridWidget(UClass* InGridClass)
{
	// Widgets are made in a world, as the widget designer makes the ones it shows.
	if (!GridScene.IsValid())
	{
		GridScene = MakeUnique<FPreviewScene>(FPreviewScene::ConstructionValues()
			.SetLightBrightness(0.0f)
			.SetCreatePhysicsScene(false)
			.SetTransactional(false));
	}

	// Design time is what has the grid draw its designer preview rather than look for a player's inventory, and keeps it from acting on
	// input. The flags are given again once the widget's tree is made, to reach every widget in it.
	const EWidgetDesignFlags DesignFlags = EWidgetDesignFlags::Designing | EWidgetDesignFlags::ExecutePreConstruct;
	UInventoryGridWidget* Widget = NewObject<UInventoryGridWidget>(GridScene->GetWorld(), InGridClass, NAME_None, RF_Transient);
	Widget->SetDesignerFlags(DesignFlags);
	Widget->Initialize();
	Widget->SetDesignerFlags(DesignFlags);
	return Widget;
}

void SInventoryIconStudio::RefreshInventoryView(UInventoryItemDefinition* Definition)
{
	UClass* WantedClass = FindGridClass();
	const FIntPoint Cells = GetItemCells();

	// While comparing, the reference goes on the grid too, before the item: the item pinned, or else this item again, with its saved icon.
	UInventoryItemDefinition* PinnedItem = GetPinnedItem();
	UInventoryItemDefinition* ReferenceItem = bCompare && Definition ? (PinnedItem ? PinnedItem : Definition) : nullptr;
	const bool bReferencePinned = ReferenceItem && PinnedItem;
	const FIntPoint ReferenceCells = ReferenceItem ? InventoryIcons::GetCells(*ReferenceItem) : FIntPoint::ZeroValue;
	const InventoryIconStudio::FGridLayout Layout = ReferenceItem
		? InventoryIconStudio::MakeCompareGrid(ReferenceCells, Cells)
		: InventoryIconStudio::MakeItemGrid(Cells);

	// Compiling the grid widget's Blueprint replaces every widget made from it, which leaves this one of an old class, or drawn with
	// something other than what's in the view.
	const bool bReplaced = GridWidget.IsValid() && (GridWidget->GetClass() != WantedClass || GridWidget->GetCachedWidget() != GridSlate.Pin());

	// Built again for another item or another shape too, for another reference or none, and for another grid widget.
	const bool bRebuild = !bGridBuilt || bReplaced || WantedClass != GridClass.Get() || Definition != GridItem.Get() || Cells != GridCells
		|| ReferenceItem != GridReferenceItem.Get() || ReferenceCells != GridReferenceCells;
	if (bRebuild)
	{
		GridHost->SetContent(SNullWidget::NullWidget);
		GridWidget.Reset();
		GridSlate.Reset();
		GridClass = WantedClass;
		GridItem = Definition;
		GridCells = Cells;
		GridReferenceItem = ReferenceItem;
		GridReferenceCells = ReferenceCells;
		GridIcon.Reset();
		GridReferenceIcon.Reset();
		bGridBuilt = true;

		GridCellSize = InventoryIconStudio::PlainCellSize;
		if (WantedClass)
		{
			GridWidget.Reset(MakeGridWidget(WantedClass));
			GridCellSize = FMath::Max(GridWidget->GetCellSize(), 1.0f);
		}
	}

	// The item, shrunk here to the size the grid draws it, as the saved icon's own smaller copies are when a widget draws it small. A grid
	// with cells larger than the icon's draws the icon as it is.
	if (bRebuild || bInventoryIconChanged)
	{
		bInventoryIconChanged = false;
		InventoryIconStudio::ShowOnGrid(InventoryTexture, InventoryBrush, PreviewPixels, PreviewSize, Cells, GridCellSize);
	}

	// The reference: the pinned item's picture, shrunk the same way, or else the saved icon as it is, which has smaller copies of its own.
	if (bReferencePinned)
	{
		if (bRebuild || bReferenceIconChanged || !bGridReferencePinned)
		{
			bReferenceIconChanged = false;
			InventoryIconStudio::ShowOnGrid(ReferenceInventoryTexture, ReferenceInventoryBrush, Pinned.Pixels, Pinned.RenderedSize, ReferenceCells, GridCellSize);
		}
	}
	else
	{
		UTexture2D* SavedIcon = ReferenceItem ? ItemIcon.Get() : nullptr;
		if (ReferenceInventoryBrush.GetResourceObject() != SavedIcon)
		{
			ReferenceInventoryBrush.SetResourceObject(SavedIcon);
		}
	}
	bGridReferencePinned = bReferencePinned;

	// The grid widget is told again only when it's to draw another texture, as telling it builds its cells again.
	UTexture2D* Icon = InventoryBrush.GetResourceObject() ? InventoryTexture.Get() : nullptr;
	UTexture2D* ReferenceIcon = Cast<UTexture2D>(ReferenceInventoryBrush.GetResourceObject());
	if (GridWidget.IsValid() && (bRebuild || Icon != GridIcon.Get() || ReferenceIcon != GridReferenceIcon.Get()))
	{
		TArray<FInventoryItemPreview> Items;
		if (ReferenceItem && ReferenceIcon)
		{
			FInventoryItemPreview& Reference = Items.AddDefaulted_GetRef();
			Reference.Definition = ReferenceItem;
			Reference.Icon = ReferenceIcon;
			Reference.Cell = Layout.ReferenceCell;
		}
		if (Definition && Icon)
		{
			FInventoryItemPreview& Item = Items.AddDefaulted_GetRef();
			Item.Definition = Definition;
			Item.Icon = Icon;
			Item.Cell = Layout.ItemCell;
		}
		GridWidget->SetDesignerPreview(Layout.GridSize, Items);
	}
	GridIcon = Icon;
	GridReferenceIcon = ReferenceIcon;

	if (bRebuild)
	{
		if (GridWidget.IsValid())
		{
			const TSharedRef<SWidget> Slate = GridWidget->TakeWidget();
			GridSlate = Slate;
			GridHost->SetContent(Slate);
		}
		else
		{
			// The brushes are drawn as they are when the grid is, so they needn't be given again when only their textures change.
			TArray<InventoryIconStudio::FPlainGridIcon> PlainIcons;
			if (ReferenceItem)
			{
				InventoryIconStudio::FPlainGridIcon& Reference = PlainIcons.AddDefaulted_GetRef();
				Reference.Brush = &ReferenceInventoryBrush;
				Reference.Cell = Layout.ReferenceCell;
				Reference.Cells = ReferenceCells;
			}
			InventoryIconStudio::FPlainGridIcon& Item = PlainIcons.AddDefaulted_GetRef();
			Item.Brush = &InventoryBrush;
			Item.Cell = Layout.ItemCell;
			Item.Cells = Cells;

			GridHost->SetContent(
				SNew(InventoryIconStudio::SPlainGrid)
				.GridSize(Layout.GridSize)
				.Icons(PlainIcons)
				.CellColor(this, &SInventoryIconStudio::GetBackdropColor));
		}
	}
}

// Compare
void SInventoryIconStudio::RefreshPinnedPicture()
{
	UInventoryItemDefinition* Item = GetPinnedItem();
	if (!Item)
	{
		// Nothing's pinned, or the item pinned no longer exists: its picture goes, with the renderer that made it.
		if (Pinned.Renderer.IsValid() || Pinned.Brush.GetResourceObject())
		{
			Pinned = FPinnedPicture();
			bReferenceIconChanged = true;
		}
		return;
	}

	// Only made while something shows it.
	if (!bCompare && !bComparing)
	{
		return;
	}

	const InventoryIconStudio::FPin& Wanted = InventoryIconStudio::Pin;
	UStaticMesh* Mesh = InventoryIcons::LoadWorldMesh(*Item);
	const FIntPoint Size = InventoryIcons::GetIconSize(*Item);
	const uint32 Seed = InventoryIcons::MakeSeed(*Item);

	// The style the pinned settings use, looked for again only when something says it may have changed, as for the item shown. The one
	// that's loaded already costs nothing to ask for.
	UInventoryIconStyle* Loaded = Wanted.Look.Style.Get();
	if (!Loaded)
	{
		Loaded = GetDefault<UInventoryEditorSettings>()->DefaultIconStyle.Get();
	}
	const bool bLost = Pinned.bHadStyle && !Pinned.Style.IsValid();
	if (!Pinned.bStyleFound || Loaded != Pinned.Style.Get() || bLost)
	{
		Pinned.bStyleFound = true;
		Pinned.Style = InventoryIcons::FindStyle(Wanted.Look);
		Pinned.bHadStyle = Pinned.Style.IsValid();
	}
	const UInventoryIconStyle& PinnedStyle = InventoryIcons::GetStyleOrBuiltIn(Pinned.Style.Get());

	const bool bItemChanged = Item != Pinned.RenderedItem.Get() || Mesh != Pinned.RenderedMesh.Get() || Size != Pinned.RenderedSize || Seed != Pinned.RenderedSeed;
	const bool bLookChanged = !(Wanted.Framing == Pinned.RenderedFraming && Wanted.Look == Pinned.RenderedLook);
	const bool bStyleChanged = &PinnedStyle != Pinned.RenderedStyle.Get() || PinnedStyle.GetChangeCount() != Pinned.RenderedStyleChange;
	if (!Pinned.bSettingsChanged && !(Pinned.bMeshChanged && Mesh) && !bItemChanged && !bLookChanged && !bStyleChanged)
	{
		return;
	}

	Pinned.RenderedItem = Item;
	Pinned.RenderedMesh = Mesh;
	Pinned.RenderedStyle = &PinnedStyle;
	Pinned.RenderedStyleChange = PinnedStyle.GetChangeCount();
	Pinned.RenderedSize = Size;
	Pinned.RenderedSeed = Seed;
	Pinned.RenderedFraming = Wanted.Framing;
	Pinned.RenderedLook = Wanted.Look;
	Pinned.bSettingsChanged = false;
	bReferenceIconChanged = true;

	if (!Pinned.Renderer.IsValid())
	{
		Pinned.Renderer = MakeUnique<FInventoryIconRenderer>();
	}

	// Without a mesh to show, one that has changed stays noted until there is one.
	if (Mesh && (Pinned.Renderer->GetMesh() != Mesh || Pinned.bMeshChanged))
	{
		Pinned.Renderer->SetMesh(Mesh);
		Pinned.bMeshChanged = false;
	}

	Pinned.Pixels.Reset();
	if (Mesh)
	{
		Pinned.Pixels = Pinned.Renderer->Render(Pinned.RenderedFraming, Pinned.RenderedLook, PinnedStyle, Size, Seed);
	}
	if (Pinned.Pixels.IsEmpty())
	{
		Pinned.Brush.SetResourceObject(nullptr);
		return;
	}
	InventoryIconStudio::ShowPixels(Pinned.Texture, Pinned.Brush, Size, Pinned.Pixels);
}

UInventoryItemDefinition* SInventoryIconStudio::GetPinnedItem() const
{
	return InventoryIconStudio::Pin.Item.Get();
}

const FSlateBrush* SInventoryIconStudio::GetReferenceBrush() const
{
	if (HasPin())
	{
		return Pinned.Brush.GetResourceObject() ? &Pinned.Brush : nullptr;
	}
	return SavedBrush.GetResourceObject() ? &SavedBrush : nullptr;
}

FIntPoint SInventoryIconStudio::GetReferenceCells() const
{
	// The saved icon fills the item's cells, as an inventory draws it, whatever shape it was generated in.
	if (const UInventoryItemDefinition* PinnedItem = GetPinnedItem())
	{
		return InventoryIcons::GetCells(*PinnedItem);
	}
	return GetItemCells();
}

FIntPoint SInventoryIconStudio::GetItemCells() const
{
	const UInventoryItemDefinition* Item = GetItem();
	return Item ? InventoryIcons::GetCells(*Item) : FIntPoint(1, 1);
}

FIntPoint SInventoryIconStudio::GetFitCells() const
{
	return bCompare ? InventoryIconStudio::GetCompareFitCells(GetReferenceCells(), GetItemCells()) : FIntPoint::ZeroValue;
}

FIntPoint SInventoryIconStudio::GetPreviewCells() const
{
	return bComparing && GetReferenceBrush() ? GetReferenceCells() : GetItemCells();
}

bool SInventoryIconStudio::CanRestore() const
{
	const UInventoryIconRecipe* Recipe = GetRecipe();
	const UInventoryItemDefinition* PinnedItem = GetPinnedItem();
	const InventoryIconStudio::FPin& Wanted = InventoryIconStudio::Pin;
	return Recipe && PinnedItem && PinnedItem == GetItem() && !(Recipe->Framing == Wanted.Framing && Recipe->Look == Wanted.Look);
}

// Saving, and what's remembered
void SInventoryIconStudio::NoteChangedAsset(UObject* Asset)
{
	if (Asset)
	{
		InventoryIconStudio::ChangedAssets.AddUnique(TWeakObjectPtr<UObject>(Asset));
	}
}

void SInventoryIconStudio::NoteGeneratedIcon(const UInventoryItemDefinition& Item)
{
	// Generating writes the icon's texture, and gives the cosmetics a new texture when the item had none, or a hand-made one.
	if (UInventoryItemCosmetics* Cosmetics = Item.Cosmetics.Get())
	{
		NoteChangedAsset(Cosmetics);
		NoteChangedAsset(Cosmetics->Icon.Get());
	}
}

TArray<UObject*> SInventoryIconStudio::GetUnsavedAssets() const
{
	TArray<UObject*> Candidates;
	for (const TWeakObjectPtr<UObject>& Asset : InventoryIconStudio::ChangedAssets)
	{
		if (UObject* Object = Asset.Get())
		{
			Candidates.Add(Object);
		}
	}

	// The style under the Style tab is edited in place, so it's saved here whatever changed it.
	if (UInventoryIconStyle* Shown = Style.Get())
	{
		Candidates.Add(Shown);
	}

	TArray<UObject*> Unsaved;
	TSet<UPackage*> Packages;
	for (UObject* Object : Candidates)
	{
		UPackage* Package = Object->GetPackage();
		if (Package && Package->IsDirty() && !Packages.Contains(Package))
		{
			Packages.Add(Package);
			Unsaved.Add(Object);
		}
	}
	return Unsaved;
}

void SInventoryIconStudio::LoadRememberedState()
{
	FString Value;
	if (GConfig->GetString(InventoryIconStudio::ConfigSection, TEXT("View"), Value, GEditorPerProjectIni))
	{
		View = Value == TEXT("InInventory") ? EView::InInventory : EView::Icon;
	}
	if (GConfig->GetString(InventoryIconStudio::ConfigSection, TEXT("Backdrop"), Value, GEditorPerProjectIni))
	{
		Backdrop = Value == TEXT("Dark") ? EBackdrop::Dark : (Value == TEXT("Light") ? EBackdrop::Light : EBackdrop::Grey);
	}
	if (GConfig->GetString(InventoryIconStudio::ConfigSection, TEXT("Tab"), Value, GEditorPerProjectIni))
	{
		Tab = Value == TEXT("Style") ? ETab::Style : (Value == TEXT("Project") ? ETab::Project : ETab::Item);
	}
	if (GConfig->GetString(InventoryIconStudio::ConfigSection, TEXT("Compare"), Value, GEditorPerProjectIni))
	{
		bCompare = Value == TEXT("True");
	}
	if (GConfig->GetString(InventoryIconStudio::ConfigSection, TEXT("Item"), Value, GEditorPerProjectIni) && !Value.IsEmpty())
	{
		RememberedItem = FSoftObjectPath(Value);
	}
}

void SInventoryIconStudio::RememberState() const
{
	const TCHAR* ViewName = View == EView::InInventory ? TEXT("InInventory") : TEXT("Icon");
	const TCHAR* BackdropName = Backdrop == EBackdrop::Dark ? TEXT("Dark") : (Backdrop == EBackdrop::Light ? TEXT("Light") : TEXT("Grey"));
	const TCHAR* TabName = Tab == ETab::Style ? TEXT("Style") : (Tab == ETab::Project ? TEXT("Project") : TEXT("Item"));
	GConfig->SetString(InventoryIconStudio::ConfigSection, TEXT("View"), ViewName, GEditorPerProjectIni);
	GConfig->SetString(InventoryIconStudio::ConfigSection, TEXT("Backdrop"), BackdropName, GEditorPerProjectIni);
	GConfig->SetString(InventoryIconStudio::ConfigSection, TEXT("Tab"), TabName, GEditorPerProjectIni);
	GConfig->SetString(InventoryIconStudio::ConfigSection, TEXT("Compare"), bCompare ? TEXT("True") : TEXT("False"), GEditorPerProjectIni);
	GConfig->SetString(InventoryIconStudio::ConfigSection, TEXT("Item"), *ShownPath.ToString(), GEditorPerProjectIni);
}

// What the widgets show
FText SInventoryIconStudio::GetItemText() const
{
	if (const UInventoryItemDefinition* Item = GetItem())
	{
		return FText::FromString(Item->GetName());
	}
	return ShownPath.IsNull() ? LOCTEXT("NoItemShown", "No item") : FText::FromString(ShownPath.GetAssetName());
}

FText SInventoryIconStudio::GetItemPathText() const
{
	if (const UInventoryItemDefinition* Item = GetItem())
	{
		return FText::FromString(Item->GetPackage()->GetName());
	}
	return ShownPath.IsNull() ? FText::GetEmpty() : FText::FromString(ShownPath.ToString());
}

FText SInventoryIconStudio::GetHintText() const
{
	if (View == EView::InInventory)
	{
		const bool bOwnGrid = GridWidget.IsValid();
		const bool bPlainGrid = !bOwnGrid && GetDefault<UInventoryEditorSettings>()->InventoryPreviewWidget.IsNull();
		if (!bOwnGrid && !bPlainGrid)
		{
			// A warning goes before anything else.
			return LOCTEXT("UnusableGridHint", "Inventory Preview Widget under Project can't be used: it's abstract, or it couldn't be loaded. Showing a plain grid.");
		}
		if (bCompare && GetItem())
		{
			if (const UInventoryItemDefinition* PinnedItem = GetPinnedItem())
			{
				return FText::Format(LOCTEXT("ComparePinnedHint", "Left: {0} as pinned. Right: as Generate Icon would make it."), FText::FromString(PinnedItem->GetName()));
			}
			return ItemIcon.IsValid()
				? LOCTEXT("CompareSavedHint", "Left: the saved icon. Right: as Generate Icon would make it.")
				: LOCTEXT("CompareNoSavedHint", "No saved icon to compare with yet: pin an item in the Icon view to compare with it.");
		}
		return bOwnGrid
			? LOCTEXT("InventoryHint", "On the project's grid widget, as Generate Icon would make it. Frame it in the Icon view.")
			: LOCTEXT("PlainGridHint", "On a plain grid of 64-pixel cells. Set Inventory Preview Widget under Project to use your own grid.");
	}
	if (bPickingColor)
	{
		return LOCTEXT("PickHint", "Click the color for this item's icon to keep \u00B7 Esc cancels");
	}
	return LOCTEXT("Controls", "Drag to turn \u00B7 Right-drag to move \u00B7 Scroll to zoom \u00B7 Shift snaps to 15\u00B0");
}

FText SInventoryIconStudio::GetHintTooltip() const
{
	if (View == EView::InInventory)
	{
		FText GridTooltip;
		if (GridWidget.IsValid())
		{
			GridTooltip = LOCTEXT("InventoryHintTooltip", "The icon on the project's grid widget, as the preview would generate it. Frame it in the Icon view.");
		}
		else
		{
			GridTooltip = GetDefault<UInventoryEditorSettings>()->InventoryPreviewWidget.IsNull()
				? LOCTEXT("PlainGridHintTooltip", "The icon on a plain grid with cells of 64 pixels, as the preview would generate it. Set Inventory Preview Widget under Project to see it on your own grid. Frame it in the Icon view.")
				: LOCTEXT("UnusableGridHintTooltip", "The icon on a plain grid with cells of 64 pixels, as the preview would generate it. The Inventory Preview Widget under Project can't be used: it's abstract, or it couldn't be loaded. Frame it in the Icon view.");
		}
		if (bCompare)
		{
			return FText::Format(LOCTEXT("CompareGridTooltip", "{0}\n\nWith Compare, the reference is on the grid too, with one empty cell before this item: the item pinned in the Icon view, or else this item's saved icon."), GridTooltip);
		}
		return GridTooltip;
	}
	return LOCTEXT("ControlsTooltip", "Drag to turn the mesh, right-drag to move it, scroll to zoom. Hold Shift while dragging to turn it in steps of 15\u00B0.\n\nOnce the preview has been clicked: F resets the framing, R rotates 90\u00B0, hold C to see the reference (the item pinned, or else the saved icon), Enter generates, Esc cancels a pick, Page Up and Page Down show the item before and after this one in the list, Ctrl+Z and Ctrl+Y undo and redo.\n\nOnce a row of the list has been clicked: Up, Down, Page Up, Page Down, Home and End move through the list.\n\nCtrl+S saves.");
}

FSlateColor SInventoryIconStudio::GetHintColor() const
{
	// Amber while the hint warns, or while a click on the preview picks a color rather than turning the mesh.
	const bool bUnusableGrid = View == EView::InInventory && !GridWidget.IsValid() && !GetDefault<UInventoryEditorSettings>()->InventoryPreviewWidget.IsNull();
	const bool bPicking = View == EView::Icon && bPickingColor;
	return bUnusableGrid || bPicking ? FSlateColor(InventoryEditorUI::Amber()) : FSlateColor::UseSubduedForeground();
}

FText SInventoryIconStudio::GetStatusText() const
{
	if (!GetItem())
	{
		return ShownPath.IsNull() ? LOCTEXT("StatusNoItem", "No item") : InventoryIconStudio::GetStateText(InventoryIconStudio::EItemState::Gone);
	}
	return InventoryIconStudio::GetStateText(ShownState);
}

FText SInventoryIconStudio::GetStatusTooltip() const
{
	const UInventoryItemDefinition* Definition = GetItem();
	if (!Definition)
	{
		return ShownPath.IsNull()
			? LOCTEXT("NoItem", "Pick an item in the list, or right-click item definitions in the Content Browser and choose Edit Item Icon.")
			: LOCTEXT("NoLongerExists", "The item no longer exists.");
	}
	if (!HasMesh())
	{
		return LOCTEXT("NoMesh", "The item has no World Mesh to render. Set one on its cosmetics, and the preview appears.");
	}

	const FIntPoint Size = InventoryIcons::GetIconSize(*Definition);
	UTexture2D* Icon = ItemIcon.Get();
	if (!Icon)
	{
		return FText::Format(LOCTEXT("NewIcon", "Generate Icon creates a {0} x {1} icon texture."), Size.X, Size.Y);
	}
	if (!InventoryIcons::FindRecipe(Icon))
	{
		return FText::Format(LOCTEXT("HandMadeIcon", "{0} is hand-made. Generate Icon creates a new {1} x {2} texture for the item and leaves {0} as it is."),
			FText::FromString(Icon->GetName()), Size.X, Size.Y);
	}
	if (ShownState == InventoryIconStudio::EItemState::UpToDate)
	{
		return FText::Format(LOCTEXT("UpToDateIcon", "{0} was generated with what This Item shows. Generate Icon renders it again ({1} x {2}), such as after its style changed."),
			FText::FromString(Icon->GetName()), Size.X, Size.Y);
	}
	return FText::Format(LOCTEXT("ChangedIcon", "This Item has changes that {0} doesn't have yet. Generate Icon updates it ({1} x {2})."),
		FText::FromString(Icon->GetName()), Size.X, Size.Y);
}

FText SInventoryIconStudio::GetMessageText() const
{
	const UInventoryItemDefinition* Item = GetItem();
	if (!Item)
	{
		if (!ShownPath.IsNull())
		{
			return LOCTEXT("MessageGone", "The item no longer exists.");
		}
		if (AllItems.IsEmpty() && !bFindingItems)
		{
			return LOCTEXT("MessageNoItems", "No item definitions yet. Right-click a static mesh in the Content Browser and choose Create Inventory Item.");
		}
		return LOCTEXT("MessagePick", "Pick an item in the list.");
	}
	if (!Item->Cosmetics)
	{
		return FText::Format(LOCTEXT("MessageNoCosmetics", "{0} has no cosmetics, so there's no World Mesh to render."), FText::FromString(Item->GetName()));
	}
	if (!HasMesh())
	{
		return FText::Format(LOCTEXT("MessageNoMesh", "{0} has no World Mesh to render."), FText::FromString(Item->GetName()));
	}
	if (const UStaticMesh* Mesh = PreparingMesh.Get())
	{
		return FText::Format(LOCTEXT("MessagePreparing", "Preparing {0}\u2026"), FText::FromString(Mesh->GetName()));
	}
	return FText::GetEmpty();
}

EVisibility SInventoryIconStudio::GetMessageVisibility() const
{
	// Only the button under the message takes the mouse.
	return GetMessageText().IsEmpty() ? EVisibility::Collapsed : EVisibility::SelfHitTestInvisible;
}

FText SInventoryIconStudio::GetMessageActionText() const
{
	const UInventoryItemDefinition* Item = GetItem();
	return Item && !Item->Cosmetics ? LOCTEXT("OpenItem", "Open Item") : LOCTEXT("OpenCosmetics", "Open Cosmetics");
}

EVisibility SInventoryIconStudio::GetMessageActionVisibility() const
{
	return GetItem() && !HasMesh() ? EVisibility::Visible : EVisibility::Collapsed;
}

FText SInventoryIconStudio::GetItemReachText() const
{
	const UInventoryItemDefinition* Item = GetItem();
	return Item
		? FText::Format(LOCTEXT("ItemReach", "Changes only {0}'s icon, when you generate it."), FText::FromString(Item->GetName()))
		: LOCTEXT("ItemReachNoItem", "Changes only one item's icon, when you generate it.");
}

FText SInventoryIconStudio::GetStyleTabLabel() const
{
	return IsStyleUnsaved() ? LOCTEXT("StyleTabUnsaved", "Style*") : LOCTEXT("StyleTab", "Style");
}

FText SInventoryIconStudio::GetStyleNameText() const
{
	const UInventoryIconStyle* Shown = Style.Get();
	if (!Shown)
	{
		return LOCTEXT("BuiltInStyleName", "Built-in look");
	}
	const FText StyleName = FText::FromString(Shown->GetName());
	return IsStyleUnsaved() ? FText::Format(LOCTEXT("UnsavedStyleName", "{0}*"), StyleName) : StyleName;
}

FText SInventoryIconStudio::GetStyleUseText() const
{
	UInventoryIconStyle* Shown = Style.Get();
	if (!Shown)
	{
		return FText::GetEmpty();
	}

	// Whose style it is: picked for this item under This Item, or the project's Default Icon Style.
	const UInventoryIconRecipe* Recipe = GetRecipe();
	const bool bItemsOwn = Recipe && !Recipe->Look.Style.IsNull() && Recipe->Look.Style.Get() == Shown;
	const FText Whose = bItemsOwn ? LOCTEXT("ItemsOwnStyle", "this item's own style") : LOCTEXT("ProjectDefaultStyle", "project default");

	// The count waits until every item's icon has been looked at, so it never shows a number that's still growing.
	if (!bListStatesKnown)
	{
		return Whose;
	}
	const int32* Uses = StyleUses.Find(FSoftObjectPath(Shown));
	return FText::Format(LOCTEXT("StyleUse", "{0} \u00B7 used by {1} {1}|plural(one=item,other=items)"), Whose, Uses ? *Uses : 0);
}

FText SInventoryIconStudio::GetStyleReachText() const
{
	return Style.IsValid()
		? LOCTEXT("StyleReach", "Changes every icon that uses this style, once they're generated again: Update Icons does that.")
		: LOCTEXT("BuiltInStyleReach", "The look icons have without a style. It can't be changed: create an Icon Style to give icons a look of your own.");
}

FText SInventoryIconStudio::GetSaveText() const
{
	const int32 Count = GetUnsavedAssets().Num();
	return Count > 0 ? FText::Format(LOCTEXT("SaveCount", "Save ({0})"), Count) : LOCTEXT("Save", "Save");
}

FText SInventoryIconStudio::GetSaveTooltip() const
{
	TArray<FString> Names;
	for (const UObject* Asset : GetUnsavedAssets())
	{
		Names.Add(Asset->GetName());
	}
	if (Names.IsEmpty())
	{
		return LOCTEXT("SaveNothingTooltip", "Saves the icon textures and cosmetics the studio generated, and the style under the Style tab, while they have changes that aren't saved. There are none now.");
	}
	return FText::Format(LOCTEXT("SaveTooltip", "Saves the assets the studio changed that aren't saved yet: {0}. Ctrl+S does too."), InventoryIconStudio::ListNames(Names));
}

FText SInventoryIconStudio::GetListCountText() const
{
	if (ShownItems.Num() == AllItems.Num())
	{
		return FText::AsNumber(AllItems.Num());
	}
	return FText::Format(LOCTEXT("ListCount", "{0} of {1}"), ShownItems.Num(), AllItems.Num());
}

FText SInventoryIconStudio::GetOpenedText() const
{
	return FText::Format(LOCTEXT("OpenedItems", "Opened items ({0})  \u00D7"), OpenedPaths.Num());
}

FText SInventoryIconStudio::GetEmptyListText() const
{
	if (AllItems.IsEmpty())
	{
		return bFindingItems
			? LOCTEXT("FindingItems", "Finding items\u2026")
			: LOCTEXT("NoItemsYet", "No item definitions yet. Right-click a static mesh in the Content Browser and choose Create Inventory Item.");
	}
	if (!SearchWords.IsEmpty())
	{
		return FText::Format(LOCTEXT("NoMatch", "No item matches \"{0}\"."), SearchText);
	}
	return LOCTEXT("OpenedGone", "The opened items no longer exist.");
}

FText SInventoryIconStudio::GetChangedCountText() const
{
	return FText::Format(LOCTEXT("ChangedCount", "{0} with changes"), ChangedCount);
}

FText SInventoryIconStudio::GetGenerateAllTooltip() const
{
	TArray<FString> Names;
	for (const TSharedRef<FListItem>& Row : AllItems)
	{
		if (Row->State == InventoryIconStudio::EItemState::Changed)
		{
			Names.Add(Row->Name);
		}
	}
	return FText::Format(LOCTEXT("GenerateAllTooltip", "Generates the icon of every item with changes that aren't generated yet, each with its settings here: {0}. Save keeps them. Not while the game is playing in the editor."),
		InventoryIconStudio::ListNames(Names));
}

FText SInventoryIconStudio::GetListItemTooltip(TSharedRef<FListItem> Row) const
{
	return FText::Format(LOCTEXT("ListItemTooltip", "{0} \u00B7 {1}"), FText::FromString(Row->PackageName), InventoryIconStudio::GetStateText(Row->State));
}

FText SInventoryIconStudio::GetReferenceCaption() const
{
	if (const UInventoryItemDefinition* PinnedItem = GetPinnedItem())
	{
		return FText::Format(LOCTEXT("PinnedCaption", "PINNED \u00B7 {0}"), FText::FromString(PinnedItem->GetName()));
	}
	return LOCTEXT("SavedCaption", "SAVED ICON");
}

FText SInventoryIconStudio::GetReferenceCaptionTooltip() const
{
	if (const UInventoryItemDefinition* PinnedItem = GetPinnedItem())
	{
		return FText::Format(LOCTEXT("PinnedCaptionTooltip", "{0}, with the settings it had when you pinned it, and its style as it is now."), FText::FromString(PinnedItem->GetName()));
	}
	return LOCTEXT("SavedCaptionTooltip", "The icon the item has now, as an inventory draws it. Pin keeps this item's settings as they are, to compare other settings and other items with.");
}

FText SInventoryIconStudio::GetCurrentCaption() const
{
	const UInventoryItemDefinition* Item = GetItem();
	return Item
		? FText::Format(LOCTEXT("CurrentCaption", "CURRENT \u00B7 {0}"), FText::FromString(Item->GetName()))
		: LOCTEXT("CurrentCaptionNoItem", "CURRENT");
}

FText SInventoryIconStudio::GetReferenceMessage() const
{
	if (GetReferenceBrush())
	{
		return FText::GetEmpty();
	}
	if (const UInventoryItemDefinition* PinnedItem = GetPinnedItem())
	{
		return FText::Format(LOCTEXT("PinnedNoMesh", "{0} has no World Mesh to render."), FText::FromString(PinnedItem->GetName()));
	}
	return GetItem() ? LOCTEXT("NoSavedIcon", "No saved icon yet. Pin keeps this item's settings as they are now, to compare with.") : FText::GetEmpty();
}

FText SInventoryIconStudio::GetReferenceLabel() const
{
	if (const UInventoryItemDefinition* PinnedItem = GetPinnedItem())
	{
		return FText::Format(LOCTEXT("PinnedLabel", "Pinned \u00B7 {0}"), FText::FromString(PinnedItem->GetName()));
	}
	return LOCTEXT("SavedIcon", "Saved icon");
}

const FSlateBrush* SInventoryIconStudio::GetPreviewBrush() const
{
	// Nothing while a mesh is being prepared, so the item shown before isn't left under this one's name.
	if (PreparingMesh.IsValid())
	{
		return nullptr;
	}
	const FSlateBrush* Reference = bComparing ? GetReferenceBrush() : nullptr;
	return Reference ? Reference : &PreviewBrush;
}

FLinearColor SInventoryIconStudio::GetBackdropColor() const
{
	return GetBackdropColorFor(Backdrop);
}

FLinearColor SInventoryIconStudio::GetBackdropColorFor(EBackdrop Choice)
{
	switch (Choice)
	{
	case EBackdrop::Dark:
		return FLinearColor(0.02f, 0.02f, 0.02f);
	case EBackdrop::Light:
		return FLinearColor(0.45f, 0.45f, 0.45f);
	default:
		// A mid grey shows both dark and light edges.
		return FLinearColor(0.1f, 0.1f, 0.1f);
	}
}

bool SInventoryIconStudio::IsShownListItem(TSharedRef<FListItem> Row) const
{
	// By the item while both are loaded, which follows a rename, else by path.
	const UInventoryItemDefinition* Item = GetItem();
	const UInventoryItemDefinition* RowItem = Row->Item.Get();
	if (Item && RowItem)
	{
		return Item == RowItem;
	}
	return !ShownPath.IsNull() && Row->Path == ShownPath;
}

bool SInventoryIconStudio::HasItem() const
{
	return GetItem() != nullptr;
}

bool SInventoryIconStudio::CanRevert() const
{
	// Exactly when the item has changes that aren't generated, as the dot beside it in the list shows.
	return GetRecipe() && ShownState == InventoryIconStudio::EItemState::Changed;
}

bool SInventoryIconStudio::HasStyleAsset() const
{
	return Style.IsValid();
}

bool SInventoryIconStudio::IsStyleUnsaved() const
{
	const UInventoryIconStyle* Shown = Style.Get();
	const UPackage* Package = Shown ? Shown->GetPackage() : nullptr;
	return Package && Package->IsDirty();
}

bool SInventoryIconStudio::HasUnsavedAssets() const
{
	return !GetUnsavedAssets().IsEmpty();
}

// What the preview reports
void SInventoryIconStudio::BeginGesture(EGesture InGesture, UInventoryIconRecipe& Recipe)
{
	EndGesture();

	Gesture = InGesture;
	GestureRecipe = &Recipe;
	GestureStart = Recipe.Framing;
	GestureReached = Recipe.Framing;
}

void SInventoryIconStudio::EndGesture()
{
	if (Gesture == EGesture::None)
	{
		return;
	}
	const bool bDrag = Gesture == EGesture::Drag;
	Gesture = EGesture::None;

	// Nothing to record when it changed nothing, or when something else has changed the framing since, such as an undo.
	UInventoryIconRecipe* Recipe = GestureRecipe.Get();
	if (!Recipe || GestureReached == GestureStart || !(Recipe->Framing == GestureReached))
	{
		return;
	}

	// The step goes from the framing before the drag or the run, so the recipe has that one again for as long as it takes to note it.
	Recipe->Framing = GestureStart;
	const FScopedTransaction Transaction(bDrag ? LOCTEXT("FrameIcon", "Frame Icon") : LOCTEXT("ZoomIcon", "Zoom Icon"));
	Recipe->Modify();
	Recipe->Framing = GestureReached;
}

void SInventoryIconStudio::HandleDragStarted()
{
	UInventoryIconRecipe* Recipe = GetRecipe();
	if (!Recipe || !HasMesh())
	{
		return;
	}

	// One step to undo for the whole drag, however far it goes.
	BeginGesture(EGesture::Drag, *Recipe);
	DragRotation = Recipe->Framing.Rotation;
}

void SInventoryIconStudio::HandleDragged(FVector2D Delta, bool bMove, bool bSnap)
{
	UInventoryIconRecipe* Recipe = GetRecipe();
	if (!Recipe || Gesture != EGesture::Drag || GestureRecipe.Get() != Recipe)
	{
		return;
	}

	FInventoryIconFraming& Framing = Recipe->Framing;
	if (bMove)
	{
		Framing.Offset += Delta;
	}
	else
	{
		// The mesh follows the mouse: a drag across the whole icon turns it half way round.
		const FQuat Yaw(FVector::UpVector, -Delta.X * UE_PI);
		const FQuat Pitch(FVector::RightVector, -Delta.Y * UE_PI);
		DragRotation = (Yaw * Pitch * FQuat(DragRotation)).Rotator();
		Framing.Rotation = bSnap ? InventoryIconStudio::SnapRotation(DragRotation) : DragRotation;
	}
	GestureReached = Framing;
}

void SInventoryIconStudio::HandleDragEnded()
{
	if (Gesture == EGesture::Drag)
	{
		EndGesture();
	}
}

void SInventoryIconStudio::HandleZoomed(float WheelDelta)
{
	UInventoryIconRecipe* Recipe = GetRecipe();
	if (!Recipe || !HasMesh() || Gesture == EGesture::Drag)
	{
		return;
	}

	// One step to undo for a run of the wheel, rather than one for each notch. A run starts afresh when something else has changed the
	// framing in between, such as a number typed under This Item.
	if (Gesture != EGesture::Zoom || GestureRecipe.Get() != Recipe || !(Recipe->Framing == GestureReached))
	{
		BeginGesture(EGesture::Zoom, *Recipe);
	}
	ZoomEndTime = FSlateApplication::Get().GetCurrentTime() + InventoryIconStudio::ZoomUndoDelay;

	FInventoryIconFraming& Framing = Recipe->Framing;
	Framing.Zoom = FMath::Clamp(Framing.Zoom * FMath::Pow(1.1f, WheelDelta), 0.1f, 10.0f);
	GestureReached = Framing;
}

void SInventoryIconStudio::HandlePicked(FVector2D Position)
{
	UInventoryIconRecipe* Recipe = GetRecipe();
	const bool bOnIcon = Position.X >= 0.0 && Position.Y >= 0.0 && Position.X < 1.0 && Position.Y < 1.0;
	if (!Recipe || !bPickingColor || PreviewMode != EInventoryIconRender::Unstyled || PreviewPixels.Num() != PreviewSize.X * PreviewSize.Y || !bOnIcon)
	{
		return;
	}

	// The average of the pixels around the click that the mesh covers, so one odd pixel doesn't decide the color.
	const int32 CenterX = FMath::Clamp(static_cast<int32>(Position.X * PreviewSize.X), 0, PreviewSize.X - 1);
	const int32 CenterY = FMath::Clamp(static_cast<int32>(Position.Y * PreviewSize.Y), 0, PreviewSize.Y - 1);
	FLinearColor Sum(0.0f, 0.0f, 0.0f, 0.0f);
	int32 NumCovered = 0;
	for (int32 Y = FMath::Max(CenterY - 2, 0); Y <= FMath::Min(CenterY + 2, PreviewSize.Y - 1); ++Y)
	{
		for (int32 X = FMath::Max(CenterX - 2, 0); X <= FMath::Min(CenterX + 2, PreviewSize.X - 1); ++X)
		{
			const FColor& Pixel = PreviewPixels[Y * PreviewSize.X + X];
			if (Pixel.A > 127)
			{
				Sum += FLinearColor::FromSRGBColor(Pixel);
				++NumCovered;
			}
		}
	}
	if (NumCovered == 0)
	{
		// A click beside the mesh picks nothing, and the next one can still pick.
		return;
	}

	EndGesture();
	const FScopedTransaction Transaction(LOCTEXT("PickKeptColor", "Pick Kept Color"));
	Recipe->Modify();
	FInventoryIconKeptColor& Kept = Recipe->Look.KeptColors.AddDefaulted_GetRef();
	Kept.Color = FLinearColor(Sum.R / NumCovered, Sum.G / NumCovered, Sum.B / NumCovered);
	bPickingColor = false;
}

FReply SInventoryIconStudio::HandleKeyDown(const FKeyEvent& KeyEvent)
{
	const FKey Key = KeyEvent.GetKey();
	if (Gesture == EGesture::Drag)
	{
		// While the mesh is being dragged, only the drag changes its framing.
		return FReply::Unhandled();
	}

	if (KeyEvent.IsControlDown())
	{
		// Undo and redo, for when the editor's own shortcuts don't reach this tab. A run of the wheel ends first, to be what's undone.
		if (Key == EKeys::Z && !KeyEvent.IsShiftDown() && GEditor)
		{
			EndGesture();
			GEditor->UndoTransaction();
			return FReply::Handled();
		}
		if ((Key == EKeys::Y || (Key == EKeys::Z && KeyEvent.IsShiftDown())) && GEditor)
		{
			EndGesture();
			GEditor->RedoTransaction();
			return FReply::Handled();
		}
		return FReply::Unhandled();
	}
	if (KeyEvent.IsAltDown() || KeyEvent.IsCommandDown())
	{
		return FReply::Unhandled();
	}

	if (Key == EKeys::Escape && bPickingColor)
	{
		bPickingColor = false;
		return FReply::Handled();
	}
	if (Key == EKeys::C)
	{
		bComparing = true;
		return FReply::Handled();
	}
	if (KeyEvent.IsRepeat())
	{
		// A key held down acts once.
		return FReply::Unhandled();
	}

	if (Key == EKeys::F && HasMesh())
	{
		return HandleResetFramingClicked();
	}
	if (Key == EKeys::R && HasMesh())
	{
		return HandleRotateClicked();
	}
	if (Key == EKeys::Enter && HasMesh())
	{
		return HandleGenerateClicked();
	}
	if ((Key == EKeys::PageUp || Key == EKeys::PageDown) && !ShownItems.IsEmpty())
	{
		// The item before or after this one in the list as it's shown, round to the other end past the first and the last.
		StepThroughList(Key == EKeys::PageUp ? -1 : 1, true, false);
		return FReply::Handled();
	}
	return FReply::Unhandled();
}

FReply SInventoryIconStudio::HandleKeyUp(const FKeyEvent& KeyEvent)
{
	if (KeyEvent.GetKey() == EKeys::C && bComparing)
	{
		bComparing = false;
		return FReply::Handled();
	}
	return FReply::Unhandled();
}

// Buttons
FReply SInventoryIconStudio::HandleListItemClicked(TSharedRef<FListItem> Row)
{
	ShowListItem(Row);
	return FReply::Handled();
}

FReply SInventoryIconStudio::HandleClearOpenedClicked()
{
	OpenedPaths.Reset();
	RebuildList();
	FocusShownRow(false);
	return FReply::Handled();
}

FReply SInventoryIconStudio::HandleViewClicked(EView Choice)
{
	View = Choice;
	bPickingColor = false;
	RememberState();
	return FReply::Handled();
}

FReply SInventoryIconStudio::HandleCompareClicked()
{
	bCompare = !bCompare;
	RememberState();
	return FReply::Handled();
}

FReply SInventoryIconStudio::HandlePinClicked()
{
	UInventoryItemDefinition* Item = GetItem();
	const UInventoryIconRecipe* Recipe = GetRecipe();
	if (!Item || !Recipe)
	{
		return FReply::Handled();
	}

	// A run of the wheel ends first, so what's pinned is what its step to undo holds.
	EndGesture();
	InventoryIconStudio::FPin& NewPin = InventoryIconStudio::Pin;
	NewPin.Item = Item;
	NewPin.Framing = Recipe->Framing;
	NewPin.Look = Recipe->Look;
	Pinned.bSettingsChanged = true;
	Pinned.bStyleFound = false;
	return FReply::Handled();
}

FReply SInventoryIconStudio::HandleUnpinClicked()
{
	InventoryIconStudio::Pin = InventoryIconStudio::FPin();
	return FReply::Handled();
}

FReply SInventoryIconStudio::HandleRestoreClicked()
{
	UInventoryIconRecipe* Recipe = GetRecipe();
	if (!Recipe || !CanRestore())
	{
		return FReply::Handled();
	}

	EndGesture();
	const FScopedTransaction Transaction(LOCTEXT("RestorePinned", "Restore Pinned Settings"));
	Recipe->Modify();
	Recipe->Framing = InventoryIconStudio::Pin.Framing;
	Recipe->Look = InventoryIconStudio::Pin.Look;
	return FReply::Handled();
}

FReply SInventoryIconStudio::HandleBackdropClicked(EBackdrop Choice)
{
	Backdrop = Choice;
	RememberState();
	return FReply::Handled();
}

FReply SInventoryIconStudio::HandleTabClicked(ETab Choice)
{
	Tab = Choice;
	RememberState();
	return FReply::Handled();
}

FReply SInventoryIconStudio::HandleSaveClicked()
{
	// A run of the wheel ends first, so what's saved is what's shown.
	EndGesture();

	TArray<UPackage*> Packages;
	for (const UObject* Asset : GetUnsavedAssets())
	{
		Packages.Add(Asset->GetPackage());
	}
	if (!Packages.IsEmpty())
	{
		UEditorLoadingAndSavingUtils::SavePackages(Packages, false);
	}

	// What has been saved, or deleted, needs saving no longer. What couldn't be saved stays, for the next Save.
	InventoryIconStudio::ChangedAssets.RemoveAll([](const TWeakObjectPtr<UObject>& Asset)
	{
		const UObject* Object = Asset.Get();
		const UPackage* Package = Object ? Object->GetPackage() : nullptr;
		return !Package || !Package->IsDirty();
	});
	return FReply::Handled();
}

FReply SInventoryIconStudio::HandleBrowseClicked()
{
	if (UInventoryItemDefinition* Item = GetItem())
	{
		const TArray<UObject*> Assets = { Item };
		FModuleManager::LoadModuleChecked<FContentBrowserModule>("ContentBrowser").Get().SyncBrowserToAssets(Assets);
	}
	return FReply::Handled();
}

FReply SInventoryIconStudio::HandleMessageActionClicked()
{
	UInventoryItemDefinition* Item = GetItem();
	if (!Item || !GEditor)
	{
		return FReply::Handled();
	}

	// The cosmetics hold the World Mesh. An item without cosmetics is opened, to give it some.
	UObject* Asset = Item->Cosmetics ? static_cast<UObject*>(Item->Cosmetics.Get()) : static_cast<UObject*>(Item);
	GEditor->GetEditorSubsystem<UAssetEditorSubsystem>()->OpenEditorForAsset(Asset->GetPathName());
	return FReply::Handled();
}

FReply SInventoryIconStudio::HandleResetFramingClicked()
{
	const UInventoryItemDefinition* Definition = GetItem();
	UInventoryIconRecipe* Recipe = GetRecipe();
	const UStaticMesh* Mesh = Definition && Recipe ? InventoryIcons::LoadWorldMesh(*Definition) : nullptr;
	if (Mesh)
	{
		EndGesture();
		const FScopedTransaction Transaction(LOCTEXT("ResetIconFraming", "Reset Icon Framing"));
		Recipe->Modify();
		Recipe->Framing = InventoryIcons::MakeDefaultFraming(*Mesh, InventoryIcons::GetCells(*Definition), GetStyle());
	}
	return FReply::Handled();
}

FReply SInventoryIconStudio::HandleRotateClicked()
{
	if (UInventoryIconRecipe* Recipe = GetRecipe())
	{
		EndGesture();
		const FScopedTransaction Transaction(LOCTEXT("RotateIcon", "Rotate Icon"));
		Recipe->Modify();
		FInventoryIconFraming& Framing = Recipe->Framing;
		Framing.Rotation = (FQuat(FVector::ForwardVector, UE_HALF_PI) * FQuat(Framing.Rotation)).Rotator();
	}
	return FReply::Handled();
}

FReply SInventoryIconStudio::HandlePickColorClicked()
{
	bPickingColor = !bPickingColor;
	if (bPickingColor)
	{
		// Colors are picked on the icon itself.
		View = EView::Icon;
	}

	// The keys go to the preview, so that Esc leaves picking without a click on it first, which would pick.
	bFocusPreview = true;
	return FReply::Handled();
}

FReply SInventoryIconStudio::HandleRevertClicked()
{
	UInventoryIconRecipe* Recipe = GetRecipe();
	if (!Recipe || !CanRevert())
	{
		return FReply::Handled();
	}

	// Back to what the item's generated icon was made with, or, for an item without one, to what it had when the studio first showed it.
	FInventoryIconFraming Framing;
	FInventoryIconItemLook Look;
	if (const UInventoryIconRecipe* Saved = FindSavedRecipe())
	{
		Framing = Saved->Framing;
		Look = Saved->Look;
	}
	else if (const InventoryIconStudio::FDraft* Draft = InventoryIconStudio::Drafts.Find(ShownKey))
	{
		Framing = Draft->StartFraming;
		Look = Draft->StartLook;
	}
	else
	{
		return FReply::Handled();
	}

	EndGesture();
	const FScopedTransaction Transaction(LOCTEXT("RevertIcon", "Revert Icon"));
	Recipe->Modify();
	Recipe->Framing = Framing;
	Recipe->Look = Look;
	return FReply::Handled();
}

FReply SInventoryIconStudio::HandleGenerateClicked()
{
	// A run of the wheel ends first, so the icon is generated from what its step to undo holds.
	EndGesture();

	UInventoryItemDefinition* Definition = GetItem();
	const UInventoryIconRecipe* Recipe = GetRecipe();
	if (!Definition || !Recipe)
	{
		return FReply::Handled();
	}

	FText Error;
	if (InventoryIcons::GenerateIcon(*Definition, Recipe->Framing, Recipe->Look, *Renderer, Error))
	{
		NoteGeneratedIcon(*Definition);
		const UTexture2D* Icon = InventoryIcons::LoadIcon(*Definition);
		InventoryEditor::Notify(FText::Format(LOCTEXT("Generated", "Generated {0}. Save keeps it."), FText::FromString(GetNameSafe(Icon))));
	}
	else
	{
		InventoryEditor::Notify(FText::Format(LOCTEXT("GenerateFailed", "{0} {1}"), FText::FromString(Definition->GetName()), Error));
	}
	NextListStatesTime = 0.0;
	return FReply::Handled();
}

FReply SInventoryIconStudio::HandleGenerateAllClicked()
{
	EndGesture();

	// The items with changes as of now, each with its settings here.
	SyncDrafts();
	RefreshListStates();
	TArray<InventoryIcons::FInventoryIconEdit> Edits;
	for (const TSharedRef<FListItem>& Row : AllItems)
	{
		UInventoryItemDefinition* Item = Row->Item.Get();
		const InventoryIconStudio::FDraft* Draft = Item ? InventoryIconStudio::Drafts.Find(FObjectKey(Item)) : nullptr;
		if (Draft && Row->State == InventoryIconStudio::EItemState::Changed)
		{
			InventoryIcons::FInventoryIconEdit& Edit = Edits.AddDefaulted_GetRef();
			Edit.Item = Item;
			Edit.Framing = Draft->Framing;
			Edit.Look = Draft->Look;
		}
	}
	if (Edits.IsEmpty())
	{
		return FReply::Handled();
	}

	InventoryIcons::GenerateEditedIcons(Edits);
	for (const InventoryIcons::FInventoryIconEdit& Edit : Edits)
	{
		NoteGeneratedIcon(*Edit.Item);
	}
	NextListStatesTime = 0.0;
	return FReply::Handled();
}

FReply SInventoryIconStudio::HandleCreateStyleClicked()
{
	EndGesture();

	IAssetTools& AssetTools = FModuleManager::LoadModuleChecked<FAssetToolsModule>("AssetTools").Get();
	UInventoryIconStyleFactory* Factory = NewObject<UInventoryIconStyleFactory>();
	UInventoryIconStyle* Created = Cast<UInventoryIconStyle>(AssetTools.CreateAssetWithDialog(TEXT("DA_IconStyle"), TEXT("/Game"), UInventoryIconStyle::StaticClass(), Factory));
	if (Created)
	{
		NoteChangedAsset(Created);
		UInventoryEditorSettings* Settings = GetMutableDefault<UInventoryEditorSettings>();
		Settings->DefaultIconStyle = Created;
		Settings->PostEditChange();
		SaveProjectSettings();
	}
	return FReply::Handled();
}

FReply SInventoryIconStudio::HandleUpdateStyleIconsClicked()
{
	EndGesture();
	for (const UInventoryItemDefinition* Item : InventoryIcons::GenerateIconsUsingStyle(Style.Get()))
	{
		if (Item)
		{
			NoteGeneratedIcon(*Item);
		}
	}
	NextListStatesTime = 0.0;
	return FReply::Handled();
}

FReply SInventoryIconStudio::HandleBrowseStyleClicked()
{
	if (UInventoryIconStyle* Shown = Style.Get())
	{
		const TArray<UObject*> Assets = { Shown };
		FModuleManager::LoadModuleChecked<FContentBrowserModule>("ContentBrowser").Get().SyncBrowserToAssets(Assets);
	}
	return FReply::Handled();
}

void SInventoryIconStudio::HandleSearchChanged(const FText& Text)
{
	SearchText = Text;
	SearchWords = InventoryIconStudio::SplitWords(Text.ToString());
	RebuildList();
	if (ListScroll.IsValid())
	{
		ListScroll->ScrollToStart();
	}
}

void SInventoryIconStudio::HandleSearchCommitted(const FText& Text, ETextCommit::Type CommitType)
{
	if (CommitType == ETextCommit::OnEnter)
	{
		ShowListRow(0, false);
	}
}

void SInventoryIconStudio::HandleSettingsChanged(UObject* Settings, FPropertyChangedEvent& Event)
{
	bSettingsChanged = true;

	// The pinned picture too: the Default Icon Style may be the style it uses.
	Pinned.bSettingsChanged = true;
	Pinned.bStyleFound = false;

	// The Default Icon Style decides which style the icons without one of their own use, as the Style tab counts them.
	NextListStatesTime = 0.0;
}

void SInventoryIconStudio::HandleProjectSettingsEdited(const FPropertyChangedEvent& Event)
{
	SaveProjectSettings();
}

void SInventoryIconStudio::HandleObjectPropertyChanged(UObject* Object, FPropertyChangedEvent& Event)
{
	// The mesh's pictures are taken again when what it's drawn with has changed. Not while a value is still being dragged, as taking
	// them waits for the mesh's shaders.
	const bool bStillChanging = (Event.ChangeType & EPropertyChangeType::Interactive) != 0;
	if (!bStillChanging && Renderer->Uses(Object))
	{
		bMeshChanged = true;
	}
	if (!bStillChanging && Pinned.Renderer.IsValid() && Pinned.Renderer->Uses(Object))
	{
		Pinned.bMeshChanged = true;
	}

	// A style edited under the Style tab is one of the assets Save saves, even after another item with another style is shown.
	if (Object && Object == Style.Get())
	{
		NoteChangedAsset(Object);
	}
}

void SInventoryIconStudio::HandleObjectsReplaced(const TMap<UObject*, UObject*>& Replaced)
{
	// Compiling a widget Blueprint replaces every widget made from it, the grid's and those inside it alike, so the grid is built again.
	if (GridWidget.IsValid())
	{
		bGridBuilt = false;
	}
}

void SInventoryIconStudio::SaveProjectSettings()
{
	if (!GetMutableDefault<UInventoryEditorSettings>()->TryUpdateDefaultConfigFile())
	{
		InventoryEditor::Notify(LOCTEXT("SettingsNotSaved", "The setting couldn't be saved to Config/DefaultEditor.ini, so it lasts only until the editor closes. Check that the file isn't read-only."));
	}
}

#undef LOCTEXT_NAMESPACE
