#include "ModularActivatableWidget.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Blueprint/WidgetTree.h"
#include "Components/Button.h"
#include "Containers/Ticker.h"
#include "Framework/Application/SlateApplication.h"
#include "Input/Events.h"
#include "InputCoreTypes.h"
#include "Misc/AutomationTest.h"
#include "Tests/AutomationCommon.h"
#include "UObject/StrongObjectPtr.h"

BEGIN_DEFINE_SPEC(FModularActivatableWidgetSpec, "ModularUI.ActivatableWidget", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
	TUniquePtr<FTestWorldWrapper> World;
	TStrongObjectPtr<UModularActivatableWidget> Widget;
	TSharedPtr<SWidget> SlateWidget;

	/** Presses a mouse button for the second time in a row, where no window is. Whether the press was kept from whatever would get it. */
	static bool IsDoubleClickKept(const FKey& Button);
END_DEFINE_SPEC(FModularActivatableWidgetSpec)

bool FModularActivatableWidgetSpec::IsDoubleClickKept(const FKey& Button)
{
	const FVector2f Nowhere(-30000.0f, -30000.0f);
	const FPointerEvent Press(/*UserIndex*/ 0u, FSlateApplicationBase::CursorPointerIndex, Nowhere, Nowhere, TSet<FKey>({ Button }), Button, /*WheelDelta*/ 0.0f, FModifierKeysState());
	return FSlateApplication::Get().ProcessMouseButtonDoubleClickEvent(nullptr, Press);
}

void FModularActivatableWidgetSpec::Define()
{
	BeforeEach([this]()
	{
		World = MakeUnique<FTestWorldWrapper>();
		if (!TestTrue(TEXT("The test has a world"), World->CreateTestWorld(EWorldType::Game) && World->BeginPlayInTestWorld()))
		{
			return;
		}

		{
			// The class is only meant for a Blueprint to be made of it, so it's abstract.
			FScopedAllowAbstractClassAllocation AllowAbstract;
			Widget.Reset(NewObject<UModularActivatableWidget>(World->GetTestWorld()));
		}
		Widget->WidgetTree = NewObject<UWidgetTree>(Widget.Get());
		Widget->WidgetTree->RootWidget = NewObject<UButton>(Widget->WidgetTree);
		Widget->Initialize();
		SlateWidget = Widget->TakeWidget();
	});

	AfterEach([this]()
	{
		// A widget holds on to the world, so it goes first.
		if (Widget && Widget->IsActivated())
		{
			Widget->DeactivateWidget();
		}
		SlateWidget.Reset();
		Widget.Reset();
		World->DestroyTestWorld(true);
		World->ForwardErrorMessages(this);
		World.Reset();
	});

	Describe("The second click of the click that opened it", [this]()
	{
		It("presses nothing in the frame it opened in, as what the first click pressed is still under the cursor", [this]()
		{
			TestFalse(TEXT("Before it opens, a double-click goes where it would anyway"), IsDoubleClickKept(EKeys::LeftMouseButton));
			Widget->ActivateWidget();
			TestTrue(TEXT("As it opens, it's kept"), IsDoubleClickKept(EKeys::LeftMouseButton));
			TestFalse(TEXT("Another button's isn't"), IsDoubleClickKept(EKeys::RightMouseButton));
			Widget->DeactivateWidget();
			TestFalse(TEXT("Once it's closed, nothing is"), IsDoubleClickKept(EKeys::LeftMouseButton));
		});

		LatentIt("goes where it would anyway from the next frame on, unless it's on the widget", [this](const FDoneDelegate& Done)
		{
			Widget->ActivateWidget();
			const uint64 OpenedFrame = GFrameCounter;
			FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([this, Done, OpenedFrame](float)
			{
				if (GFrameCounter == OpenedFrame)
				{
					return true;
				}
				TestFalse(TEXT("A press beside it"), IsDoubleClickKept(EKeys::LeftMouseButton));
				Done.Execute();
				return false;
			}));
		});
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS
