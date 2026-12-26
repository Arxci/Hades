#include "Widgets/ModularAutoHideBox.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Components/NativeWidgetHost.h"
#include "Input/HittestGrid.h"
#include "Misc/AutomationTest.h"
#include "Rendering/DrawElements.h"
#include "Styling/WidgetStyle.h"
#include "Types/PaintArgs.h"
#include "UObject/Package.h"
#include "UObject/StrongObjectPtr.h"
#include "Widgets/SLeafWidget.h"
#include "Widgets/SNullWidget.h"
#include "Widgets/SVirtualWindow.h"

#if WITH_EDITOR
#include "Blueprint/UserWidget.h"
#include "Editor/WidgetCompilerLog.h"
#endif

namespace
{
	const FVector2D AutoHideScreenSize(400.0, 300.0);
	const FVector2D AutoHideContentSize(100.0, 50.0);

	/** What's inside the box. It tells whether it was drawn, and how opaque. */
	class SAutoHideTestContent : public SLeafWidget
	{
	public:
		SLATE_BEGIN_ARGS(SAutoHideTestContent) {}
		SLATE_END_ARGS()

		void Construct(const FArguments& InArgs) {}

		virtual FVector2D ComputeDesiredSize(float LayoutScaleMultiplier) const override
		{
			return AutoHideContentSize;
		}

		virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect, FSlateWindowElementList& OutDrawElements,
			int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override
		{
			DrawnOpacity = InWidgetStyle.GetColorAndOpacityTint().A;
			return LayerId;
		}

		/** Unset while it isn't drawn. */
		mutable TOptional<float> DrawnOpacity;
	};

#if WITH_EDITOR
	class FAutoHideTestLog : public IWidgetCompilerLog
	{
	public:
		virtual ~FAutoHideTestLog() = default;

		virtual TSubclassOf<UUserWidget> GetContextClass() const override { return UUserWidget::StaticClass(); }

		TArray<FString> Said;

	protected:
		virtual void InternalLogMessage(TSharedRef<FTokenizedMessage>& Message) override { Said.Add(Message->ToText().ToString()); }
	};
#endif
}

