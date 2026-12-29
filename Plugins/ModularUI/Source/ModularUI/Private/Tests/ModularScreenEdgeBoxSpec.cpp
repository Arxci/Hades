#include "Widgets/ModularScreenEdgeBox.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Blueprint/UserWidget.h"
#include "Blueprint/WidgetTree.h"
#include "Misc/AutomationTest.h"
#include "Slate/SGameLayerManager.h"
#include "UObject/Package.h"
#include "UObject/StrongObjectPtr.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Layout/SBox.h"

#include "Tests/ModularUITestPlayer.h"
#include "Tests/ModularUITestScreen.h"

BEGIN_DEFINE_SPEC(FModularScreenEdgeBoxSpec, "ModularUI.ScreenEdgeBox", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
	/** A frame of 1920 x 1080 units in the middle of a screen, as big as it fits, as a Scale Box set to Scale to Fit lays it out. */
	static FGeometry FitFrame(const FGeometry& Screen);

	void TestReach(const TCHAR* What, const FMargin& Actual, const FMargin& Expected);

	/** What the box draws, on a screen of 400 x 300 with 50 units left out beside the box, and 20 above and below it. */
	TSharedPtr<SModularScreenEdgeBox> Box;
	TSharedPtr<SWidget> Content;
	TUniquePtr<FModularUITestScreen> Screen;
	FGeometry WholeScreen;

	void TestContent(const TCHAR* When, const FSlateRect& Expected);
END_DEFINE_SPEC(FModularScreenEdgeBoxSpec)

FGeometry FModularScreenEdgeBoxSpec::FitFrame(const FGeometry& Screen)
{
	const FVector2f FrameSize(1920.0f, 1080.0f);
	const FVector2f ScreenSize = Screen.GetLocalSize();
	const float Scale = FMath::Min(ScreenSize.X / FrameSize.X, ScreenSize.Y / FrameSize.Y);
	return Screen.MakeChild(FrameSize, FSlateLayoutTransform(Scale, (ScreenSize - FrameSize * Scale) * 0.5f));
}

void FModularScreenEdgeBoxSpec::TestReach(const TCHAR* What, const FMargin& Actual, const FMargin& Expected)
{
	const auto Describe = [](const FMargin& Margin) { return FString::Printf(TEXT("%.2f, %.2f, %.2f, %.2f"), Margin.Left, Margin.Top, Margin.Right, Margin.Bottom); };
	const bool bEqual = FMath::IsNearlyEqual(Actual.Left, Expected.Left, 0.01f) && FMath::IsNearlyEqual(Actual.Top, Expected.Top, 0.01f)
		&& FMath::IsNearlyEqual(Actual.Right, Expected.Right, 0.01f) && FMath::IsNearlyEqual(Actual.Bottom, Expected.Bottom, 0.01f);
	TestTrue(FString::Printf(TEXT("%s: got %s, expected %s"), What, *Describe(Actual), *Describe(Expected)), bEqual);
}

void FModularScreenEdgeBoxSpec::TestContent(const TCHAR* When, const FSlateRect& Expected)
{
	Screen->Draw(0.0f);
	const FSlateRect Actual = Content->GetPaintSpaceGeometry().GetLayoutBoundingRect();
	TestTrue(FString::Printf(TEXT("%s: got %s, expected %s"), When, *Actual.ToString(), *Expected.ToString()), FSlateRect::IsRectangleContained(Actual.ExtendBy(FMargin(0.01f)), Expected)
		&& FSlateRect::IsRectangleContained(Expected.ExtendBy(FMargin(0.01f)), Actual));
}

void FModularScreenEdgeBoxSpec::Define()
{
	Describe("How far the screen reaches past a box", [this]()
	{
		It("is nothing on a screen of the menu's own shape, whatever its size", [this]()
		{
			for (const FVector2f& Size : { FVector2f(1920.0f, 1080.0f), FVector2f(1280.0f, 720.0f), FVector2f(3840.0f, 2160.0f) })
			{
				const FGeometry Whole = FGeometry::MakeRoot(Size, FSlateLayoutTransform());
				TestReach(*Size.ToString(), ModularUI::GetReachToScreenEdges(FitFrame(Whole), Whole), FMargin(0.0f));
			}
		});

		It("is the room beside a menu on a wider screen, and above and below it on a taller one, in the menu's own units", [this]()
		{
			const FGeometry Wide = FGeometry::MakeRoot(FVector2f(3440.0f, 1440.0f), FSlateLayoutTransform());
			TestReach(TEXT("21:9"), ModularUI::GetReachToScreenEdges(FitFrame(Wide), Wide), FMargin(330.0f, 0.0f));

			const FGeometry Tall = FGeometry::MakeRoot(FVector2f(1280.0f, 800.0f), FSlateLayoutTransform());
			TestReach(TEXT("16:10"), ModularUI::GetReachToScreenEdges(FitFrame(Tall), Tall), FMargin(0.0f, 60.0f));
		});

		It("counts from the box, wherever it is in the menu, and wherever the window is on the desktop", [this]()
		{
			const FGeometry Wide = FGeometry::MakeRoot(FVector2f(3440.0f, 1440.0f), FSlateLayoutTransform(FVector2f(-500.0f, 200.0f)));
			const FGeometry Panel = FitFrame(Wide).MakeChild(FVector2f(510.0f, 978.0f), FSlateLayoutTransform(FVector2f(1330.0f, 0.0f)));
			TestReach(TEXT("A panel at the right"), ModularUI::GetReachToScreenEdges(Panel, Wide), FMargin(1660.0f, 0.0f, 410.0f, 102.0f));
		});

		It("follows a menu that slides or grows as it opens", [this]()
		{
			const FGeometry Whole = FGeometry::MakeRoot(FVector2f(1920.0f, 1080.0f), FSlateLayoutTransform());
			TestReach(TEXT("16 to the right of its place"), ModularUI::GetReachToScreenEdges(Whole.MakeChild(FSlateRenderTransform(FVector2f(16.0f, 0.0f))), Whole), FMargin(16.0f, 0.0f, 0.0f, 0.0f));
			TestReach(TEXT("At half its size"), ModularUI::GetReachToScreenEdges(Whole.MakeChild(FSlateRenderTransform(0.5f)), Whole), FMargin(960.0f, 540.0f));
			TestReach(TEXT("Grown from nothing"), ModularUI::GetReachToScreenEdges(Whole.MakeChild(FSlateRenderTransform(0.0f)), Whole), FMargin(0.0f));
		});

		It("is never less than nothing, for a box bigger than the screen, or without a screen", [this]()
		{
			const FGeometry Small = FGeometry::MakeRoot(FVector2f(800.0f, 600.0f), FSlateLayoutTransform());
			const FGeometry Big = Small.MakeChild(FVector2f(1000.0f, 700.0f), FSlateLayoutTransform(FVector2f(-100.0f, -50.0f)));
			TestReach(TEXT("Bigger than the screen"), ModularUI::GetReachToScreenEdges(Big, Small), FMargin(0.0f));
			TestReach(TEXT("No screen"), ModularUI::GetReachToScreenEdges(Small, FGeometry()), FMargin(0.0f));
		});
	});

	Describe("The content", [this]()
	{
		BeforeEach([this]()
		{
			WholeScreen = FGeometry::MakeRoot(FVector2f(400.0f, 300.0f), FSlateLayoutTransform());
			Screen = MakeUnique<FModularUITestScreen>(
				SNew(SBox)
				.Padding(FMargin(50.0f, 20.0f))
				[
					SAssignNew(Box, SModularScreenEdgeBox)
					.Screen_Lambda([this]() { return WholeScreen; })
					[
						SAssignNew(Content, SImage)
					]
				]);
		});

		AfterEach([this]()
		{
			Screen.Reset();
			Content.Reset();
			Box.Reset();
		});

		It("is drawn as far as the screen's edges, while the box keeps its place", [this]()
		{
			TestContent(TEXT("All four edges"), FSlateRect(0.0f, 0.0f, 400.0f, 300.0f));
			TestTrue(TEXT("The box is where it was laid out"), Box->GetPaintSpaceGeometry().GetLayoutBoundingRect() == FSlateRect(50.0f, 20.0f, 350.0f, 280.0f));
		});

		It("ends where the box does on a side that's off", [this]()
		{
			Box->SetEdges(true, false, true, true);
			TestContent(TEXT("Not the top"), FSlateRect(0.0f, 20.0f, 400.0f, 300.0f));
			Box->SetEdges(false, true, false, false);
			TestContent(TEXT("Only the top"), FSlateRect(50.0f, 0.0f, 350.0f, 280.0f));
		});

		It("follows the screen as it changes, in the same frame", [this]()
		{
			TestContent(TEXT("At first"), FSlateRect(0.0f, 0.0f, 400.0f, 300.0f));
			WholeScreen = FGeometry::MakeRoot(FVector2f(380.0f, 300.0f), FSlateLayoutTransform(FVector2f(10.0f, 0.0f)));
			TestContent(TEXT("On a smaller one"), FSlateRect(10.0f, 0.0f, 390.0f, 300.0f));
		});

		It("is as big as the box without a player, as in the designer", [this]()
		{
			const TStrongObjectPtr<UModularScreenEdgeBox> Placed(NewObject<UModularScreenEdgeBox>());
			const TSharedRef<SWidget> PlacedBox = Placed->TakeWidget();
			StaticCastSharedRef<SModularScreenEdgeBox>(PlacedBox)->SetContent(Content.ToSharedRef());
			Screen = MakeUnique<FModularUITestScreen>(SNew(SBox).Padding(FMargin(50.0f, 20.0f))[PlacedBox]);
			TestContent(TEXT("No player"), FSlateRect(50.0f, 20.0f, 350.0f, 280.0f));
		});

		It("finds the screen of the player whose menu it's in by itself", [this]()
		{
			const FModularUITestPlayer Player(*this);
			TStrongObjectPtr<UUserWidget> Menu;
			{
				// The class is only meant for a Blueprint to be made of it, so it's abstract.
				FScopedAllowAbstractClassAllocation AllowAbstract;
				Menu.Reset(NewObject<UUserWidget>(&Player.GetWorld()));
			}
			Menu->SetPlayerContext(FLocalPlayerContext(Player.Controller));
			Menu->WidgetTree = NewObject<UWidgetTree>(Menu.Get());
			const TSharedRef<SWidget> PlacedBox = NewObject<UModularScreenEdgeBox>(Menu->WidgetTree)->TakeWidget();
			StaticCastSharedRef<SModularScreenEdgeBox>(PlacedBox)->SetContent(Content.ToSharedRef());

			// What a game's viewport puts everything on the player's screen into.
			const TSharedRef<SGameLayerManager> Layers = SNew(SGameLayerManager)
				[
					SNew(SBox).Padding(FMargin(50.0f, 20.0f))[PlacedBox]
				];
			Player.GetLocalPlayer().ViewportClient->SetGameLayerManager(Layers);
			Screen = MakeUnique<FModularUITestScreen>(Layers);
			TestContent(TEXT("Its player's screen"), FSlateRect(0.0f, 0.0f, 400.0f, 300.0f));
			Screen.Reset();
		});
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS
