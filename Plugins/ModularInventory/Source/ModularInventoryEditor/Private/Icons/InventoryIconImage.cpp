#include "Icons/InventoryIconImage.h"

#include "Icons/InventoryIconRecipe.h"
#include "Icons/InventoryIconStyle.h"

namespace
{
	/** The picture being worked on, at the icon's size: each pixel's color as a screen shows it (sRGB), and how much of it the mesh covers in alpha. */
	struct FIconPicture
	{
		FIntPoint Size = FIntPoint::ZeroValue;
		TArray<FLinearColor> Pixels;
	};

	/** What the mesh's surface is like under each of the icon's pixels. Empty when the captures had no depth to tell. */
	struct FIconSurface
	{
		/** Outward edges, and creases: 0 on flat and gently curved parts. */
		TArray<float> Ridge;
		TArray<float> Valley;

		/** How tucked in behind other parts the surface is: 0 in the open. */
		TArray<float> Occlusion;

		/** How far the surface faces away from the camera: 0 facing it, 1 edge on. */
		TArray<float> Rim;

		/** Wear's stains, from -1 to 1, and its scratches, from 0 to 1. Empty without Wear. */
		TArray<float> Mottle;
		TArray<float> Scratch;
	};

	/** Krzysztof Narkowicz's fit of the ACES filmic curve, close to Unreal's default tonemapper. */
	float ToneMap(float Value)
	{
		return FMath::Clamp((Value * (2.51f * Value + 0.03f)) / (Value * (2.43f * Value + 0.59f) + 0.14f), 0.0f, 1.0f);
	}

	/**
	 * Averages each Supersampling x Supersampling block of premultiplied HDR samples into one tone-mapped sRGB pixel with straight alpha.
	 * Icons whose style does nothing to the picture are made by this alone, as they were before styles, so they come out the same to the bit.
	 */
	TArray<FColor> ResolveSamples(const TArray<FLinearColor>& Samples, FIntPoint ImageSize, int32 Supersampling, float Exposure)
	{
		const int32 RowLength = ImageSize.X * Supersampling;
		const float SamplesPerPixel = static_cast<float>(Supersampling * Supersampling);

		TArray<FColor> Pixels;
		Pixels.Reserve(ImageSize.X * ImageSize.Y);
		for (int32 Y = 0; Y < ImageSize.Y; ++Y)
		{
			for (int32 X = 0; X < ImageSize.X; ++X)
			{
				FLinearColor Sum(0.0f, 0.0f, 0.0f, 0.0f);
				for (int32 SampleY = 0; SampleY < Supersampling; ++SampleY)
				{
					for (int32 SampleX = 0; SampleX < Supersampling; ++SampleX)
					{
						const FLinearColor& Sample = Samples[(Y * Supersampling + SampleY) * RowLength + X * Supersampling + SampleX];
						Sum += FLinearColor(Sample.R, Sample.G, Sample.B, 1.0f - Sample.A);
					}
				}

				const FLinearColor Color = Sum.A > 0.0f ? FLinearColor(Sum.R, Sum.G, Sum.B) * (Exposure / Sum.A) : FLinearColor::Black;
				FColor Pixel = FLinearColor(ToneMap(Color.R), ToneMap(Color.G), ToneMap(Color.B)).ToFColor(true);
				Pixel.A = static_cast<uint8>(FMath::RoundToInt(FMath::Clamp(Sum.A / SamplesPerPixel, 0.0f, 1.0f) * 255.0f));
				Pixels.Add(Pixel);
			}
		}
		return Pixels;
	}

	/** Grows coverage by Radius pixels in every direction, one axis at a time. Outside the image counts as empty. */
	void Dilate(TArray<float>& Mask, FIntPoint Size, int32 Radius)
	{
		if (Radius <= 0)
		{
			return;
		}

		TArray<float> Rows;
		Rows.SetNumUninitialized(Mask.Num());
		for (int32 Y = 0; Y < Size.Y; ++Y)
		{
			for (int32 X = 0; X < Size.X; ++X)
			{
				float Coverage = 0.0f;
				for (int32 SampleX = FMath::Max(0, X - Radius); SampleX <= FMath::Min(Size.X - 1, X + Radius); ++SampleX)
				{
					Coverage = FMath::Max(Coverage, Mask[Y * Size.X + SampleX]);
				}
				Rows[Y * Size.X + X] = Coverage;
			}
		}
		for (int32 Y = 0; Y < Size.Y; ++Y)
		{
			for (int32 X = 0; X < Size.X; ++X)
			{
				float Coverage = 0.0f;
				for (int32 SampleY = FMath::Max(0, Y - Radius); SampleY <= FMath::Min(Size.Y - 1, Y + Radius); ++SampleY)
				{
					Coverage = FMath::Max(Coverage, Rows[SampleY * Size.X + X]);
				}
				Mask[Y * Size.X + X] = Coverage;
			}
		}
	}

	/** A Gaussian blur that has faded out Softness pixels from an edge, one axis at a time. Outside the image counts as empty. */
	void Blur(TArray<float>& Mask, FIntPoint Size, float Softness)
	{
		const int32 Radius = FMath::CeilToInt(Softness);
		const float Sigma = Softness / 3.0f;
		if (Radius <= 0 || Sigma < 0.1f)
		{
			return;
		}

		TArray<float> Kernel;
		Kernel.SetNumUninitialized(2 * Radius + 1);
		float KernelSum = 0.0f;
		for (int32 Index = -Radius; Index <= Radius; ++Index)
		{
			const float Weight = FMath::Exp(-static_cast<float>(Index * Index) / (2.0f * Sigma * Sigma));
			Kernel[Index + Radius] = Weight;
			KernelSum += Weight;
		}
		for (float& Weight : Kernel)
		{
			Weight /= KernelSum;
		}

		TArray<float> Rows;
		Rows.SetNumZeroed(Mask.Num());
		for (int32 Y = 0; Y < Size.Y; ++Y)
		{
			for (int32 X = 0; X < Size.X; ++X)
			{
				float Coverage = 0.0f;
				for (int32 SampleX = FMath::Max(0, X - Radius); SampleX <= FMath::Min(Size.X - 1, X + Radius); ++SampleX)
				{
					Coverage += Mask[Y * Size.X + SampleX] * Kernel[SampleX - X + Radius];
				}
				Rows[Y * Size.X + X] = Coverage;
			}
		}
		for (int32 Y = 0; Y < Size.Y; ++Y)
		{
			for (int32 X = 0; X < Size.X; ++X)
			{
				float Coverage = 0.0f;
				for (int32 SampleY = FMath::Max(0, Y - Radius); SampleY <= FMath::Min(Size.Y - 1, Y + Radius); ++SampleY)
				{
					Coverage += Rows[SampleY * Size.X + X] * Kernel[SampleY - Y + Radius];
				}
				Mask[Y * Size.X + X] = Coverage;
			}
		}
	}

