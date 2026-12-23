#include "HudTestWorld.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "AbilitySystemComponent.h"
#include "Blueprint/WidgetTree.h"
#include "Components/CanvasPanel.h"
#include "Components/Overlay.h"
#include "Components/ScaleBox.h"
#include "Framework/Application/SlateApplication.h"
#include "Math/PerspectiveMatrix.h"
#include "Misc/AutomationTest.h"
#include "Slate/WidgetTransform.h"

#include "Actions/ModularWeaponAction.h"
#include "ModularWeapon.h"
#include "ModularWeaponDefinition.h"


namespace
{
	/** What a camera sees with when the angle from left to right is given. The angles are halves, from the middle to the edge. */
	FMatrix MakeViewByWidth(float HalfDegreesAcross, float Width, float Height)
	{
		const float HalfAngle = FMath::DegreesToRadians(HalfDegreesAcross);
		return FReversedZPerspectiveMatrix(HalfAngle, HalfAngle, 1.0f, Width / Height, 10.0f, 10.0f);
	}

	/**
	 * What a camera sees with when the angle from bottom to top stays the one of a 16 to 9 screen with 90 degrees across. From the middle of that
	 * screen to its upper edge it's 9 up for 16 forward: a tangent of 9 / 16 = 0.5625.
	 */
	FMatrix MakeViewByHeight(float Width, float Height)
	{
		const float HalfAngle = FMath::Atan(9.0f / 16.0f);
		return FReversedZPerspectiveMatrix(HalfAngle, HalfAngle, Height / Width, 1.0f, 10.0f, 10.0f);
	}
}


BEGIN_DEFINE_SPEC(FModularCrosshairSpec, "ModularWeapons.UI.Crosshair", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	/** The middle of the screen, in pixels. */
	const FVector2D Middle = FVector2D(960.0, 540.0);

	/**
	 * How far from the middle a shot can land that strays by 1 or by 2 degrees, in pixels. The screen shows 90 degrees across, so its edge, 960 pixels
	 * from the middle, is as far to the side as it's in front: 960 * tan(1 degree) = 960 * 0.0174551, and 960 * tan(2 degrees) = 960 * 0.0349208.
	 */
	const double OneDegree = 16.757;
	const double TwoDegrees = 33.524;

	/** Makes a crosshair with all its parts, in place of the one there was. Its Gap is 10, and it shows without a fade. It isn't on the screen yet. */
	void MakeCrosshair(TSubclassOf<UPanelWidget> PanelClass = UOverlay::StaticClass());

	/** Moves the world and the screen on together. */
	void RunFrame();
	void Run(float Seconds);

	/** A frame that takes no time, in which the crosshair can see what changed. */
	void RunFrameOfNoTime();

	/** Paints the screen in a frame of the editor, which also finds out which of Slate's timers are due. */
	void PaintInEditor();

	/** The pawn takes a weapon out, until it's ready. */
	UModularWeapon* TakeOut(const UModularWeaponDefinition* Weapon);

	/** How far the inner end of a line is from the middle of the screen, in pixels. */
	double GetDistance(const UHudTestPart* Line) const;

	/** Every line can be seen, starts so many pixels from the middle, and hasn't moved to the side. */
	void TestLines(const FString& When, double Distance);

	/** The same, but only for the lines that can be seen. */
	void TestLinesThatShow(const FString& When, double Distance);

	void TestNoLines(const FString& When);

	/** The dot and every line can be seen this well. */
	void TestOpacity(const FString& When, float Opacity);

	void TestSize(const UHudTestPart* Part, double Width, double Height);

	TUniquePtr<FHudTestWorld> World;
	AHudTestPawn* Pawn = nullptr;
	UHudTestCrosshair* Crosshair = nullptr;
	UHudTestPart* Dot = nullptr;
	UHudTestPart* Top = nullptr;
	UHudTestPart* Bottom = nullptr;
	UHudTestPart* Left = nullptr;
	UHudTestPart* Right = nullptr;
	TArray<UHudTestPart*> Lines;

END_DEFINE_SPEC(FModularCrosshairSpec)

void FModularCrosshairSpec::MakeCrosshair(TSubclassOf<UPanelWidget> PanelClass)
{
	Crosshair = &World->MakeWidget<UHudTestCrosshair>();
	Crosshair->MakeParts(PanelClass);
	Crosshair->Gap = 10.0f;
	Crosshair->FadeTime = 0.0f;

	Dot = CastChecked<UHudTestPart>(Crosshair->Dot);
	Top = CastChecked<UHudTestPart>(Crosshair->TopLine);
	Bottom = CastChecked<UHudTestPart>(Crosshair->BottomLine);
	Left = CastChecked<UHudTestPart>(Crosshair->LeftLine);
	Right = CastChecked<UHudTestPart>(Crosshair->RightLine);
	Lines = { Top, Bottom, Left, Right };
}

void FModularCrosshairSpec::RunFrame()
{
	World->RunFrame();
	World->Paint();
}

void FModularCrosshairSpec::Run(float Seconds)
{
	for (int32 Frames = FMath::RoundToInt32(Seconds / FHudTestWorld::FrameTime); Frames > 0; --Frames)
	{
		RunFrame();
	}
}

void FModularCrosshairSpec::RunFrameOfNoTime()
{
	World->RunFrame();
	World->Paint(0.0f);
}

void FModularCrosshairSpec::PaintInEditor()
{
	FSlateApplication::Get().Tick(ESlateTickType::Widgets);
	World->Paint();
}

UModularWeapon* FModularCrosshairSpec::TakeOut(const UModularWeaponDefinition* Weapon)
{
	UModularWeapon* Equipped = Pawn->Weapons->EquipWeapon(Weapon);
	Run(0.6f);
	return Equipped;
}

double FModularCrosshairSpec::GetDistance(const UHudTestPart* Line) const
{
	const FBox2D Box = Line->GetBox();
	if (Line == Top)
	{
		return Middle.Y - Box.Max.Y;
	}
	if (Line == Bottom)
	{
		return Box.Min.Y - Middle.Y;
	}
	return Line == Left ? Middle.X - Box.Max.X : Box.Min.X - Middle.X;
}

void FModularCrosshairSpec::TestLines(const FString& When, double Distance)
{
	for (const UHudTestPart* Line : Lines)
	{
		TestTrue(FString::Printf(TEXT("%s: %s can be seen"), *When, *Line->GetName()), Line->IsSeen());
	}
	TestLinesThatShow(When, Distance);
}

void FModularCrosshairSpec::TestLinesThatShow(const FString& When, double Distance)
{
	for (const UHudTestPart* Line : Lines)
	{
		if (Line->IsSeen())
		{
			TestNearlyEqual(FString::Printf(TEXT("%s: from the middle to %s"), *When, *Line->GetName()), GetDistance(Line), Distance, 0.1);

			const FVector2D FromMiddle = Line->GetBox().GetCenter() - Middle;
			const double ToTheSide = Line == Top || Line == Bottom ? FromMiddle.X : FromMiddle.Y;
			TestNearlyEqual(FString::Printf(TEXT("%s: how far %s is off to the side"), *When, *Line->GetName()), ToTheSide, 0.0, 0.1);
		}
	}
}

void FModularCrosshairSpec::TestNoLines(const FString& When)
{
	for (const UHudTestPart* Line : Lines)
	{
		TestFalse(FString::Printf(TEXT("%s: %s can be seen"), *When, *Line->GetName()), Line->IsSeen());
	}
}

void FModularCrosshairSpec::TestOpacity(const FString& When, float Opacity)
{
	TestNearlyEqual(FString::Printf(TEXT("%s: the dot's opacity"), *When), Dot->GetSeenOpacity(), Opacity, 0.01f);
	for (const UHudTestPart* Line : Lines)
	{
		TestNearlyEqual(FString::Printf(TEXT("%s: the opacity of %s"), *When, *Line->GetName()), Line->GetSeenOpacity(), Opacity, 0.01f);
	}
}

void FModularCrosshairSpec::TestSize(const UHudTestPart* Part, double Width, double Height)
{
	const FVector2D PartSize = Part->GetBox().GetSize();
	TestNearlyEqual(FString::Printf(TEXT("How wide %s is"), *Part->GetName()), PartSize.X, Width, 0.1);
	TestNearlyEqual(FString::Printf(TEXT("How high %s is"), *Part->GetName()), PartSize.Y, Height, 0.1);
}

void FModularCrosshairSpec::Define()
{
	Describe("The spread", [this]()
	{
		It("reaches as many pixels from the middle as a shot can stray, on a 16 to 9 screen that shows 90 degrees across", [this]()
		{
			// The edge is 960 pixels from the middle. It's 45 degrees to the side, which is as far to the side as in front: tan(45 degrees) = 1.
			const FMatrix View = MakeViewByWidth(45.0f, 1920.0f, 1080.0f);
			// 960 * tan(2 degrees) = 960 * 0.0349208
			TestNearlyEqual(TEXT("2 degrees"), UHudTestCrosshair::GetSpreadRadius(2.0f, View, 1920.0f), 33.524f, 0.01f);
			// 960 * tan(10 degrees) = 960 * 0.1763270
			TestNearlyEqual(TEXT("10 degrees"), UHudTestCrosshair::GetSpreadRadius(10.0f, View, 1920.0f), 169.274f, 0.01f);
			// The edge itself.
			TestNearlyEqual(TEXT("45 degrees"), UHudTestCrosshair::GetSpreadRadius(45.0f, View, 1920.0f), 960.0f, 0.05f);
		});

		It("reaches as many pixels on a 21 to 9 screen of the same height, which only shows more to the sides", [this]()
		{
			// The edge is 1260 pixels from the middle, and 1260 / 960 = 1.3125 to the side for 1 in front. 1260 * 0.0349208 / 1.3125 = 33.524
			const FMatrix View = MakeViewByHeight(2520.0f, 1080.0f);
			TestNearlyEqual(TEXT("2 degrees"), UHudTestCrosshair::GetSpreadRadius(2.0f, View, 2520.0f), 33.524f, 0.01f);
		});

		It("reaches as many pixels on a 4 to 3 screen of the same height, which only shows less to the sides", [this]()
		{
			// The edge is 720 pixels from the middle, and 720 / 960 = 0.75 to the side for 1 in front. 720 * 0.0349208 / 0.75 = 33.524
			const FMatrix View = MakeViewByHeight(1440.0f, 1080.0f);
			TestNearlyEqual(TEXT("2 degrees"), UHudTestCrosshair::GetSpreadRadius(2.0f, View, 1440.0f), 33.524f, 0.01f);
		});

		It("reaches twice as many pixels when the camera zooms in so that half as much is seen", [this]()
		{
			// Half as much to the side at the edge is a tangent of 0.5, which is 26.565 degrees. 960 * 0.0349208 / 0.5 = 67.048
			const FMatrix View = MakeViewByWidth(FMath::RadiansToDegrees(FMath::Atan(0.5f)), 1920.0f, 1080.0f);
			TestNearlyEqual(TEXT("2 degrees"), UHudTestCrosshair::GetSpreadRadius(2.0f, View, 1920.0f), 67.048f, 0.01f);
		});

		It("reaches as many pixels in the left half of a split screen, which only shows less to the sides", [this]()
		{
			// The edge is 480 pixels from the middle of that half, and 480 / 960 = 0.5 to the side for 1 in front. 480 * 0.0349208 / 0.5 = 33.524
			const FMatrix View = MakeViewByHeight(960.0f, 1080.0f);
			TestNearlyEqual(TEXT("2 degrees"), UHudTestCrosshair::GetSpreadRadius(2.0f, View, 960.0f), 33.524f, 0.01f);
		});

		It("reaches half as many pixels in the left half of a split screen that still shows 90 degrees across", [this]()
		{
			// 480 * tan(2 degrees) = 480 * 0.0349208
			const FMatrix View = MakeViewByWidth(45.0f, 960.0f, 1080.0f);
			TestNearlyEqual(TEXT("2 degrees"), UHudTestCrosshair::GetSpreadRadius(2.0f, View, 960.0f), 16.762f, 0.01f);
		});

		It("reaches nowhere for 0 degrees and for a number below 0", [this]()
		{
			const FMatrix View = MakeViewByWidth(45.0f, 1920.0f, 1080.0f);
			TestEqual(TEXT("0 degrees"), UHudTestCrosshair::GetSpreadRadius(0.0f, View, 1920.0f), 0.0f);
			TestEqual(TEXT("-1 degree"), UHudTestCrosshair::GetSpreadRadius(-1.0f, View, 1920.0f), 0.0f);
			TestEqual(TEXT("-100 degrees"), UHudTestCrosshair::GetSpreadRadius(-100.0f, View, 1920.0f), 0.0f);
		});

		It("never reaches without end, and never comes back in for more degrees", [this]()
		{
			const FMatrix View = MakeViewByWidth(45.0f, 1920.0f, 1080.0f);
			const float AtTheEdge = UHudTestCrosshair::GetSpreadRadius(45.0f, View, 1920.0f);
			for (const float Degrees : { 89.0f, 89.999f, 90.0f, 90.001f, 120.0f, 180.0f, 270.0f, 360.0f, 1000.0f })
			{
				const float Radius = UHudTestCrosshair::GetSpreadRadius(Degrees, View, 1920.0f);
				TestTrue(FString::Printf(TEXT("%.3f degrees end somewhere"), Degrees), FMath::IsFinite(Radius));
				TestTrue(FString::Printf(TEXT("%.3f degrees reach as far as 45 at least"), Degrees), Radius >= AtTheEdge);
			}
		});
	});

	Describe("On the screen", [this]()
	{
		BeforeEach([this]()
		{
			World = MakeUnique<FHudTestWorld>(*this);
			Pawn = &World->SpawnPawn();
			World->Possess(Pawn);
			MakeCrosshair();
		});

		AfterEach([this]()
		{
			Lines.Empty();
			Dot = Top = Bottom = Left = Right = nullptr;
			Crosshair = nullptr;
			Pawn = nullptr;
			World.Reset();
		});

		Describe("each line", [this]()
		{
			It("starts the Gap away from the middle, for a weapon that always hits the middle", [this]()
			{
				World->AddToScreen(*Crosshair);
				TakeOut(World->MakeWeapon(TEXT("Laser")));
				TestLines(TEXT("Without spread"), 10.0);
				TestSize(Top, 4.0, 12.0);
				TestSize(Bottom, 4.0, 12.0);
				TestSize(Left, 12.0, 4.0);
				TestSize(Right, 12.0, 4.0);
			});

			It("starts as much further out as a shot can stray", [this]()
			{
				World->AddToScreen(*Crosshair);
				TakeOut(World->MakeWeapon(TEXT("Rifle"), 2.0f));
				TestLines(TEXT("With 2 degrees"), 10.0 + TwoDegrees);
				TestSize(Top, 4.0, 12.0);
				TestSize(Left, 12.0, 4.0);
			});

			It("moves when the spread changes, such as to half of it while aiming", [this]()
			{
				UModularWeaponDefinition* Rifle = World->MakeWeapon(TEXT("Rifle"), 2.0f);
				FModularTagMultiplier& WhileAiming = CastChecked<UModularWeaponAction_Attack>(Rifle->Actions[0])->Spread.Multipliers.AddDefaulted_GetRef();
				WhileAiming.Tag = HudTestTags::Aiming;
				WhileAiming.Multiplier = 0.5f;
				World->AddToScreen(*Crosshair);
				TakeOut(Rifle);
				TestLines(TEXT("Before"), 10.0 + TwoDegrees);

				Pawn->AbilitySystem->AddLooseGameplayTag(HudTestTags::Aiming);
				Run(0.1f);
				TestLines(TEXT("While aiming"), 10.0 + OneDegree);

				Pawn->AbilitySystem->RemoveLooseGameplayTag(HudTestTags::Aiming);
				Run(0.1f);
				TestLines(TEXT("After aiming"), 10.0 + TwoDegrees);
			});

			It("is placed by how it looks, such as one that is another one turned by 90 degrees", [this]()
			{
				// The lines to the sides are made as the ones above and below, and lie on their sides in the designer.
				Left->Size = FVector2D(4.0, 12.0);
				Left->SetRenderTransformAngle(90.0f);
				Right->Size = FVector2D(4.0, 12.0);
				Right->SetRenderTransformAngle(-90.0f);
				World->AddToScreen(*Crosshair);
				TakeOut(World->MakeWeapon(TEXT("Rifle"), 2.0f));
				TestLines(TEXT("With 2 degrees"), 10.0 + TwoDegrees);
				TestSize(Left, 12.0, 4.0);
				TestSize(Right, 12.0, 4.0);
			});

			It("is in the same place in a Canvas Panel", [this]()
			{
				MakeCrosshair(UCanvasPanel::StaticClass());
				World->AddToScreen(*Crosshair);
				TakeOut(World->MakeWeapon(TEXT("Rifle"), 2.0f));
				TestLines(TEXT("With 2 degrees"), 10.0 + TwoDegrees);
				TestSize(Top, 4.0, 12.0);
				TestSize(Left, 12.0, 4.0);
			});

			It("opens by the same pixels with a layout scale of 2, such as on a screen twice as high", [this]()
			{
				World->AddToScreen(*Crosshair, 2.0f);
				TakeOut(World->MakeWeapon(TEXT("Rifle"), 2.0f));
				TestLines(TEXT("With 2 degrees"), 2.0 * 10.0 + TwoDegrees);
				TestSize(Top, 8.0, 24.0);
				TestSize(Left, 24.0, 8.0);
			});

			It("opens by the same pixels in a widget with a render scale of 2", [this]()
			{
				Crosshair->SetRenderScale(FVector2D(2.0, 2.0));
				World->AddToScreen(*Crosshair);
				TakeOut(World->MakeWeapon(TEXT("Rifle"), 2.0f));
				TestLines(TEXT("With 2 degrees"), 2.0 * 10.0 + TwoDegrees);
				TestSize(Top, 8.0, 24.0);
				TestSize(Left, 24.0, 8.0);
			});

			It("opens by the same pixels with both", [this]()
			{
				Crosshair->SetRenderScale(FVector2D(2.0, 2.0));
				World->AddToScreen(*Crosshair, 2.0f);
				TakeOut(World->MakeWeapon(TEXT("Rifle"), 2.0f));
				TestLines(TEXT("With 2 degrees"), 4.0 * 10.0 + TwoDegrees);
			});

			It("opens by the same pixels in a Scale Box that makes it twice as large", [this]()
			{
				UScaleBox* ScaleBox = Crosshair->WidgetTree->ConstructWidget<UScaleBox>();
				ScaleBox->SetStretch(EStretch::UserSpecified);
				ScaleBox->SetUserSpecifiedScale(2.0f);
				ScaleBox->AddChild(Crosshair->WidgetTree->RootWidget);
				Crosshair->WidgetTree->RootWidget = ScaleBox;
				World->AddToScreen(*Crosshair);
				TakeOut(World->MakeWeapon(TEXT("Rifle"), 2.0f));
				TestLines(TEXT("With 2 degrees"), 2.0 * 10.0 + TwoDegrees);
				TestSize(Top, 8.0, 24.0);
				TestSize(Left, 24.0, 8.0);
			});

			It("opens by the same pixels to every side in a widget that's stretched to one side only", [this]()
			{
				Crosshair->SetRenderScale(FVector2D(2.0, 1.0));
				World->AddToScreen(*Crosshair);
				TakeOut(World->MakeWeapon(TEXT("Rifle"), 2.0f));

				// The Gap is a part of the crosshair, and is stretched along with it.
				TestNearlyEqual(TEXT("From the middle to the left"), GetDistance(Left), 2.0 * 10.0 + TwoDegrees, 0.1);
				TestNearlyEqual(TEXT("From the middle to the right"), GetDistance(Right), 2.0 * 10.0 + TwoDegrees, 0.1);
				TestNearlyEqual(TEXT("From the middle up"), GetDistance(Top), 10.0 + TwoDegrees, 0.1);
				TestNearlyEqual(TEXT("From the middle down"), GetDistance(Bottom), 10.0 + TwoDegrees, 0.1);
			});

			It("goes by what the player's camera shows", [this]()
			{
				World->AddToScreen(*Crosshair);
				TakeOut(World->MakeWeapon(TEXT("Rifle"), 2.0f));

				World->ShowView(90.0f);
				RunFrame();
				TestLines(TEXT("90 degrees across"), 10.0 + TwoDegrees);

				// Half as much is seen when the edge is half as far to the side as it's in front: 2 * atan(0.5) = 53.130 degrees.
				World->ShowView(53.130f);
				RunFrame();
				TestLines(TEXT("Zoomed in so that half as much is seen"), 10.0 + 2.0 * TwoDegrees);

				World->ShowView(90.0f, FVector2D(0.5, 1.0));
				RunFrame();
				TestLines(TEXT("90 degrees across in half of a split screen"), 10.0 + 0.5 * TwoDegrees);
			});

			It("is in its place in the very first frame, or can't be seen yet", [this]()
			{
				TakeOut(World->MakeWeapon(TEXT("Rifle"), 2.0f));
				for (const float Fade : { 0.0f, 0.1f })
				{
					MakeCrosshair();
					Crosshair->FadeTime = Fade;
					World->AddToScreen(*Crosshair);
					for (int32 Frame = 1; Frame <= 10; ++Frame)
					{
						World->Paint();
						TestLinesThatShow(FString::Printf(TEXT("Frame %d with a Fade Time of %.1f"), Frame, Fade), 10.0 + TwoDegrees);
					}
					TestLines(FString::Printf(TEXT("In the end with a Fade Time of %.1f"), Fade), 10.0 + TwoDegrees);
				}
			});

			It("is in its place in the first frame after the crosshair is added again, or can't be seen yet", [this]()
			{
				World->AddToScreen(*Crosshair);
				TakeOut(World->MakeWeapon(TEXT("Rifle"), 2.0f));
				World->RemoveFromScreen(*Crosshair);

				// Meanwhile the pawn takes out another weapon, whose shots stray less.
				Pawn->Weapons->EquipWeapon(World->MakeWeapon(TEXT("Handgun"), 1.0f));
				Run(1.2f);

				World->AddToScreen(*Crosshair);
				for (int32 Frame = 1; Frame <= 10; ++Frame)
				{
					World->Paint();
					TestLinesThatShow(FString::Printf(TEXT("Frame %d"), Frame), 10.0 + OneDegree);
				}
				TestLines(TEXT("In the end"), 10.0 + OneDegree);
			});
		});

		Describe("what the designer set on a part stays", [this]()
		{
			It("such as a line that's half see-through", [this]()
			{
				Top->SetRenderOpacity(0.5f);
				World->AddToScreen(*Crosshair);
				UModularWeapon* Rifle = TakeOut(World->MakeWeapon(TEXT("Rifle")));
				TestNearlyEqual(TEXT("The line that's half see-through"), Top->GetSeenOpacity(), 0.5f, 0.01f);
				TestNearlyEqual(TEXT("Another line"), Bottom->GetSeenOpacity(), 1.0f, 0.01f);

				Pawn->Weapons->UnequipWeapon(Rifle);
				Run(0.1f);
				TakeOut(World->MakeWeapon(TEXT("Handgun")));
				TestNearlyEqual(TEXT("Once it was hidden and is shown again"), Top->GetSeenOpacity(), 0.5f, 0.01f);

				World->RemoveFromScreen(*Crosshair);
				World->AddToScreen(*Crosshair);
				Run(0.1f);
				TestNearlyEqual(TEXT("Once the crosshair was removed and is added again"), Top->GetSeenOpacity(), 0.5f, 0.01f);
			});

			It("such as a dot that's turned to stand on its corner", [this]()
			{
				Dot->SetRenderTransformAngle(45.0f);
				World->AddToScreen(*Crosshair);
				TakeOut(World->MakeWeapon(TEXT("Rifle"), 2.0f));

				// From corner to corner, a square of 4 by 4 is 4 * 1.41421 long.
				TestSize(Dot, 5.657, 5.657);
			});

			It("such as a dot that's moved", [this]()
			{
				Dot->SetRenderTranslation(FVector2D(10.0, -6.0));
				World->AddToScreen(*Crosshair);
				TakeOut(World->MakeWeapon(TEXT("Rifle"), 2.0f));
				TestTrue(TEXT("It's 10 to the right and 6 up"), Dot->GetBox().GetCenter().Equals(Middle + FVector2D(10.0, -6.0), 0.1));

				World->RemoveFromScreen(*Crosshair);
				World->AddToScreen(*Crosshair);
				Run(0.1f);
				TestTrue(TEXT("It still is once the crosshair was removed and is added again"), Dot->GetBox().GetCenter().Equals(Middle + FVector2D(10.0, -6.0), 0.1));
			});

			It("such as a line that's moved, also with another Crosshair Size", [this]()
			{
				Top->SetRenderTranslation(FVector2D(0.0, -5.0));
				World->AddToScreen(*Crosshair);
				TakeOut(World->MakeWeapon(TEXT("Rifle"), 2.0f));
				TestNearlyEqual(TEXT("From the middle to the line that's moved"), GetDistance(Top), 10.0 + 5.0 + TwoDegrees, 0.1);
				TestNearlyEqual(TEXT("From the middle to another line"), GetDistance(Bottom), 10.0 + TwoDegrees, 0.1);

				Crosshair->SetCrosshairSize(2.0f);
				RunFrame();
				TestNearlyEqual(TEXT("At 2, from the middle to the line that's moved"), GetDistance(Top), 2.0 * (10.0 + 5.0) + TwoDegrees, 0.1);
				TestNearlyEqual(TEXT("At 2, from the middle to another line"), GetDistance(Bottom), 2.0 * 10.0 + TwoDegrees, 0.1);
			});

			It("such as a line's pivot, which changes nothing about where it is", [this]()
			{
				// At the end next to the middle, at a corner, and beside the line.
				Top->SetRenderTransformPivot(FVector2D(0.5, 1.0));
				Left->SetRenderTransformPivot(FVector2D(0.0, 0.0));
				Right->SetRenderTransformPivot(FVector2D(-1.0, 0.5));
				World->AddToScreen(*Crosshair);
				TakeOut(World->MakeWeapon(TEXT("Rifle"), 2.0f));
				TestLines(TEXT("At 1"), 10.0 + TwoDegrees);

				Crosshair->SetCrosshairSize(2.0f);
				RunFrame();
				TestLines(TEXT("At 2"), 2.0 * 10.0 + TwoDegrees);
				TestSize(Top, 8.0, 24.0);
				TestSize(Left, 24.0, 8.0);
				TestSize(Right, 24.0, 8.0);
			});

			It("and what an animation or a Blueprint sets while it's shown counts too", [this]()
			{
				World->AddToScreen(*Crosshair);
				TakeOut(World->MakeWeapon(TEXT("Rifle"), 2.0f));
				Dot->SetRenderTransformAngle(45.0f);
				Top->SetRenderOpacity(0.25f);
				Bottom->SetRenderScale(FVector2D(1.0, 2.0));

				for (int32 Frame = 1; Frame <= 3; ++Frame)
				{
					RunFrame();
					TestLines(FString::Printf(TEXT("Frame %d"), Frame), 10.0 + TwoDegrees);
					TestSize(Dot, 5.657, 5.657);
					TestSize(Bottom, 4.0, 24.0);
					TestNearlyEqual(TEXT("The line that got an opacity"), Top->GetSeenOpacity(), 0.25f, 0.01f);
				}
			});

			It("and an opacity that's set while the crosshair is hidden counts once it shows", [this]()
			{
				World->AddToScreen(*Crosshair);
				Run(0.1f);
				Top->SetRenderOpacity(0.5f);
				Run(0.1f);
				TestNoLines(TEXT("With empty hands"));

				TakeOut(World->MakeWeapon(TEXT("Rifle")));
				TestNearlyEqual(TEXT("The line that got an opacity"), Top->GetSeenOpacity(), 0.5f, 0.01f);
				TestNearlyEqual(TEXT("Another line"), Bottom->GetSeenOpacity(), 1.0f, 0.01f);
			});

			It("because the crosshair only moves what's painted, and never the part itself", [this]()
			{
				Crosshair->SetCrosshairSize(2.0f);
				World->AddToScreen(*Crosshair);
				TakeOut(World->MakeWeapon(TEXT("Rifle"), 2.0f));
				for (const UHudTestPart* Part : TArray<const UHudTestPart*>({ Dot, Top, Bottom, Left, Right }))
				{
					TestTrue(FString::Printf(TEXT("%s has the transform it began with"), *Part->GetName()), Part->GetRenderTransform() == FWidgetTransform());
				}
			});
		});

#if WITH_EDITOR
		Describe("in the designer", [this]()
		{
			It("the lines are where a weapon with the Preview Spread has them, and follow what's changed there", [this]()
			{
				Crosshair->PreviewSpread = 1.5f;
				Crosshair->SetDesignerFlags(EWidgetDesignFlags::Designing);
				World->AddToScreen(*Crosshair);
				PaintInEditor();
				PaintInEditor();

				// 960 * tan(1.5 degrees) = 960 * 0.0261859
				TestLines(TEXT("With 1.5 degrees"), 10.0 + 25.138);
				TestOpacity(TEXT("With 1.5 degrees"), 1.0f);

				Crosshair->Gap = 30.0f;
				PaintInEditor();
				TestLines(TEXT("With another Gap"), 30.0 + 25.138);

				Crosshair->PreviewSpread = 2.0f;
				PaintInEditor();
				TestLines(TEXT("With another Preview Spread"), 30.0 + TwoDegrees);
			});
		});
#endif

		Describe("parts that aren't there", [this]()
		{
			It("are no problem for the others", [this]()
			{
				Crosshair->Dot = nullptr;
				Crosshair->BottomLine = nullptr;
				Crosshair->LeftLine = nullptr;
				Crosshair->RightLine = nullptr;
				Lines = { Top };
				World->AddToScreen(*Crosshair);
				TakeOut(World->MakeWeapon(TEXT("Rifle"), 2.0f));
				TestLines(TEXT("With 2 degrees"), 10.0 + TwoDegrees);
			});

			It("are no problem when none is there", [this]()
			{
				UHudTestCrosshair& Empty = World->MakeWidget<UHudTestCrosshair>();
				Empty.SetCrosshairSize(2.0f);
				Empty.SetAlwaysShowDot(true);
				World->AddToScreen(Empty);
				TakeOut(World->MakeWeapon(TEXT("Rifle"), 2.0f));
				TestTrue(TEXT("It still knows that it's shown"), Empty.IsCrosshairShown());
			});
		});

		Describe("it shows", [this]()
		{
			BeforeEach([this]()
			{
				World->AddToScreen(*Crosshair);
				Run(0.1f);
			});

			It("nothing with empty hands", [this]()
			{
				TestFalse(TEXT("Is Crosshair Shown"), Crosshair->IsCrosshairShown());
				TestOpacity(TEXT("With empty hands"), 0.0f);
			});

			It("from the moment a weapon starts to come out", [this]()
			{
				UModularWeapon* Rifle = Pawn->Weapons->EquipWeapon(World->MakeWeapon(TEXT("Rifle")));
				RunFrame();
				TestTrue(TEXT("The weapon is still on its way out"), Rifle->GetState() == EModularWeaponState::Drawing);
				TestTrue(TEXT("Is Crosshair Shown"), Crosshair->IsCrosshairShown());
				TestOpacity(TEXT("As it comes out"), 1.0f);
			});

			It("until a weapon is put away", [this]()
			{
				UModularWeapon* Rifle = TakeOut(World->MakeWeapon(TEXT("Rifle")));
				Pawn->Weapons->PutAwayWeapon();
				RunFrame();

				int32 FramesOnItsWay = 0;
				for (; FramesOnItsWay < 100 && Rifle->GetState() == EModularWeaponState::PuttingAway; ++FramesOnItsWay)
				{
					TestTrue(TEXT("Is Crosshair Shown while it's on its way"), Crosshair->IsCrosshairShown());
					RunFrame();
				}
				TestTrue(TEXT("It took a while"), FramesOnItsWay > 10);
				TestTrue(TEXT("It's away"), Rifle->GetState() == EModularWeaponState::PutAway);
				TestFalse(TEXT("Is Crosshair Shown once it's away"), Crosshair->IsCrosshairShown());
				TestNoLines(TEXT("Once it's away"));
			});

			It("not any more when the weapon is taken away from the pawn", [this]()
			{
				UModularWeapon* Rifle = TakeOut(World->MakeWeapon(TEXT("Rifle")));
				Pawn->Weapons->UnequipWeapon(Rifle);
				RunFrame();
				TestFalse(TEXT("Is Crosshair Shown"), Crosshair->IsCrosshairShown());
			});

			It("without a blink when the pawn switches from one weapon to another", [this]()
			{
				TakeOut(World->MakeWeapon(TEXT("Rifle")));
				UModularWeapon* Handgun = Pawn->Weapons->EquipWeapon(World->MakeWeapon(TEXT("Handgun")));

				int32 FramesWithoutIt = 0;
				for (int32 Frame = 0; Frame < 75; ++Frame)
				{
					RunFrame();
					FramesWithoutIt += Crosshair->IsCrosshairShown() && Top->IsSeen() ? 0 : 1;
				}
				TestTrue(TEXT("The other weapon is out"), Handgun->GetState() == EModularWeaponState::Ready);
				TestEqual(TEXT("Frames without it"), FramesWithoutIt, 0);
				TestEqual(TEXT("How often On Crosshair Shown Changed came"), Crosshair->Told.Num(), 1);
			});
		});

		Describe("Show While", [this]()
		{
			It("can take a tag of the pawn, such as one for aiming", [this]()
			{
				Crosshair->ShowWhile.RequireTags.AddTag(HudTestTags::Aiming);
				World->AddToScreen(*Crosshair);
				TakeOut(World->MakeWeapon(TEXT("Rifle")));
				TestFalse(TEXT("Shown without the tag"), Crosshair->IsCrosshairShown());

				Pawn->AbilitySystem->AddLooseGameplayTag(HudTestTags::Aiming);
				RunFrame();
				TestTrue(TEXT("Shown with the tag"), Crosshair->IsCrosshairShown());

				Pawn->AbilitySystem->RemoveLooseGameplayTag(HudTestTags::Aiming);
				RunFrame();
				TestFalse(TEXT("Shown without the tag again"), Crosshair->IsCrosshairShown());
			});

			It("can take a tag of the weapon, such as its type", [this]()
			{
				Crosshair->ShowWhile.RequireTags.AddTag(HudTestTags::Type_Handgun);
				World->AddToScreen(*Crosshair);
				TakeOut(World->MakeWeapon(TEXT("Rifle")));
				TestFalse(TEXT("Shown for a rifle"), Crosshair->IsCrosshairShown());

				UModularWeaponDefinition* Handgun = World->MakeWeapon(TEXT("Handgun"));
				Handgun->Tags.AddTag(HudTestTags::Type_Handgun);
				Pawn->Weapons->EquipWeapon(Handgun);
				Run(1.2f);
				TestTrue(TEXT("Shown for a handgun"), Crosshair->IsCrosshairShown());
			});

			It("can take one tag of the pawn and one of the weapon", [this]()
			{
				Crosshair->ShowWhile.RequireTags.AddTag(HudTestTags::Aiming);
				Crosshair->ShowWhile.RequireTags.AddTag(HudTestTags::Type_Handgun);
				World->AddToScreen(*Crosshair);

				UModularWeaponDefinition* Handgun = World->MakeWeapon(TEXT("Handgun"));
				Handgun->Tags.AddTag(HudTestTags::Type_Handgun);
				TakeOut(Handgun);
				TestFalse(TEXT("Shown with the weapon's tag alone"), Crosshair->IsCrosshairShown());

				Pawn->AbilitySystem->AddLooseGameplayTag(HudTestTags::Aiming);
				RunFrame();
				TestTrue(TEXT("Shown with both"), Crosshair->IsCrosshairShown());
			});

			It("can take a tag that hides it, such as one for being stunned", [this]()
			{
				Crosshair->ShowWhile.IgnoreTags.AddTag(HudTestTags::Stunned);
				World->AddToScreen(*Crosshair);
				TakeOut(World->MakeWeapon(TEXT("Rifle")));
				TestTrue(TEXT("Shown without the tag"), Crosshair->IsCrosshairShown());

				Pawn->AbilitySystem->AddLooseGameplayTag(HudTestTags::Stunned);
				RunFrame();
				TestFalse(TEXT("Shown with the tag"), Crosshair->IsCrosshairShown());
			});

			It("can take a tag of the weapon that hides it", [this]()
			{
				Crosshair->ShowWhile.IgnoreTags.AddTag(HudTestTags::Type_Handgun);
				World->AddToScreen(*Crosshair);
				UModularWeaponDefinition* Handgun = World->MakeWeapon(TEXT("Handgun"));
				Handgun->Tags.AddTag(HudTestTags::Type_Handgun);
				TakeOut(Handgun);
				TestFalse(TEXT("Shown"), Crosshair->IsCrosshairShown());
			});

			It("goes by the ability system on the player state when it's there", [this]()
			{
				Crosshair->ShowWhile.RequireTags.AddTag(HudTestTags::Aiming);
				World->AddToScreen(*Crosshair);
				Pawn = &World->PossessPawnOfPlayerState();
				TakeOut(World->MakeWeapon(TEXT("Rifle")));
				TestFalse(TEXT("Shown without the tag"), Crosshair->IsCrosshairShown());

				Pawn->AbilitySystem->AddLooseGameplayTag(HudTestTags::Aiming);
				RunFrame();
				TestTrue(TEXT("Shown with the tag"), Crosshair->IsCrosshairShown());
			});
		});

		Describe("Fade Time", [this]()
		{
			BeforeEach([this]()
			{
				Crosshair->FadeTime = 0.1f;
				World->AddToScreen(*Crosshair);
				Run(0.1f);
			});

			It("is how long it takes to be there completely", [this]()
			{
				Pawn->Weapons->EquipWeapon(World->MakeWeapon(TEXT("Rifle")));
				RunFrameOfNoTime();
				World->Paint(0.05f);
				TestOpacity(TEXT("Halfway"), 0.5f);
				World->Paint(0.05f);
				TestOpacity(TEXT("In the end"), 1.0f);
			});

			It("is how long it takes to be gone", [this]()
			{
				UModularWeapon* Rifle = TakeOut(World->MakeWeapon(TEXT("Rifle")));
				Pawn->Weapons->UnequipWeapon(Rifle);
				RunFrameOfNoTime();
				TestFalse(TEXT("Is Crosshair Shown while it fades out"), Crosshair->IsCrosshairShown());
				World->Paint(0.05f);
				TestOpacity(TEXT("Halfway"), 0.5f);
				World->Paint(0.05f);
				TestOpacity(TEXT("In the end"), 0.0f);
			});

			It("counts from where it is when it's turned around halfway", [this]()
			{
				UModularWeapon* Rifle = Pawn->Weapons->EquipWeapon(World->MakeWeapon(TEXT("Rifle")));
				RunFrameOfNoTime();
				World->Paint(0.05f);

				Pawn->Weapons->UnequipWeapon(Rifle);
				RunFrameOfNoTime();
				TestOpacity(TEXT("As it turns around"), 0.5f);
				World->Paint(0.025f);
				TestOpacity(TEXT("On its way back"), 0.25f);

				Pawn->Weapons->EquipWeapon(World->MakeWeapon(TEXT("Handgun")));
				RunFrameOfNoTime();
				TestOpacity(TEXT("As it turns around once more"), 0.25f);
				World->Paint(0.025f);
				TestOpacity(TEXT("On its way in again"), 0.5f);
			});

			It("of 0 is at once", [this]()
			{
				Crosshair->FadeTime = 0.0f;
				UModularWeapon* Rifle = Pawn->Weapons->EquipWeapon(World->MakeWeapon(TEXT("Rifle")));
				RunFrame();
				TestOpacity(TEXT("A frame after the weapon starts to come out"), 1.0f);

				Pawn->Weapons->UnequipWeapon(Rifle);
				RunFrame();
				TestOpacity(TEXT("A frame after it's gone"), 0.0f);
			});

			It("goes on while the game is paused", [this]()
			{
				Pawn->Weapons->EquipWeapon(World->MakeWeapon(TEXT("Rifle")));
				RunFrameOfNoTime();
				World->SetPaused(true);
				World->RunFrame();
				World->Paint(0.05f);
				TestOpacity(TEXT("Halfway"), 0.5f);
				World->RunFrame();
				World->Paint(0.05f);
				TestOpacity(TEXT("In the end"), 1.0f);
				World->SetPaused(false);
			});

			It("leaves the lines where they are while they fade out", [this]()
			{
				TakeOut(World->MakeWeapon(TEXT("Rifle"), 2.0f));
				Pawn->Weapons->PutAwayWeapon();

				int32 FramesOfFading = 0;
				for (int32 Frame = 1; Frame <= 50; ++Frame)
				{
					RunFrame();
					TestLinesThatShow(FString::Printf(TEXT("Frame %d"), Frame), 10.0 + TwoDegrees);
					FramesOfFading += Top->IsSeen() && Top->GetSeenOpacity() < 0.99f ? 1 : 0;
				}
				TestTrue(TEXT("It was fading for some frames"), FramesOfFading > 0);
				TestNoLines(TEXT("In the end"));
			});
		});

		Describe("Set Always Show Dot", [this]()
		{
			It("shows the dot with empty hands, and only the dot", [this]()
			{
				Crosshair->FadeTime = 0.1f;
				Crosshair->SetAlwaysShowDot(true);
				World->AddToScreen(*Crosshair);
				Run(0.2f);
				TestNearlyEqual(TEXT("The dot's opacity"), Dot->GetSeenOpacity(), 1.0f, 0.01f);
				TestNoLines(TEXT("With empty hands"));
				TestFalse(TEXT("Is Crosshair Shown"), Crosshair->IsCrosshairShown());
				TestEqual(TEXT("How often On Crosshair Shown Changed came"), Crosshair->Told.Num(), 0);
			});

			It("shows the dot without a pawn", [this]()
			{
				World->Possess(nullptr);
				Crosshair->SetAlwaysShowDot(true);
				World->AddToScreen(*Crosshair);
				Run(0.2f);
				TestNearlyEqual(TEXT("The dot's opacity"), Dot->GetSeenOpacity(), 1.0f, 0.01f);
				TestNoLines(TEXT("Without a pawn"));
			});

			It("shows the dot for a pawn without a Weapon Component", [this]()
			{
				World->Possess(&World->SpawnPawnWithoutWeapons());
				Crosshair->SetAlwaysShowDot(true);
				World->AddToScreen(*Crosshair);
				Run(0.2f);
				TestNearlyEqual(TEXT("The dot's opacity"), Dot->GetSeenOpacity(), 1.0f, 0.01f);
				TestNoLines(TEXT("Without a Weapon Component"));
			});

			It("keeps the opacity the dot has in the designer", [this]()
			{
				Dot->SetRenderOpacity(0.5f);
				Crosshair->SetAlwaysShowDot(true);
				World->AddToScreen(*Crosshair);
				Run(0.2f);
				TestNearlyEqual(TEXT("The dot's opacity"), Dot->GetSeenOpacity(), 0.5f, 0.01f);
			});

			It("leaves the dot to go with the lines once it's switched off again", [this]()
			{
				Crosshair->SetAlwaysShowDot(true);
				World->AddToScreen(*Crosshair);
				Run(0.2f);
				Crosshair->SetAlwaysShowDot(false);
				Run(0.2f);
				TestOpacity(TEXT("With empty hands"), 0.0f);

				TakeOut(World->MakeWeapon(TEXT("Rifle")));
				TestOpacity(TEXT("With a weapon out"), 1.0f);
			});
		});

		Describe("Set Crosshair Size", [this]()
		{
			It("makes the parts and the Gap twice as large at 2, and leaves the spread alone", [this]()
			{
				Crosshair->SetCrosshairSize(2.0f);
				World->AddToScreen(*Crosshair);
				TakeOut(World->MakeWeapon(TEXT("Rifle"), 2.0f));
				TestLines(TEXT("At 2"), 2.0 * 10.0 + TwoDegrees);
				TestSize(Top, 8.0, 24.0);
				TestSize(Left, 24.0, 8.0);
				TestSize(Dot, 8.0, 8.0);
				TestTrue(TEXT("The dot is still in the middle"), Dot->GetBox().GetCenter().Equals(Middle, 0.1));
			});

			It("works while it's shown, and back", [this]()
			{
				World->AddToScreen(*Crosshair);
				TakeOut(World->MakeWeapon(TEXT("Rifle"), 2.0f));
				Crosshair->SetCrosshairSize(2.0f);
				RunFrame();
				TestLines(TEXT("At 2"), 2.0 * 10.0 + TwoDegrees);
				TestSize(Top, 8.0, 24.0);

				Crosshair->SetCrosshairSize(1.0f);
				RunFrame();
				TestLines(TEXT("At 1 again"), 10.0 + TwoDegrees);
				TestSize(Top, 4.0, 12.0);
			});

			It("stays when the crosshair is removed and added again", [this]()
			{
				Crosshair->SetCrosshairSize(2.0f);
				World->AddToScreen(*Crosshair);
				TakeOut(World->MakeWeapon(TEXT("Rifle"), 2.0f));
				World->RemoveFromScreen(*Crosshair);
				World->AddToScreen(*Crosshair);
				Run(0.1f);
				TestLines(TEXT("Added again"), 2.0 * 10.0 + TwoDegrees);
				TestSize(Top, 8.0, 24.0);
			});
		});

		Describe("Set Crosshair Color", [this]()
		{
			It("tints every part, so that what's black stays black", [this]()
			{
				const FLinearColor Green(0.1f, 0.9f, 0.2f);
				Crosshair->SetCrosshairColor(Green);
				World->AddToScreen(*Crosshair);
				TakeOut(World->MakeWeapon(TEXT("Rifle")));
				TestTrue(TEXT("It's the widget's Color And Opacity, which multiplies"), Crosshair->GetColorAndOpacity().Equals(Green, 0.001f));
				TestTrue(TEXT("The dot has it"), Dot->GetSeenTint().Equals(Green, 0.001f));
				for (const UHudTestPart* Line : Lines)
				{
					TestTrue(FString::Printf(TEXT("%s has it"), *Line->GetName()), Line->GetSeenTint().Equals(Green, 0.001f));
				}
			});

			It("stays when the crosshair is removed and added again", [this]()
			{
				const FLinearColor Green(0.1f, 0.9f, 0.2f);
				World->AddToScreen(*Crosshair);
				TakeOut(World->MakeWeapon(TEXT("Rifle")));
				Crosshair->SetCrosshairColor(Green);
				World->RemoveFromScreen(*Crosshair);
				World->AddToScreen(*Crosshair);
				Run(0.1f);
				TestTrue(TEXT("A line has it"), Top->GetSeenTint().Equals(Green, 0.001f));
			});
		});

		It("still always shows the dot when it's removed and added again", [this]()
		{
			Crosshair->SetAlwaysShowDot(true);
			World->AddToScreen(*Crosshair);
			Run(0.1f);
			World->RemoveFromScreen(*Crosshair);
			World->AddToScreen(*Crosshair);
			Run(0.1f);
			TestNearlyEqual(TEXT("The dot's opacity"), Dot->GetSeenOpacity(), 1.0f, 0.01f);
			TestNoLines(TEXT("With empty hands"));
		});

		Describe("On Crosshair Shown Changed", [this]()
		{
			It("doesn't come as the crosshair is made with empty hands", [this]()
			{
				World->AddToScreen(*Crosshair);
				Run(0.5f);
				TestEqual(TEXT("How often it came"), Crosshair->Told.Num(), 0);
			});

			It("comes once as it starts to show, and once as it starts to fade out", [this]()
			{
				Crosshair->FadeTime = 0.1f;
				World->AddToScreen(*Crosshair);
				Run(0.1f);
				TakeOut(World->MakeWeapon(TEXT("Rifle")));
				TestTrue(TEXT("It came once, for being shown"), Crosshair->Told == TArray<bool>({ true }));

				Pawn->Weapons->PutAwayWeapon();
				Run(1.0f);
				TestTrue(TEXT("It came once more, for being hidden"), Crosshair->Told == TArray<bool>({ true, false }));
			});

			It("comes once for a weapon that's out already as the crosshair is made", [this]()
			{
				TakeOut(World->MakeWeapon(TEXT("Rifle")));
				World->AddToScreen(*Crosshair);
				Run(0.5f);
				TestTrue(TEXT("It came once, for being shown"), Crosshair->Told == TArray<bool>({ true }));
			});
		});
	});
}

#endif
