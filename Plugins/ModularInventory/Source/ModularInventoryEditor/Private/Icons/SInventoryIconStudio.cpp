#include "Icons/SInventoryIconStudio.h"

#include "AssetToolsModule.h"
#include "Brushes/SlateColorBrush.h"
#include "Editor.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "Framework/Application/SlateApplication.h"
#include "Framework/Docking/TabManager.h"
#include "IAssetTools.h"
#include "IDetailsView.h"
#include "InputCoreTypes.h"
#include "Modules/ModuleManager.h"
#include "PropertyEditorModule.h"
#include "Rendering/DrawElements.h"
#include "ScopedTransaction.h"
#include "Styling/AppStyle.h"
#include "Styling/CoreStyle.h"
#include "Styling/StyleColors.h"
#include "TextureResource.h"
#include "UObject/Package.h"
#include "Widgets/Docking/SDockTab.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SCheckBox.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScaleBox.h"
#include "Widgets/Layout/SSpacer.h"
#include "Widgets/Layout/SSplitter.h"
#include "Widgets/Layout/SWidgetSwitcher.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SLeafWidget.h"
#include "Widgets/SNullWidget.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

#include "Assets/InventoryAssetFactories.h"
#include "Data/InventoryItemDefinition.h"
#include "Icons/InventoryIconGenerator.h"
#include "Icons/InventoryIconStyle.h"
#include "InventoryEditorSettings.h"
#include "InventoryEditorStyle.h"
#include "ModularInventoryEditor.h"
#include "Widgets/InventoryGridWidget.h"

#define LOCTEXT_NAMESPACE "InventoryIconStudio"

namespace InventoryIconStudio
{
	FName TabName()
	{
		static const FName Name(TEXT("ModularInventoryIconStudio"));
		return Name;
	}

	/** The studio in the tab, while it's open. */
	TWeakPtr<SInventoryIconStudio> OpenStudio;

	/** The cells of the In Inventory view's grid, in pixels, when the project has no grid widget to draw them with. */
	constexpr float PlainCellSize = 64.0f;

	/** How far a drag turns the mesh at a time while Shift is held, in degrees. */
	constexpr double RotationSnap = 15.0;

	/** How long after the wheel last turned its zooming still counts as the same step to undo, in seconds. */
	constexpr double ZoomUndoDelay = 0.4;

	// The stripe each section wears, so the three are told apart at a glance.
	const FLinearColor ItemColor = FLinearColor(FColor(47, 129, 247));
	const FLinearColor StyleColor = FLinearColor(FColor(210, 153, 34));
	const FLinearColor ProjectColor = FLinearColor(FColor(163, 113, 247));

	DECLARE_DELEGATE_ThreeParams(FOnIconDragged, FVector2D /*Delta*/, bool /*bMove*/, bool /*bSnap*/);
	DECLARE_DELEGATE_OneParam(FOnIconZoomed, float /*WheelDelta*/);
	DECLARE_DELEGATE_OneParam(FOnIconPicked, FVector2D /*Position*/);
	DECLARE_DELEGATE_RetVal_OneParam(FReply, FOnIconKey, const FKeyEvent& /*KeyEvent*/);

	/** White, so whatever draws it tints it with a color. */
	const FSlateBrush* WhiteBrush()
	{
		static const FSlateColorBrush Brush(FLinearColor::White);
		return &Brush;
	}

	/**
	 * Draws the icon as large as it fits, on a backdrop. Drags are reported as fractions of the icon's size, so they feel the same at any
	 * size, and a click while picking as a place on the icon: 0 at its left and top, 1 at its right and bottom. A drag lasts for as long as
	 * it has the mouse captured. Keys reach it once it has been clicked, so typing in a field never sets one off.
	 */
	class SIconPreview : public SLeafWidget
	{
	public:
		SLATE_BEGIN_ARGS(SIconPreview) {}
			SLATE_ATTRIBUTE(const FSlateBrush*, Brush)
			SLATE_ATTRIBUTE(FLinearColor, BackdropColor)
			SLATE_ATTRIBUTE(bool, IsPicking)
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
			return true;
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
		/** Centered, as large as fits. False until there's an icon to show. */
		static bool GetIconRect(const FGeometry& Geometry, const FSlateBrush* Icon, FVector2D& OutPosition, FVector2D& OutSize)
		{
			if (!Icon || !Icon->GetResourceObject())
			{
				return false;
			}

			const FVector2D ImageSize(Icon->GetImageSize());
			const FVector2D Area(Geometry.GetLocalSize());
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
		FSimpleDelegate OnDragStarted;
		FOnIconDragged OnDragged;
		FSimpleDelegate OnDragEnded;
		FOnIconZoomed OnZoomed;
		FOnIconPicked OnPicked;
		FOnIconKey OnKeyPressed;
		FOnIconKey OnKeyReleased;
	};

	/**
	 * The In Inventory view's grid for a project without a grid widget of its own: flat cells, one more than the item's on every side,
	 * with the icon over the item's.
	 */
	class SPlainGrid : public SLeafWidget
	{
	public:
		SLATE_BEGIN_ARGS(SPlainGrid)
			: _Icon(nullptr)
			, _Cells(1, 1)
		{}
			SLATE_ARGUMENT(const FSlateBrush*, Icon)
			SLATE_ARGUMENT(FIntPoint, Cells)
			SLATE_ATTRIBUTE(FLinearColor, CellColor)
		SLATE_END_ARGS()

		void Construct(const FArguments& InArgs)
		{
			Icon = InArgs._Icon;
			Cells = InArgs._Cells;
			CellColor = InArgs._CellColor;
		}

		virtual FVector2D ComputeDesiredSize(float LayoutScaleMultiplier) const override
		{
			return FVector2D(Cells + FIntPoint(2, 2)) * PlainCellSize;
		}

		virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
			FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override
		{
			const FIntPoint GridSize = Cells + FIntPoint(2, 2);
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

			if (Icon && Icon->GetResourceObject())
			{
				const FVector2D Position(PlainCellSize, PlainCellSize);
				const FVector2D Extent = FVector2D(Cells) * PlainCellSize;
				FSlateDrawElement::MakeBox(OutDrawElements, LayerId + 2, AllottedGeometry.ToPaintGeometry(Extent, FSlateLayoutTransform(Position)), Icon);
			}
			return LayerId + 2;
		}

	private:
		const FSlateBrush* Icon = nullptr;
		FIntPoint Cells = FIntPoint(1, 1);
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