	/** Coverage between pixel centers, blended from the four nearest. Outside the image counts as empty. */
	float SampleMask(const TArray<float>& Mask, FIntPoint Size, float X, float Y)
	{
		const int32 Left = FMath::FloorToInt(X);
		const int32 Top = FMath::FloorToInt(Y);
		const float AlongX = X - Left;
		const float AlongY = Y - Top;
		auto At = [&Mask, Size](int32 PixelX, int32 PixelY)
		{
			const bool bInside = PixelX >= 0 && PixelY >= 0 && PixelX < Size.X && PixelY < Size.Y;
			return bInside ? Mask[PixelY * Size.X + PixelX] : 0.0f;
		};
		return FMath::Lerp(FMath::Lerp(At(Left, Top), At(Left + 1, Top), AlongX), FMath::Lerp(At(Left, Top + 1), At(Left + 1, Top + 1), AlongX), AlongY);
	}

	/**
	 * Lays the icon over a soft shadow of itself: its coverage grown by Spread, blurred by Softness, moved by Offset and tinted Color.
	 * Blended in linear color, as light mixes.
	 */
	void AddShadow(TArray<FColor>& Pixels, FIntPoint Size, const UInventoryIconStyle& Style)
	{
		TArray<float> Mask;
		Mask.SetNumUninitialized(Pixels.Num());
		for (int32 Index = 0; Index < Pixels.Num(); ++Index)
		{
			Mask[Index] = Pixels[Index].A / 255.0f;
		}
		Dilate(Mask, Size, Style.ShadowSpread);
		Blur(Mask, Size, Style.ShadowSoftness);

		const FLinearColor ShadowColor(Style.ShadowColor.R, Style.ShadowColor.G, Style.ShadowColor.B);
		const float ShadowOpacity = FMath::Clamp(Style.ShadowColor.A, 0.0f, 1.0f);
		const FVector2f Offset(Style.ShadowOffset);
		for (int32 Y = 0; Y < Size.Y; ++Y)
		{
			for (int32 X = 0; X < Size.X; ++X)
			{
				FColor& Pixel = Pixels[Y * Size.X + X];
				const float Shadow = FMath::Clamp(SampleMask(Mask, Size, X - Offset.X, Y - Offset.Y), 0.0f, 1.0f) * ShadowOpacity;
				const FLinearColor Icon = FLinearColor::FromSRGBColor(Pixel);
				const float ShadowShown = Shadow * (1.0f - Icon.A);
				const float Alpha = Icon.A + ShadowShown;
				if (Alpha <= 0.0f)
				{
					continue;
				}

				const FLinearColor Color = (FLinearColor(Icon.R, Icon.G, Icon.B) * Icon.A + ShadowColor * ShadowShown) / Alpha;
				Pixel = FLinearColor(Color.R, Color.G, Color.B, Alpha).ToFColor(true);
			}
		}
	}

	/** A linear value as a screen shows it: the sRGB curve. */
	float EncodeSRGB(float Linear)
	{
		const float Value = FMath::Clamp(Linear, 0.0f, 1.0f);
		return Value <= 0.0031308f ? Value * 12.92f : 1.055f * FMath::Pow(Value, 1.0f / 2.4f) - 0.055f;
	}

	/** How bright a color looks. */
	float GetLuma(const FLinearColor& Color)
	{
		return Color.R * 0.2126f + Color.G * 0.7152f + Color.B * 0.0722f;
	}

	/** 0 up to Edge0, 1 from Edge1, and a smooth slope between them. */
	float SmoothStep(float Edge0, float Edge1, float Value)
	{
		const float Along = FMath::Clamp((Value - Edge0) / (Edge1 - Edge0), 0.0f, 1.0f);
		return Along * Along * (3.0f - 2.0f * Along);
	}

	/** A number from 0 to 1 that looks random, and is always the same for the same place and seed. */
	float HashNoise(int32 X, int32 Y, uint32 Seed)
	{
		uint32 Hash = static_cast<uint32>(X) * 0x9E3779B1u + static_cast<uint32>(Y) * 0x85EBCA77u + Seed * 0xC2B2AE3Du;
		Hash ^= Hash >> 15;
		Hash *= 0x2C1B3C6Du;
		Hash ^= Hash >> 12;
		Hash *= 0x297A2D39u;
		Hash ^= Hash >> 15;
		return static_cast<float>(Hash / 4294967295.0);
	}

	/** Smooth noise from 0 to 1: Hash Noise on a grid with cells Cell pixels wide, blended between its corners. */
	float ValueNoise(float X, float Y, float Cell, uint32 Seed)
	{
		const float CellX = X / Cell;
		const float CellY = Y / Cell;
		const int32 Left = FMath::FloorToInt(CellX);
		const int32 Top = FMath::FloorToInt(CellY);
		float AlongX = CellX - Left;
		float AlongY = CellY - Top;
		AlongX = AlongX * AlongX * (3.0f - 2.0f * AlongX);
		AlongY = AlongY * AlongY * (3.0f - 2.0f * AlongY);
		const float TopRow = FMath::Lerp(HashNoise(Left, Top, Seed), HashNoise(Left + 1, Top, Seed), AlongX);
		const float BottomRow = FMath::Lerp(HashNoise(Left, Top + 1, Seed), HashNoise(Left + 1, Top + 1, Seed), AlongX);
		return FMath::Lerp(TopRow, BottomRow, AlongY);
	}

	/** Value Noise with finer layers of itself added, each half as strong, for patches with ragged edges. From 0 to 1. */
	float FractalNoise(float X, float Y, float Cell, uint32 Seed, int32 Octaves)
	{
		float Total = 0.0f;
		float Amplitude = 1.0f;
		float AmplitudeSum = 0.0f;
		for (int32 Octave = 0; Octave < Octaves; ++Octave)
		{
			const float OctaveCell = FMath::Max(Cell / static_cast<float>(1 << Octave), 1.0f);
			Total += Amplitude * ValueNoise(X, Y, OctaveCell, Seed + static_cast<uint32>(Octave) * 101u);
			AmplitudeSum += Amplitude;
			Amplitude *= 0.5f;
		}
		return Total / AmplitudeSum;
	}

