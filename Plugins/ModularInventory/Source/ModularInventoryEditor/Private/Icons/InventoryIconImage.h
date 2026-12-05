#pragma once

#include "CoreMinimal.h"

class UInventoryIconStyle;
struct FInventoryIconItemLook;

/**
 * Makes an icon's pixels from what the icon camera captured, as its style says: the samples are averaged and tone mapped, then the
 * style works on the picture in this order: Surface, Saturation, Tone, Darkest Color and Brightest Color, Finish. Its shadow is laid
 * under the result last.
 * Nothing here draws or reads the scene, so the same captures always give the same pixels.
 */
namespace InventoryIconImage
{
	/** What the icon camera captured for one icon: Supersampling x Supersampling samples for each of the icon's pixels, row by row. */
	struct FCaptures
	{
		/** The icon's size in pixels, so the captures are this times Supersampling. */
		FIntPoint ImageSize = FIntPoint::ZeroValue;
		int32 Supersampling = 1;

		/** Linear HDR color, premultiplied, with how see-through each sample is in alpha: 1 where the mesh isn't. */
		TArray<FLinearColor> Color;

		/** How far each sample is from the camera, along the way it looks, in world units. Empty when the style's Surface group does nothing. */
		TArray<float> Depth;

		/** The way the surface faces at each sample, as the camera sees it: X to the right, Y up, Z toward the camera. Empty as Depth is. */
		TArray<FVector3f> Normals;

		/** How far the camera is from the middle of the mesh, in world units. */
		float Distance = 0.0f;

		/** The tangent of half the camera's horizontal field of view. */
		float HalfWidthTangent = 0.0f;
	};

	/**
	 * The icon: sRGB pixels with straight alpha, row by row. Seed picks the pattern Wear and Grain draw. Empty when the captures don't
	 * hold a whole icon.
	 */
	TArray<FColor> Develop(const FCaptures& Captures, const UInventoryIconStyle& Style, const FInventoryIconItemLook& ItemLook, uint32 Seed);

	/**
	 * The icon as the camera saw it, lit and exposed as the style says but with nothing else of the style, and no shadow: the colors
	 * the mesh has before the style changes them.
	 */
	TArray<FColor> DevelopUnstyled(const FCaptures& Captures, const UInventoryIconStyle& Style);
}
