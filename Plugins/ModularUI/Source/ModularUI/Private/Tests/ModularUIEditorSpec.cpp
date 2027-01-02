#include "Tests/ModularUITestBlueprint.h"

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "CommonUserWidget.h"
#include "Framework/Application/SlateApplication.h"

#include "Layers/ModularRootLayout.h"
#include "Messages/ModularMessageEntryWidget.h"
#include "Messages/ModularMessageKeyBar.h"
#include "Tests/ModularUITestMenus.h"
#include "Tests/ModularUITestPlayer.h"
#include "Tests/ModularUITestScreen.h"
#include "Tests/ModularUITestTypes.h"
#include "Widgets/ModularBoundActionBar.h"
#include "Widgets/ModularDrivenImage.h"
#include "Widgets/ModularKeyBindingList.h"
#include "Widgets/ModularScreenEdgeBox.h"
#include "Widgets/ModularWipeBox.h"
#include "WorldMarkers/ModularWorldMarker.h"
#include "WorldMarkers/ModularWorldMarkerLayer.h"
#include "WorldMarkers/ModularWorldMarkerManagerComponent.h"
#include "WorldMarkers/ModularWorldMarkerWidget.h"

BEGIN_DEFINE_SPEC(FModularUIEditorSpec, "ModularUI.Editor", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
	using FBlueprint = FModularUITestBlueprint;
	using ESays = FModularUITestBlueprint::ESays;

	/** Checks that a setting only shows while Condition is so. */
	void TestShowsWhile(const UClass* Class, const TCHAR* Setting, const TCHAR* Condition)
	{
		const FProperty* Property = FindFProperty<FProperty>(Class, Setting);
		TestEqual(FString::Printf(TEXT("When %s shows"), Setting), Property->GetMetaData(TEXT("EditCondition")), FString(Condition));
		TestTrue(FString::Printf(TEXT("%s hides otherwise, rather than turning gray"), Setting), Property->HasMetaData(TEXT("EditConditionHides")));
	}
END_DEFINE_SPEC(FModularUIEditorSpec)

void FModularUIEditorSpec::Define()
{
	Describe("Class Defaults", [this]()
	{
		It("only name groups that have a setting in them", [this]()
		{
			TestEqual(TEXT("The ones that don't"), FString::Join(FindModularUITestGroupsWithoutSettings(TEXT("/Script/ModularUI")), TEXT(", ")), FString());
		});

		It("start with what a widget adds itself", [this]()
		{
			const UClass* First[] =
			{
				UModularActivatableWidget::StaticClass(), UModularBoundActionBar::StaticClass(), UModularButton::StaticClass(), UModularDrivenImage::StaticClass(),
				UModularInputKeyWidget::StaticClass(), UModularKeyBindingList::StaticClass(), UModularMessageEntryWidget::StaticClass(), UModularMessageFeed::StaticClass(),
				UModularMessageKeyBar::StaticClass(), UModularPageSwitcher::StaticClass(), UModularRootLayout::StaticClass(), UModularScreenEdgeBox::StaticClass(),
				UModularTabListWidget::StaticClass(), UModularWipeBox::StaticClass(), UModularWorldMarkerWidget::StaticClass()
			};
			TestEqual(TEXT("The ones that don't"), FString::Join(FindModularUITestClassesUnderOthers(TEXT("/Script/ModularUI"), First), TEXT(", ")), FString());
		});

		It("offer no look for the highlight on a button that never is, such as a tab", [this]()
		{
			TestTrue(TEXT("A button can be"), GetDefault<UModularUITestButton>()->CanBeHighlighted());
			TestFalse(TEXT("A tab can be"), GetDefault<UModularUITestTab>()->CanBeHighlighted());
			TestNotNull(TEXT("What the editor asks the button"), UModularButton::StaticClass()->FindFunctionByName(TEXT("CanBeHighlighted")));
			for (const TCHAR* Setting : { TEXT("HighlightStyle"), TEXT("HighlightSound"), TEXT("UnavailableHighlightStyle") })
			{
				TestShowsWhile(UModularButton::StaticClass(), Setting, TEXT("CanBeHighlighted()"));
			}
		});

		It("offer what a feed shows a message in itself only while it makes no entries", [this]()
		{
			for (const TCHAR* Setting : { TEXT("CountFormat"), TEXT("bHideCountOfOne"), TEXT("bKeepIconShape"), TEXT("ShowTransition"), TEXT("bHideReversesShow") })
			{
				TestShowsWhile(UModularMessageFeed::StaticClass(), Setting, TEXT("EntryClass == nullptr"));
			}
			TestShowsWhile(UModularMessageFeed::StaticClass(), TEXT("HideTransition"), TEXT("EntryClass == nullptr && !bHideReversesShow"));
		});
	});

	Describe("Compile", [this]()
	{
		It("warns of a message feed that shows nothing of a message, and only notes it where a game's own class or a child may show it", [this]()
		{
			const TCHAR* Words = TEXT("nothing of them shows");
			UClass* Feed = UModularMessageFeed::StaticClass();
			FBlueprint(Feed).TestSays(*this, TEXT("Empty"), Words, ESays::Warning);
			FBlueprint(UModularUITestFeed::StaticClass()).TestSays(*this, TEXT("Empty, of a game's own class"), Words, ESays::Note);
			FBlueprint(Feed, {}, CLASS_Abstract).TestSays(*this, TEXT("Empty, a base for others"), Words, ESays::Note);
			FBlueprint(Feed).Place(UTextBlock::StaticClass(), TEXT("MessageText")).TestSays(*this, TEXT("With MessageText"), Words, ESays::Nothing);
			FBlueprint(Feed).Use(TEXT("OnMessageShown")).TestSays(*this, TEXT("With a graph that shows it"), Words, ESays::Nothing);
			FBlueprint(Feed, { { TEXT("EntryClass"), UModularMessageEntryWidget::StaticClass()->GetPathName() } }).Place(UVerticalBox::StaticClass(), TEXT("EntryPanel"))
				.TestSays(*this, TEXT("With entries"), Words, ESays::Nothing);
		});

		It("notes a menu that leaves the input to whatever had it", [this]()
		{
			const TCHAR* Words = TEXT("Input Config is Default");
			UClass* Menu = UModularActivatableWidget::StaticClass();
			FBlueprint(Menu).TestSays(*this, TEXT("New"), Words, ESays::Note);
			FBlueprint(Menu, { { TEXT("InputConfig"), TEXT("Menu") } }).TestSays(*this, TEXT("Menu"), Words, ESays::Nothing);
		});

		It("notes a button whose Description shows nowhere", [this]()
		{
			const TCHAR* Words = TEXT("Use has a Description, but");
			UClass* Menu = UModularActivatableWidget::StaticClass();
			UClass* Button = UModularButton::StaticClass();
			const FBlueprint::FSettings Described = { { TEXT("Description"), TEXT("INVTEXT(\"Uses it.\")") } };
			FBlueprint(Menu).Place(Button, TEXT("Use"), Described).TestSays(*this, TEXT("Without a line"), Words, ESays::Note);
			FBlueprint(Menu).Place(Button, TEXT("Use"), Described).Place(UTextBlock::StaticClass(), TEXT("DescriptionText"))
				.TestSays(*this, TEXT("With one"), Words, ESays::Nothing);
			FBlueprint(Menu).Place(Button, TEXT("Use")).TestSays(*this, TEXT("Without a Description"), Words, ESays::Nothing);

			UClass* ContextMenu = UModularContextMenuWidget::StaticClass();
			FBlueprint(ContextMenu).Place(Button, TEXT("Use"), Described).TestSays(*this, TEXT("In a context menu, whose screen says it"), Words, ESays::Nothing);
			FBlueprint(ContextMenu, { { TEXT("bShowDescriptionOnScreen"), TEXT("False") } }).Place(Button, TEXT("Use"), Described)
				.TestSays(*this, TEXT("In one whose screen doesn't"), Words, ESays::Note);
		});

		It("warns of a button whose Label takes no text style", [this]()
		{
			const TCHAR* Words = TEXT("takes no text style");
			UClass* Button = UModularButton::StaticClass();
			const FBlueprint::FSettings Styled = { { TEXT("HighlightStyle"), UModularUITestHighlightStyle::StaticClass()->GetPathName() } };
			FBlueprint(Button, Styled).Place(UTextBlock::StaticClass(), TEXT("Label")).TestSays(*this, TEXT("A Text"), Words, ESays::Warning);
			FBlueprint(Button, Styled).Place(UModularTextBlock::StaticClass(), TEXT("Label")).TestSays(*this, TEXT("A Modular Text"), Words, ESays::Nothing);
			FBlueprint(Button).Place(UTextBlock::StaticClass(), TEXT("Label")).TestSays(*this, TEXT("A Text, in a button without a style"), Words, ESays::Nothing);
		});

		It("warns of a button whose words show nowhere, in its own Blueprint and where it's placed", [this]()
		{
			const TCHAR* Words = TEXT("has a Label Text, but its Blueprint has no widget named Label");
			UClass* Button = UModularButton::StaticClass();
			const FBlueprint::FSettings Use = { { TEXT("LabelText"), TEXT("INVTEXT(\"Use\")") } };
			FBlueprint(Button, Use).TestSays(*this, TEXT("Without Label"), Words, ESays::Warning);
			FBlueprint(Button, Use).Place(UModularTextBlock::StaticClass(), TEXT("Label")).TestSays(*this, TEXT("With it"), Words, ESays::Nothing);
			FBlueprint(Button, Use).Call(Button, TEXT("GetLabelText")).TestSays(*this, TEXT("With a graph that shows them"), Words, ESays::Nothing);
			FBlueprint(Button).TestSays(*this, TEXT("Without words, such as a button that's only a picture"), Words, ESays::Nothing);

			UClass* Menu = UModularActivatableWidget::StaticClass();
			const TStrongObjectPtr<UClass> Picture(FBlueprint(Button).MakeClass());
			const TStrongObjectPtr<UClass> Labelled(FBlueprint(Button).Place(UModularTextBlock::StaticClass(), TEXT("Label")).MakeClass());
			FBlueprint(Menu).Place(Picture.Get(), TEXT("UseButton"), Use).TestSays(*this, TEXT("On a menu, without Label"), TEXT("UseButton has a Label Text"), ESays::Warning);
			FBlueprint(Menu).Place(Labelled.Get(), TEXT("UseButton"), Use).TestSays(*this, TEXT("On a menu, with it"), Words, ESays::Nothing);
		});

		It("warns of a button that has to be held while nothing says how long", [this]()
		{
			// Their input data, which has no Default Hold Data, is the project's for as long.
			const FModularUITestMenus Menus(*this);
			const TCHAR* Words = TEXT("can never be pressed");
			UClass* Button = UModularButton::StaticClass();
			FBlueprint(Button, { { TEXT("bRequiresHold"), TEXT("True") } }).TestSays(*this, TEXT("Held"), Words, ESays::Warning);
			FBlueprint(Button, { { TEXT("bRequiresHold"), TEXT("True") }, { TEXT("HoldData"), UCommonUIHoldData::StaticClass()->GetPathName() } })
				.TestSays(*this, TEXT("Held for a time"), Words, ESays::Nothing);
			FBlueprint(Button).TestSays(*this, TEXT("Pressed"), Words, ESays::Nothing);
		});

		It("warns of a context menu that can't open beside anything", [this]()
		{
			const TCHAR* Words = TEXT("isn't directly in a Canvas Panel");
			UClass* Menu = UModularContextMenuWidget::StaticClass();
			UClass* Box = UVerticalBox::StaticClass();
			FBlueprint(Menu).Place(Box, TEXT("MenuPanel")).TestSays(*this, TEXT("In a Vertical Box"), Words, ESays::Warning);
			FBlueprint(Menu, { { TEXT("Placement"), TEXT("AsDesigned") } }).Place(Box, TEXT("MenuPanel"))
				.TestSays(*this, TEXT("In a Vertical Box, where it's to stay"), Words, ESays::Nothing);
			FBlueprint(Menu).Place(UCanvasPanel::StaticClass(), TEXT("Screen")).Place(Box, TEXT("MenuPanel"), {}, TEXT("Screen"))
				.TestSays(*this, TEXT("In a Canvas Panel"), Words, ESays::Nothing);
		});

		It("warns of a context menu that only asks what lists its answers, when it has a button that does nothing", [this]()
		{
			const TCHAR* Words = TEXT("a button in PromptPanel, does nothing");
			UClass* Button = UModularButton::StaticClass();
			const FName Panel = TEXT("PromptPanel");
			const auto MakeMenu = [Panel](UClass* Parent = UModularContextMenuWidget::StaticClass())
			{
				UClass* Box = UVerticalBox::StaticClass();
				FBlueprint Menu(Parent, { { TEXT("AnswerButtonClass"), UModularUITestButton::StaticClass()->GetPathName() } });
				return Menu.Place(Box, Panel).Place(Box, TEXT("AnswerPanel"), {}, Panel);
			};
			MakeMenu().Place(Button, TEXT("ConfirmButon"), {}, Panel).TestSays(*this, TEXT("Misspelled"), Words, ESays::Warning);
			MakeMenu().Place(Button, TEXT("ConfirmButton"), {}, Panel).Place(Button, TEXT("Minus"), {}, Panel)
				.TestSays(*this, TEXT("Spelled right, beside one that does nothing"), Words, ESays::Nothing);
			MakeMenu().Place(Button, TEXT("Use")).TestSays(*this, TEXT("With no button in the question"), Words, ESays::Nothing);
			MakeMenu().Place(Button, TEXT("Minus"), {}, Panel).Hear(TEXT("Minus")).TestSays(*this, TEXT("With one that a graph hears"), Words, ESays::Nothing);
			const TStrongObjectPtr<UClass> Minus(FBlueprint(Button).Use(TEXT("BP_OnClicked")).MakeClass());
			MakeMenu().Place(Minus.Get(), TEXT("Minus"), {}, Panel).TestSays(*this, TEXT("With one that does its work itself"), Words, ESays::Nothing);
			MakeMenu(UModularUITestContextMenu::StaticClass()).Place(Button, TEXT("MinusButton"), {}, Panel)
				.TestSays(*this, TEXT("With one that a game's own class has as a part"), Words, ESays::Nothing);
		});

		It("warns of a question that nobody can say yes to, or read", [this]()
		{
			const TCHAR* NoYes = TEXT("a question for a plain yes or no has no yes");
			const TCHAR* NoWords = TEXT("never reads what the question is");
			UClass* Prompt = UModularPromptWidget::StaticClass();
			UClass* Button = UModularButton::StaticClass();
			const auto MakeWithAnswers = [Prompt]()
			{
				return FBlueprint(Prompt, { { TEXT("AnswerButtonClass"), UModularUITestButton::StaticClass()->GetPathName() } }).Place(UVerticalBox::StaticClass(), TEXT("AnswerPanel"));
			};
			FBlueprint(Prompt).TestSays(*this, TEXT("Empty"), NoYes, ESays::Warning);
			FBlueprint(Prompt).TestSays(*this, TEXT("Empty"), NoWords, ESays::Warning);
			FBlueprint(Prompt).Place(Button, TEXT("ConfirmButton")).TestSays(*this, TEXT("With ConfirmButton"), NoYes, ESays::Nothing);
			MakeWithAnswers().TestSays(*this, TEXT("With nothing but answers of its own"), NoYes, ESays::Nothing);
			MakeWithAnswers().Place(Button, TEXT("ConfirmButon")).TestSays(*this, TEXT("With answers of its own, and a misspelled yes"), NoYes, ESays::Warning);
			MakeWithAnswers().Place(Button, TEXT("Minus")).Hear(TEXT("Minus")).TestSays(*this, TEXT("With answers of its own, and a button that a graph hears"), NoYes, ESays::Nothing);
			MakeWithAnswers().Place(Button, TEXT("CancelButton")).TestSays(*this, TEXT("With answers of its own, and a no"), NoYes, ESays::Warning);
			FBlueprint(Prompt).Call(Prompt, TEXT("Confirm")).TestSays(*this, TEXT("With a graph that says it"), NoYes, ESays::Nothing);
			FBlueprint(Prompt).Place(UTextBlock::StaticClass(), TEXT("PromptText")).TestSays(*this, TEXT("With PromptText"), NoWords, ESays::Nothing);
			FBlueprint(Prompt).Use(TEXT("OnRequestChanged")).TestSays(*this, TEXT("With a graph that shows it"), NoWords, ESays::Nothing);
		});

		It("warns of tabs that don't show", [this]()
		{
			const TCHAR* NoClass = TEXT("has Tabs but no Tab Button Class");
			const TCHAR* SameId = TEXT("more than one tab with the Tab Id Items");
			UClass* TabList = UModularTabListWidget::StaticClass();
			const TPair<const TCHAR*, FString> Tabs(TEXT("Tabs"), TEXT("((TabId=\"Items\"),(TabId=\"Map\"),())"));
			const TPair<const TCHAR*, FString> Class(TEXT("TabButtonClass"), UModularUITestTab::StaticClass()->GetPathName());
			FBlueprint(TabList, { Tabs, Class }).TestSays(*this, TEXT("Right"), NoClass, ESays::Nothing);
			FBlueprint(TabList, { Tabs, Class }).TestSays(*this, TEXT("Right"), SameId, ESays::Nothing);
			FBlueprint(TabList, { Tabs }).TestSays(*this, TEXT("Without a class"), NoClass, ESays::Warning);
			FBlueprint(TabList).TestSays(*this, TEXT("Without a class, and without tabs yet"), NoClass, ESays::Nothing);
			FBlueprint(TabList, { { TEXT("Tabs"), TEXT("((TabId=\"Items\"),(TabId=\"Map\"),(TabId=\"Items\"))") }, Class }).TestSays(*this, TEXT("Two of one name"), SameId, ESays::Warning);
		});

		It("warns of a footer without buttons, by its name in the designer", [this]()
		{
			const TCHAR* Words = TEXT("Footer has no Action Button Class");
			UClass* Menu = UModularActivatableWidget::StaticClass();
			UClass* Footer = UModularBoundActionBar::StaticClass();
			FBlueprint(Menu).Place(Footer, TEXT("Footer")).TestSays(*this, TEXT("Without a class"), Words, ESays::Warning);
			FBlueprint(Menu).Place(Footer, TEXT("Footer"), { { TEXT("ActionButtonClass"), TEXT("/Script/CommonUI.CommonBoundActionButton") } })
				.TestSays(*this, TEXT("With one"), Words, ESays::Nothing);
		});

		It("warns of a list of keys without rows", [this]()
		{
			const TCHAR* Words = TEXT("has no Row Class");
			UClass* List = UModularKeyBindingList::StaticClass();
			FBlueprint(List).TestSays(*this, TEXT("Without a class"), Words, ESays::Warning);
			FBlueprint(List, { { TEXT("RowClass"), UModularKeyBindingRow::StaticClass()->GetPathName() } }).TestSays(*this, TEXT("With one"), Words, ESays::Nothing);
		});
	});

	Describe("The log", [this]()
	{
		It("names a world marker that has no widget to show, once", [this]()
		{
			FModularUITestPlayer Player(*this);
			UModularWorldMarkerManagerComponent* Markers = NewObject<UModularWorldMarkerManagerComponent>(Player.Controller);
			Markers->AddMarker(NewObject<UModularWorldMarker>(Markers));

			const TStrongObjectPtr<UCommonUserWidget> HUD(CreateWidget<UCommonUserWidget>(Player.Controller, UCommonUserWidget::StaticClass()));
			HUD->WidgetTree->RootWidget = HUD->WidgetTree->ConstructWidget<UModularWorldMarkerLayer>();
			FModularUITestScreen Screen(HUD->TakeWidget());
			AddExpectedMessagePlain(TEXT("has no Widget Class, so it doesn't show"), ELogVerbosity::Warning, EAutomationExpectedMessageFlags::Contains, 1);
			for (int32 Frame = 0; Frame < 2; ++Frame)
			{
				// The layer updates with a timer, and Slate finds out which timers are due once a frame.
				FSlateApplication::Get().Tick(ESlateTickType::Widgets);
				Screen.Draw(0.1f);
			}
		});
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