	/** A Gaussian blur, one axis at a time. Past the image's edges, its edge pixels repeat. */
	void BlurImage(TArray<float>& Values, FIntPoint Size, float Sigma)
	{
		if (Sigma <= 0.01f)
		{
			return;
		}

		const int32 Radius = FMath::Max(1, FMath::CeilToInt(Sigma * 3.0f));
		TArray<float> Kernel;
		Kernel.SetNumUninitialized(2 * Radius + 1);
		float KernelSum = 0.0f;
		for (int32 Index = -Radius; Index <= Radius; ++Index)
		{
			const float Weight = FMath::Exp(-static_cast<float>(Index * Index) / (2.0f * Sigma * Sigma));
			Kernel[Index + Radius] = Weight;
			KernelSum += Weight;
		}
		for (float& Weight : Kernel)
		{
			Weight /= KernelSum;
		}

		TArray<float> Rows;
		Rows.SetNumUninitialized(Values.Num());
		for (int32 Y = 0; Y < Size.Y; ++Y)
		{
			for (int32 X = 0; X < Size.X; ++X)
			{
				float Sum = 0.0f;
				for (int32 Index = -Radius; Index <= Radius; ++Index)
				{
					Sum += Values[Y * Size.X + FMath::Clamp(X + Index, 0, Size.X - 1)] * Kernel[Index + Radius];
				}
				Rows[Y * Size.X + X] = Sum;
			}
		}
		for (int32 Y = 0; Y < Size.Y; ++Y)
		{
			for (int32 X = 0; X < Size.X; ++X)
			{
				float Sum = 0.0f;
				for (int32 Index = -Radius; Index <= Radius; ++Index)
				{
					Sum += Rows[FMath::Clamp(Y + Index, 0, Size.Y - 1) * Size.X + X] * Kernel[Index + Radius];
				}
				Values[Y * Size.X + X] = Sum;
			}
		}
	}

	/** Blurs Values where Mask is 1, so that nothing from where it's 0, such as the background, bleeds into them. */
	void BlurInside(TArray<float>& Values, const TArray<float>& Mask, FIntPoint Size, float Sigma)
	{
		if (Sigma <= 0.01f)
		{
			return;
		}

		TArray<float> Weights = Mask;
		for (int32 Index = 0; Index < Values.Num(); ++Index)
		{
			Values[Index] *= Mask[Index];
		}
		BlurImage(Values, Size, Sigma);
		BlurImage(Weights, Size, Sigma);
		for (int32 Index = 0; Index < Values.Num(); ++Index)
		{
			Values[Index] /= FMath::Max(Weights[Index], 1.e-6f);
		}
	}

	/** Thin straight scratches from 0 to 1, each short, fading toward its ends, at a place and an angle of its own. */
	TArray<float> DrawScratches(FIntPoint Size, uint32 Seed, int32 Count, float Length)
	{
		TArray<float> Scratches;
		Scratches.SetNumZeroed(Size.X * Size.Y);
		for (int32 Index = 0; Index < Count; ++Index)
		{
			const float CenterX = HashNoise(0, Index, Seed) * Size.X;
			const float CenterY = HashNoise(1, Index, Seed) * Size.Y;
			const float Angle = HashNoise(2, Index, Seed) * UE_PI;
			const float HalfLength = Length * (0.3f + HashNoise(3, Index, Seed)) * 0.5f;
			const float Strength = 0.3f + 0.7f * HashNoise(4, Index, Seed);
			const float StepX = FMath::Cos(Angle);
			const float StepY = FMath::Sin(Angle);

			const int32 Steps = FMath::FloorToInt(HalfLength * 2.0f) + 1;
			for (int32 Step = 0; Step < Steps; ++Step)
			{
				const float Along = Steps > 1 ? FMath::Lerp(-HalfLength, HalfLength, static_cast<float>(Step) / static_cast<float>(Steps - 1)) : -HalfLength;
				const int32 X = FMath::FloorToInt(CenterX + StepX * Along);
				const int32 Y = FMath::FloorToInt(CenterY + StepY * Along);
				if (X >= 0 && Y >= 0 && X < Size.X && Y < Size.Y)
				{
					const float Fade = 1.0f - FMath::Abs(Along) / FMath::Max(HalfLength, 1.e-6f);
					float& Scratch = Scratches[Y * Size.X + X];
					Scratch = FMath::Max(Scratch, Strength * Fade);
				}
			}
		}
		return Scratches;
	}

	/**
	 * How tucked in each pixel's surface is: how much of what's around it, within Radius pixels, rises above the plane the surface lies in.
	 * A surface that only slopes away from its surroundings scores nothing, so smooth round shapes stay clean. From 0, in the open, to 1.
	 */
	TArray<float> MeasureOcclusion(const TArray<FVector3f>& Positions, const TArray<FVector3f>& Normals, const TArray<float>& Inside, FIntPoint Size, float Radius, float WorldPerPixel)
	{
		constexpr int32 NumSamples = 24;
		// The angle between one sample and the next, which spreads them evenly over the disc however many there are.
		constexpr float GoldenAngle = 2.39996323f;
		const float Reach = Radius * WorldPerPixel;

		TArray<float> Occlusion;
		Occlusion.SetNumZeroed(Size.X * Size.Y);
		int32 SamplesTaken = 0;
		for (int32 Sample = 0; Sample < NumSamples; ++Sample)
		{
			const float Distance = Radius * FMath::Sqrt((Sample + 0.5f) / NumSamples);
			const float Angle = Sample * GoldenAngle + 7.0f;
			const int32 OffsetX = FMath::RoundToInt(FMath::Cos(Angle) * Distance);
			const int32 OffsetY = FMath::RoundToInt(FMath::Sin(Angle) * Distance);
			if (OffsetX == 0 && OffsetY == 0)
			{
				continue;
			}
			++SamplesTaken;

			for (int32 Y = 0; Y < Size.Y; ++Y)
			{
				const int32 OtherY = Y - OffsetY;
				if (OtherY < 0 || OtherY >= Size.Y)
				{
					continue;
				}
				for (int32 X = 0; X < Size.X; ++X)
				{
					const int32 OtherX = X - OffsetX;
					const int32 Index = Y * Size.X + X;
					const int32 OtherIndex = OtherY * Size.X + OtherX;
					if (OtherX < 0 || OtherX >= Size.X || Inside[Index] <= 0.0f || Inside[OtherIndex] <= 0.0f)
					{
						continue;
					}

					const FVector3f Toward = Positions[OtherIndex] - Positions[Index];
					const float Length = FMath::Max(Toward.Size(), 1.e-9f);
					const float Rise = FMath::Clamp(FVector3f::DotProduct(Normals[Index], Toward) / Length - 0.08f, 0.0f, 1.0f);
					Occlusion[Index] += Rise / (1.0f + FMath::Square(Length / Reach));
				}
			}
		}

		const float Scale = 3.0f / FMath::Max(SamplesTaken, 1);
		for (float& Value : Occlusion)
		{
			Value = FMath::Clamp(Value * Scale, 0.0f, 1.0f);
		}
		BlurInside(Occlusion, Inside, Size, FMath::Max(1.0f, Radius * 0.12f));
		return Occlusion;
	}

