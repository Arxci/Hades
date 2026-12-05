#pragma once

#include "CoreMinimal.h"

#include "Engine/DataAsset.h"

#include "InventoryIconStyle.generated.h"


/** One of an icon style's lights. Each shines one way everywhere, like the sun, so where the mesh sits never changes how it's lit. */
USTRUCT()
struct FInventoryIconLight
{
	GENERATED_BODY()

	bool operator==(const FInventoryIconLight& Other) const
	{
		return Direction == Other.Direction && Intensity == Other.Intensity && Color == Other.Color;
	}

	/** The way the light shines, seen from the icon camera: Yaw 0 shines away from the camera, Yaw 90 to the right, Pitch -90 straight down. */
	UPROPERTY(EditAnywhere, Category = "Light")
	FRotator Direction = FRotator::ZeroRotator;

	UPROPERTY(EditAnywhere, Category = "Light", meta = (ClampMin = "0"))
	float Intensity = 1.0f;

	UPROPERTY(EditAnywhere, Category = "Light")
	FLinearColor Color = FLinearColor::White;
};


/**
 * A look for generated item icons: how the camera sees the mesh, how it's lit, and what is done to the picture afterwards. Icons that
 * share a style share its look, and change together when it changes: generate them again to see it. An icon uses the project's
 * Default Icon Style, unless its item picks another in the Icon Studio.
 * A new style changes nothing: it looks the way icons do with no style at all. Camera and Lighting set up the picture that's taken
 * of the mesh. Everything else works on that picture, in this order: Surface, Saturation, Tone, Darkest Color and Brightest Color,
 * Finish, and the shadow last, so the shadow is never tinted or speckled. What's left at its default costs nothing.
 * Editor only: styles aren't cooked, and nothing in the game reads them.
 */
UCLASS()
class UInventoryIconStyle : public UDataAsset
{
	GENERATED_BODY()

public:
	UInventoryIconStyle();