	/**
	 * One of the three sections of settings: a stripe of its color, what it's called, how far a change in it reaches, any buttons of
	 * its own, and the settings below.
	 */
	TSharedRef<SWidget> MakeSection(const FLinearColor& Color, const TAttribute<FText>& Title, const TAttribute<FText>& Reach, const TSharedRef<SWidget>& Buttons, const TSharedRef<SWidget>& Settings)
	{
		return SNew(SBorder)
			.BorderImage(WhiteBrush())
			.BorderBackgroundColor(FStyleColors::Panel)
			.Padding(0.0f)
			[
				SNew(SVerticalBox)
				+ SVerticalBox::Slot()
				.AutoHeight()
				[
					SNew(SBorder)
					.BorderImage(WhiteBrush())
					.BorderBackgroundColor(FStyleColors::Header)
					.Padding(0.0f)
					[
						SNew(SHorizontalBox)
						+ SHorizontalBox::Slot()
						.AutoWidth()
						[
							SNew(SBox)
							.WidthOverride(4.0f)
							[
								SNew(SBorder)
								.BorderImage(WhiteBrush())
								.BorderBackgroundColor(FSlateColor(Color))
							]
						]
						+ SHorizontalBox::Slot()
						.FillWidth(1.0f)
						.Padding(10.0f, 6.0f)
						[
							SNew(SVerticalBox)
							+ SVerticalBox::Slot()
							.AutoHeight()
							[
								SNew(STextBlock)
								.Text(Title)
								.Font(FCoreStyle::GetDefaultFontStyle(TEXT("Bold"), 10))
							]
							+ SVerticalBox::Slot()
							.AutoHeight()
							.Padding(0.0f, 2.0f, 0.0f, 0.0f)
							[
								SNew(STextBlock)
								.Text(Reach)
								.Font(FCoreStyle::GetDefaultFontStyle(TEXT("Regular"), 9))
								.ColorAndOpacity(FSlateColor::UseSubduedForeground())
								.AutoWrapText(true)
							]
						]
						+ SHorizontalBox::Slot()
						.AutoWidth()
						.VAlign(VAlign_Center)
						.Padding(0.0f, 0.0f, 8.0f, 0.0f)
						[
							Buttons
						]
					]
				]
				+ SVerticalBox::Slot()
				.FillHeight(1.0f)
				[
					Settings
				]
			];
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
		.SetTooltipText(LOCTEXT("TabTooltip", "Frames, styles and generates item icons. Edit Item Icon opens it on the items you choose."))
		.SetIcon(FSlateIcon(FInventoryEditorStyle::GetStyleSetName(), "ModularInventory.GenerateIcons"))
		.SetMenuType(ETabSpawnerMenuType::Hidden);

	// Room for the preview beside the three sections when the tab first opens in a window of its own.
	FTabManager::RegisterDefaultTabWindowSize(FTabId(InventoryIconStudio::TabName()), FVector2D(1180.0, 780.0));
}

void SInventoryIconStudio::UnregisterTab()
{
	if (FSlateApplication::IsInitialized())
	{
		FGlobalTabmanager::Get()->UnregisterNomadTabSpawner(InventoryIconStudio::TabName());
		FTabManager::UnregisterDefaultTabWindowSize(FTabId(InventoryIconStudio::TabName()));
	}
}

void SInventoryIconStudio::Open(TConstArrayView<UInventoryItemDefinition*> Items)
{
	FGlobalTabmanager::Get()->TryInvokeTab(FTabId(InventoryIconStudio::TabName()));
	const TSharedPtr<SInventoryIconStudio> Studio = InventoryIconStudio::OpenStudio.Pin();
	if (Studio.IsValid())
	{
		Studio->SetItems(Items);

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

	ChildSlot
	[
		SNew(SSplitter)
		.Orientation(Orient_Horizontal)
		+ SSplitter::Slot()
		.Value(0.56f)
		[
			MakePreviewColumn()
		]
		+ SSplitter::Slot()
		.Value(0.44f)
		[
			MakeSettingsColumn()
		]
	];

	RefreshStyle();
}

SInventoryIconStudio::~SInventoryIconStudio()
{
	FCoreUObjectDelegates::OnObjectPropertyChanged.RemoveAll(this);
	FCoreUObjectDelegates::OnObjectsReplaced.RemoveAll(this);
	if (UObjectInitialized())
	{
		GetMutableDefault<UInventoryEditorSettings>()->OnSettingChanged().Remove(SettingsChangedHandle);
	}

	// The grid's widget goes before the world it was made in.
	if (GridHost.IsValid())
	{
		GridHost->SetContent(SNullWidget::NullWidget);
	}
	GridWidget.Reset();
}

TSharedRef<SWidget> SInventoryIconStudio::MakePreviewColumn()
{
	return SNew(SVerticalBox)

		// Which item, and how the preview shows it.
		+ SVerticalBox::Slot()
		.AutoHeight()
		.Padding(8.0f, 8.0f, 8.0f, 0.0f)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot()
			.AutoWidth()
			.VAlign(VAlign_Center)
			[
				SNew(SButton)
				.Text(LOCTEXT("Previous", "Previous"))
				.ToolTipText(LOCTEXT("PreviousTooltip", "Shows the item before this one. Page Up does too, once the preview has been clicked."))
				.Visibility_Lambda([this]() { return HasSeveralItems() ? EVisibility::Visible : EVisibility::Collapsed; })
				.OnClicked(this, &SInventoryIconStudio::HandleStepClicked, -1)
			]
			+ SHorizontalBox::Slot()
			.AutoWidth()
			.VAlign(VAlign_Center)
			.Padding(4.0f, 0.0f, 0.0f, 0.0f)
			[
				SNew(SButton)
				.Text(LOCTEXT("Next", "Next"))
				.ToolTipText(LOCTEXT("NextTooltip", "Shows the item after this one. Page Down does too, once the preview has been clicked."))
				.Visibility_Lambda([this]() { return HasSeveralItems() ? EVisibility::Visible : EVisibility::Collapsed; })
				.OnClicked(this, &SInventoryIconStudio::HandleStepClicked, 1)
			]
			+ SHorizontalBox::Slot()
			.FillWidth(1.0f)
			.VAlign(VAlign_Center)
			.Padding(8.0f, 0.0f)
			[
				SNew(STextBlock)
				.Text(this, &SInventoryIconStudio::GetItemText)
				.Font(FCoreStyle::GetDefaultFontStyle(TEXT("Bold"), 11))
			]
			+ SHorizontalBox::Slot()
			.AutoWidth()
			.VAlign(VAlign_Center)
			[
				MakeViewChoice(EView::Icon, LOCTEXT("IconView", "Icon"), LOCTEXT("IconViewTooltip", "The icon as large as it fits, to frame it: drag, right-drag and scroll here."))
			]
			+ SHorizontalBox::Slot()
			.AutoWidth()
			.VAlign(VAlign_Center)
			[
				MakeViewChoice(EView::InInventory, LOCTEXT("InventoryView", "In Inventory"), LOCTEXT("InventoryViewTooltip", "The icon on a grid, at the size an inventory draws it: on the project settings' Inventory Preview Widget, or on a plain grid while that's empty."))
			]
			+ SHorizontalBox::Slot()
			.AutoWidth()
			.VAlign(VAlign_Center)
			.Padding(12.0f, 0.0f, 0.0f, 0.0f)
			[
				MakeBackdropChoice(EBackdrop::Dark, LOCTEXT("DarkBackdrop", "Dark"), LOCTEXT("DarkBackdropTooltip", "Shows the icon on a dark tile. Only the preview changes, never the icon."))
			]
			+ SHorizontalBox::Slot()
			.AutoWidth()
			.VAlign(VAlign_Center)
			[
				MakeBackdropChoice(EBackdrop::Grey, LOCTEXT("GreyBackdrop", "Grey"), LOCTEXT("GreyBackdropTooltip", "Shows the icon on a grey tile, where dark edges and light ones both show. Only the preview changes, never the icon."))
			]
			+ SHorizontalBox::Slot()
			.AutoWidth()
			.VAlign(VAlign_Center)
			[
				MakeBackdropChoice(EBackdrop::Light, LOCTEXT("LightBackdrop", "Light"), LOCTEXT("LightBackdropTooltip", "Shows the icon on a light tile. Only the preview changes, never the icon."))
			]
		]

		// The preview.
		+ SVerticalBox::Slot()
		.FillHeight(1.0f)
		.Padding(8.0f)
		[
			SNew(SWidgetSwitcher)
			.WidgetIndex_Lambda([this]() { return View == EView::Icon ? 0 : 1; })
			+ SWidgetSwitcher::Slot()
			[
				SNew(SOverlay)
				+ SOverlay::Slot()
				[
					SAssignNew(Preview, InventoryIconStudio::SIconPreview)
					.Brush(this, &SInventoryIconStudio::GetPreviewBrush)
					.BackdropColor(this, &SInventoryIconStudio::GetBackdropColor)
					.IsPicking_Lambda([this]() { return bPickingColor; })
					.OnDragStarted(this, &SInventoryIconStudio::HandleDragStarted)
					.OnDragged(this, &SInventoryIconStudio::HandleDragged)
					.OnDragEnded(this, &SInventoryIconStudio::HandleDragEnded)
					.OnZoomed(this, &SInventoryIconStudio::HandleZoomed)
					.OnPicked(this, &SInventoryIconStudio::HandlePicked)
					.OnKeyPressed(this, &SInventoryIconStudio::HandleKeyDown)
					.OnKeyReleased(this, &SInventoryIconStudio::HandleKeyUp)
				]
				+ SOverlay::Slot()
				.HAlign(HAlign_Left)
				.VAlign(VAlign_Top)
				.Padding(8.0f)
				[
					SNew(STextBlock)
					.Text(LOCTEXT("SavedIcon", "Saved icon"))
					.Font(FCoreStyle::GetDefaultFontStyle(TEXT("Bold"), 10))
					.Visibility_Lambda([this]() { return bComparing && SavedBrush.GetResourceObject() ? EVisibility::HitTestInvisible : EVisibility::Collapsed; })
				]
			]
			+ SWidgetSwitcher::Slot()
			[
				SNew(SBorder)
				.BorderImage(InventoryIconStudio::WhiteBrush())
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

		+ SVerticalBox::Slot()
		.AutoHeight()
		.Padding(8.0f, 0.0f)
		[
			SNew(STextBlock)
			.Text(this, &SInventoryIconStudio::GetHintText)
			.ColorAndOpacity(FSlateColor::UseSubduedForeground())
			.AutoWrapText(true)
		]
		+ SVerticalBox::Slot()
		.AutoHeight()
		.Padding(8.0f, 6.0f, 8.0f, 0.0f)
		[
			SNew(STextBlock)
			.Text(this, &SInventoryIconStudio::GetStatusText)
			.AutoWrapText(true)
		]

		// What can be done to this item's icon.
		+ SVerticalBox::Slot()
		.AutoHeight()
		.Padding(8.0f)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot()
			.AutoWidth()
			[
				SNew(SButton)
				.Text(LOCTEXT("ResetFraming", "Reset Framing"))
				.ToolTipText(LOCTEXT("ResetFramingTooltip", "Puts the mesh back the way a new icon frames it: turned by the style's Default Rotation, fitted and centered. Changes this item only. F does too, once the preview has been clicked."))
				.IsEnabled(this, &SInventoryIconStudio::HasMesh)
				.OnClicked(this, &SInventoryIconStudio::HandleResetFramingClicked)
			]
			+ SHorizontalBox::Slot()
			.AutoWidth()
			.Padding(4.0f, 0.0f, 0.0f, 0.0f)
			[
				SNew(SButton)
				.Text(LOCTEXT("Rotate", "Rotate 90\u00B0"))
				.ToolTipText(LOCTEXT("RotateTooltip", "Turns the mesh a quarter of the way round in the picture, to stand a long item up or lay it down. Changes this item only. R does too, once the preview has been clicked."))
				.IsEnabled(this, &SInventoryIconStudio::HasMesh)
				.OnClicked(this, &SInventoryIconStudio::HandleRotateClicked)
			]
			+ SHorizontalBox::Slot()
			.AutoWidth()
			.Padding(4.0f, 0.0f, 0.0f, 0.0f)
			[
				SNew(SButton)
				.Text_Lambda([this]() { return bPickingColor ? LOCTEXT("CancelPick", "Cancel Pick") : LOCTEXT("PickColor", "Pick Kept Color"); })
				.ToolTipText(LOCTEXT("PickColorTooltip", "Then click a color on the mesh, such as a colored label: this item's icon keeps that color while the style, or this item's Saturation, takes the color out of the rest. It's added to Kept Colors under This Item. The preview shows the mesh's own colors until you click."))
				.IsEnabled(this, &SInventoryIconStudio::HasMesh)
				.OnClicked(this, &SInventoryIconStudio::HandlePickColorClicked)
			]
			+ SHorizontalBox::Slot()
			.FillWidth(1.0f)
			[
				SNew(SSpacer)
			]
			+ SHorizontalBox::Slot()
			.AutoWidth()
			.Padding(0.0f, 0.0f, 4.0f, 0.0f)
			[
				SNew(SButton)
				.Text(LOCTEXT("Revert", "Revert"))
				.ToolTipText(LOCTEXT("RevertTooltip", "Puts everything under This Item back to what the item's saved icon was made with."))
				.IsEnabled(this, &SInventoryIconStudio::CanRevert)
				.OnClicked(this, &SInventoryIconStudio::HandleRevertClicked)
			]
			+ SHorizontalBox::Slot()
			.AutoWidth()
			[
				SNew(SButton)
				.ButtonStyle(FAppStyle::Get(), "PrimaryButton")
				.Text(LOCTEXT("Generate", "Generate Icon"))
				.ToolTipText(LOCTEXT("GenerateTooltip", "Renders this item's icon as the preview shows it and writes it to the item's icon texture, with everything under This Item. Enter does too, once the preview has been clicked."))
				.IsEnabled(this, &SInventoryIconStudio::HasMesh)
				.OnClicked(this, &SInventoryIconStudio::HandleGenerateClicked)
			]
		];
}

TSharedRef<SWidget> SInventoryIconStudio::MakeSettingsColumn()
{
	return SNew(SSplitter)
		.Orientation(Orient_Vertical)
		+ SSplitter::Slot()
		.Value(0.3f)
		[
			InventoryIconStudio::MakeSection(InventoryIconStudio::ItemColor,
				LOCTEXT("ItemSection", "This Item"),
				TAttribute<FText>::Create(TAttribute<FText>::FGetter::CreateSP(this, &SInventoryIconStudio::GetItemSectionReach)),
				SNullWidget::NullWidget,
				ItemDetails.ToSharedRef())
		]
		+ SSplitter::Slot()
		.Value(0.5f)
		[
			InventoryIconStudio::MakeSection(InventoryIconStudio::StyleColor,
				TAttribute<FText>::Create(TAttribute<FText>::FGetter::CreateSP(this, &SInventoryIconStudio::GetStyleSectionTitle)),
				TAttribute<FText>::Create(TAttribute<FText>::FGetter::CreateSP(this, &SInventoryIconStudio::GetStyleSectionReach)),
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot()
				.AutoWidth()
				[
					SNew(SButton)
					.Text(LOCTEXT("CreateStyle", "Create Icon Style..."))
					.ToolTipText(LOCTEXT("CreateStyleTooltip", "Makes an Icon Style asset where you choose, and makes it the project's Default Icon Style, so every icon without a style of its own uses it. It starts out looking like the built-in look."))
					.Visibility_Lambda([this]() { return HasStyleAsset() ? EVisibility::Collapsed : EVisibility::Visible; })
					.OnClicked(this, &SInventoryIconStudio::HandleCreateStyleClicked)
				]
				+ SHorizontalBox::Slot()
				.AutoWidth()
				.Padding(4.0f, 0.0f, 0.0f, 0.0f)
				[
					SNew(SButton)
					.Text(LOCTEXT("UpdateIcons", "Update Icons"))
					.ToolTipText(LOCTEXT("UpdateIconsTooltip", "Generates again every icon in the project that uses this style, each with its own saved framing, so they all show the style as it is now. Hand-made icons are left alone. Not while the game is playing in the editor."))
					.IsEnabled_Lambda([]() { return !GEditor || GEditor->PlayWorld == nullptr; })
					.OnClicked(this, &SInventoryIconStudio::HandleUpdateStyleIconsClicked)
				],
				StyleDetails.ToSharedRef())
		]
		+ SSplitter::Slot()
		.Value(0.2f)
		[
			InventoryIconStudio::MakeSection(InventoryIconStudio::ProjectColor,
				LOCTEXT("ProjectSection", "Project"),
				LOCTEXT("ProjectReach", "Changes here change every generated icon in the project, once the icons are generated again."),
				SNew(SButton)
				.Text(LOCTEXT("AllSettings", "All Settings..."))
				.ToolTipText(LOCTEXT("AllSettingsTooltip", "Opens Project Settings > Plugins > Modular Inventory, which also has where icons are saved and how assets are named."))
				.OnClicked_Lambda([]()
				{
					UInventoryEditorSettings::Open();
					return FReply::Handled();
				}),
				ProjectDetails.ToSharedRef())
		];
}

TSharedRef<SWidget> SInventoryIconStudio::MakeViewChoice(EView Choice, const FText& Label, const FText& Tooltip)
{
	return SNew(SCheckBox)
		.Style(FAppStyle::Get(), "ToggleButtonCheckbox")
		.ToolTipText(Tooltip)
		.IsChecked_Lambda([this, Choice]() { return View == Choice ? ECheckBoxState::Checked : ECheckBoxState::Unchecked; })
		.OnCheckStateChanged_Lambda([this, Choice](ECheckBoxState State)
		{
			View = Choice;
			bPickingColor = false;
		})
		[
			SNew(STextBlock)
			.Text(Label)
			.Margin(FMargin(8.0f, 2.0f))
		];
}

TSharedRef<SWidget> SInventoryIconStudio::MakeBackdropChoice(EBackdrop Choice, const FText& Label, const FText& Tooltip)
{
	return SNew(SCheckBox)
		.Style(FAppStyle::Get(), "ToggleButtonCheckbox")
		.ToolTipText(Tooltip)
		.IsChecked_Lambda([this, Choice]() { return Backdrop == Choice ? ECheckBoxState::Checked : ECheckBoxState::Unchecked; })
		.OnCheckStateChanged_Lambda([this, Choice](ECheckBoxState State) { Backdrop = Choice; })
		[
			SNew(STextBlock)
			.Text(Label)
			.Margin(FMargin(8.0f, 2.0f))
		];
}

// Items
void SInventoryIconStudio::SetItems(TConstArrayView<UInventoryItemDefinition*> Items)
{
	// An item that's open already keeps what was being edited for it.
	TArray<FEntry> NewEntries;
	for (UInventoryItemDefinition* Item : Items)
	{
		const bool bListed = NewEntries.ContainsByPredicate([Item](const FEntry& Entry) { return Entry.Item.Get() == Item; });
		if (!Item || bListed)
		{
			continue;
		}

		const FEntry* Existing = Entries.FindByPredicate([Item](const FEntry& Entry) { return Entry.Item.Get() == Item; });
		FEntry& Entry = NewEntries.AddDefaulted_GetRef();
		Entry.Item = Item;
		if (Existing)
		{
			Entry.Recipe = Existing->Recipe;
		}
	}

	Entries = MoveTemp(NewEntries);
	EntryIndex = INDEX_NONE;
	ShowEntry(0);
}

void SInventoryIconStudio::ShowEntry(int32 Index)
{
	// What was being done to the item shown until now is over.
	EndGesture();

	EntryIndex = Entries.IsValidIndex(Index) ? Index : INDEX_NONE;
	bPickingColor = false;
	bComparing = false;

	if (EntryIndex != INDEX_NONE)
	{
		FEntry& Entry = Entries[EntryIndex];
		const UInventoryItemDefinition* Item = Entry.Item.Get();
		if (!Entry.Recipe && Item)
		{
			// Transactional, so that changes to it can be undone.
			Entry.Recipe.Reset(NewObject<UInventoryIconRecipe>(GetTransientPackage(), NAME_None, RF_Transient | RF_Transactional));
			Entry.Recipe->Framing = InventoryIcons::GetFraming(*Item);
			Entry.Recipe->Look = InventoryIcons::GetItemLook(*Item);
		}
	}

	ItemDetails->SetObject(GetRecipe());
	RefreshItemAssets();
	RefreshStyle();
}

UInventoryItemDefinition* SInventoryIconStudio::GetItem() const
{
	return Entries.IsValidIndex(EntryIndex) ? Entries[EntryIndex].Item.Get() : nullptr;
}

UInventoryIconRecipe* SInventoryIconStudio::GetRecipe() const
{
	return Entries.IsValidIndex(EntryIndex) ? Entries[EntryIndex].Recipe.Get() : nullptr;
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

bool SInventoryIconStudio::MatchesSavedIcon() const
{
	const UInventoryIconRecipe* Recipe = GetRecipe();
	const UInventoryIconRecipe* Saved = FindSavedRecipe();
	return Recipe && Saved && Recipe->Framing == Saved->Framing && Recipe->Look == Saved->Look;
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

	RefreshStyle();
	RefreshItemAssets();

	UInventoryItemDefinition* Definition = GetItem();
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
		RenderPreview(Definition, Mesh, Size, Seed, Mode);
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
	const FIntPoint Cells = Definition ? InventoryIcons::GetCells(*Definition) : FIntPoint(1, 1);

	// Compiling the grid widget's Blueprint replaces every widget made from it, which leaves this one of an old class, or drawn with
	// something other than what's in the view.
	const bool bReplaced = GridWidget.IsValid() && (GridWidget->GetClass() != WantedClass || GridWidget->GetCachedWidget() != GridSlate.Pin());

	// Built again for another item or another shape too, and for another grid widget.
	const bool bRebuild = !bGridBuilt || bReplaced || WantedClass != GridClass.Get() || Definition != GridItem.Get() || Cells != GridCells;
	if (bRebuild)
	{
		GridHost->SetContent(SNullWidget::NullWidget);
		GridWidget.Reset();
		GridSlate.Reset();
		GridClass = WantedClass;
		GridItem = Definition;
		GridCells = Cells;
		GridIcon.Reset();
		bGridBuilt = true;

		GridCellSize = InventoryIconStudio::PlainCellSize;
		if (WantedClass)
		{
			GridWidget.Reset(MakeGridWidget(WantedClass));
			GridCellSize = FMath::Max(GridWidget->GetCellSize(), 1.0f);
		}
	}

	if (bRebuild || bInventoryIconChanged)
	{
		bInventoryIconChanged = false;
		if (PreviewPixels.IsEmpty())
		{
			InventoryBrush.SetResourceObject(nullptr);
		}
		else
		{
			// Shrunk here to the size the grid draws it, as the saved icon's own smaller copies are when a widget draws it small. A grid
			// with cells larger than the icon's draws the icon as it is.
			const FIntPoint DrawnSize(FMath::RoundToInt(Cells.X * GridCellSize), FMath::RoundToInt(Cells.Y * GridCellSize));
			const bool bShrink = DrawnSize.X < PreviewSize.X && DrawnSize.Y < PreviewSize.Y;
			if (bShrink)
			{
				InventoryIconStudio::ShowPixels(InventoryTexture, InventoryBrush, DrawnSize, InventoryIconStudio::ShrinkIcon(PreviewPixels, PreviewSize, DrawnSize));
			}
			else
			{
				InventoryIconStudio::ShowPixels(InventoryTexture, InventoryBrush, PreviewSize, PreviewPixels);
			}
		}
	}

	// The grid widget is told again only when it's to draw another texture, as telling it builds its cells again.
	UTexture2D* Icon = InventoryBrush.GetResourceObject() ? InventoryTexture.Get() : nullptr;
	if (GridWidget.IsValid() && (bRebuild || Icon != GridIcon.Get()))
	{
		TArray<FInventoryItemPreview> Items;
		if (Definition && Icon)
		{
			FInventoryItemPreview& Item = Items.AddDefaulted_GetRef();
			Item.Definition = Definition;
			Item.Icon = Icon;
			Item.Cell = FIntPoint(1, 1);
		}
		GridWidget->SetDesignerPreview(Cells + FIntPoint(2, 2), Items);
	}
	GridIcon = Icon;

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
			GridHost->SetContent(
				SNew(InventoryIconStudio::SPlainGrid)
				.Icon(&InventoryBrush)
				.Cells(Cells)
				.CellColor(this, &SInventoryIconStudio::GetBackdropColor));
		}
	}
}

// What the widgets show
FText SInventoryIconStudio::GetItemText() const
{
	const UInventoryItemDefinition* Item = GetItem();
	if (!Item)
	{
		return Entries.IsEmpty() ? LOCTEXT("NoItemOpen", "No item is open") : LOCTEXT("ItemGone", "This item no longer exists");
	}
	if (!HasSeveralItems())
	{
		return FText::FromString(Item->GetName());
	}
	return FText::Format(LOCTEXT("ItemOfMany", "{0}  ({1} of {2})"), FText::FromString(Item->GetName()), EntryIndex + 1, Entries.Num());
}

FText SInventoryIconStudio::GetHintText() const
{
	if (View == EView::InInventory)
	{
		if (GridWidget.IsValid())
		{
			return LOCTEXT("InventoryHint", "The icon on the project's grid widget, as the preview would generate it. Frame it in the Icon view.");
		}
		return GetDefault<UInventoryEditorSettings>()->InventoryPreviewWidget.IsNull()
			? LOCTEXT("PlainGridHint", "The icon on a plain grid with cells of 64 pixels, as the preview would generate it. Set Inventory Preview Widget under Project to see it on your own grid. Frame it in the Icon view.")
			: LOCTEXT("UnusableGridHint", "The icon on a plain grid with cells of 64 pixels, as the preview would generate it. The Inventory Preview Widget under Project can't be used: it's abstract, or it couldn't be loaded. Frame it in the Icon view.");
	}
	if (bPickingColor)
	{
		return LOCTEXT("PickHint", "Click the color on the mesh for this item's icon to keep. Esc, or Cancel Pick, leaves it.");
	}
	return LOCTEXT("Controls", "Drag to turn the mesh, right-drag to move it, scroll to zoom. Hold Shift while dragging to turn it in steps of 15\u00B0. Once the preview has been clicked: F resets the framing, R rotates 90\u00B0, hold C to see the saved icon, Enter generates, Page Up and Page Down change item, Ctrl+Z and Ctrl+Y undo and redo.");
}

FText SInventoryIconStudio::GetStatusText() const
{
	const UInventoryItemDefinition* Definition = GetItem();
	if (!Definition)
	{
		return Entries.IsEmpty()
			? LOCTEXT("NoItem", "In the Content Browser, select one or more item definitions, right-click, and choose Edit Item Icon.")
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
	if (MatchesSavedIcon())
	{
		return FText::Format(LOCTEXT("UpToDateIcon", "{0} was generated with what This Item shows. Generate Icon renders it again ({1} x {2}), such as after its style changed."),
			FText::FromString(Icon->GetName()), Size.X, Size.Y);
	}
	return FText::Format(LOCTEXT("ChangedIcon", "This Item has changes that {0} doesn't have yet. Generate Icon updates it ({1} x {2})."),
		FText::FromString(Icon->GetName()), Size.X, Size.Y);
}

FText SInventoryIconStudio::GetItemSectionReach() const
{
	const UInventoryItemDefinition* Item = GetItem();
	return Item
		? FText::Format(LOCTEXT("ItemReach", "Changes here change only {0}'s icon, once you click Generate Icon."), FText::FromString(Item->GetName()))
		: LOCTEXT("ItemReachNoItem", "Changes here change only one item's icon.");
}

FText SInventoryIconStudio::GetStyleSectionTitle() const
{
	return Style.IsValid()
		? FText::Format(LOCTEXT("StyleSection", "Style: {0}"), FText::FromString(Style->GetName()))
		: LOCTEXT("BuiltInStyleSection", "Style: Built-in");
}

FText SInventoryIconStudio::GetStyleSectionReach() const
{
	if (!Style.IsValid())
	{
		return LOCTEXT("BuiltInStyleReach", "The look icons have without a style. It can't be changed: create an Icon Style to give icons a look of your own.");
	}

	const UInventoryIconRecipe* Recipe = GetRecipe();
	const bool bItemsOwn = Recipe && !Recipe->Look.Style.IsNull() && Recipe->Look.Style.Get() == Style.Get();
	return bItemsOwn
		? LOCTEXT("ItemStyleReach", "The style picked for this item under This Item. Changes here change every icon that uses it, once those icons are generated again: Update Icons does that.")
		: LOCTEXT("ProjectStyleReach", "The project's Default Icon Style. Changes here change every icon that uses it, once those icons are generated again: Update Icons does that.");
}

const FSlateBrush* SInventoryIconStudio::GetPreviewBrush() const
{
	return bComparing && SavedBrush.GetResourceObject() ? &SavedBrush : &PreviewBrush;
}

FLinearColor SInventoryIconStudio::GetBackdropColor() const
{
	switch (Backdrop)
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

bool SInventoryIconStudio::CanRevert() const
{
	return FindSavedRecipe() && !MatchesSavedIcon();
}

bool SInventoryIconStudio::HasStyleAsset() const
{
	return Style.IsValid();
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
	if (Key == EKeys::PageUp && HasSeveralItems())
	{
		return HandleStepClicked(-1);
	}
	if (Key == EKeys::PageDown && HasSeveralItems())
	{
		return HandleStepClicked(1);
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
FReply SInventoryIconStudio::HandleStepClicked(int32 Step)
{
	if (HasSeveralItems())
	{
		// Round to the other end past the first and the last.
		ShowEntry((FMath::Max(EntryIndex, 0) + Step + Entries.Num()) % Entries.Num());
	}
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
	const UInventoryIconRecipe* Saved = FindSavedRecipe();
	if (Recipe && Saved)
	{
		EndGesture();
		const FScopedTransaction Transaction(LOCTEXT("RevertIcon", "Revert Icon"));
		Recipe->Modify();
		Recipe->Framing = Saved->Framing;
		Recipe->Look = Saved->Look;
	}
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
		const UTexture2D* Icon = InventoryIcons::LoadIcon(*Definition);
		InventoryEditor::Notify(FText::Format(LOCTEXT("Generated", "Generated {0}. Save the changed assets to keep it."), FText::FromString(GetNameSafe(Icon))));
	}
	else
	{
		InventoryEditor::Notify(FText::Format(LOCTEXT("GenerateFailed", "{0} {1}"), FText::FromString(Definition->GetName()), Error));
	}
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
	InventoryIcons::GenerateIconsUsingStyle(Style.Get());
	return FReply::Handled();
}

void SInventoryIconStudio::HandleSettingsChanged(UObject* Settings, FPropertyChangedEvent& Event)
{
	bSettingsChanged = true;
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