	/**
	 * Works out, at the icon's size, what the style's Surface group needs to know of the mesh's surface. The captured normals are used
	 * when they hold normals; a renderer that can't capture them leaves something else there, and they're worked out from the depth instead.
	 */
	FIconSurface MeasureSurface(const InventoryIconImage::FCaptures& Captures, const UInventoryIconStyle& Style, uint32 Seed)
	{
		const FIntPoint Size = Captures.ImageSize;
		const int32 Supersampling = Captures.Supersampling;
		const int32 RowLength = Size.X * Supersampling;
		const int32 NumPixels = Size.X * Size.Y;
		const int32 NumSamples = NumPixels * Supersampling * Supersampling;

		FIconSurface Surface;
		if (Captures.Depth.Num() != NumSamples || Captures.Distance <= 0.0f || Captures.HalfWidthTangent <= 0.0f)
		{
			return Surface;
		}

		// The mesh lies around Distance from the camera. Anything much further is the empty background, and anything much nearer isn't
		// a depth at all, such as from a renderer that leaves something else where the depth should be.
		const float MinDepth = Captures.Distance * 0.25f;
		const float MaxDepth = Captures.Distance * 4.0f;
		auto IsCovered = [&Captures, MinDepth, MaxDepth](int32 SampleIndex)
		{
			const float Depth = Captures.Depth[SampleIndex];
			return Captures.Color[SampleIndex].A < 0.5f && FMath::IsFinite(Depth) && Depth > MinDepth && Depth < MaxDepth;
		};

		// Normals have a length of 1. Where most of them don't, what was captured isn't normals.
		bool bHasNormals = Captures.Normals.Num() == NumSamples;
		if (bHasNormals)
		{
			int32 NumCovered = 0;
			int32 NumUnitLength = 0;
			for (int32 SampleIndex = 0; SampleIndex < NumSamples; ++SampleIndex)
			{
				if (IsCovered(SampleIndex))
				{
					const float LengthSquared = Captures.Normals[SampleIndex].SizeSquared();
					++NumCovered;
					NumUnitLength += LengthSquared > 0.81f && LengthSquared < 1.21f ? 1 : 0;
				}
			}
			bHasNormals = NumCovered > 0 && NumUnitLength >= NumCovered * 0.9f;
		}

		// Each pixel's depth and normal: the average of its samples on the mesh.
		TArray<float> Inside;
		TArray<float> Depth;
		TArray<float> NormalX;
		TArray<float> NormalY;
		TArray<float> NormalZ;
		Inside.SetNumZeroed(NumPixels);
		Depth.SetNumZeroed(NumPixels);
		NormalX.SetNumZeroed(NumPixels);
		NormalY.SetNumZeroed(NumPixels);
		NormalZ.SetNumZeroed(NumPixels);
		int32 NumInside = 0;
		for (int32 Y = 0; Y < Size.Y; ++Y)
		{
			for (int32 X = 0; X < Size.X; ++X)
			{
				const int32 Index = Y * Size.X + X;
				int32 NumCovered = 0;
				for (int32 SampleY = 0; SampleY < Supersampling; ++SampleY)
				{
					for (int32 SampleX = 0; SampleX < Supersampling; ++SampleX)
					{
						const int32 SampleIndex = (Y * Supersampling + SampleY) * RowLength + X * Supersampling + SampleX;
						if (!IsCovered(SampleIndex))
						{
							continue;
						}
						++NumCovered;
						Depth[Index] += Captures.Depth[SampleIndex];
						if (bHasNormals)
						{
							const FVector3f& Normal = Captures.Normals[SampleIndex];
							NormalX[Index] += Normal.X;
							NormalY[Index] += Normal.Y;
							NormalZ[Index] += Normal.Z;
						}
					}
				}
				if (NumCovered > 0)
				{
					Inside[Index] = 1.0f;
					Depth[Index] /= NumCovered;
					++NumInside;
				}
			}
		}
		if (NumInside == 0)
		{
			// No depth anywhere on the mesh tells nothing of its surface.
			return Surface;
		}

		auto IsInside = [&Inside, Size](int32 X, int32 Y)
		{
			return X >= 0 && Y >= 0 && X < Size.X && Y < Size.Y && Inside[Y * Size.X + X] > 0.0f;
		};

		// Where each pixel's surface is, seen from the camera: X to the right, Y up, and the camera looking along -Z.
		const float TangentX = Captures.HalfWidthTangent;
		const float TangentY = TangentX * Size.Y / Size.X;
		TArray<FVector3f> Positions;
		Positions.SetNumUninitialized(NumPixels);
		for (int32 Y = 0; Y < Size.Y; ++Y)
		{
			for (int32 X = 0; X < Size.X; ++X)
			{
				const int32 Index = Y * Size.X + X;
				const float AcrossX = ((X + 0.5f) / Size.X * 2.0f - 1.0f) * TangentX;
				const float AcrossY = (1.0f - (Y + 0.5f) / Size.Y * 2.0f) * TangentY;
				Positions[Index] = FVector3f(AcrossX * Depth[Index], AcrossY * Depth[Index], -Depth[Index]);
			}
		}

		if (!bHasNormals)
		{
			// The surface runs from each pixel to its neighbours. Of the two neighbours along an axis, the one nearer in depth is on the
			// same part of the mesh, so edges between parts stay sharp.
			auto GetSlope = [&Positions, &IsInside, Size](int32 X, int32 Y, int32 StepX, int32 StepY)
			{
				const int32 Index = Y * Size.X + X;
				const bool bHasNext = IsInside(X + StepX, Y + StepY);
				const bool bHasPrevious = IsInside(X - StepX, Y - StepY);
				const FVector3f Next = bHasNext ? Positions[Index + StepY * Size.X + StepX] - Positions[Index] : FVector3f::ZeroVector;
				const FVector3f Previous = bHasPrevious ? Positions[Index] - Positions[Index - StepY * Size.X - StepX] : FVector3f::ZeroVector;
				const bool bUseNext = (bHasNext && FMath::Abs(Next.Z) <= FMath::Abs(Previous.Z)) || !bHasPrevious;
				return bUseNext ? Next : Previous;
			};
			for (int32 Y = 0; Y < Size.Y; ++Y)
			{
				for (int32 X = 0; X < Size.X; ++X)
				{
					if (!IsInside(X, Y))
					{
						continue;
					}
					// Rows run downward, so the step to the row above is the slope upward.
					const FVector3f Right = GetSlope(X, Y, 1, 0);
					const FVector3f Up = GetSlope(X, Y, 0, 1) * -1.0f;
					FVector3f Normal = FVector3f::CrossProduct(Right, Up);
					if (Normal.Z < 0.0f)
					{
						Normal = Normal * -1.0f;
					}
					const int32 Index = Y * Size.X + X;
					NormalX[Index] = Normal.X;
					NormalY[Index] = Normal.Y;
					NormalZ[Index] = Normal.Z;
				}
			}
		}

		// A light blur keeps real edges and drops the pixel-sized sparkle of a normal map. Normals worked out from depth are rougher, as
		// depth comes in steps, so they get a little more.
		const float NormalBlur = bHasNormals ? 0.5f : 1.0f;
		BlurInside(NormalX, Inside, Size, NormalBlur);
		BlurInside(NormalY, Inside, Size, NormalBlur);
		BlurInside(NormalZ, Inside, Size, NormalBlur);
		TArray<FVector3f> Normals;
		Normals.SetNumUninitialized(NumPixels);
		for (int32 Index = 0; Index < NumPixels; ++Index)
		{
			const FVector3f Normal(NormalX[Index], NormalY[Index], NormalZ[Index]);
			const float Length = Normal.Size();
			Normals[Index] = Inside[Index] > 0.0f && Length > 1.e-6f ? Normal * (1.0f / Length) : FVector3f(0.0f, 0.0f, 1.0f);
		}

		// How much the normals fan outward, on a ridge, or inward, in a valley, from one side of a pixel to the other. A barrel or a bottle
		// curves gently all over without having an edge, so only what's above a threshold counts.
		constexpr float GentleCurve = 0.06f;
		Surface.Ridge.SetNumZeroed(NumPixels);
		Surface.Valley.SetNumZeroed(NumPixels);
		Surface.Rim.SetNumZeroed(NumPixels);
		for (int32 Y = 0; Y < Size.Y; ++Y)
		{
			for (int32 X = 0; X < Size.X; ++X)
			{
				if (!IsInside(X, Y))
				{
					continue;
				}
				const int32 Index = Y * Size.X + X;
				const float AcrossX = IsInside(X + 1, Y) && IsInside(X - 1, Y) ? Normals[Index + 1].X - Normals[Index - 1].X : 0.0f;
				const float AcrossY = IsInside(X, Y - 1) && IsInside(X, Y + 1) ? Normals[Index - Size.X].Y - Normals[Index + Size.X].Y : 0.0f;
				const float Curvature = (AcrossX + AcrossY) * 0.5f;
				Surface.Ridge[Index] = FMath::Max(Curvature - GentleCurve, 0.0f);
				Surface.Valley[Index] = FMath::Max(-Curvature - GentleCurve, 0.0f);
				Surface.Rim[Index] = FMath::Square(FMath::Clamp(1.0f - Normals[Index].Z, 0.0f, 1.0f));
			}
		}

		if (Style.Wear > 0.0f)
		{
			const float Wear = Style.Wear;
			const float Cell = FMath::Max(2.0f, Style.WearSize);
			const uint32 WearSeed = Seed * 13u;

			// Grime gathers around the creases, in patches.
			TArray<float> NearValley = Surface.Valley;
			BlurInside(NearValley, Inside, Size, 3.0f);

			Surface.Mottle.SetNumZeroed(NumPixels);
			for (int32 Y = 0; Y < Size.Y; ++Y)
			{
				for (int32 X = 0; X < Size.X; ++X)
				{
					const int32 Index = Y * Size.X + X;
					if (Inside[Index] <= 0.0f)
					{
						continue;
					}
					const float PixelX = static_cast<float>(X);
					const float PixelY = static_cast<float>(Y);

					// Edges chip unevenly: their highlight only stays where the noise is high.
					const float Coarse = FractalNoise(PixelX, PixelY, Cell, WearSeed + 1u, 4);
					const float Fine = FractalNoise(PixelX, PixelY, FMath::Max(1.0f, Cell * 0.2f), WearSeed + 5u, 3);
					const float Chip = SmoothStep(0.45f, 0.6f, Coarse * 0.6f + Fine * 0.4f);
					Surface.Ridge[Index] = Surface.Ridge[Index] * (1.0f - Wear) + Surface.Ridge[Index] * Chip * Wear * 1.8f;

					const float Grime = SmoothStep(0.4f, 0.65f, FractalNoise(PixelX, PixelY, Cell * 1.5f, WearSeed + 9u, 4));
					Surface.Valley[Index] += NearValley[Index] * Grime * Wear * 3.0f;

					// Uneven stains across the whole surface.
					Surface.Mottle[Index] = (FractalNoise(PixelX, PixelY, Cell * 2.2f, WearSeed + 17u, 5) - 0.5f) * 2.0f;
				}
			}

			const int32 NumScratches = FMath::FloorToInt(NumPixels / (Cell * Cell) * 0.06f);
			Surface.Scratch = DrawScratches(Size, WearSeed + 23u, NumScratches, Cell * 2.5f);
		}

		if (Style.Occlusion > 0.0f)
		{
			const float Radius = FMath::Max(2.0f, 0.06f * FMath::Min(Size.X, Size.Y));
			const float WorldPerPixel = 2.0f * TangentY * Captures.Distance / Size.Y;
			Surface.Occlusion = MeasureOcclusion(Positions, Normals, Inside, Size, Radius, WorldPerPixel);
		}
		return Surface;
	}

	/** Averages each pixel's samples as Resolve Samples does, but keeps the colors as numbers to work on, rather than rounding them to bytes. */
	FIconPicture ResolvePicture(const InventoryIconImage::FCaptures& Captures, float Exposure)
	{
		const FIntPoint Size = Captures.ImageSize;
		const int32 Supersampling = Captures.Supersampling;
		const int32 RowLength = Size.X * Supersampling;
		const float SamplesPerPixel = static_cast<float>(Supersampling * Supersampling);

		FIconPicture Picture;
		Picture.Size = Size;
		Picture.Pixels.Reserve(Size.X * Size.Y);
		for (int32 Y = 0; Y < Size.Y; ++Y)
		{
			for (int32 X = 0; X < Size.X; ++X)
			{
				FLinearColor Sum(0.0f, 0.0f, 0.0f, 0.0f);
				for (int32 SampleY = 0; SampleY < Supersampling; ++SampleY)
				{
					for (int32 SampleX = 0; SampleX < Supersampling; ++SampleX)
					{
						const FLinearColor& Sample = Captures.Color[(Y * Supersampling + SampleY) * RowLength + X * Supersampling + SampleX];
						Sum += FLinearColor(Sample.R, Sample.G, Sample.B, 1.0f - Sample.A);
					}
				}

				const FLinearColor Color = Sum.A > 0.0f ? FLinearColor(Sum.R, Sum.G, Sum.B) * (Exposure / Sum.A) : FLinearColor::Black;
				const float Coverage = FMath::Clamp(Sum.A / SamplesPerPixel, 0.0f, 1.0f);
				Picture.Pixels.Add(FLinearColor(EncodeSRGB(ToneMap(Color.R)), EncodeSRGB(ToneMap(Color.G)), EncodeSRGB(ToneMap(Color.B)), Coverage));
			}
		}
		return Picture;
	}

	/** Where a color is around the color wheel, from 0 to 1, and how colorful it is, from 0 for a grey to 1. */
	void GetHueAndChroma(const FLinearColor& Color, float& OutHue, float& OutChroma)
	{
		const float Brightest = FMath::Max(Color.R, FMath::Max(Color.G, Color.B));
		const float Darkest = FMath::Min(Color.R, FMath::Min(Color.G, Color.B));
		OutChroma = Brightest - Darkest;
		OutHue = 0.0f;
		if (OutChroma <= 1.e-6f)
		{
			return;
		}

		if (Brightest == Color.R)
		{
			OutHue = (Color.G - Color.B) / OutChroma;
		}
		else if (Brightest == Color.G)
		{
			OutHue = 2.0f + (Color.B - Color.R) / OutChroma;
		}
		else
		{
			OutHue = 4.0f + (Color.R - Color.G) / OutChroma;
		}
		OutHue /= 6.0f;
		if (OutHue < 0.0f)
		{
			OutHue += 1.0f;
		}
	}

	/**
	 * How much color each pixel keeps: Saturation, except where the pixel has one of the item's kept colors, which has its own. A pixel
	 * counts as having a kept color by where its color is around the color wheel, however light or dark it is; greys have none.
	 */
	TArray<float> MeasureSaturation(const FIconPicture& Picture, float Saturation, const TArray<FInventoryIconKeptColor>& KeptColors)
	{
		TArray<float> Saturations;
		Saturations.Init(Saturation, Picture.Pixels.Num());
		for (const FInventoryIconKeptColor& Kept : KeptColors)
		{
			float KeptHue = 0.0f;
			float KeptChroma = 0.0f;
			GetHueAndChroma(FLinearColor(EncodeSRGB(Kept.Color.R), EncodeSRGB(Kept.Color.G), EncodeSRGB(Kept.Color.B)), KeptHue, KeptChroma);
			if (KeptChroma < 0.02f)
			{
				// A grey isn't anywhere around the color wheel, so nothing can be like it.
				continue;
			}

			const float Tolerance = FMath::Clamp(Kept.Range, 0.0f, 1.0f) * 0.5f;
			for (int32 Index = 0; Index < Picture.Pixels.Num(); ++Index)
			{
				float Hue = 0.0f;
				float Chroma = 0.0f;
				GetHueAndChroma(Picture.Pixels[Index], Hue, Chroma);

				// The wheel comes back around, so two colors are never more than half of it apart.
				float Apart = FMath::Abs(Hue - KeptHue);
				Apart = Apart > 0.5f ? 1.0f - Apart : Apart;
				const float Alike = 1.0f - SmoothStep(Tolerance, Tolerance * 1.5f + 0.01f, Apart);
				const float Weight = Alike * SmoothStep(0.04f, 0.12f, Chroma);
				Saturations[Index] = FMath::Lerp(Saturations[Index], Kept.Saturation, Weight);
			}
		}
		return Saturations;
	}

	void ApplySurface(FIconPicture& Picture, const FIconSurface& Surface, const UInventoryIconStyle& Style)
	{
		if (Surface.Ridge.Num() != Picture.Pixels.Num())
		{
			return;
		}

		const bool bHasOcclusion = Surface.Occlusion.Num() == Picture.Pixels.Num();
		const bool bHasWear = Surface.Mottle.Num() == Picture.Pixels.Num() && Surface.Scratch.Num() == Picture.Pixels.Num();
		for (int32 Index = 0; Index < Picture.Pixels.Num(); ++Index)
		{
			FLinearColor& Pixel = Picture.Pixels[Index];
			// Darkening multiplies, and lightening goes part of the way to white, so neither can leave the range a screen shows.
			auto Darken = [&Pixel](float Amount)
			{
				Pixel.R *= 1.0f - Amount;
				Pixel.G *= 1.0f - Amount;
				Pixel.B *= 1.0f - Amount;
			};
			auto Lighten = [&Pixel](float Amount)
			{
				Pixel.R += (1.0f - Pixel.R) * Amount;
				Pixel.G += (1.0f - Pixel.G) * Amount;
				Pixel.B += (1.0f - Pixel.B) * Amount;
			};

			if (bHasOcclusion)
			{
				Darken(FMath::Clamp(Style.Occlusion * Surface.Occlusion[Index] * 2.0f, 0.0f, 0.9f));
			}
			Darken(FMath::Clamp(Style.Cavity * Surface.Valley[Index] * 5.0f, 0.0f, 0.9f));
			Lighten(FMath::Clamp(Style.EdgeHighlight * Surface.Ridge[Index] * 2.5f, 0.0f, 0.9f));
			if (bHasWear)
			{
				Darken(-Surface.Mottle[Index] * 0.35f * Style.Wear);
				Lighten(FMath::Clamp(Surface.Scratch[Index] * 0.25f * Style.Wear, 0.0f, 1.0f));
				Pixel.R = FMath::Clamp(Pixel.R, 0.0f, 1.0f);
				Pixel.G = FMath::Clamp(Pixel.G, 0.0f, 1.0f);
				Pixel.B = FMath::Clamp(Pixel.B, 0.0f, 1.0f);
			}
			if (Style.Rim > 0.0f)
			{
				Lighten(FMath::Clamp(Style.Rim * Surface.Rim[Index], 0.0f, 1.0f));
			}
			else if (Style.Rim < 0.0f)
			{
				Darken(FMath::Clamp(-Style.Rim * Surface.Rim[Index], 0.0f, 1.0f));
			}
		}
	}

	void ApplySaturation(FIconPicture& Picture, const TArray<float>& Saturations)
	{
		for (int32 Index = 0; Index < Picture.Pixels.Num(); ++Index)
		{
			FLinearColor& Pixel = Picture.Pixels[Index];
			const float Luma = GetLuma(Pixel);
			Pixel.R = Luma + (Pixel.R - Luma) * Saturations[Index];
			Pixel.G = Luma + (Pixel.G - Luma) * Saturations[Index];
			Pixel.B = Luma + (Pixel.B - Luma) * Saturations[Index];
		}
	}

	/**
	 * Stretches the icon's brightness so the darkest hundredth of the mesh is black and the brightest hundredth white, by Amount of the
	 * way. Pixels count by how much of them the mesh covers, and those it hardly covers don't count.
	 */
	void ApplyAutoLevels(FIconPicture& Picture, float Amount)
	{
		constexpr int32 NumBins = 1024;
		TArray<float> Histogram;
		Histogram.SetNumZeroed(NumBins);
		float Total = 0.0f;
		for (const FLinearColor& Pixel : Picture.Pixels)
		{
			if (Pixel.A > 0.5f)
			{
				const int32 Bin = FMath::Clamp(FMath::RoundToInt(GetLuma(Pixel) * (NumBins - 1)), 0, NumBins - 1);
				Histogram[Bin] += Pixel.A;
				Total += Pixel.A;
			}
		}
		if (Total <= 0.0f)
		{
			return;
		}

		auto FindLevel = [&Histogram, Total](float Fraction)
		{
			float Below = 0.0f;
			for (int32 Bin = 0; Bin < NumBins; ++Bin)
			{
				Below += Histogram[Bin];
				if (Below >= Fraction * Total)
				{
					return static_cast<float>(Bin) / (NumBins - 1);
				}
			}
			return 1.0f;
		};
		const float Black = FindLevel(0.01f);
		const float White = FindLevel(0.99f);
		if (White - Black <= 1.e-4f)
		{
			return;
		}

		for (FLinearColor& Pixel : Picture.Pixels)
		{
			Pixel.R = FMath::Lerp(Pixel.R, (Pixel.R - Black) / (White - Black), Amount);
			Pixel.G = FMath::Lerp(Pixel.G, (Pixel.G - Black) / (White - Black), Amount);
			Pixel.B = FMath::Lerp(Pixel.B, (Pixel.B - Black) / (White - Black), Amount);
		}
	}

	/** Brightness bends the middle tones up or down. Contrast is an S-shaped curve, or its opposite. Both keep black and white where they are. */
	void ApplyTone(FIconPicture& Picture, float Brightness, float Contrast)
	{
		const float BrightnessPower = FMath::Pow(2.0f, -Brightness);
		const float ContrastPower = FMath::Pow(2.0f, Contrast * 1.5f);
		auto Curve = [Brightness, Contrast, BrightnessPower, ContrastPower](float Value)
		{
			Value = FMath::Clamp(Value, 0.0f, 1.0f);
			if (Brightness != 0.0f)
			{
				Value = FMath::Pow(Value, BrightnessPower);
			}
			if (Contrast != 0.0f)
			{
				const float Up = FMath::Pow(Value, ContrastPower);
				const float Down = FMath::Pow(1.0f - Value, ContrastPower);
				Value = Up / FMath::Max(Up + Down, 1.e-9f);
			}
			return Value;
		};
		for (FLinearColor& Pixel : Picture.Pixels)
		{
			Pixel.R = Curve(Pixel.R);
			Pixel.G = Curve(Pixel.G);
			Pixel.B = Curve(Pixel.B);
		}
	}

	/** Squeezes the picture between Darkest and Brightest: its black becomes one, its white the other. */
	void ApplyColorRange(FIconPicture& Picture, const FLinearColor& Darkest, const FLinearColor& Brightest)
	{
		const FLinearColor Low(EncodeSRGB(Darkest.R), EncodeSRGB(Darkest.G), EncodeSRGB(Darkest.B));
		const FLinearColor High(EncodeSRGB(Brightest.R), EncodeSRGB(Brightest.G), EncodeSRGB(Brightest.B));
		for (FLinearColor& Pixel : Picture.Pixels)
		{
			Pixel.R = Low.R + Pixel.R * (High.R - Low.R);
			Pixel.G = Low.G + Pixel.G * (High.G - Low.G);
			Pixel.B = Low.B + Pixel.B * (High.B - Low.B);
		}
	}

	/**
	 * Adds back, Amount times over, what a blur of Sigma pixels takes out of the picture's brightness: a wide blur brings out its larger
	 * shapes, a narrow one its fine detail. Its colors stay as they are.
	 */
	void ApplyDetail(FIconPicture& Picture, float Sigma, float Amount)
	{
		TArray<float> Lumas;
		TArray<float> Inside;
		Lumas.SetNumUninitialized(Picture.Pixels.Num());
		Inside.SetNumUninitialized(Picture.Pixels.Num());
		for (int32 Index = 0; Index < Picture.Pixels.Num(); ++Index)
		{
			Lumas[Index] = GetLuma(Picture.Pixels[Index]);
			Inside[Index] = Picture.Pixels[Index].A > 0.02f ? 1.0f : 0.0f;
		}

		TArray<float> Soft = Lumas;
		BlurInside(Soft, Inside, Picture.Size, Sigma);
		for (int32 Index = 0; Index < Picture.Pixels.Num(); ++Index)
		{
			FLinearColor& Pixel = Picture.Pixels[Index];
			const float Detail = (Lumas[Index] - Soft[Index]) * Amount;
			Pixel.R = FMath::Clamp(Pixel.R + Detail, 0.0f, 1.0f);
			Pixel.G = FMath::Clamp(Pixel.G + Detail, 0.0f, 1.0f);
			Pixel.B = FMath::Clamp(Pixel.B + Detail, 0.0f, 1.0f);
		}
	}

	/** Speckles the picture, strongest in the middle tones and lighter in deep shadows and bright highlights, as film grain is. */
	void ApplyGrain(FIconPicture& Picture, float Amount, float GrainSize, uint32 Seed)
	{
		const float Cell = FMath::Max(1.0f, GrainSize);
		const uint32 GrainSeed = Seed * 31u + 3u;
		for (int32 Y = 0; Y < Picture.Size.Y; ++Y)
		{
			for (int32 X = 0; X < Picture.Size.X; ++X)
			{
				// Two noises added together land near the middle more often than at the ends, which reads as grain rather than as static.
				float Grain;
				if (Cell <= 1.0f)
				{
					Grain = HashNoise(X, Y, GrainSeed) + HashNoise(X, Y, GrainSeed + 1u) - 1.0f;
				}
				else
				{
					const float PixelX = static_cast<float>(X);
					const float PixelY = static_cast<float>(Y);
					Grain = (ValueNoise(PixelX, PixelY, Cell, GrainSeed) + ValueNoise(PixelX, PixelY, Cell, GrainSeed + 1u) - 1.0f) * 1.6f;
				}

				FLinearColor& Pixel = Picture.Pixels[Y * Picture.Size.X + X];
				const float Luma = FMath::Clamp(GetLuma(Pixel), 0.0f, 1.0f);
				const float Strength = Grain * Amount * 0.3f * (0.35f + 0.65f * 4.0f * Luma * (1.0f - Luma));
				Pixel.R = FMath::Clamp(Pixel.R + Strength, 0.0f, 1.0f);
				Pixel.G = FMath::Clamp(Pixel.G + Strength, 0.0f, 1.0f);
				Pixel.B = FMath::Clamp(Pixel.B + Strength, 0.0f, 1.0f);
			}
		}
	}

	TArray<FColor> ToPixels(const FIconPicture& Picture)
	{
		auto ToByte = [](float Value)
		{
			return static_cast<uint8>(FMath::RoundToInt(FMath::Clamp(Value, 0.0f, 1.0f) * 255.0f));
		};

		TArray<FColor> Pixels;
		Pixels.Reserve(Picture.Pixels.Num());
		for (const FLinearColor& Pixel : Picture.Pixels)
		{
			// Where the mesh isn't, the picture stays empty, whatever was done to the colors around it.
			const uint8 Alpha = ToByte(Pixel.A);
			Pixels.Add(Alpha > 0 ? FColor(ToByte(Pixel.R), ToByte(Pixel.G), ToByte(Pixel.B), Alpha) : FColor(0, 0, 0, 0));
		}
		return Pixels;
	}

	bool HoldsIcon(const InventoryIconImage::FCaptures& Captures)
	{
		const FIntPoint Size = Captures.ImageSize;
		return Size.X > 0 && Size.Y > 0 && Captures.Supersampling > 0
			&& Captures.Color.Num() == Size.X * Size.Y * Captures.Supersampling * Captures.Supersampling;
	}
}

TArray<FColor> InventoryIconImage::Develop(const FCaptures& Captures, const UInventoryIconStyle& Style, const FInventoryIconItemLook& ItemLook, uint32 Seed)
{
	if (!HoldsIcon(Captures))
	{
		return {};
	}

	const float Saturation = ItemLook.bOverrideSaturation ? ItemLook.Saturation : Style.Saturation;
	bool bKeepsColors = false;
	for (const FInventoryIconKeptColor& Kept : ItemLook.KeptColors)
	{
		bKeepsColors |= Kept.Saturation != Saturation;
	}
	const bool bChangesColors = Saturation != 1.0f || bKeepsColors;
	const bool bHasColorRange = Style.DarkestColor.R != 0.0f || Style.DarkestColor.G != 0.0f || Style.DarkestColor.B != 0.0f
		|| Style.BrightestColor.R != 1.0f || Style.BrightestColor.G != 1.0f || Style.BrightestColor.B != 1.0f;
	const bool bHasTone = Style.AutoLevels > 0.0f || Style.Brightness != 0.0f || Style.Contrast != 0.0f;
	const bool bHasFinish = Style.LocalContrast > 0.0f || Style.Sharpen > 0.0f || Style.Grain > 0.0f;

	TArray<FColor> Pixels;
	if (!Style.UsesSurface() && !bChangesColors && !bHasColorRange && !bHasTone && !bHasFinish)
	{
		Pixels = ResolveSamples(Captures.Color, Captures.ImageSize, Captures.Supersampling, Style.Exposure);
	}
	else
	{
		FIconPicture Picture = ResolvePicture(Captures, Style.Exposure);

		// Kept colors are found on the mesh's own colors, before anything below changes them.
		TArray<float> Saturations;
		if (bChangesColors)
		{
			Saturations = MeasureSaturation(Picture, Saturation, ItemLook.KeptColors);
		}

		if (Style.UsesSurface())
		{
			ApplySurface(Picture, MeasureSurface(Captures, Style, Seed), Style);
		}
		if (bChangesColors)
		{
			ApplySaturation(Picture, Saturations);
		}
		if (Style.AutoLevels > 0.0f)
		{
			ApplyAutoLevels(Picture, Style.AutoLevels);
		}
		ApplyTone(Picture, Style.Brightness, Style.Contrast);
		if (bHasColorRange)
		{
			ApplyColorRange(Picture, Style.DarkestColor, Style.BrightestColor);
		}
		if (Style.LocalContrast > 0.0f)
		{
			ApplyDetail(Picture, FMath::Max(1.0f, 0.05f * FMath::Min(Picture.Size.X, Picture.Size.Y)), Style.LocalContrast * 0.75f);
		}
		if (Style.Sharpen > 0.0f)
		{
			ApplyDetail(Picture, 1.0f, Style.Sharpen * 1.5f);
		}
		if (Style.Grain > 0.0f)
		{
			ApplyGrain(Picture, Style.Grain, Style.GrainSize, Seed);
		}
		Pixels = ToPixels(Picture);
	}

	if (Style.bDrawShadow)
	{
		AddShadow(Pixels, Captures.ImageSize, Style);
	}
	return Pixels;
}

TArray<FColor> InventoryIconImage::DevelopUnstyled(const FCaptures& Captures, const UInventoryIconStyle& Style)
{
	if (!HoldsIcon(Captures))
	{
		return {};
	}
	return ResolveSamples(Captures.Color, Captures.ImageSize, Captures.Supersampling, Style.Exposure);
}