BEGIN_DEFINE_SPEC(FModularAutoHideBoxSpec, "ModularUI.AutoHideBox", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
	TStrongObjectPtr<UModularAutoHideBox> Box;
	TSharedPtr<SAutoHideTestContent> Content;
	TSharedPtr<SVirtualWindow> Window;

	void AddToScreen();
	void RemoveFromScreen();

	/** Draws the screen once, so many seconds after the last time. */
	void Draw(float Seconds);

	/** What's inside is drawn this opaque now. */
	void TestShown(const TCHAR* When, float Opacity);

	/** What's inside isn't drawn at all now. */
	void TestGone(const TCHAR* When);
END_DEFINE_SPEC(FModularAutoHideBoxSpec)

void FModularAutoHideBoxSpec::AddToScreen()
{
	Window = SNew(SVirtualWindow).Size(AutoHideScreenSize);
	Window->SetContent(Box->TakeWidget());
}

void FModularAutoHideBoxSpec::RemoveFromScreen()
{
	Window->SetContent(SNullWidget::NullWidget);
	Box->ReleaseSlateResources(/*bReleaseChildren*/ false);
}

void FModularAutoHideBoxSpec::Draw(float Seconds)
{
	Content->DrawnOpacity.Reset();
	Window->SlatePrepass(1.0f);

	FHittestGrid HittestGrid;
	HittestGrid.SetHittestArea(FVector2D::ZeroVector, AutoHideScreenSize);
	const FPaintArgs PaintArgs(nullptr, HittestGrid, FVector2D::ZeroVector, FPlatformTime::Seconds(), Seconds);
	FSlateWindowElementList Elements(Window);
	const FSlateRect ScreenRect(0.0f, 0.0f, static_cast<float>(AutoHideScreenSize.X), static_cast<float>(AutoHideScreenSize.Y));
	Window->Paint(PaintArgs, FGeometry::MakeRoot(AutoHideScreenSize, FSlateLayoutTransform(1.0f)), ScreenRect, Elements, 0, FWidgetStyle(), true);
}

void FModularAutoHideBoxSpec::TestShown(const TCHAR* When, float Opacity)
{
	Draw(0.0f);
	if (TestTrue(FString::Printf(TEXT("%s: it's drawn"), When), Content->DrawnOpacity.IsSet()))
	{
		TestNearlyEqual(FString::Printf(TEXT("%s: its opacity"), When), Content->DrawnOpacity.GetValue(), Opacity, 0.001f);
	}
}

void FModularAutoHideBoxSpec::TestGone(const TCHAR* When)
{
	Draw(0.0f);
	TestFalse(FString::Printf(TEXT("%s: it's drawn"), When), Content->DrawnOpacity.IsSet());
}

void FModularAutoHideBoxSpec::Define()
{
	BeforeEach([this]()
	{
		// Waits an eighth of a second, fades in within a quarter, stays for one, and fades out within a half.
		Box.Reset(NewObject<UModularAutoHideBox>(GetTransientPackage()));
		Box->ShowTransition.Delay = 0.125f;
		Box->ShowTransition.Duration = 0.25f;
		Box->ShowTransition.Easing = EEasingFunc::Linear;
		Box->StayTime = 1.0f;
		Box->HideTransition.Duration = 0.5f;
		Box->HideTransition.Easing = EEasingFunc::Linear;

		Content = SNew(SAutoHideTestContent);
		UNativeWidgetHost* Host = NewObject<UNativeWidgetHost>(Box.Get());
		Host->SetContent(Content.ToSharedRef());
		Box->AddChild(Host);
	});

	AfterEach([this]()
	{
		Window.Reset();
		Box.Reset();
		Content.Reset();
	});

	It("starts gone, and keeps its place", [this]()
	{
		AddToScreen();
		TestGone(TEXT("At first"));
		TestFalse(TEXT("Is Shown"), Box->IsShown());
		TestTrue(TEXT("It's as large as what's inside"), FVector2D(Box->GetCachedWidget()->GetDesiredSize()).Equals(AutoHideContentSize));
	});

	It("comes in with the Show Transition, stays for the Stay Time, and goes with the Hide Transition", [this]()
	{
		AddToScreen();
		Box->Show();
		TestTrue(TEXT("Is Shown at once"), Box->IsShown());
		Draw(0.125f);
		TestShown(TEXT("Once the Delay is over"), 0.0f);
		Draw(0.125f);
		TestShown(TEXT("Half way in"), 0.5f);
		Draw(0.125f);
		TestShown(TEXT("All in"), 1.0f);

		Draw(0.75f);
		TestShown(TEXT("After three quarters of the Stay Time"), 1.0f);
		TestTrue(TEXT("Is Shown then"), Box->IsShown());
		Draw(0.25f);
		TestShown(TEXT("As the Stay Time ends"), 1.0f);
		TestFalse(TEXT("Is Shown on its way out"), Box->IsShown());

		Draw(0.25f);
		TestShown(TEXT("Half way out"), 0.5f);
		Draw(0.25f);
		TestGone(TEXT("In the end"));
		TestTrue(TEXT("It keeps its place"), FVector2D(Box->GetCachedWidget()->GetDesiredSize()).Equals(AutoHideContentSize));
	});

	It("starts its time again when it's asked for while it shows", [this]()
	{
		AddToScreen();
		Box->Show();
		Draw(0.375f);
		Draw(0.75f);
		Box->Show();
		TestShown(TEXT("Asked for again"), 1.0f);
		Draw(0.75f);
		TestShown(TEXT("Three quarters of the Stay Time later"), 1.0f);
		Draw(0.25f);
		Draw(0.25f);
		TestShown(TEXT("Half way out"), 0.5f);
	});

	It("turns round where it is when it's asked for on its way out, without the Delay", [this]()
	{
		AddToScreen();
		Box->Show();
		Draw(0.375f);
		Draw(1.0f);
		Draw(0.25f);
		TestShown(TEXT("Half way out"), 0.5f);

		// Half of it shows, so half of its quarter of a second is left.
		Box->Show();
		TestShown(TEXT("As it's asked for"), 0.5f);
		Draw(0.0625f);
		TestShown(TEXT("Half way back"), 0.75f);
		Draw(0.0625f);
		TestShown(TEXT("Back again"), 1.0f);

		Draw(0.75f);
		TestShown(TEXT("After three quarters of the Stay Time"), 1.0f);
		Draw(0.25f);
		Draw(0.5f);
		TestGone(TEXT("In the end"));
	});

	It("goes at once when it's in with a Stay Time of 0", [this]()
	{
		Box->StayTime = 0.0f;
		AddToScreen();
		Box->Show();
		Draw(0.25f);
		TestShown(TEXT("Half way in"), 0.5f);
		Draw(0.125f);
		TestShown(TEXT("All in"), 1.0f);
		Draw(0.25f);
		TestShown(TEXT("Half way out"), 0.5f);
	});

	It("is gone in the end after a Hide Transition that doesn't fade", [this]()
	{
		Box->HideTransition.bFade = false;
		Box->HideTransition.bSlide = true;
		AddToScreen();
		Box->Show();
		Draw(0.375f);
		Draw(1.0f);
		Draw(0.25f);
		TestShown(TEXT("Half way out"), 1.0f);
		Draw(0.25f);
		TestGone(TEXT("In the end"));
	});

	Describe("Set Keep Shown", [this]()
	{
		It("shows it for as long as it's on, and for the Stay Time once more", [this]()
		{
			AddToScreen();
			Box->SetKeepShown(true);
			TestTrue(TEXT("Is Shown"), Box->IsShown());
			Draw(0.25f);
			TestShown(TEXT("Half way in"), 0.5f);
			Draw(0.125f);
			Draw(60.0f);
			Draw(1.0f);
			TestShown(TEXT("A minute later"), 1.0f);

			Box->SetKeepShown(false);
			Draw(0.75f);
			TestShown(TEXT("After three quarters of the Stay Time"), 1.0f);
			Draw(0.25f);
			Draw(0.25f);
			TestShown(TEXT("Half way out"), 0.5f);

			Box->SetKeepShown(true);
			Draw(0.125f);
			Draw(60.0f);
			Draw(1.0f);
			TestShown(TEXT("Turned on again on its way out"), 1.0f);
		});

		It("doesn't show it when it's turned off again and again", [this]()
		{
			AddToScreen();
			Box->SetKeepShown(false);
			Draw(0.375f);
			TestGone(TEXT("Turned off while it's gone"));
		});
	});

	Describe("Hide", [this]()
	{
		It("hides it before its time is over, from however it looks", [this]()
		{
			AddToScreen();
			Box->Show();
			Draw(0.25f);
			TestShown(TEXT("Half way in"), 0.5f);

			// Half of it shows, so half of its half second is left.
			Box->Hide();
			TestShown(TEXT("As it's hidden"), 0.5f);
			Draw(0.125f);
			TestShown(TEXT("Half way out"), 0.25f);
			Draw(0.125f);
			TestGone(TEXT("In the end"));
		});

		It("turns off Set Keep Shown", [this]()
		{
			AddToScreen();
			Box->SetKeepShown(true);
			Draw(0.375f);
			Box->Hide();
			Draw(0.5f);
			TestGone(TEXT("In the end"));

			Box->SetKeepShown(true);
			Draw(0.375f);
			TestShown(TEXT("Kept shown again"), 1.0f);
		});

		It("leaves out the Hide Transition with At Once, on its way out too", [this]()
		{
			AddToScreen();
			Box->Show();
			Draw(0.375f);
			Box->Hide(/*bAtOnce*/ true);
			TestGone(TEXT("Hidden at once"));

			Box->Show();
			Draw(0.375f);
			Box->Hide();
			Draw(0.25f);
			TestShown(TEXT("Half way out"), 0.5f);
			Box->Hide(/*bAtOnce*/ true);
			TestGone(TEXT("Hidden at once on its way out"));
		});
	});

	Describe("On the screen", [this]()
	{
		It("waits while it isn't drawn, such as in a HUD that's hidden", [this]()
		{
			AddToScreen();
			Box->Show();
			Draw(0.25f);
			TestShown(TEXT("Half way in"), 0.5f);

			Box->SetVisibility(ESlateVisibility::Collapsed);
			Draw(60.0f);
			Box->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
			TestShown(TEXT("Drawn again"), 0.5f);
		});

		It("comes in for what asked for it before it was there", [this]()
		{
			Box->Show();
			AddToScreen();
			Draw(0.25f);
			TestShown(TEXT("Half way in"), 0.5f);
		});

		It("comes in again when it's put there again while it's kept shown", [this]()
		{
			AddToScreen();
			Box->SetKeepShown(true);
			Draw(0.375f);
			RemoveFromScreen();

			AddToScreen();
			Draw(0.25f);
			TestShown(TEXT("Half way in"), 0.5f);
			Draw(0.125f);
			Draw(60.0f);
			Draw(1.0f);
			TestShown(TEXT("A minute later"), 1.0f);
		});

		It("ticks only while it has something to do", [this]()
		{
			AddToScreen();
			const TSharedPtr<SWidget> Built = Box->GetCachedWidget();
			TestFalse(TEXT("While it's gone"), Built->GetCanTick());
			Box->Show();
			TestTrue(TEXT("As it comes in"), Built->GetCanTick());
			Draw(0.375f);
			TestTrue(TEXT("While its time runs"), Built->GetCanTick());
			Box->SetKeepShown(true);
			Draw(0.0f);
			TestFalse(TEXT("While it's kept shown"), Built->GetCanTick());
			Box->Hide();
			TestTrue(TEXT("As it goes"), Built->GetCanTick());
			Draw(0.5f);
			TestFalse(TEXT("Once it's gone again"), Built->GetCanTick());
		});

		It("looks as it does in the designer once it's in", [this]()
		{
			FWidgetTransform Designed;
			Designed.Translation = FVector2D(5.0, 7.0);
			Box->SetRenderOpacity(0.8f);
			Box->SetRenderTransform(Designed);
			Box->ShowTransition.bSlide = true;
			Box->ShowTransition.SlideDistance = 20.0f;
			Box->ShowTransition.SlideFrom = EModularUISlide::FromBelow;
			AddToScreen();

			// Twice, as the second time it starts from how the first one left it.
			for (int32 Time = 0; Time < 2; ++Time)
			{
				Box->Show();
				Draw(0.25f);
				TestShown(TEXT("Half way in"), 0.4f);
				TestTrue(TEXT("Its place half way in"), Box->GetRenderTransform().Translation.Equals(FVector2D(5.0, 17.0), 0.01));
				Draw(0.125f);
				TestShown(TEXT("All in"), 0.8f);
				TestTrue(TEXT("Its place once it's in"), Box->GetRenderTransform().Translation.Equals(FVector2D(5.0, 7.0), 0.01));
				Draw(1.0f);
				Draw(0.5f);
				TestGone(TEXT("In the end"));
			}
		});
	});

#if WITH_EDITOR
	Describe("In the editor", [this]()
	{
		It("always shows what's inside in the designer", [this]()
		{
			Box->SetRenderOpacity(0.8f);
			Box->SetDesignerFlags(EWidgetDesignFlags::Designing);
			AddToScreen();
			TestShown(TEXT("At first"), 0.8f);

			// Such as from the widget's own Pre Construct, which the designer runs too.
			Box->Show();
			Draw(60.0f);
			TestShown(TEXT("A minute after it was asked for"), 0.8f);
			Box->Hide(/*bAtOnce*/ true);
			TestShown(TEXT("Told to hide"), 0.8f);
		});

		It("warns about a Render Opacity of 0 as it compiles", [this]()
		{
			FAutoHideTestLog Log;
			Box->ValidateCompiledDefaults(Log);
			TestEqual(TEXT("How many warnings with a Render Opacity of 1"), Log.Said.Num(), 0);

			Box->SetRenderOpacity(0.0f);
			Box->ValidateCompiledDefaults(Log);
			if (TestEqual(TEXT("How many warnings with a Render Opacity of 0"), Log.Said.Num(), 1))
			{
				TestTrue(FString::Printf(TEXT("It names the setting: %s"), *Log.Said[0]), Log.Said[0].Contains(TEXT("Render Opacity")));
			}
		});
	});
#endif
}

#endif // WITH_DEV_AUTOMATION_TESTS
