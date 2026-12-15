#pragma once

#include "CoreMinimal.h"

#include "Styling/SlateBrush.h"
#include "Styling/SlateColor.h"
#include "Types/SlateEnums.h"
#include "UObject/ObjectKey.h"
#include "UObject/SoftObjectPath.h"
#include "UObject/StrongObjectPtr.h"
#include "Widgets/SCompoundWidget.h"

#include "Icons/InventoryIconRecipe.h"
#include "Icons/InventoryIconRenderer.h"
#include "Icons/InventoryIconStudioHelpers.h"

class IDetailsView;
class SBox;
class SScrollBox;
class SSearchBox;
class UInventoryGridWidget;
class UInventoryIconStyle;
class UInventoryItemDefinition;
class UStaticMesh;
class UTexture2D;
struct FKeyEvent;
struct FPropertyChangedEvent;
struct FStreamableHandle;


/**
 * Frames, styles and generates item icons, with a preview that follows every change, in a tab that docks like any other.
 * Every item in the project is in a list beside the preview, and one click shows another. The settings for each item's icon are edited
 * on a copy, which Generate Icon writes to the item's icon. The copies last for the editor session, so neither another item, nor
 * opening the studio on others, nor closing it loses one.
 * What can be edited is under three tabs, each saying how far a change there reaches: this item's icon alone, every icon that uses the
 * style, or every generated icon in the project.
 * Compare shows a reference beside the item, at the same scale per cell: the item's saved icon, or an item pinned with its settings.
 */
class SInventoryIconStudio : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SInventoryIconStudio) {}
	SLATE_END_ARGS()

	/** Adds the studio's tab to the editor, and takes it away, with the settings it keeps for the editor session. The editor module does both. */
	static void RegisterTab();
	static void UnregisterTab();

	/**
	 * Opens the studio's tab, or brings it forward. With one item, it shows that item among every item in the project. With several, its
	 * list shows only those until that's cleared, and it shows the first. With none, it shows what it showed last.
	 */
	static void Open(TConstArrayView<UInventoryItemDefinition*> Items = TConstArrayView<UInventoryItemDefinition*>());

	void Construct(const FArguments& InArgs);
	virtual ~SInventoryIconStudio() override;

	//~ Begin SWidget Interface
	virtual void Tick(const FGeometry& AllottedGeometry, const double InCurrentTime, const float InDeltaTime) override;
	virtual FReply OnPreviewKeyDown(const FGeometry& MyGeometry, const FKeyEvent& InKeyEvent) override;
	virtual FReply OnKeyDown(const FGeometry& MyGeometry, const FKeyEvent& InKeyEvent) override;
	//~ End SWidget Interface

