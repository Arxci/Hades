#include "Icons/InventoryIconImage.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"
#include "UObject/Package.h"

#include "Icons/InventoryIconRecipe.h"
#include "Icons/InventoryIconStyle.h"

BEGIN_DEFINE_SPEC(FInventoryIconImageSpec, "ModularInventory.Editor.Icons.Image", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

	/** The tests' pictures are this many pixels each way, each pixel from this many samples each way. */
	static constexpr int32 PictureSize = 16;
	static constexpr int32 SamplesPerSide = 2;

	/** How far the tests' camera is from what it captures. */
	static constexpr float CameraDistance = 100.0f;

	static FLinearColor Grey(float Value)
	{
		return FLinearColor(Value, Value, Value);
	}

	/**
	 * What the icon camera captures of a flat plate that faces it, colored ColorAt's color at each pixel. The plate fills the picture
	 * but for Margin empty pixels around it.
	 */
	static InventoryIconImage::FCaptures MakePlate(TFunctionRef<FLinearColor(int32 X, int32 Y)> ColorAt, int32 Margin = 0)
	{
		InventoryIconImage::FCaptures Captures;
		Captures.ImageSize = FIntPoint(PictureSize, PictureSize);
		Captures.Supersampling = SamplesPerSide;
		Captures.Distance = CameraDistance;
		Captures.HalfWidthTangent = 0.25f;

		const int32 RowLength = PictureSize * SamplesPerSide;
		Captures.Color.Reserve(RowLength * RowLength);
		Captures.Depth.Reserve(RowLength * RowLength);
		Captures.Normals.Reserve(RowLength * RowLength);
		for (int32 SampleY = 0; SampleY < RowLength; ++SampleY)
		{
			for (int32 SampleX = 0; SampleX < RowLength; ++SampleX)
			{
				const int32 X = SampleX / SamplesPerSide;
				const int32 Y = SampleY / SamplesPerSide;
				const bool bOnPlate = X >= Margin && Y >= Margin && X < PictureSize - Margin && Y < PictureSize - Margin;
				const FLinearColor Color = bOnPlate ? ColorAt(X, Y) : FLinearColor::Black;

				// A capture's alpha is how see-through the sample is: 0 on the mesh and 1 where it isn't, where its depth is far past the mesh.
				Captures.Color.Add(FLinearColor(Color.R, Color.G, Color.B, bOnPlate ? 0.0f : 1.0f));
				Captures.Depth.Add(bOnPlate ? CameraDistance : 1.e9f);
				Captures.Normals.Add(FVector3f(0.0f, 0.0f, 1.0f));
			}
		}
		return Captures;
	}

	/** Takes one sample off the plate, as at the plate's edge, where only some of a pixel's samples are on it. */
	static void ClearSample(InventoryIconImage::FCaptures& Captures, int32 SampleX, int32 SampleY)
	{
		const int32 SampleIndex = SampleY * PictureSize * SamplesPerSide + SampleX;
		Captures.Color[SampleIndex] = FLinearColor(0.0f, 0.0f, 0.0f, 1.0f);
		Captures.Depth[SampleIndex] = 1.e9f;
	}

	/**
	 * Has the plate's two halves face apart, Slope of the way to their sides: outward, as on the two sides of a roof whose ridge runs down
	 * the middle of the picture toward the camera, or inward for a Slope below 0, as on the two sides of a gutter.
	 */
	static void FoldNormals(InventoryIconImage::FCaptures& Captures, float Slope)
	{
		const int32 RowLength = PictureSize * SamplesPerSide;
		for (int32 SampleIndex = 0; SampleIndex < Captures.Normals.Num(); ++SampleIndex)
		{
			const float Side = SampleIndex % RowLength < RowLength / 2 ? -1.0f : 1.0f;
			Captures.Normals[SampleIndex] = FVector3f(Side * Slope, 0.0f, FMath::Sqrt(1.0f - Slope * Slope));
		}
	}

	/**
	 * Folds the plate itself into a roof whose ridge runs down the middle of the picture, nearest the camera, and falls away by Fall
	 * for each sample to either side. The captured normals are replaced with what a renderer that can't capture them leaves behind.
	 */
	static void FoldDepth(InventoryIconImage::FCaptures& Captures, float Fall)
	{
		const int32 RowLength = PictureSize * SamplesPerSide;
		for (int32 SampleIndex = 0; SampleIndex < Captures.Depth.Num(); ++SampleIndex)
		{
			const int32 SampleX = SampleIndex % RowLength;
			const int32 FromRidge = SampleX < RowLength / 2 ? RowLength / 2 - 1 - SampleX : SampleX - RowLength / 2;
			Captures.Depth[SampleIndex] += Fall * static_cast<float>(FromRidge);
			Captures.Normals[SampleIndex] = FVector3f(0.3f, 0.2f, 0.1f);
		}
	}

	/** Sinks the plate's columns from First to Last by Depth, as a groove cut down it. */
	static void SinkColumns(InventoryIconImage::FCaptures& Captures, int32 First, int32 Last, float Depth)
	{
		const int32 RowLength = PictureSize * SamplesPerSide;
		for (int32 SampleIndex = 0; SampleIndex < Captures.Depth.Num(); ++SampleIndex)
		{
			const int32 X = SampleIndex % RowLength / SamplesPerSide;
			if (X >= First && X <= Last)
			{
				Captures.Depth[SampleIndex] += Depth;
			}
		}
	}

	/** A style as it's first made, which changes nothing. Nothing holds it: garbage collection doesn't run in the middle of a test. */
	static UInventoryIconStyle& MakeStyle()
	{
		return *NewObject<UInventoryIconStyle>(GetTransientPackage());
	}

	/** The icon of an item that has nothing of its own. */
	static TArray<FColor> MakeIcon(const InventoryIconImage::FCaptures& Captures, const UInventoryIconStyle& Style, uint32 Seed = 1)
	{
		return InventoryIconImage::Develop(Captures, Style, FInventoryIconItemLook(), Seed);
	}

	/** The pixel in column X of row Y. A picture that's missing gives empty pixels, so a test of one fails rather than reads past its end. */
	static FColor At(const TArray<FColor>& Pixels, int32 X, int32 Y)
	{
		const int32 Index = Y * PictureSize + X;
		return Pixels.IsValidIndex(Index) ? Pixels[Index] : FColor(0, 0, 0, 0);
	}

	static bool IsNear(const FColor& Pixel, const FColor& Other, int32 Tolerance)
	{
		return FMath::Abs(Pixel.R - Other.R) <= Tolerance && FMath::Abs(Pixel.G - Other.G) <= Tolerance
			&& FMath::Abs(Pixel.B - Other.B) <= Tolerance && FMath::Abs(Pixel.A - Other.A) <= Tolerance;
	}

	/** How many pixels of the two pictures are further apart than Tolerance in any channel. All of them, for pictures of different sizes. */
	static int32 CountDifferent(const TArray<FColor>& Pixels, const TArray<FColor>& Others, int32 Tolerance = 0)
	{
		if (Pixels.Num() != Others.Num())
		{
			return FMath::Max(Pixels.Num(), Others.Num());
		}

		int32 NumDifferent = 0;
		for (int32 Index = 0; Index < Pixels.Num(); ++Index)
		{
			NumDifferent += IsNear(Pixels[Index], Others[Index], Tolerance) ? 0 : 1;
		}
		return NumDifferent;
	}

	/** How many pixels have a color: a channel further than Tolerance from another. */
	static int32 CountColored(const TArray<FColor>& Pixels, int32 Tolerance = 0)
	{
		int32 NumColored = 0;
		for (const FColor& Pixel : Pixels)
		{
			NumColored += FMath::Abs(Pixel.R - Pixel.G) > Tolerance || FMath::Abs(Pixel.G - Pixel.B) > Tolerance ? 1 : 0;
		}
		return NumColored;
	}

	/** How many pixels are see-through all the way and yet not empty. */
	static int32 CountStained(const TArray<FColor>& Pixels)
	{
		int32 NumStained = 0;
		for (const FColor& Pixel : Pixels)
		{
			NumStained += Pixel.A == 0 && (Pixel.R != 0 || Pixel.G != 0 || Pixel.B != 0) ? 1 : 0;
		}
		return NumStained;
	}

	/**
	 * Compares a pixel with what it should be, so a failure says which pixel it got. Colors may be 1 apart: they're rounded to bytes at
	 * the end of sums that needn't come out the same to the last digit on every machine.
	 */
	void TestPixel(const TCHAR* What, const FColor& Actual, const FColor& Expected, int32 Tolerance = 1)
	{
		const FString PixelMessage = FString::Printf(TEXT("%s: got (%d, %d, %d, %d), expected (%d, %d, %d, %d)"), What,
			static_cast<int32>(Actual.R), static_cast<int32>(Actual.G), static_cast<int32>(Actual.B), static_cast<int32>(Actual.A),
			static_cast<int32>(Expected.R), static_cast<int32>(Expected.G), static_cast<int32>(Expected.B), static_cast<int32>(Expected.A));
		TestTrue(*PixelMessage, IsNear(Actual, Expected, Tolerance));
	}

END_DEFINE_SPEC(FInventoryIconImageSpec)

void FInventoryIconImageSpec::Define()
{
	Describe("An icon whose style changes nothing", [this]()
	{
		It("is the camera's picture, tone mapped, with how much of each pixel the mesh covers as its alpha", [this]()
		{
			// The grey that photographs as middle grey, with two empty pixels around it. Half the samples of pixel (5, 5) miss the plate.
			InventoryIconImage::FCaptures Captures = MakePlate([](int32, int32) { return Grey(0.18f); }, 2);
			ClearSample(Captures, 10, 10);
			ClearSample(Captures, 11, 10);

			const TArray<FColor> Pixels = MakeIcon(Captures, MakeStyle());
			TestEqual(TEXT("Pixels"), Pixels.Num(), PictureSize * PictureSize);
			TestPixel(TEXT("On the plate"), At(Pixels, 8, 8), FColor(141, 141, 141, 255));
			TestPixel(TEXT("Half on the plate: as bright, and half see-through"), At(Pixels, 5, 5), FColor(141, 141, 141, 128));
			TestPixel(TEXT("Off the plate"), At(Pixels, 0, 0), FColor(0, 0, 0, 0), 0);
		});

		It("is brighter with more Exposure", [this]()
		{
			const InventoryIconImage::FCaptures Captures = MakePlate([](int32, int32) { return Grey(0.18f); });
			UInventoryIconStyle& Style = MakeStyle();
			Style.Exposure = 2.0f;
			TestPixel(TEXT("Twice the light"), At(MakeIcon(Captures, Style), 8, 8), FColor(188, 188, 188, 255));
		});

		It("is the same whatever the seed", [this]()
		{
			const InventoryIconImage::FCaptures Captures = MakePlate([](int32 X, int32 Y) { return FLinearColor(0.05f * X, 0.03f * Y, 0.2f); }, 1);
			TestEqual(TEXT("Pixels that differ"), CountDifferent(MakeIcon(Captures, MakeStyle(), 1), MakeIcon(Captures, MakeStyle(), 2)), 0);
		});

		It("is nothing, from captures that don't hold a whole icon", [this]()
		{
			InventoryIconImage::FCaptures Captures = MakePlate([](int32, int32) { return Grey(0.18f); });
			Captures.Color.SetNum(Captures.Color.Num() - 1);
			TestEqual(TEXT("Pixels"), MakeIcon(Captures, MakeStyle()).Num(), 0);
			TestEqual(TEXT("Pixels of the mesh's own colors"), InventoryIconImage::DevelopUnstyled(Captures, MakeStyle()).Num(), 0);
		});
	});

	Describe("Generating an icon again", [this]()
	{
		It("gives the same pixels from the same captures, style and seed", [this]()
		{
			InventoryIconImage::FCaptures Captures = MakePlate([](int32 X, int32 Y) { return FLinearColor(0.05f * X, 0.03f * Y, 0.2f); }, 2);
			FoldNormals(Captures, 0.5f);
			SinkColumns(Captures, 4, 5, 3.0f);

			UInventoryIconStyle& Style = MakeStyle();
			Style.Occlusion = 1.0f;
			Style.Cavity = 1.0f;
			Style.EdgeHighlight = 1.0f;
			Style.Rim = 0.5f;
			Style.Wear = 1.0f;
			Style.Saturation = 0.5f;
			Style.AutoLevels = 1.0f;
			Style.Brightness = 0.2f;
			Style.Contrast = 0.3f;
			Style.DarkestColor = FLinearColor(0.02f, 0.01f, 0.01f);
			Style.BrightestColor = FLinearColor(0.9f, 0.85f, 0.8f);
			Style.LocalContrast = 1.0f;
			Style.Sharpen = 1.0f;
			Style.Grain = 1.0f;
			Style.bDrawShadow = true;
			TestEqual(TEXT("Pixels that differ"), CountDifferent(MakeIcon(Captures, Style, 7), MakeIcon(Captures, Style, 7)), 0);
		});

		It("draws Wear and Grain another way for another seed, and nothing else", [this]()
		{
			InventoryIconImage::FCaptures Captures = MakePlate([](int32, int32) { return Grey(0.18f); }, 2);
			FoldNormals(Captures, 0.5f);

			UInventoryIconStyle& Worn = MakeStyle();
			Worn.Wear = 1.0f;
			TestTrue(TEXT("Wear differs"), CountDifferent(MakeIcon(Captures, Worn, 1), MakeIcon(Captures, Worn, 2)) > 0);

			UInventoryIconStyle& Grainy = MakeStyle();
			Grainy.Grain = 1.0f;
			TestTrue(TEXT("Grain differs"), CountDifferent(MakeIcon(Captures, Grainy, 1), MakeIcon(Captures, Grainy, 2)) > 0);

			UInventoryIconStyle& Neither = MakeStyle();
			Neither.Occlusion = 1.0f;
			Neither.Cavity = 1.0f;
			Neither.EdgeHighlight = 1.0f;
			Neither.Saturation = 0.0f;
			Neither.AutoLevels = 1.0f;
			Neither.Contrast = 0.3f;
			Neither.LocalContrast = 1.0f;
			Neither.Sharpen = 1.0f;
			Neither.bDrawShadow = true;
			TestEqual(TEXT("Pixels that differ without either"), CountDifferent(MakeIcon(Captures, Neither, 1), MakeIcon(Captures, Neither, 2)), 0);
		});
	});

	Describe("Saturation", [this]()
	{
		// Red on the left and blue on the right, both darker in the upper half.
		auto RedAndBlue = [](int32 X, int32 Y)
		{
			const float Light = Y < PictureSize / 2 ? 0.3f : 1.0f;
			return X < PictureSize / 2 ? FLinearColor(0.6f * Light, 0.05f * Light, 0.05f * Light) : FLinearColor(0.05f * Light, 0.05f * Light, 0.6f * Light);
		};

		It("at 0 leaves greys, as bright as the colors looked", [this, RedAndBlue]()
		{
			const InventoryIconImage::FCaptures Captures = MakePlate(RedAndBlue);
			const TArray<FColor> Colors = MakeIcon(Captures, MakeStyle());
			UInventoryIconStyle& Style = MakeStyle();
			Style.Saturation = 0.0f;
			const TArray<FColor> Greys = MakeIcon(Captures, Style);

			TestEqual(TEXT("Pixels with a color, before"), CountColored(Colors), PictureSize * PictureSize);
			TestEqual(TEXT("Pixels with a color, after"), CountColored(Greys), 0);

			const FColor Red = At(Colors, 2, 12);
			const uint8 Luma = static_cast<uint8>(FMath::RoundToInt(Red.R * 0.2126f + Red.G * 0.7152f + Red.B * 0.0722f));
			TestPixel(TEXT("The red"), At(Greys, 2, 12), FColor(Luma, Luma, Luma, 255), 2);
		});

		It("is the item's own, for an item that overrides its style's", [this, RedAndBlue]()
		{
			const InventoryIconImage::FCaptures Captures = MakePlate(RedAndBlue);
			UInventoryIconStyle& GreyStyle = MakeStyle();
			GreyStyle.Saturation = 0.0f;

			FInventoryIconItemLook Colorful;
			Colorful.bOverrideSaturation = true;
			Colorful.Saturation = 1.0f;
			TestEqual(TEXT("Pixels with a color, in a grey style"), CountColored(InventoryIconImage::Develop(Captures, GreyStyle, Colorful, 1)), PictureSize * PictureSize);

			FInventoryIconItemLook Colorless;
			Colorless.bOverrideSaturation = true;
			Colorless.Saturation = 0.0f;
			TestEqual(TEXT("Pixels with a color, in a colorful style"), CountColored(InventoryIconImage::Develop(Captures, MakeStyle(), Colorless, 1)), 0);

			// A saturation the item has but doesn't use changes nothing.
			Colorless.bOverrideSaturation = false;
			TestEqual(TEXT("Pixels with a color, not overriding"), CountColored(InventoryIconImage::Develop(Captures, MakeStyle(), Colorless, 1)), PictureSize * PictureSize);
		});

		It("leaves a kept color as it was, however light or dark, and greys the rest", [this, RedAndBlue]()
		{
			const InventoryIconImage::FCaptures Captures = MakePlate(RedAndBlue);
			const TArray<FColor> Colors = MakeIcon(Captures, MakeStyle());
			UInventoryIconStyle& Style = MakeStyle();
			Style.Saturation = 0.0f;

			FInventoryIconItemLook Look;
			FInventoryIconKeptColor& Kept = Look.KeptColors.AddDefaulted_GetRef();
			Kept.Color = FLinearColor(1.0f, 0.0f, 0.0f);
			const TArray<FColor> Pixels = InventoryIconImage::Develop(Captures, Style, Look, 1);

			TestPixel(TEXT("Light red"), At(Pixels, 2, 12), At(Colors, 2, 12));
			TestPixel(TEXT("Dark red"), At(Pixels, 2, 2), At(Colors, 2, 2));
			TestEqual(TEXT("Pixels with a color"), CountColored(Pixels), PictureSize * PictureSize / 2);
			TestTrue(TEXT("Light blue is grey"), At(Pixels, 12, 12).R == At(Pixels, 12, 12).B);
			TestTrue(TEXT("Dark blue is grey"), At(Pixels, 12, 2).R == At(Pixels, 12, 2).B);
		});

		It("gives a kept color the saturation it asks for", [this, RedAndBlue]()
		{
			const InventoryIconImage::FCaptures Captures = MakePlate(RedAndBlue);
			const TArray<FColor> Colors = MakeIcon(Captures, MakeStyle());
			UInventoryIconStyle& Style = MakeStyle();
			Style.Saturation = 0.0f;

			FInventoryIconItemLook Look;
			FInventoryIconKeptColor& Kept = Look.KeptColors.AddDefaulted_GetRef();
			Kept.Color = FLinearColor(1.0f, 0.0f, 0.0f);
			Kept.Saturation = 0.5f;
			const TArray<FColor> Pixels = InventoryIconImage::Develop(Captures, Style, Look, 1);

			// Half the saturation is half as far between the color's channels.
			const int32 Before = At(Colors, 2, 12).R - At(Colors, 2, 12).G;
			const int32 After = At(Pixels, 2, 12).R - At(Pixels, 2, 12).G;
			TestTrue(*FString::Printf(TEXT("Red is %d over green, from %d"), After, Before), Before > 100 && FMath::Abs(After * 2 - Before) <= 4);
		});

		It("keeps nothing for a kept color that is a grey", [this, RedAndBlue]()
		{
			const InventoryIconImage::FCaptures Captures = MakePlate(RedAndBlue);
			UInventoryIconStyle& Style = MakeStyle();
			Style.Saturation = 0.0f;

			FInventoryIconItemLook Look;
			FInventoryIconKeptColor& Kept = Look.KeptColors.AddDefaulted_GetRef();
			Kept.Color = Grey(0.5f);
			Kept.Range = 1.0f;
			TestEqual(TEXT("Pixels with a color"), CountColored(InventoryIconImage::Develop(Captures, Style, Look, 1)), 0);
		});
	});

	Describe("Tone", [this]()
	{
		// Four bands from left to right: black, a dark grey, a light grey and white.
		auto Bands = [](int32 X, int32)
		{
			static const float Values[] = { 0.0f, 0.05f, 0.6f, 20.0f };
			return Grey(Values[X * 4 / PictureSize]);
		};

		It("stretches a dim picture from black to white with Auto Levels", [this]()
		{
			// Dim greys, lighter toward the right.
			const InventoryIconImage::FCaptures Captures = MakePlate([](int32 X, int32) { return Grey(0.02f + 0.08f * X / (PictureSize - 1)); });
			const TArray<FColor> Dim = MakeIcon(Captures, MakeStyle());
			UInventoryIconStyle& Style = MakeStyle();
			Style.AutoLevels = 1.0f;
			const TArray<FColor> Stretched = MakeIcon(Captures, Style);

			TestTrue(TEXT("Is dim before"), At(Dim, 0, 8).R > 20 && At(Dim, PictureSize - 1, 8).R < 128);
			TestPixel(TEXT("Its darkest"), At(Stretched, 0, 8), FColor(0, 0, 0, 255), 2);
			TestPixel(TEXT("Its lightest"), At(Stretched, PictureSize - 1, 8), FColor(255, 255, 255, 255), 2);
			for (int32 X = 1; X < PictureSize; ++X)
			{
				TestTrue(*FString::Printf(TEXT("Column %d is lighter than the one before"), X), At(Stretched, X, 8).R > At(Stretched, X - 1, 8).R);
			}

			Style.AutoLevels = 0.5f;
			const FColor Halfway = At(MakeIcon(Captures, Style), PictureSize - 1, 8);
			TestTrue(TEXT("Half of it goes part of the way"), Halfway.R > At(Dim, PictureSize - 1, 8).R + 20 && Halfway.R < 235);
		});

		It("lifts or lowers the middle tones with Brightness, and leaves black and white where they are", [this, Bands]()
		{
			const InventoryIconImage::FCaptures Captures = MakePlate(Bands);
			const TArray<FColor> Before = MakeIcon(Captures, MakeStyle());
			UInventoryIconStyle& Style = MakeStyle();
			Style.Brightness = 0.5f;
			const TArray<FColor> Lifted = MakeIcon(Captures, Style);
			Style.Brightness = -0.5f;
			const TArray<FColor> Lowered = MakeIcon(Captures, Style);

			TestPixel(TEXT("Black, lifted"), At(Lifted, 1, 8), FColor(0, 0, 0, 255));
			TestPixel(TEXT("White, lifted"), At(Lifted, 14, 8), FColor(255, 255, 255, 255));
			TestPixel(TEXT("Black, lowered"), At(Lowered, 1, 8), FColor(0, 0, 0, 255));
			TestPixel(TEXT("White, lowered"), At(Lowered, 14, 8), FColor(255, 255, 255, 255));
			TestTrue(TEXT("Dark grey, lifted"), At(Lifted, 5, 8).R > At(Before, 5, 8).R + 10);
			TestTrue(TEXT("Light grey, lifted"), At(Lifted, 10, 8).R > At(Before, 10, 8).R + 5);
			TestTrue(TEXT("Dark grey, lowered"), At(Lowered, 5, 8).R < At(Before, 5, 8).R - 10);
			TestTrue(TEXT("Light grey, lowered"), At(Lowered, 10, 8).R < At(Before, 10, 8).R - 5);
		});

		It("pushes dark and light apart with Contrast, or together below 0", [this, Bands]()
		{
			const InventoryIconImage::FCaptures Captures = MakePlate(Bands);
			const TArray<FColor> Before = MakeIcon(Captures, MakeStyle());
			UInventoryIconStyle& Style = MakeStyle();
			Style.Contrast = 0.5f;
			const TArray<FColor> Apart = MakeIcon(Captures, Style);
			Style.Contrast = -0.5f;
			const TArray<FColor> Together = MakeIcon(Captures, Style);

			TestPixel(TEXT("Black, apart"), At(Apart, 1, 8), FColor(0, 0, 0, 255));
			TestPixel(TEXT("White, apart"), At(Apart, 14, 8), FColor(255, 255, 255, 255));
			TestTrue(TEXT("Dark grey, apart"), At(Apart, 5, 8).R < At(Before, 5, 8).R - 10);
			TestTrue(TEXT("Light grey, apart"), At(Apart, 10, 8).R > At(Before, 10, 8).R + 10);
			TestTrue(TEXT("Dark grey, together"), At(Together, 5, 8).R > At(Before, 5, 8).R + 10);
			TestTrue(TEXT("Light grey, together"), At(Together, 10, 8).R < At(Before, 10, 8).R - 10);
		});

		It("makes Darkest Color the picture's black and Brightest Color its white", [this, Bands]()
		{
			const InventoryIconImage::FCaptures Captures = MakePlate(Bands);
			UInventoryIconStyle& Style = MakeStyle();
			Style.DarkestColor = FLinearColor(0.1f, 0.0f, 0.0f);
			Style.BrightestColor = FLinearColor(1.0f, 1.0f, 0.5f);
			const TArray<FColor> Pixels = MakeIcon(Captures, Style);

			// The colors are given as light mixes and shown as a screen shows them: 0.1 is 89 of 255, and 0.5 is 188.
			TestPixel(TEXT("Black"), At(Pixels, 1, 8), FColor(89, 0, 0, 255));
			TestPixel(TEXT("White"), At(Pixels, 14, 8), FColor(255, 255, 188, 255));
			TestTrue(TEXT("Greys lie between"), At(Pixels, 5, 8).R > 89 && At(Pixels, 5, 8).R < At(Pixels, 10, 8).R && At(Pixels, 10, 8).R < 255);
		});
	});

	Describe("Surface", [this]()
	{
		It("lightens an outward edge with Edge Highlight, and nothing else", [this]()
		{
			InventoryIconImage::FCaptures Roof = MakePlate([](int32, int32) { return Grey(0.18f); });
			FoldNormals(Roof, 0.5f);
			InventoryIconImage::FCaptures Gutter = MakePlate([](int32, int32) { return Grey(0.18f); });
			FoldNormals(Gutter, -0.5f);

			UInventoryIconStyle& Style = MakeStyle();
			Style.EdgeHighlight = 1.0f;
			const FColor Flat = At(MakeIcon(Roof, MakeStyle()), 8, 8);
			const TArray<FColor> Pixels = MakeIcon(Roof, Style);
			TestTrue(TEXT("Left of the ridge"), At(Pixels, 7, 8).R > Flat.R + 50);
			TestTrue(TEXT("Right of the ridge"), At(Pixels, 8, 8).R > Flat.R + 50);
			TestPixel(TEXT("Away from the ridge"), At(Pixels, 3, 8), Flat);
			TestEqual(TEXT("Pixels of a gutter that differ"), CountDifferent(MakeIcon(Gutter, Style), MakeIcon(Gutter, MakeStyle()), 1), 0);
		});

		It("darkens a crease with Cavity, and nothing else", [this]()
		{
			InventoryIconImage::FCaptures Roof = MakePlate([](int32, int32) { return Grey(0.18f); });
			FoldNormals(Roof, 0.5f);
			InventoryIconImage::FCaptures Gutter = MakePlate([](int32, int32) { return Grey(0.18f); });
			FoldNormals(Gutter, -0.5f);

			UInventoryIconStyle& Style = MakeStyle();
			Style.Cavity = 1.0f;
			const FColor Flat = At(MakeIcon(Gutter, MakeStyle()), 8, 8);
			const TArray<FColor> Pixels = MakeIcon(Gutter, Style);
			TestTrue(TEXT("Left of the crease"), At(Pixels, 7, 8).R < Flat.R - 50);
			TestTrue(TEXT("Right of the crease"), At(Pixels, 8, 8).R < Flat.R - 50);
			TestPixel(TEXT("Away from the crease"), At(Pixels, 3, 8), Flat);
			TestEqual(TEXT("Pixels of a roof that differ"), CountDifferent(MakeIcon(Roof, Style), MakeIcon(Roof, MakeStyle()), 1), 0);
		});

		It("darkens what's tucked in behind other parts with Occlusion, and nothing in the open", [this]()
		{
			// A groove two pixels wide down the middle of the plate.
			InventoryIconImage::FCaptures Captures = MakePlate([](int32, int32) { return Grey(0.18f); });
			SinkColumns(Captures, 7, 8, 3.0f);

			UInventoryIconStyle& Style = MakeStyle();
			Style.Occlusion = 1.0f;
			UInventoryIconStyle& Half = MakeStyle();
			Half.Occlusion = 0.5f;
			const FColor Open = At(MakeIcon(Captures, MakeStyle()), 8, 8);
			const TArray<FColor> Pixels = MakeIcon(Captures, Style);
			TestTrue(TEXT("In the groove"), At(Pixels, 7, 8).R < Open.R - 30 && At(Pixels, 8, 8).R < Open.R - 30);
			TestTrue(TEXT("Less at half the Occlusion"), At(MakeIcon(Captures, Half), 7, 8).R > At(Pixels, 7, 8).R + 10 && At(MakeIcon(Captures, Half), 7, 8).R < Open.R - 10);

			// The shade is soft, so it fades out over the few pixels beside the groove.
			TestPixel(TEXT("Away from the groove"), At(Pixels, 2, 8), Open);
		});

		It("lightens what faces away from the camera with Rim, or darkens it below 0", [this]()
		{
			// The right half is turned most of the way to its side.
			InventoryIconImage::FCaptures Captures = MakePlate([](int32, int32) { return Grey(0.18f); });
			const int32 RowLength = PictureSize * SamplesPerSide;
			for (int32 SampleIndex = 0; SampleIndex < Captures.Normals.Num(); ++SampleIndex)
			{
				if (SampleIndex % RowLength >= RowLength / 2)
				{
					Captures.Normals[SampleIndex] = FVector3f(0.8f, 0.0f, 0.6f);
				}
			}

			const FColor Before = At(MakeIcon(Captures, MakeStyle()), 12, 8);
			UInventoryIconStyle& Style = MakeStyle();
			Style.Rim = 1.0f;
			const TArray<FColor> Lit = MakeIcon(Captures, Style);
			Style.Rim = -1.0f;
			const TArray<FColor> Shaded = MakeIcon(Captures, Style);

			TestTrue(TEXT("Turned away, lit"), At(Lit, 12, 8).R > Before.R + 10);
			TestTrue(TEXT("Turned away, shaded"), At(Shaded, 12, 8).R < Before.R - 10);
			TestPixel(TEXT("Facing the camera, lit"), At(Lit, 3, 8), Before);
			TestPixel(TEXT("Facing the camera, shaded"), At(Shaded, 3, 8), Before);
		});

		It("marks the mesh with Wear, and nothing around it", [this]()
		{
			InventoryIconImage::FCaptures Captures = MakePlate([](int32, int32) { return Grey(0.18f); }, 3);
			FoldNormals(Captures, 0.5f);
			const TArray<FColor> Clean = MakeIcon(Captures, MakeStyle());
			UInventoryIconStyle& Style = MakeStyle();
			Style.Wear = 1.0f;
			const TArray<FColor> Worn = MakeIcon(Captures, Style);

			TestTrue(TEXT("Pixels that differ"), CountDifferent(Worn, Clean, 1) > 20);
			TestEqual(TEXT("Empty pixels with a color in them"), CountStained(Worn), 0);
			for (int32 Index = 0; Index < Worn.Num() && Index < Clean.Num(); ++Index)
			{
				if (Worn[Index].A != Clean[Index].A)
				{
					AddError(FString::Printf(TEXT("Pixel %d is covered another way: %d, from %d"), Index, static_cast<int32>(Worn[Index].A), static_cast<int32>(Clean[Index].A)));
					break;
				}
			}
		});

		It("works the surface out from the depth, for captures whose normals aren't normals", [this]()
		{
			InventoryIconImage::FCaptures Captures = MakePlate([](int32, int32) { return Grey(0.18f); });
			FoldDepth(Captures, 1.5f);

			UInventoryIconStyle& Style = MakeStyle();
			Style.EdgeHighlight = 1.0f;
			const FColor Flat = At(MakeIcon(Captures, MakeStyle()), 8, 8);
			const TArray<FColor> Pixels = MakeIcon(Captures, Style);
			TestTrue(TEXT("Left of the ridge"), At(Pixels, 7, 8).R > Flat.R + 30);
			TestTrue(TEXT("Right of the ridge"), At(Pixels, 8, 8).R > Flat.R + 30);
			TestPixel(TEXT("Away from the ridge"), At(Pixels, 3, 8), Flat);
		});

		It("leaves the picture as it is, for captures with no depth to tell the surface from", [this]()
		{
			InventoryIconImage::FCaptures Captures = MakePlate([](int32 X, int32 Y) { return FLinearColor(0.05f * X, 0.03f * Y, 0.2f); }, 2);
			FoldNormals(Captures, 0.5f);
			const TArray<FColor> Before = MakeIcon(Captures, MakeStyle());

			UInventoryIconStyle& Style = MakeStyle();
			Style.Occlusion = 1.0f;
			Style.Cavity = 1.0f;
			Style.EdgeHighlight = 1.0f;
			Style.Rim = 1.0f;
			Style.Wear = 1.0f;

			// What a renderer that can't capture depth leaves behind: nothing where the depth should be.
			for (float& Depth : Captures.Depth)
			{
				Depth = 0.0f;
			}
			TestEqual(TEXT("Pixels that differ, with nothing for a depth"), CountDifferent(MakeIcon(Captures, Style), Before, 1), 0);

			Captures.Depth.Reset();
			Captures.Normals.Reset();
			TestEqual(TEXT("Pixels that differ, with no depth captured"), CountDifferent(MakeIcon(Captures, Style), Before, 1), 0);
		});
	});

	Describe("Finish", [this]()
	{
		It("speckles the mesh with Grain, and nothing around it", [this]()
		{
			const InventoryIconImage::FCaptures Captures = MakePlate([](int32, int32) { return Grey(0.18f); }, 3);
			const TArray<FColor> Clean = MakeIcon(Captures, MakeStyle());
			UInventoryIconStyle& Style = MakeStyle();
			Style.Grain = 1.0f;
			const TArray<FColor> Grainy = MakeIcon(Captures, Style);

			TestTrue(TEXT("Pixels that differ"), CountDifferent(Grainy, Clean, 1) > 50);
			TestEqual(TEXT("Pixels given a color"), CountColored(Grainy), 0);
			TestEqual(TEXT("Empty pixels with a color in them"), CountStained(Grainy), 0);
			TestPixel(TEXT("Off the plate"), At(Grainy, 1, 1), FColor(0, 0, 0, 0), 0);
			TestEqual(TEXT("How much of a pixel on the plate is covered"), static_cast<int32>(At(Grainy, 8, 8).A), 255);

			Style.GrainSize = 3.0f;
			TestTrue(TEXT("Pixels that differ, with larger speckles"), CountDifferent(MakeIcon(Captures, Style), Clean, 1) > 50);
		});

		It("brings out an edge with Sharpen and with Local Contrast, and leaves a flat picture as it is", [this]()
		{
			// Dark on the left, light on the right.
			const InventoryIconImage::FCaptures Edge = MakePlate([](int32 X, int32) { return Grey(X < PictureSize / 2 ? 0.05f : 0.3f); }, 2);
			const InventoryIconImage::FCaptures Flat = MakePlate([](int32, int32) { return Grey(0.18f); }, 2);
			const TArray<FColor> Before = MakeIcon(Edge, MakeStyle());

			UInventoryIconStyle& Sharp = MakeStyle();
			Sharp.Sharpen = 1.0f;
			TestTrue(TEXT("Sharpen, the dark side of the edge"), At(MakeIcon(Edge, Sharp), 7, 8).R < At(Before, 7, 8).R - 5);
			TestTrue(TEXT("Sharpen, the light side of the edge"), At(MakeIcon(Edge, Sharp), 8, 8).R > At(Before, 8, 8).R + 5);
			TestEqual(TEXT("Sharpen, pixels of a flat picture that differ"), CountDifferent(MakeIcon(Flat, Sharp), MakeIcon(Flat, MakeStyle()), 1), 0);

			UInventoryIconStyle& Local = MakeStyle();
			Local.LocalContrast = 1.0f;
			TestTrue(TEXT("Local Contrast, the dark side of the edge"), At(MakeIcon(Edge, Local), 7, 8).R < At(Before, 7, 8).R - 5);
			TestTrue(TEXT("Local Contrast, the light side of the edge"), At(MakeIcon(Edge, Local), 8, 8).R > At(Before, 8, 8).R + 5);
			TestEqual(TEXT("Local Contrast, pixels of a flat picture that differ"), CountDifferent(MakeIcon(Flat, Local), MakeIcon(Flat, MakeStyle()), 1), 0);
		});
	});

	Describe("The shadow", [this]()
	{
		It("is laid under the icon, around the mesh", [this]()
		{
			// A plate five pixels in from each side: pixels 5 to 10.
			const InventoryIconImage::FCaptures Captures = MakePlate([](int32, int32) { return Grey(0.18f); }, 5);
			const TArray<FColor> Before = MakeIcon(Captures, MakeStyle());
			UInventoryIconStyle& Style = MakeStyle();
			Style.bDrawShadow = true;
			Style.ShadowColor = FLinearColor(0.0f, 0.0f, 0.0f, 1.0f);
			Style.ShadowSoftness = 0.0f;
			Style.ShadowSpread = 2;
			Style.ShadowOffset = FVector2D(1.0, 0.0);
			const TArray<FColor> Pixels = MakeIcon(Captures, Style);

			TestPixel(TEXT("The plate"), At(Pixels, 8, 8), At(Before, 8, 8));
			TestPixel(TEXT("Empty, before"), At(Before, 12, 8), FColor(0, 0, 0, 0), 0);

			// Grown by two pixels and moved one to the right, the shadow covers pixels 4 to 13 of the plate's rows.
			TestPixel(TEXT("Right of the plate, in the shadow"), At(Pixels, 13, 8), FColor(0, 0, 0, 255));
			TestPixel(TEXT("Right of the shadow"), At(Pixels, 14, 8), FColor(0, 0, 0, 0), 0);
			TestPixel(TEXT("Left of the plate, in the shadow"), At(Pixels, 4, 8), FColor(0, 0, 0, 255));
			TestPixel(TEXT("Left of the shadow"), At(Pixels, 3, 8), FColor(0, 0, 0, 0), 0);

			Style.ShadowColor = FLinearColor(1.0f, 0.0f, 0.0f, 0.5f);
			TestPixel(TEXT("A red shadow, half as dark"), At(MakeIcon(Captures, Style), 13, 8), FColor(255, 0, 0, 128));
		});

		It("fades out over its Softness", [this]()
		{
			const InventoryIconImage::FCaptures Captures = MakePlate([](int32, int32) { return Grey(0.18f); }, 5);
			UInventoryIconStyle& Style = MakeStyle();
			Style.bDrawShadow = true;
			Style.ShadowColor = FLinearColor(0.0f, 0.0f, 0.0f, 1.0f);
			Style.ShadowSoftness = 4.0f;
			Style.ShadowSpread = 0;
			Style.ShadowOffset = FVector2D::ZeroVector;
			const TArray<FColor> Pixels = MakeIcon(Captures, Style);

			TestTrue(TEXT("Beside the plate"), At(Pixels, 11, 8).A > 40 && At(Pixels, 11, 8).A < 200);
			TestTrue(TEXT("Thinner further out"), At(Pixels, 12, 8).A < At(Pixels, 11, 8).A && At(Pixels, 13, 8).A < At(Pixels, 12, 8).A);
			TestEqual(TEXT("Gone past its softness"), static_cast<int32>(At(Pixels, 15, 8).A), 0);
		});

		It("is the same shadow whatever the style does to the icon over it", [this]()
		{
			InventoryIconImage::FCaptures Captures = MakePlate([](int32 X, int32 Y) { return FLinearColor(0.05f * X, 0.03f * Y, 0.2f); }, 4);
			ClearSample(Captures, 8, 8);
			UInventoryIconStyle& Plain = MakeStyle();
			Plain.bDrawShadow = true;
			UInventoryIconStyle& Styled = MakeStyle();
			Styled.bDrawShadow = true;
			Styled.Saturation = 0.0f;
			Styled.AutoLevels = 1.0f;
			Styled.Contrast = 0.5f;
			Styled.DarkestColor = FLinearColor(0.05f, 0.03f, 0.02f);
			Styled.Sharpen = 1.0f;
			Styled.Grain = 1.0f;

			const TArray<FColor> PlainPixels = MakeIcon(Captures, Plain);
			const TArray<FColor> StyledPixels = MakeIcon(Captures, Styled);
			TestEqual(TEXT("Pixels"), StyledPixels.Num(), PlainPixels.Num());
			for (int32 Index = 0; Index < StyledPixels.Num() && Index < PlainPixels.Num(); ++Index)
			{
				if (StyledPixels[Index].A != PlainPixels[Index].A)
				{
					AddError(FString::Printf(TEXT("Pixel %d is covered another way: %d, from %d"), Index, static_cast<int32>(StyledPixels[Index].A), static_cast<int32>(PlainPixels[Index].A)));
					break;
				}
			}

			// The shadow is laid down last, so no grain speckles it and nothing tints it.
			TestPixel(TEXT("In the shadow alone"), At(StyledPixels, 2, 8), FColor(0, 0, 0, At(PlainPixels, 2, 8).A), 0);
			TestTrue(TEXT("The shadow shows there"), At(PlainPixels, 2, 8).A > 0);
		});

		It("is left out of the picture of the mesh's own colors, as is everything else of the style but its Exposure", [this]()
		{
			const InventoryIconImage::FCaptures Captures = MakePlate([](int32 X, int32 Y) { return FLinearColor(0.05f * X, 0.03f * Y, 0.2f); }, 3);
			UInventoryIconStyle& Style = MakeStyle();
			Style.Exposure = 2.0f;
			Style.bDrawShadow = true;
			Style.Saturation = 0.0f;
			Style.Contrast = 0.5f;
			Style.Wear = 1.0f;
			Style.Grain = 1.0f;

			UInventoryIconStyle& Exposed = MakeStyle();
			Exposed.Exposure = 2.0f;
			TestEqual(TEXT("Pixels that differ"), CountDifferent(InventoryIconImage::DevelopUnstyled(Captures, Style), MakeIcon(Captures, Exposed)), 0);
		});
	});

	Describe("An icon style", [this]()
	{
		It("uses the mesh's surface only while something in its Surface group is on", [this]()
		{
			UInventoryIconStyle& Style = MakeStyle();
			TestFalse(TEXT("As first made"), Style.UsesSurface());

			Style.Saturation = 0.0f;
			Style.Grain = 1.0f;
			Style.bDrawShadow = true;
			TestFalse(TEXT("With other groups on"), Style.UsesSurface());

			Style.Occlusion = 0.1f;
			TestTrue(TEXT("Occlusion"), Style.UsesSurface());
			Style.Occlusion = 0.0f;
			Style.Cavity = 0.1f;
			TestTrue(TEXT("Cavity"), Style.UsesSurface());
			Style.Cavity = 0.0f;
			Style.EdgeHighlight = 0.1f;
			TestTrue(TEXT("Edge Highlight"), Style.UsesSurface());
			Style.EdgeHighlight = 0.0f;
			Style.Rim = -0.1f;
			TestTrue(TEXT("Rim, below 0"), Style.UsesSurface());
			Style.Rim = 0.0f;
			Style.Wear = 0.1f;
			TestTrue(TEXT("Wear"), Style.UsesSurface());

			// Wear Size does nothing without Wear.
			Style.Wear = 0.0f;
			Style.WearSize = 32.0f;
			TestFalse(TEXT("Wear Size alone"), Style.UsesSurface());
		});

		It("needs as much room around the mesh as its shadow reaches", [this]()
		{
			UInventoryIconStyle& Style = MakeStyle();
			Style.ShadowSpread = 4;
			Style.ShadowSoftness = 12.0f;
			Style.ShadowOffset = FVector2D(3.0, -5.0);
			TestEqual(TEXT("Without a shadow"), Style.GetShadowReach(), 0.0f);

			// Its spread, its softness, and how far it's moved along the axis it's moved furthest.
			Style.bDrawShadow = true;
			TestEqual(TEXT("With a shadow"), Style.GetShadowReach(), 21.0f);
		});
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS
