#include "WorldMarkers/ModularWorldMarkerWidget.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"

namespace
{
	/** Half a 1920 by 1080 screen. */
	const FVector2D HalfScreen(960.0, 540.0);

	/** More room above, where a marker raised over its anchor draws. */
	const FMargin RaisedPadding(65.0f, 112.0f, 65.0f, 18.0f);
}

BEGIN_DEFINE_SPEC(FModularWorldMarkerEdgeSpec, "ModularUI.WorldMarkerEdge", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
END_DEFINE_SPEC(FModularWorldMarkerEdgeSpec)

void FModularWorldMarkerEdgeSpec::Define()
{
	Describe("Pinning to the screen edge", [this]()
	{
		It("leaves a point inside the padded screen where it is", [this]()
		{
			FVector2D FromCenter(800.0, -400.0);
			TestFalse(TEXT("Not pinned"), ModularUI::PinToScreenEdge(FromCenter, HalfScreen, FMargin(48.0f)));
			TestEqual(TEXT("X unmoved"), FromCenter.X, 800.0, 0.000001);
			TestEqual(TEXT("Y unmoved"), FromCenter.Y, -400.0, 0.000001);
		});

		It("pulls a point further out back along the line to the center, Padding inside the edge", [this]()
		{
			FVector2D FromCenter(2000.0, 500.0);
			TestTrue(TEXT("Pinned"), ModularUI::PinToScreenEdge(FromCenter, HalfScreen, RaisedPadding));
			TestEqual(TEXT("Right padding in from the right edge"), FromCenter.X, 960.0 - 65.0, 0.001);
			TestEqual(TEXT("On the line to the center"), FromCenter.Y / FromCenter.X, 500.0 / 2000.0, 0.000001);
		});

		It("keeps the padding of the side it's toward", [this]()
		{
			FVector2D Up(0.0, -1000.0);
			FVector2D Down(0.0, 1000.0);
			ModularUI::PinToScreenEdge(Up, HalfScreen, RaisedPadding);
			ModularUI::PinToScreenEdge(Down, HalfScreen, RaisedPadding);
			TestEqual(TEXT("Top padding in from the top"), Up.Y, -(540.0 - 112.0), 0.001);
			TestEqual(TEXT("Bottom padding in from the bottom"), Down.Y, 540.0 - 18.0, 0.001);
		});
	});

	Describe("The edge arrow", [this]()
	{
		It("points down as a marker raised above its anchor pins, so it doesn't jump", [this]()
		{
			// Half a pixel past the right edge's padding, with the marker drawn 46.8 above where it's pinned.
			FVector2D FromCenter(960.0 - 65.0 + 0.5, 0.0);
			const FVector2D Unpinned = HalfScreen + FromCenter;
			TestTrue(TEXT("Pinned"), ModularUI::PinToScreenEdge(FromCenter, HalfScreen, RaisedPadding));
			const FVector2D Placed = HalfScreen + FromCenter + FVector2D(0.0, -46.8);
			TestEqual(TEXT("Down"), ModularUI::GetEdgeArrowAngle(Placed, Unpinned, FromCenter), 90.0f, 1.0f);
		});

		It("turns toward an anchor far off screen", [this]()
		{
			FVector2D FromCenter(5000.0, 0.0);
			const FVector2D Unpinned = HalfScreen + FromCenter;
			ModularUI::PinToScreenEdge(FromCenter, HalfScreen, RaisedPadding);
			const FVector2D Placed = HalfScreen + FromCenter + FVector2D(0.0, -46.8);
			const float Angle = ModularUI::GetEdgeArrowAngle(Placed, Unpinned, FromCenter);
			TestTrue(TEXT("Nearly right, a little down"), Angle > 0.0f && Angle < 1.0f);
		});

		It("points the way from the screen center without a Screen Offset, as it always has", [this]()
		{
			FVector2D FromCenter(2000.0, 500.0);
			const FVector2D Unpinned = HalfScreen + FromCenter;
			ModularUI::PinToScreenEdge(FromCenter, HalfScreen, FMargin(48.0f));
			const float Expected = static_cast<float>(FMath::RadiansToDegrees(FMath::Atan2(500.0, 2000.0)));
			TestEqual(TEXT("The way from the center"), ModularUI::GetEdgeArrowAngle(HalfScreen + FromCenter, Unpinned, FromCenter), Expected, 0.001f);
		});

		It("takes the fallback's way when the two points meet", [this]()
		{
			TestEqual(TEXT("Down"), ModularUI::GetEdgeArrowAngle(FVector2D(10.0, 10.0), FVector2D(10.0, 10.0), FVector2D(0.0, 3.0)), 90.0f, 0.001f);
		});
	});

	Describe("Edge fade distance", [this]()
	{
		It("is 1 in the middle of each edge with either shape", [this]()
		{
			TestEqual(TEXT("Ellipse, right"), ModularUI::GetEdgeFadeDistance(FVector2D(1.0, 0.0), EModularWorldMarkerEdgeFadeShape::Ellipse), 1.0f, 0.0001f);
			TestEqual(TEXT("Ellipse, top"), ModularUI::GetEdgeFadeDistance(FVector2D(0.0, -1.0), EModularWorldMarkerEdgeFadeShape::Ellipse), 1.0f, 0.0001f);
			TestEqual(TEXT("Rectangle, left"), ModularUI::GetEdgeFadeDistance(FVector2D(-1.0, 0.0), EModularWorldMarkerEdgeFadeShape::Rectangle), 1.0f, 0.0001f);
			TestEqual(TEXT("Rectangle, bottom"), ModularUI::GetEdgeFadeDistance(FVector2D(0.0, 1.0), EModularWorldMarkerEdgeFadeShape::Rectangle), 1.0f, 0.0001f);
		});

		It("is the same all along an edge with Rectangle, corners included", [this]()
		{
			TestEqual(TEXT("Toward a corner"), ModularUI::GetEdgeFadeDistance(FVector2D(0.85, 0.6), EModularWorldMarkerEdgeFadeShape::Rectangle), 0.85f, 0.0001f);
			TestEqual(TEXT("At a corner"), ModularUI::GetEdgeFadeDistance(FVector2D(-1.0, 1.0), EModularWorldMarkerEdgeFadeShape::Rectangle), 1.0f, 0.0001f);
		});

		It("reaches past 1 toward the corners with Ellipse", [this]()
		{
			TestEqual(TEXT("At a corner"), ModularUI::GetEdgeFadeDistance(FVector2D(1.0, 1.0), EModularWorldMarkerEdgeFadeShape::Ellipse), UE_SQRT_2, 0.0001f);
		});
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS
