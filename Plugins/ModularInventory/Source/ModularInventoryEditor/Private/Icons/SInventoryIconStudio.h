#pragma once

#include "CoreMinimal.h"

#include "Styling/SlateBrush.h"
#include "UObject/SoftObjectPath.h"
#include "UObject/StrongObjectPtr.h"
#include "Widgets/SCompoundWidget.h"

#include "Icons/InventoryIconRecipe.h"
#include "Icons/InventoryIconRenderer.h"

class IDetailsView;
class SBox;
class UInventoryGridWidget;
class UInventoryIconStyle;
class UInventoryItemDefinition;
class UStaticMesh;
class UTexture2D;
struct FKeyEvent;
struct FPropertyChangedEvent;


/**
 * Frames, styles and generates item icons, with a preview that follows every change, in a tab that docks like any other.
 * It's opened with one item or several and shows one at a time. Each item's framing and look are edited on a copy, which Generate Icon
 * writes to the item's icon, so stepping between items loses nothing.
 * What can be edited is in three sections, each saying how far a change there reaches: this item's icon alone, every icon that uses the
 * style, or every generated icon in the project.
 */
class SInventoryIconStudio : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SInventoryIconStudio) {}
	SLATE_END_ARGS()

	static void RegisterTab();
	static void UnregisterTab();

	/** Opens the studio's tab, or brings it forward, with Items to edit. It shows the first. */
	static void Open(TConstArrayView<UInventoryItemDefinition*> Items);

	void Construct(const FArguments& InArgs);
	virtual ~SInventoryIconStudio() override;

	//~ Begin SWidget Interface
	virtual void Tick(const FGeometry& AllottedGeometry, const double InCurrentTime, const float InDeltaTime) override;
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

	/** What's drawn behind the icon, to judge it on the kind of tile it will sit on. Kept only while the studio is open. */
	enum class EBackdrop : uint8
	{
		Dark,
		Grey,
		Light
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

	/** An item the studio was opened with, and the copy of its icon's framing and look being edited. */
	struct FEntry
	{
		TWeakObjectPtr<UInventoryItemDefinition> Item;

		/** Made when the item is first shown. */
		TStrongObjectPtr<UInventoryIconRecipe> Recipe;
	};

	TSharedRef<SWidget> MakePreviewColumn();
	TSharedRef<SWidget> MakeSettingsColumn();
	TSharedRef<SWidget> MakeViewChoice(EView Choice, const FText& Label, const FText& Tooltip);
	TSharedRef<SWidget> MakeBackdropChoice(EBackdrop Choice, const FText& Label, const FText& Tooltip);

	void SetItems(TConstArrayView<UInventoryItemDefinition*> Items);
	void ShowEntry(int32 Index);
	UInventoryItemDefinition* GetItem() const;
	UInventoryIconRecipe* GetRecipe() const;

	/** Looks up the item's World Mesh and icon, once for everything that asks until the next tick. */
	void RefreshItemAssets();

	/** The recipe kept with the item's generated icon. Null for an item without one. */
	const UInventoryIconRecipe* FindSavedRecipe() const;

	/** Whether what's being edited is what the item's generated icon was made with. */
	bool MatchesSavedIcon() const;

	/** Finds the style the look being edited uses, again whenever something says it has changed, and shows it in the Style section. */
	void RefreshStyle();
	const UInventoryIconStyle& GetStyle() const;

	void RenderPreview(UInventoryItemDefinition* Definition, UStaticMesh* Mesh, FIntPoint Size, uint32 Seed, EInventoryIconRender Mode);

	/** Keeps the In Inventory view showing the item on the project's grid widget, or on a plain grid without one. */
	void RefreshInventoryView(UInventoryItemDefinition* Definition);

	/** The project's grid widget to draw the In Inventory view with. Null when there's none that can be made. */
	UClass* FindGridClass();
	UInventoryGridWidget* MakeGridWidget(UClass* InGridClass);

	// What the widgets show
	FText GetItemText() const;
	FText GetHintText() const;
	FText GetStatusText() const;
	FText GetItemSectionReach() const;
	FText GetStyleSectionTitle() const;
	FText GetStyleSectionReach() const;
	const FSlateBrush* GetPreviewBrush() const;
	FLinearColor GetBackdropColor() const;
	bool HasSeveralItems() const { return Entries.Num() > 1; }
	bool HasMesh() const { return ItemMesh.IsValid(); }
	bool CanRevert() const;
	bool HasStyleAsset() const;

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
	FReply HandleStepClicked(int32 Step);
	FReply HandleResetFramingClicked();
	FReply HandleRotateClicked();
	FReply HandlePickColorClicked();
	FReply HandleRevertClicked();
	FReply HandleGenerateClicked();
	FReply HandleCreateStyleClicked();
	FReply HandleUpdateStyleIconsClicked();

	void HandleSettingsChanged(UObject* Settings, FPropertyChangedEvent& Event);
	void HandleProjectSettingsEdited(const FPropertyChangedEvent& Event);
	void HandleObjectPropertyChanged(UObject* Object, FPropertyChangedEvent& Event);
	void HandleObjectsReplaced(const TMap<UObject*, UObject*>& Replaced);

	/** Writes the project settings to Config/DefaultEditor.ini, as the Project Settings window does after an edit. */
	void SaveProjectSettings();

	TArray<FEntry> Entries;
	int32 EntryIndex = INDEX_NONE;

	TUniquePtr<FInventoryIconRenderer> Renderer;
	TSharedPtr<SWidget> Preview;
	TSharedPtr<IDetailsView> ItemDetails;
	TSharedPtr<IDetailsView> StyleDetails;
	TSharedPtr<IDetailsView> ProjectDetails;

	EView View = EView::Icon;
	EBackdrop Backdrop = EBackdrop::Grey;

	/** The next click on the preview picks a color for the item to keep. The preview shows the mesh's own colors meanwhile. */
	bool bPickingColor = false;

	/** The preview shows the item's saved icon, while C is held. */
	bool bComparing = false;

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

	/** A grid widget class that couldn't be loaded, so it isn't looked for again every frame. */
	FSoftObjectPath MissingGridClass;

	FDelegateHandle SettingsChangedHandle;
};
