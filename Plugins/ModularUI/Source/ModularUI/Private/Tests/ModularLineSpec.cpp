#include "Widgets/ModularLine.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "UObject/StrongObjectPtr.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SOverlay.h"

#include "Tests/ModularUITestScreen.h"

BEGIN_DEFINE_SPEC(FModularLineSpec, "ModularUI.Line", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
	/** How many pixels thick a line across a panel is, this many pixels under the panel's top, on a screen of this scale: as an Image, and as it's drawn. */
	struct FThickness
	{
		int32 AsImage = 0;
		int32 Drawn = 0;
	};
	static FThickness GetThickness(float Units, float Offset, float Scale);

	/** Lines of one unit, as a designer places them: one along each edge of a panel, on a screen of this scale. */
	TArray<FIntRect> DrawFrame(float Scale, FIntRect& OutPanel);
END_DEFINE_SPEC(FModularLineSpec)

FModularLineSpec::FThickness FModularLineSpec::GetThickness(float Units, float Offset, float Scale)
{
	// As Slate counts them.
	const auto CountPixels = [](const FGeometry& Geometry)
	{
		const FSlateRect Rect = Geometry.GetRenderBoundingRect();
		return FMath::RoundToInt32(Rect.Bottom) - FMath::RoundToInt32(Rect.Top);
	};
	const FGeometry Panel = FGeometry::MakeRoot(FVector2f(300.0f, 200.0f), FSlateLayoutTransform(Scale, FVector2f(20.0f, 10.0f)));
	const FGeometry Line = Panel.MakeChild(FVector2f(300.0f, Units), FSlateLayoutTransform(FVector2f(0.0f, Offset / Scale)));
	return { CountPixels(Line), CountPixels(ModularUI::GetLineGeometry(Line, Panel)) };
}

TArray<FIntRect> FModularLineSpec::DrawFrame(float Scale, FIntRect& OutPanel)
{
	const TSharedRef<SOverlay> Panel = SNew(SOverlay);
	TArray<TStrongObjectPtr<UModularLine>> Lines;
	const auto AddLine = [&Panel, &Lines](EHorizontalAlignment Horizontal, EVerticalAlignment Vertical)
	{
		UModularLine* Line = Lines.Emplace_GetRef(NewObject<UModularLine>()).Get();
		FSlateBrush Brush;
		Brush.ImageSize = FVector2f(1.0f, 1.0f);
		Line->SetBrush(Brush);
		Panel->AddSlot().HAlign(Horizontal).VAlign(Vertical)[Line->TakeWidget()];
	};
	AddLine(HAlign_Fill, VAlign_Top);
	AddLine(HAlign_Fill, VAlign_Bottom);
	AddLine(HAlign_Left, VAlign_Fill);
	AddLine(HAlign_Right, VAlign_Fill);

	FModularUITestScreen Screen(SNew(SBox).Padding(FMargin(33.0f, 21.0f, 47.0f, 38.0f))[Panel], Scale);
	Screen.Draw(0.0f);
	const FSlateRect PanelRect = Panel->GetPaintSpaceGeometry().GetRenderBoundingRect();
	OutPanel = FIntRect(FMath::RoundToInt32(PanelRect.Left), FMath::RoundToInt32(PanelRect.Top), FMath::RoundToInt32(PanelRect.Right), FMath::RoundToInt32(PanelRect.Bottom));
	return Screen.GetBoxes();
}

void FModularLineSpec::Define()
{
	It("is never lost, wherever it lies and however small the screen is", [this]()
	{
		int32 NumLost = 0;
		int32 NumSaved = 0;
		int32 NumChanged = 0;
		for (int32 Percent = 40; Percent <= 200; ++Percent)
		{
			for (int32 Tenth = 0; Tenth < 20; ++Tenth)
			{
				const FThickness Thickness = GetThickness(1.0f, 30.0f + Tenth / 10.0f, Percent / 100.0f);
				NumLost += Thickness.Drawn < 1 ? 1 : 0;
				NumSaved += Thickness.AsImage < 1 && Thickness.Drawn == 1 ? 1 : 0;
				NumChanged += Thickness.AsImage >= 1 && Thickness.Drawn != Thickness.AsImage ? 1 : 0;
			}
		}
		TestEqual(TEXT("Lines that are lost"), NumLost, 0);
		TestTrue(TEXT("Some would be, as an Image"), NumSaved > 0);
		TestEqual(TEXT("Lines that look different, although an Image has a pixel there"), NumChanged, 0);
	});

	It("isn't there while it has no size", [this]()
	{
		TestEqual(TEXT("Pixels of a line of no units"), GetThickness(0.0f, 30.0f, 0.5f).Drawn, 0);
	});

	It("draws all four edges of a panel, inside it, on a screen of any size", [this]()
	{
		for (int32 Percent = 40; Percent <= 100; Percent += 3)
		{
			FIntRect Panel;
			const TArray<FIntRect> Drawn = DrawFrame(Percent / 100.0f, Panel);
			const TArray<FIntRect> Wanted = { FIntRect(Panel.Min.X, Panel.Min.Y, Panel.Max.X, Panel.Min.Y + 1), FIntRect(Panel.Min.X, Panel.Max.Y - 1, Panel.Max.X, Panel.Max.Y),
				FIntRect(Panel.Min.X, Panel.Min.Y, Panel.Min.X + 1, Panel.Max.Y), FIntRect(Panel.Max.X - 1, Panel.Min.Y, Panel.Max.X, Panel.Max.Y) };
			const auto Describe = [](const TArray<FIntRect>& Boxes) { return FString::JoinBy(Boxes, TEXT("; "), [](const FIntRect& Box) { return Box.ToString(); }); };
			TestEqual(FString::Printf(TEXT("The edges at %d%%"), Percent), Describe(Drawn), Describe(Wanted));
		}
	});

	It("stays as it is while it's turned", [this]()
	{
		const FGeometry Panel = FGeometry::MakeRoot(FVector2f(300.0f, 200.0f), FSlateLayoutTransform(0.4f));
		const FGeometry Turned = Panel.MakeChild(FVector2f(300.0f, 1.0f), FSlateLayoutTransform(FVector2f(0.0f, 30.0f)), FSlateRenderTransform(FQuat2D(0.3f)), FVector2f(0.5f, 0.5f));
		TestTrue(TEXT("Its place"), ModularUI::GetLineGeometry(Turned, Panel) == Turned);
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS
