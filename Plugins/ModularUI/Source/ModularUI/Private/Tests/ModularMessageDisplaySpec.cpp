#include "Messages/ModularMessageTypes.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Misc/AutomationTest.h"

namespace
{
	/** A box twice as wide as it's tall, such as an icon beside a name. */
	const FVector2D WideBox(74.0, 37.0);

	ModularUI::FMessageListPlace MakePlace(float Size, float Shown, float Carry = 0.0f)
	{
		ModularUI::FMessageListPlace Place;
		Place.LayoutSize = Size;
		Place.ShownSize = Shown;
		Place.Carry = Carry;
		return Place;
	}
}

BEGIN_DEFINE_SPEC(FModularMessageDisplaySpec, "ModularUI.MessageDisplay", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
END_DEFINE_SPEC(FModularMessageDisplaySpec)

void FModularMessageDisplaySpec::Define()
{
	Describe("Fitting an icon inside its box", [this]()
	{
		It("fits a square one to the box's height", [this]()
		{
			const FVector2D Fitted = ModularUI::FitInside(FVector2D(512.0, 512.0), WideBox);
			TestEqual(TEXT("Width"), Fitted.X, 37.0, 0.001);
			TestEqual(TEXT("Height"), Fitted.Y, 37.0, 0.001);
		});

		It("fits one the box's shape exactly", [this]()
		{
			const FVector2D Fitted = ModularUI::FitInside(FVector2D(1024.0, 512.0), WideBox);
			TestEqual(TEXT("Width"), Fitted.X, 74.0, 0.001);
			TestEqual(TEXT("Height"), Fitted.Y, 37.0, 0.001);
		});

		It("fits one wider than the box to its width, keeping its shape", [this]()
		{
			const FVector2D Fitted = ModularUI::FitInside(FVector2D(1536.0, 512.0), WideBox);
			TestEqual(TEXT("Width"), Fitted.X, 74.0, 0.001);
			TestEqual(TEXT("Height"), Fitted.Y, 74.0 / 3.0, 0.001);
		});

		It("fits one taller than it's wide to the box's height", [this]()
		{
			const FVector2D Fitted = ModularUI::FitInside(FVector2D(512.0, 1024.0), WideBox);
			TestEqual(TEXT("Width"), Fitted.X, 18.5, 0.001);
			TestEqual(TEXT("Height"), Fitted.Y, 37.0, 0.001);
		});

		It("gives the box itself for an icon with no size", [this]()
		{
			const FVector2D Fitted = ModularUI::FitInside(FVector2D::ZeroVector, WideBox);
			TestEqual(TEXT("Width"), Fitted.X, 74.0, 0.001);
			TestEqual(TEXT("Height"), Fitted.Y, 37.0, 0.001);
		});
	});

	Describe("Placing a feed's entries", [this]()
	{
		It("leaves them where the panel lays them out, the newest last", [this]()
		{
			const TArray<ModularUI::FMessageListPlace> Places = { MakePlace(40.0f, 40.0f), MakePlace(40.0f, 40.0f), MakePlace(40.0f, 40.0f) };
			TArray<float> Offsets;
			ModularUI::GetMessageListOffsets(Places, /*bNewestFirst*/ false, Offsets);
			TestEqual(TEXT("As many as places"), Offsets.Num(), 3);
			for (const float Offset : Offsets)
			{
				TestEqual(TEXT("Unmoved"), Offset, 0.0f, 0.001f);
			}
		});

		It("moves the newest first and the oldest last", [this]()
		{
			const TArray<ModularUI::FMessageListPlace> Places = { MakePlace(40.0f, 40.0f), MakePlace(40.0f, 40.0f), MakePlace(40.0f, 40.0f) };
			TArray<float> Offsets;
			ModularUI::GetMessageListOffsets(Places, /*bNewestFirst*/ true, Offsets);
			TestEqual(TEXT("The oldest, laid out first, seen last"), Offsets[0], 80.0f, 0.001f);
			TestEqual(TEXT("The middle one where it is"), Offsets[1], 0.0f, 0.001f);
			TestEqual(TEXT("The newest, laid out last, seen first"), Offsets[2], -80.0f, 0.001f);
		});

		It("pushes the others along only as far as a new one has made room, the newest first", [this]()
		{
			const TArray<ModularUI::FMessageListPlace> Places = { MakePlace(40.0f, 40.0f), MakePlace(40.0f, 10.0f) };
			TArray<float> Offsets;
			ModularUI::GetMessageListOffsets(Places, /*bNewestFirst*/ true, Offsets);
			TestEqual(TEXT("The older one pushed as far as the new one has made room"), Offsets[0], 10.0f, 0.001f);
			TestEqual(TEXT("The new one first"), Offsets[1], -40.0f, 0.001f);
		});

		It("moves the ones after a closing gap up with it", [this]()
		{
			const TArray<ModularUI::FMessageListPlace> Places = { MakePlace(40.0f, 40.0f), MakePlace(15.0f, 15.0f), MakePlace(40.0f, 40.0f) };
			TArray<float> Offsets;
			ModularUI::GetMessageListOffsets(Places, /*bNewestFirst*/ true, Offsets);
			TestEqual(TEXT("The oldest, after the gap as seen"), Offsets[0], 55.0f, 0.001f);
			TestEqual(TEXT("The gap"), Offsets[1], 0.0f, 0.001f);
			TestEqual(TEXT("The newest first"), Offsets[2], -55.0f, 0.001f);
		});

		It("adds each one's carry", [this]()
		{
			const TArray<ModularUI::FMessageListPlace> Places = { MakePlace(40.0f, 40.0f, 40.0f), MakePlace(40.0f, 40.0f) };
			TArray<float> Offsets;
			ModularUI::GetMessageListOffsets(Places, /*bNewestFirst*/ false, Offsets);
			TestEqual(TEXT("Carried"), Offsets[0], 40.0f, 0.001f);
			TestEqual(TEXT("Not carried"), Offsets[1], 0.0f, 0.001f);
		});
	});
}

#endif
