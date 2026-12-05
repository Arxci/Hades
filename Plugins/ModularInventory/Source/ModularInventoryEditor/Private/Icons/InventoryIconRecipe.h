#pragma once

#include "CoreMinimal.h"

#include "Engine/AssetUserData.h"

#include "Icons/InventoryIconStyle.h"

#include "InventoryIconRecipe.generated.h"


/** How the mesh sits in an item icon. The mesh is always centered and fitted first; these adjust the result. */
USTRUCT()
struct FInventoryIconFraming
{
	GENERATED_BODY()

	bool operator==(const FInventoryIconFraming& Other) const
	{
		return Rotation == Other.Rotation && Zoom == Other.Zoom && Offset == Other.Offset;
	}

	UPROPERTY(EditAnywhere, Category = "Framing")
	FRotator Rotation = FRotator::ZeroRotator;

	/** 1 fits the mesh to the icon, 2 shows it twice as large. */
	UPROPERTY(EditAnywhere, Category = "Framing", meta = (ClampMin = "0.1", ClampMax = "10", UIMin = "0.25", UIMax = "4"))
	float Zoom = 1.0f;

	/** Moves the mesh by a fraction of the icon: X to the right, Y down. */
	UPROPERTY(EditAnywhere, Category = "Framing", meta = (UIMin = "-0.5", UIMax = "0.5"))
	FVector2D Offset = FVector2D::ZeroVector;
};


/**
 * A color an item's icon keeps while its style takes the color out of the rest, such as the colored band that tells two medicines
 * apart on a black and white icon.
 */
USTRUCT()
struct FInventoryIconKeptColor
{
	GENERATED_BODY()

	bool operator==(const FInventoryIconKeptColor& Other) const
	{
		return Color == Other.Color && Range == Other.Range && Saturation == Other.Saturation;
	}

	/** The color to keep, as the mesh shows it before the style. Only which color it is counts: its light and dark shades are kept alike. */
	UPROPERTY(EditAnywhere, Category = "Kept Color", meta = (HideAlphaChannel))
	FLinearColor Color = FLinearColor::Red;

	/** How unlike Color a color may be and still be kept: 0.1 keeps colors close to it, 0.3 its neighbours too, such as orange with red, and 1 every color. */
	UPROPERTY(EditAnywhere, Category = "Kept Color", meta = (ClampMin = "0.01", ClampMax = "1"))
	float Range = 0.12f;

	/** How much color the kept parts have: 1 is as the mesh shows them, 2 twice as vivid, 0 none. */
	UPROPERTY(EditAnywhere, Category = "Kept Color", meta = (ClampMin = "0", ClampMax = "2"))
	float Saturation = 1.0f;
};


/** What one item's icon has of its own besides its framing: which style it uses, and how much of its color it keeps. */
USTRUCT()
struct FInventoryIconItemLook
{
	GENERATED_BODY()

	bool operator==(const FInventoryIconItemLook& Other) const
	{
		return Style == Other.Style && bOverrideSaturation == Other.bOverrideSaturation && Saturation == Other.Saturation && KeptColors == Other.KeptColors;
	}

	/** The style this item's icon uses instead of the project's Default Icon Style. Empty uses the project's. */
	UPROPERTY(EditAnywhere, Category = "Look")
	TSoftObjectPtr<UInventoryIconStyle> Style;

	UPROPERTY(EditAnywhere, Category = "Look", meta = (InlineEditConditionToggle))
	bool bOverrideSaturation = false;

	/** How much color this item's icon has, instead of its style's Saturation: 1 leaves it as it is, 0 is black and white, 2 is twice as vivid. */
	UPROPERTY(EditAnywhere, Category = "Look", meta = (EditCondition = "bOverrideSaturation", ClampMin = "0", ClampMax = "2"))
	float Saturation = 1.0f;

	/**
	 * Colors this item's icon keeps, whatever Saturation takes out of the rest. Pick Kept Color in the Icon Studio adds one by clicking
	 * it on the mesh. Each is weighed in turn, so where two overlap, the later one decides.
	 */
	UPROPERTY(EditAnywhere, Category = "Look")
	TArray<FInventoryIconKeptColor> KeptColors;
};


/**
 * Marks a texture as an icon the generator made, and keeps what it was made with, so it can be rendered again when its style or the
 * settings change. Textures without one are hand-made and never overwritten. Editor only: it isn't cooked.
 */
UCLASS()
class UInventoryIconRecipe : public UAssetUserData
{
	GENERATED_BODY()

public:
	//~ Begin UObject Interface
	virtual bool IsEditorOnly() const override { return true; }
	//~ End UObject Interface

	UPROPERTY(EditAnywhere, Category = "Icon", meta = (ShowOnlyInnerProperties))
	FInventoryIconFraming Framing;

	UPROPERTY(EditAnywhere, Category = "Icon", meta = (ShowOnlyInnerProperties))
	FInventoryIconItemLook Look;
};
