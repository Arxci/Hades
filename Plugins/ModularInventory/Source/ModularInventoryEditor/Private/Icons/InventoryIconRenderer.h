#pragma once

#include "CoreMinimal.h"

#include "PreviewScene.h"
#include "UObject/StrongObjectPtr.h"

#include "Icons/InventoryIconImage.h"
#include "Icons/InventoryIconRecipe.h"
#include "Icons/InventoryIconStyle.h"

class UDirectionalLightComponent;
class USceneCaptureComponent2D;
class UStaticMesh;
class UStaticMeshComponent;
class UTextureRenderTarget2D;


/** What Render makes of the mesh. */
enum class EInventoryIconRender : uint8
{
	/** The finished icon. */
	Final,

	/** The finished icon without supersampling: rougher edges, and several times quicker. For while the mesh is being dragged around. */
	Draft,

	/** The mesh as the style frames and lights it, without anything else of the style and without its shadow: the colors the mesh has of its own. */
	Unstyled
};


/**
 * A small photo studio for item icons: one static mesh, an icon style's lights, and a camera that keeps the background transparent.
 * The camera looks along X with Z up. The mesh is turned by the framing around the center of its bounds.
 */
class FInventoryIconRenderer
{
public:
	FInventoryIconRenderer();

	/**
	 * Sets the mesh to render, and waits until it can be drawn as it looks: built, its shaders compiled and its textures fully loaded.
	 * Setting the same mesh again takes its pictures afresh, such as after its materials changed.
	 */
	void SetMesh(UStaticMesh* Mesh);
	UStaticMesh* GetMesh() const;

	/**
	 * Whether a change to Object changes how the mesh looks: the mesh itself, a material it's drawn with or one such a material is
	 * made from, or a texture its materials use.
	 */
	bool Uses(const UObject* Object) const;

	/**
	 * sRGB pixels with straight alpha, row by row. Empty when there's no mesh. Seed picks the pattern the style's Wear and Grain draw.
	 * The pictures taken of the mesh are kept, and taken again only when what they show changes: the mesh, its framing, the icon's size
	 * or the style's Camera and Lighting. Anything else of a look is worked into the kept pictures, which is quick.
	 */
	TArray<FColor> Render(const FInventoryIconFraming& Framing, const FInventoryIconItemLook& ItemLook, const UInventoryIconStyle& Style,
		FIntPoint ImageSize, uint32 Seed, EInventoryIconRender Mode = EInventoryIconRender::Final);

private:
	/** What the kept pictures of the mesh show. They're taken again when any of it changes. */
	struct FCaptureSetup
	{
		bool operator==(const FCaptureSetup& Other) const
		{
			return Framing == Other.Framing && ImageSize == Other.ImageSize && Supersampling == Other.Supersampling && bWithSurface == Other.bWithSurface
				&& FieldOfView == Other.FieldOfView && Padding == Other.Padding && ShadowReach == Other.ShadowReach
				&& AmbientIntensity == Other.AmbientIntensity && Lights == Other.Lights;
		}

		FInventoryIconFraming Framing;
		FIntPoint ImageSize = FIntPoint::ZeroValue;
		int32 Supersampling = 0;

		/** Whether the mesh's depth and normals are among them, for a style's Surface group. */
		bool bWithSurface = false;

		float FieldOfView = 0.0f;
		float Padding = 0.0f;
		float ShadowReach = 0.0f;
		float AmbientIntensity = 0.0f;
		TArray<FInventoryIconLight> Lights;
	};

	/**
	 * Waits until the mesh can be drawn as it looks. Its render state is built again until nothing it asks for is still compiling, as a
	 * mesh drawn while its shaders compile shows the default material. Then every texture its materials use is fully streamed in.
	 * Returns whether anything had to be compiled.
	 */
	bool WaitUntilDrawable();

	/** Makes every texture the mesh's materials use fully resident, and waits until it is. */
	void StreamInTextures();

	void ApplyLighting(const FCaptureSetup& Setup);

	/** Takes the pictures Setup asks for, fitted to the mesh. False when nothing rendered. */
	bool TakeCaptures(const FCaptureSetup& Setup);

	/** Linear HDR pixels. Shift moves the camera sideways (Y) and up (Z); HalfWidthTangent sets the horizontal field of view. */
	TArray<FLinearColor> Capture(FIntPoint Size, double Distance, const FVector2D& Shift, double HalfWidthTangent);

	FPreviewScene PreviewScene;

	// The preview scene keeps the components it holds alive.
	UStaticMeshComponent* MeshComponent = nullptr;
	USceneCaptureComponent2D* CaptureComponent = nullptr;
	TArray<UDirectionalLightComponent*> Lights;

	TStrongObjectPtr<UTextureRenderTarget2D> RenderTarget;

	/** Depth is read from a target of its own: one with enough bits for distances a hundredth of a unit apart at any distance an icon is taken from. */
	TStrongObjectPtr<UTextureRenderTarget2D> DepthTarget;

	/** The pictures last taken, and what they show. */
	InventoryIconImage::FCaptures Captures;
	FCaptureSetup CaptureSetup;
	bool bHasCaptures = false;

	/** The mesh hasn't been drawn since Set Mesh. Its first draw can ask for more, so Render waits again after it. */
	bool bFirstDraw = false;
};