	//~ Begin UObject Interface
	virtual bool IsEditorOnly() const override { return true; }
	virtual void PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent) override;
	virtual void PostEditUndo() override;
	//~ End UObject Interface

	/** Goes up each time the style is edited, or an edit is undone, so a preview can tell it's out of date. */
	uint32 GetChangeCount() const { return ChangeCount; }

	/** Whether the Surface group does anything, which takes two more pictures of the mesh: how far away it is, and which way it faces. */
	bool UsesSurface() const;

	/** How far the icon shadow reaches past the mesh, in icon pixels: the room it needs around it. 0 without a shadow. */
	float GetShadowReach() const;

	// Camera
	/** Lower looks flatter, closer to an orthographic camera. */
	UPROPERTY(EditAnywhere, Category = "Camera", meta = (ClampMin = "1", ClampMax = "90", Units = "Degrees"))
	float FieldOfView = 15.0f;

	/** Empty space kept around the mesh, as a fraction of the icon. */
	UPROPERTY(EditAnywhere, Category = "Camera", meta = (ClampMin = "0", ClampMax = "0.4"))
	float Padding = 0.06f;

	/**
	 * How new icons turn the mesh. The camera looks along X with Z up. Long meshes are also turned to lie along the long side of their
	 * cells. An icon that already exists keeps its own rotation, and so does an item that's open in the Icon Studio: only Reset Framing
	 * gives them this one.
	 */
	UPROPERTY(EditAnywhere, Category = "Camera")
	FRotator DefaultRotation;

	// Lighting
	/** How bright the whole picture is: 2 is twice as bright. */
	UPROPERTY(EditAnywhere, Category = "Lighting", meta = (ClampMin = "0"))
	float Exposure = 1.0f;

	/** Soft light from every direction, like an overcast sky. Lower leaves the sides the lights don't reach darker. */
	UPROPERTY(EditAnywhere, Category = "Lighting", meta = (ClampMin = "0"))
	float AmbientIntensity = 1.0f;

	UPROPERTY(EditAnywhere, Category = "Lighting")
	TArray<FInventoryIconLight> Lights;

	// Surface
	/** Darkens the parts of the mesh that are tucked in behind or under others, such as under a handle, as dirt and shade do. */
	UPROPERTY(EditAnywhere, Category = "Surface", meta = (ClampMin = "0", ClampMax = "1"))
	float Occlusion = 0.0f;

	/** Draws thin dark lines into the creases of the mesh, such as seams, grooves and where two parts meet. */
	UPROPERTY(EditAnywhere, Category = "Surface", meta = (ClampMin = "0", ClampMax = "1"))
	float Cavity = 0.0f;

	/** Draws thin light lines along the outward edges of the mesh, as paint worn off its corners would show. */
	UPROPERTY(EditAnywhere, Category = "Surface", meta = (ClampMin = "0", ClampMax = "1"))
	float EdgeHighlight = 0.0f;

	/** Above 0, lightens the parts of the mesh that face away from the camera, so its outline glows. Below 0, darkens them instead. */
	UPROPERTY(EditAnywhere, Category = "Surface", meta = (ClampMin = "-1", ClampMax = "1"))
	float Rim = 0.0f;

	/**
	 * Roughens the picture as use would: patchy stains, grime around the creases, chipped edges and a few scratches. Each item gets
	 * its own pattern, from its name, and keeps it. It chips what Edge Highlight draws and gathers around what Cavity draws.
	 */
	UPROPERTY(EditAnywhere, Category = "Surface", meta = (ClampMin = "0", ClampMax = "1"))
	float Wear = 0.0f;

	/** How large Wear's stains and scratches are, in icon pixels. Shown while Wear is above 0. */
	UPROPERTY(EditAnywhere, Category = "Surface", meta = (EditCondition = "Wear > 0", EditConditionHides, ClampMin = "2", ClampMax = "64"))
	float WearSize = 8.0f;

	// Color
	/** How much color the icon has: 1 leaves it as it is, 0 is black and white, 2 is twice as vivid. An item can have its own, and keep single colors, in the Icon Studio. */
	UPROPERTY(EditAnywhere, Category = "Color", meta = (ClampMin = "0", ClampMax = "2"))
	float Saturation = 1.0f;

	/** What the icon's black becomes. A dark color rather than black gives it a faded, printed look, tinted that color in its darkest parts. */
	UPROPERTY(EditAnywhere, Category = "Color", meta = (HideAlphaChannel))
	FLinearColor DarkestColor = FLinearColor::Black;

	/** What the icon's white becomes. A light color rather than white dims its brightest parts and tints them that color. */
	UPROPERTY(EditAnywhere, Category = "Color", meta = (HideAlphaChannel))
	FLinearColor BrightestColor = FLinearColor::White;

	// Tone
	/**
	 * Stretches each icon's own brightness so its darkest part is black and its brightest white. 1 does it fully, so dark meshes and
	 * light ones come out equally readable; 0 leaves them as lit.
	 */
	UPROPERTY(EditAnywhere, Category = "Tone", meta = (ClampMin = "0", ClampMax = "1"))
	float AutoLevels = 0.0f;

	/** Lightens or darkens the middle tones, and leaves black and white where they are. */
	UPROPERTY(EditAnywhere, Category = "Tone", meta = (ClampMin = "-1", ClampMax = "1"))
	float Brightness = 0.0f;

	/** Above 0, pushes dark tones darker and light ones lighter. Below 0, pulls both toward grey. */
	UPROPERTY(EditAnywhere, Category = "Tone", meta = (ClampMin = "-1", ClampMax = "1"))
	float Contrast = 0.0f;

	// Finish
	/** Brings out the mesh's larger shapes by adding contrast between neighbouring areas, without changing the icon as a whole. */
	UPROPERTY(EditAnywhere, Category = "Finish", meta = (ClampMin = "0", ClampMax = "1"))
	float LocalContrast = 0.0f;

	/** Crisps up fine detail, which icons lose when they're drawn small. */
	UPROPERTY(EditAnywhere, Category = "Finish", meta = (ClampMin = "0", ClampMax = "1"))
	float Sharpen = 0.0f;

	/** Speckles the icon like a photograph's grain, strongest in its middle tones. Each item gets its own pattern, from its name, and keeps it. */
	UPROPERTY(EditAnywhere, Category = "Finish", meta = (ClampMin = "0", ClampMax = "1"))
	float Grain = 0.0f;

	/** How large the speckles are, in icon pixels. Shown while Grain is above 0. */
	UPROPERTY(EditAnywhere, Category = "Finish", meta = (EditCondition = "Grain > 0", EditConditionHides, ClampMin = "1", ClampMax = "4"))
	float GrainSize = 1.0f;

	// Shadow
	/** Bakes a soft shadow of the mesh into the icon, under it, so items stand out on any tile. Icons get a little more room around the mesh for it. */
	UPROPERTY(EditAnywhere, Category = "Shadow")
	bool bDrawShadow = false;

	/** The shadow's color. Its alpha is how dark the shadow is where it's thickest. Shown while Draw Shadow is on. */
	UPROPERTY(EditAnywhere, Category = "Shadow", meta = (EditCondition = "bDrawShadow", EditConditionHides))
	FLinearColor ShadowColor = FLinearColor(0.0f, 0.0f, 0.0f, 0.85f);

	/** How far the shadow fades out, in icon pixels. 0 gives a hard edge. Shown while Draw Shadow is on. */
	UPROPERTY(EditAnywhere, Category = "Shadow", meta = (EditCondition = "bDrawShadow", EditConditionHides, ClampMin = "0", ClampMax = "64"))
	float ShadowSoftness = 10.0f;

	/** Grows the shadow by this many icon pixels before it's softened, so it hugs the mesh like a dark outline. Shown while Draw Shadow is on. */
	UPROPERTY(EditAnywhere, Category = "Shadow", meta = (EditCondition = "bDrawShadow", EditConditionHides, ClampMin = "0", ClampMax = "32"))
	int32 ShadowSpread = 2;

	/** Moves the shadow, in icon pixels: X to the right, Y down. Shown while Draw Shadow is on. */
	UPROPERTY(EditAnywhere, Category = "Shadow", meta = (EditCondition = "bDrawShadow", EditConditionHides))
	FVector2D ShadowOffset = FVector2D(0.0, 2.0);

private:
	uint32 ChangeCount = 0;
};