private:
	/** What the preview area shows. */
	enum class EView : uint8
	{
		/** The icon as large as it fits, to frame it. */
		Icon,

		/** The icon on a grid, at the size an inventory draws it. */
		InInventory
	};

	/** What's drawn behind the icon, to judge it on the kind of tile it will sit on. */
	enum class EBackdrop : uint8
	{
		Dark,
		Grey,
		Light
	};

	/** Which settings the settings column shows, by how far a change there reaches. In the order of the tabs. */
	enum class ETab : uint8
	{
		Item,
		Style,
		Project
	};

	/** What's changing the framing while the mouse or the wheel is at it. */
	enum class EGesture : uint8
	{
		None,

		/** The mesh is being dragged, for as long as the preview has the mouse. */
		Drag,

		/** The wheel is being turned, until it has been still for a moment. */
		Zoom
	};

	/** An item in the list: what the Asset Registry says of it, the item once it's loaded, and the state of its icon. */
	struct FListItem
	{
		FSoftObjectPath Path;
		FString Name;
		FString PackageName;
		TWeakObjectPtr<UInventoryItemDefinition> Item;

		/** Loading the item was asked for, and has finished. */
		bool bItemRequested = false;
		bool bItemLoaded = false;

		/** The icon whose loading was last asked for, and whether that has finished. */
		FSoftObjectPath RequestedIcon;
		bool bIconLoaded = false;

		/** The search and the opened items let it through, so it has a row on screen. */
		bool bListed = false;

		InventoryIconStudio::EIconKind Icon = InventoryIconStudio::EIconKind::Unknown;
		InventoryIconStudio::EItemState State = InventoryIconStudio::EItemState::Unknown;

		/** The style its generated icon uses, by path: its own, or else the project's Default Icon Style. Empty without a generated icon. */
		FSoftObjectPath IconStyle;
	};

	/** The pinned item's picture, for Compare: drawn with the settings it had when it was pinned, and with its style as it is now. */
	struct FPinnedPicture
	{
		/** A renderer of its own, so the pictures it keeps of the pinned item's mesh aren't taken again each time another item is shown. */
		TUniquePtr<FInventoryIconRenderer> Renderer;
		TStrongObjectPtr<UTexture2D> Texture;
		FSlateBrush Brush;
		TArray<FColor> Pixels;

		// The style the pinned settings use, and whether it has been looked for since something said it may have changed.
		TWeakObjectPtr<UInventoryIconStyle> Style;
		bool bStyleFound = false;
		bool bHadStyle = false;

		// What the picture was rendered from, to notice when it's out of date.
		TWeakObjectPtr<UInventoryItemDefinition> RenderedItem;
		TWeakObjectPtr<UStaticMesh> RenderedMesh;
		TWeakObjectPtr<const UInventoryIconStyle> RenderedStyle;
		uint32 RenderedStyleChange = 0;
		FIntPoint RenderedSize = FIntPoint::ZeroValue;
		uint32 RenderedSeed = 0;
		FInventoryIconFraming RenderedFraming;
		FInventoryIconItemLook RenderedLook;
		bool bSettingsChanged = true;
		bool bMeshChanged = false;
	};

	// Building
	TSharedRef<SWidget> MakeHeaderActions();
	TSharedRef<SWidget> MakeListColumn();
	TSharedRef<SWidget> MakePreviewColumn();
	TSharedRef<SWidget> MakeIconView();
	TSharedRef<SWidget> MakeSettingsColumn();
	TSharedRef<SWidget> MakeItemPanel();
	TSharedRef<SWidget> MakeStylePanel();
	TSharedRef<SWidget> MakeProjectPanel();
	TSharedRef<SWidget> MakeViewTab(EView Choice, const FText& Label, const FText& Tooltip);
	TSharedRef<SWidget> MakeSettingsTab(ETab Choice, const TAttribute<FText>& Label, const FText& Tooltip, const FSlateColor& Color);
	TSharedRef<SWidget> MakeBackdropSwatch(EBackdrop Choice, const FText& Tooltip);
	TSharedRef<SWidget> MakeListRow(const TSharedRef<FListItem>& Row);

	// The list
	/** Asks the Asset Registry for the project's items, and builds the list's rows again when one was added, removed or renamed. */
	void RefreshList();
	EActiveTimerReturnType HandleListTimer(double InCurrentTime, float InDeltaTime);

	/** A row for every item in the project, each shown while the search and the opened items let it through. */
	void BuildRows();

	/** Works out which items the search and the opened items let through. */
	void RebuildList();

	/** Loads, in the background, the listed items that aren't loaded yet, and the icons of those that are. */
	void LoadListItems();
	void LoadListIcons();
	void HandleItemsLoaded(const TArray<TSharedRef<FListItem>>& Rows);
	void HandleIconsLoaded(const TArray<TSharedRef<FListItem>>& Rows, const TArray<FSoftObjectPath>& Icons);

	/** Works out every listed item's state, how many have changes, and how many icons use each style. */
	void RefreshListStates();
	void RefreshListState(FListItem& Row) const;
	TSharedPtr<FListItem> FindListItem(const FSoftObjectPath& Path) const;

	/** Where the item shown is in the list as it's shown. INDEX_NONE when the search or the opened items leave it out. */
	int32 FindShownIndex() const;

	/** Shows the item Delta rows from the item shown, in the list as it's shown. */
	void StepThroughList(int32 Delta, bool bWrap, bool bFocusRow);
	void ShowListRow(int32 Index, bool bFocusRow);
	void ShowListItem(const TSharedRef<FListItem>& Row);

	/** Scrolls the item shown into view in the list, and gives its row the keyboard when bFocus. */
	void FocusShownRow(bool bFocus);
	void ClearSearch();

	/** Shows the item the studio showed last, once the list has it, unless something asked for another first. */
	void ShowRememberedItem();

	// The item shown
	/** Shows Items: see Open. */
	void OpenOn(TConstArrayView<UInventoryItemDefinition*> Items);
	void ShowItem(UInventoryItemDefinition* Item);
	UInventoryItemDefinition* GetItem() const;
	UInventoryIconRecipe* GetRecipe() const;

	/** The studio's copy of the item's settings, made from the session's when there is one, else from the item's icon. */
	UInventoryIconRecipe* FindOrMakeRecipe(UInventoryItemDefinition& Item);

	/** Writes the settings being edited to the session's copies, so they outlive the studio. */
	void SyncDrafts() const;

	/** Looks up the item's World Mesh and icon, once for everything that asks until the next tick. */
	void RefreshItemAssets();

	/** The recipe kept with the item's generated icon. Null for an item without one. */
	const UInventoryIconRecipe* FindSavedRecipe() const;

	/** What the studio knows of an item, to tell the state of its icon. bIconLoaded says the item's icon has finished loading. */
	InventoryIconStudio::FItemFacts MakeFacts(const UInventoryItemDefinition* Item, bool bIconLoaded) const;

	/** Finds the style the look being edited uses, again whenever something says it has changed, and shows it under the Style tab. */
	void RefreshStyle();
	const UInventoryIconStyle& GetStyle() const;

	void RenderPreview(UInventoryItemDefinition* Definition, UStaticMesh* Mesh, FIntPoint Size, uint32 Seed, EInventoryIconRender Mode);

	/** Keeps the In Inventory view showing the item on the project's grid widget, or on a plain grid without one. */
	void RefreshInventoryView(UInventoryItemDefinition* Definition);

	/** The project's grid widget to draw the In Inventory view with. Null when there's none that can be made. */
	UClass* FindGridClass();
	UInventoryGridWidget* MakeGridWidget(UClass* InGridClass);

	// Compare
	/** Keeps the pinned item's picture up to date while Compare or C shows it, and lets it go once nothing's pinned. */
	void RefreshPinnedPicture();
	UInventoryItemDefinition* GetPinnedItem() const;
	bool HasPin() const { return GetPinnedItem() != nullptr; }

	/** What the reference is drawn with: the pinned item's picture, or else the item's saved icon. Null when there's neither to draw. */
	const FSlateBrush* GetReferenceBrush() const;

	/** The cells the reference fills: the pinned item's, or else the item's own. */
	FIntPoint GetReferenceCells() const;
	FIntPoint GetItemCells() const;

	/** The cells both sides of Compare make room for, so that a cell is the same size on both. None while not comparing. */
	FIntPoint GetFitCells() const;

	/** The cells of what the preview shows: the reference's while C is held, else the item's. */
	FIntPoint GetPreviewCells() const;

	/** The pinned item is the one shown, and its settings here aren't those it was pinned with. */
	bool CanRestore() const;

	// Saving, and what's remembered
	/** Notes an asset the studio changed, for Save. */
	static void NoteChangedAsset(UObject* Asset);
	static void NoteGeneratedIcon(const UInventoryItemDefinition& Item);

	/** The assets Save saves: those the studio changed, and the style under the Style tab, that are unsaved. One for each package. */
	TArray<UObject*> GetUnsavedAssets() const;

	void LoadRememberedState();
	void RememberState() const;

	// What the widgets show
	FText GetItemText() const;
	FText GetItemPathText() const;
	FText GetHintText() const;
	FText GetHintTooltip() const;
	FSlateColor GetHintColor() const;
	FText GetStatusText() const;
	FText GetStatusTooltip() const;
	FText GetMessageText() const;
	EVisibility GetMessageVisibility() const;
	FText GetMessageActionText() const;
	EVisibility GetMessageActionVisibility() const;
	FText GetItemReachText() const;
	FText GetStyleTabLabel() const;
	FText GetStyleNameText() const;
	FText GetStyleUseText() const;
	FText GetStyleReachText() const;
	FText GetSaveText() const;
	FText GetSaveTooltip() const;
	FText GetListCountText() const;
	FText GetOpenedText() const;
	FText GetEmptyListText() const;
	FText GetChangedCountText() const;
	FText GetGenerateAllTooltip() const;
	FText GetListItemTooltip(TSharedRef<FListItem> Row) const;
	FText GetReferenceCaption() const;
	FText GetReferenceCaptionTooltip() const;
	FText GetCurrentCaption() const;
	FText GetReferenceMessage() const;
	FText GetReferenceLabel() const;
	const FSlateBrush* GetPreviewBrush() const;
	FLinearColor GetBackdropColor() const;
	static FLinearColor GetBackdropColorFor(EBackdrop Choice);
	bool IsShownListItem(TSharedRef<FListItem> Row) const;
	bool IsView(EView Choice) const { return View == Choice; }
	bool IsTab(ETab Choice) const { return Tab == Choice; }
	bool HasItem() const;
	bool HasMesh() const { return ItemMesh.IsValid(); }
	bool CanRevert() const;
	bool HasStyleAsset() const;
	bool IsStyleUnsaved() const;
	bool HasUnsavedAssets() const;

	/** Starts a drag or a run of the wheel on Recipe's framing, after ending the one under way. */
	void BeginGesture(EGesture InGesture, UInventoryIconRecipe& Recipe);

	/**
	 * Ends the drag or the run of the wheel that's under way, and records it as one step to undo: from the framing it started at to
	 * the one it reached. A step is recorded as it ends rather than kept open meanwhile, so that none is ever left open between two
	 * events, where it would take in whatever else the editor does.
	 */
	void EndGesture();

	// What the preview reports
	void HandleDragStarted();
	void HandleDragged(FVector2D Delta, bool bMove, bool bSnap);
	void HandleDragEnded();
	void HandleZoomed(float WheelDelta);
	void HandlePicked(FVector2D Position);
	FReply HandleKeyDown(const FKeyEvent& KeyEvent);
	FReply HandleKeyUp(const FKeyEvent& KeyEvent);

	// Buttons
	FReply HandleListItemClicked(TSharedRef<FListItem> Row);
	FReply HandleClearOpenedClicked();
	FReply HandleViewClicked(EView Choice);
	FReply HandleCompareClicked();
	FReply HandlePinClicked();
	FReply HandleUnpinClicked();
	FReply HandleRestoreClicked();
	FReply HandleBackdropClicked(EBackdrop Choice);
	FReply HandleTabClicked(ETab Choice);
	FReply HandleSaveClicked();
	FReply HandleBrowseClicked();
	FReply HandleMessageActionClicked();
	FReply HandleResetFramingClicked();
	FReply HandleRotateClicked();
	FReply HandlePickColorClicked();
	FReply HandleRevertClicked();
	FReply HandleGenerateClicked();
	FReply HandleGenerateAllClicked();
	FReply HandleCreateStyleClicked();
	FReply HandleUpdateStyleIconsClicked();
	FReply HandleBrowseStyleClicked();

	void HandleSearchChanged(const FText& Text);
	void HandleSearchCommitted(const FText& Text, ETextCommit::Type CommitType);
	void HandleSettingsChanged(UObject* Settings, FPropertyChangedEvent& Event);
	void HandleProjectSettingsEdited(const FPropertyChangedEvent& Event);
	void HandleObjectPropertyChanged(UObject* Object, FPropertyChangedEvent& Event);
	void HandleObjectsReplaced(const TMap<UObject*, UObject*>& Replaced);

	/** Writes the project settings to Config/DefaultEditor.ini, as the Project Settings window does after an edit. */
	void SaveProjectSettings();

	// The list
	TSharedPtr<SSearchBox> SearchBox;
	TSharedPtr<SScrollBox> ListScroll;
	TSharedPtr<SBox> ListArea;

	/** Every item in the project, in the list's order, and those the search and the opened items let through. */
	TArray<TSharedRef<FListItem>> AllItems;
	TArray<TSharedRef<FListItem>> ShownItems;

	/** The button of each item's row, by the item's path, to give it the keyboard and scroll to it. */
	TMap<FSoftObjectPath, TSharedRef<SWidget>> RowWidgets;

	TArray<FString> SearchWords;
	FText SearchText;

	/** The items the studio was opened on, when it was opened on several: only they are listed, until that's cleared. */
	TSet<FSoftObjectPath> OpenedPaths;

	/** The Asset Registry is still finding the project's assets. */
	bool bFindingItems = false;

	/** Every listed item's state is known, so the counts that need them are right. */
	bool bListStatesKnown = false;

	/** How many items have changes that aren't generated. */
	int32 ChangedCount = 0;

	/** How many generated icons use each style, by the style's path. */
	TMap<FSoftObjectPath, int32> StyleUses;

	/** When the listed items' states are next worked out. 0 works them out at the next tick. */
	double NextListStatesTime = 0.0;

	/** What's loading in the background, kept until it has loaded, so the studio hears that it has. */
	TArray<TSharedPtr<FStreamableHandle>> LoadHandles;

	// The item shown
	TWeakObjectPtr<UInventoryItemDefinition> ShownItem;
	FObjectKey ShownKey;

	/** The item shown by path, which outlives it, to say when it no longer exists. Empty until an item is shown. */
	FSoftObjectPath ShownPath;

	/** The state of the shown item's icon, as of this tick. */
	InventoryIconStudio::EItemState ShownState = InventoryIconStudio::EItemState::Unknown;

	/** The studio's copies of the settings of every item it has shown since it opened, which undo and redo work on. */
	TMap<FObjectKey, TStrongObjectPtr<UInventoryIconRecipe>> Recipes;

	/** Something asked for an item, so the one shown last isn't shown again. */
	bool bItemRequested = false;
	bool bFirstTick = true;

	/** The item the studio showed when it was last open. Empty once it's shown, or another is. */
	FSoftObjectPath RememberedItem;

	TUniquePtr<FInventoryIconRenderer> Renderer;
	TSharedPtr<SWidget> Preview;
	TSharedPtr<IDetailsView> ItemDetails;
	TSharedPtr<IDetailsView> StyleDetails;
	TSharedPtr<IDetailsView> ProjectDetails;

	EView View = EView::Icon;
	EBackdrop Backdrop = EBackdrop::Grey;
	ETab Tab = ETab::Item;

	/** The next click on the preview picks a color for the item to keep. The preview shows the mesh's own colors meanwhile. */
	bool bPickingColor = false;

	/** The preview shows the reference instead, while C is held: the item pinned, or else the item's saved icon. */
	bool bComparing = false;

	/** The preview shows the reference beside the item: the item pinned, or else the item's saved icon. */
	bool bCompare = false;

	/** The preview is given the keyboard at the next tick, by when it's on screen. */
	bool bFocusPreview = false;

	// The item's World Mesh and icon, as last looked up.
	TWeakObjectPtr<UStaticMesh> ItemMesh;
	TWeakObjectPtr<UTexture2D> ItemIcon;

	// The style the look being edited uses, and what it was found from. Null is the built-in look.
	TWeakObjectPtr<UInventoryIconStyle> Style;
	FSoftObjectPath StyleItemPath;
	FSoftObjectPath StyleProjectPath;
	bool bStyleFound = false;
	bool bHadStyle = false;

	// The preview, and the pixels in it.
	TStrongObjectPtr<UTexture2D> PreviewTexture;
	FSlateBrush PreviewBrush;
	TArray<FColor> PreviewPixels;

	/** The item's saved icon, for comparing. */
	FSlateBrush SavedBrush;
	FIntPoint SavedSize = FIntPoint::ZeroValue;

	// What the preview was rendered from, to notice when it's out of date.
	TWeakObjectPtr<UInventoryItemDefinition> PreviewItem;
	TWeakObjectPtr<UStaticMesh> PreviewMesh;
	TWeakObjectPtr<const UInventoryIconStyle> PreviewStyle;
	FIntPoint PreviewSize = FIntPoint::ZeroValue;
	FInventoryIconFraming PreviewFraming;
	FInventoryIconItemLook PreviewLook;
	uint32 PreviewStyleChange = 0;
	uint32 PreviewSeed = 0;
	EInventoryIconRender PreviewMode = EInventoryIconRender::Final;
	bool bSettingsChanged = false;

	/** The mesh, or something it's drawn with, has changed, so its pictures are taken again. */
	bool bMeshChanged = false;

	/**
	 * A mesh the renderer has yet to take pictures of, which keeps the editor waiting while its shaders compile and its textures stream
	 * in. The preview says so for a few frames first, so the wait doesn't look like a hang.
	 */
	TWeakObjectPtr<UStaticMesh> PreparingMesh;
	int32 PrepareFrames = 0;

	// A drag of the mouse is one step to undo, and so is a run of the wheel: what's under way, on which recipe, the framing it
	// started at and the one it has reached.
	EGesture Gesture = EGesture::None;
	TWeakObjectPtr<UInventoryIconRecipe> GestureRecipe;
	FInventoryIconFraming GestureStart;
	FInventoryIconFraming GestureReached;

	/** When a run of the wheel ends, unless the wheel turns again before. */
	double ZoomEndTime = 0.0;

	/** The rotation a drag has reached before Shift snaps it. */
	FRotator DragRotation = FRotator::ZeroRotator;

	// The In Inventory view: the grid, what it was built for, and the icon at the size the grid draws it.
	TSharedPtr<SBox> GridHost;
	TUniquePtr<FPreviewScene> GridScene;
	TStrongObjectPtr<UInventoryGridWidget> GridWidget;

	/** What the grid widget was drawn with as it was put in the view. It has another, or none, once its Blueprint has been compiled again. */
	TWeakPtr<SWidget> GridSlate;
	TWeakObjectPtr<UClass> GridClass;
	TWeakObjectPtr<UInventoryItemDefinition> GridItem;
	TWeakObjectPtr<UTexture2D> GridIcon;
	FIntPoint GridCells = FIntPoint::ZeroValue;
	float GridCellSize = 0.0f;
	bool bGridBuilt = false;
	TStrongObjectPtr<UTexture2D> InventoryTexture;
	FSlateBrush InventoryBrush;
	bool bInventoryIconChanged = false;

	// While comparing, the reference on the grid: the item it is and its cells, as the grid was last built and told, and its icon at the
	// size the grid draws it.
	TWeakObjectPtr<UInventoryItemDefinition> GridReferenceItem;
	TWeakObjectPtr<UTexture2D> GridReferenceIcon;
	FIntPoint GridReferenceCells = FIntPoint::ZeroValue;
	bool bGridReferencePinned = false;
	TStrongObjectPtr<UTexture2D> ReferenceInventoryTexture;
	FSlateBrush ReferenceInventoryBrush;

	/** The pinned item's picture has been rendered again, so its copy at the size the grid draws it is made again. */
	bool bReferenceIconChanged = false;

	/** A grid widget class that couldn't be loaded, so it isn't looked for again every frame. */
	FSoftObjectPath MissingGridClass;

	/** The pinned item's picture, made while Compare or C shows it. */
	FPinnedPicture Pinned;

	FDelegateHandle SettingsChangedHandle;
};
