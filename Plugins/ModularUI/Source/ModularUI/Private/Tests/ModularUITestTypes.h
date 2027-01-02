#pragma once

#include "CoreMinimal.h"

#include "Animation/WidgetAnimation.h"
#include "Application/SlateApplicationBase.h"
#include "Blueprint/WidgetTree.h"
#include "CommonInputBaseTypes.h"
#include "CommonTextBlock.h"
#include "CommonUITypes.h"
#include "Components/CanvasPanel.h"
#include "Components/HorizontalBox.h"
#include "Components/Image.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/Slider.h"
#include "Components/Spacer.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Engine/DataTable.h"
#include "Input/Events.h"
#include "InputAction.h"
#include "InputCoreTypes.h"
#include "MovieScene.h"
#include "Styling/CoreStyle.h"
#include "UObject/UnrealType.h"

#if WITH_EDITOR
#include "Editor/WidgetCompilerLog.h"
#endif

#include "Messages/ModularMessageFeed.h"
#include "Messages/ModularMessageKeyWidget.h"
#include "ModularActivatableWidget.h"
#include "ModularUIGameplayTags.h"
#include "Widgets/ModularButton.h"
#include "Widgets/ModularContextMenuWidget.h"
#include "Widgets/ModularInputKeyWidget.h"
#include "Widgets/ModularPageSwitcher.h"
#include "Widgets/ModularPromptWidget.h"
#include "Widgets/ModularTabButton.h"
#include "Widgets/ModularTabListWidget.h"
#include "Widgets/ModularTextBlock.h"

#include "ModularUITestTypes.generated.h"

// Classes that tests need, in place of the Blueprints a project makes. A build without tests has none of them, and the editor never offers them.
#if WITH_TESTS

/** An animation with nothing in it, for tests of whether one plays. */
inline UWidgetAnimation* MakeModularUITestAnimation(UObject& Outer)
{
	UWidgetAnimation* Animation = NewObject<UWidgetAnimation>(&Outer);
	Animation->MovieScene = NewObject<UMovieScene>(Animation);
	return Animation;
}


/** What happened, in the order it did, such as which of a widget's events were called. */
struct FModularUITestEvents
{
	void Add(const FString& Event) { Events.Add(Event); }

	/** What happened since the last time it was asked, such as "OnMessageShown Locked, OnMessageHidden Locked". */
	FString Take()
	{
		const FString Taken = FString::Join(Events, TEXT(", "));
		Events.Reset();
		return Taken;
	}

private:
	TArray<FString> Events;
};


#if WITH_EDITOR
/** Keeps what a widget says as its Blueprint is compiled. */
class FModularUITestCompilerLog : public IWidgetCompilerLog
{
public:
	virtual ~FModularUITestCompilerLog() = default;

	virtual TSubclassOf<UUserWidget> GetContextClass() const override { return UUserWidget::StaticClass(); }

	TArray<FString> Said;

protected:
	virtual void InternalLogMessage(TSharedRef<FTokenizedMessage>& Message) override { Said.Add(Message->ToText().ToString()); }
};
#endif


/** A gray text style of 20, and a black one of 28, as a button has one for each of its states. */
UCLASS(NotBlueprintable, HideDropdown)
class UModularUITestTextStyle : public UCommonTextStyle
{
	GENERATED_BODY()

public:
	UModularUITestTextStyle()
	{
		Font = FCoreStyle::GetDefaultFontStyle(TEXT("Regular"), 20.0f);
		Color = FLinearColor::Gray;
	}
};

UCLASS(NotBlueprintable, HideDropdown)
class UModularUITestLargeTextStyle : public UModularUITestTextStyle
{
	GENERATED_BODY()

public:
	UModularUITestLargeTextStyle()
	{
		Font.Size = 28.0f;
		Color = FLinearColor::Black;
	}
};


/** The looks of a button: its Style, its Highlight Style, and the two it has while it can't be used. */
UCLASS(NotBlueprintable, HideDropdown)
class UModularUITestStyle : public UCommonButtonStyle
{
	GENERATED_BODY()

public:
	UModularUITestStyle()
	{
		NormalTextStyle = UModularUITestTextStyle::StaticClass();
	}
};

UCLASS(NotBlueprintable, HideDropdown)
class UModularUITestHighlightStyle : public UModularUITestStyle
{
	GENERATED_BODY()

public:
	UModularUITestHighlightStyle()
	{
		NormalTextStyle = UModularUITestLargeTextStyle::StaticClass();
	}
};

UCLASS(NotBlueprintable, HideDropdown)
class UModularUITestUnavailableStyle : public UModularUITestStyle
{
	GENERATED_BODY()
};

UCLASS(NotBlueprintable, HideDropdown)
class UModularUITestUnavailableHighlightStyle : public UModularUITestHighlightStyle
{
	GENERATED_BODY()
};


/** A widget with a Modular Text, in the smaller of the two styles. */
UCLASS(NotBlueprintable, HideDropdown)
class UModularUITestText : public UUserWidget
{
	GENERATED_BODY()

public:
	UModularTextBlock& GetText() const { return *Text; }

protected:
	virtual void NativeOnInitialized() override
	{
		Text = WidgetTree->ConstructWidget<UModularTextBlock>();
		Text->SetStyle(UModularUITestTextStyle::StaticClass());
		Text->SetText(INVTEXT("It's locked."));
		WidgetTree->RootWidget = Text;
		Super::NativeOnInitialized();
	}

private:
	UPROPERTY(Transient)
	TObjectPtr<UModularTextBlock> Text;
};


/** A message feed that keeps which of its events were called. */
UCLASS(NotBlueprintable, HideDropdown)
class UModularUITestFeed : public UModularMessageFeed
{
	GENERATED_BODY()

public:
	virtual void ProcessEvent(UFunction* Function, void* Parameters) override
	{
		const FStructProperty* Message = CastField<FStructProperty>(Function->FindPropertyByName(TEXT("Message")));
		if (Message && Message->Struct == FModularMessage::StaticStruct())
		{
			const FBoolProperty* Merged = CastField<FBoolProperty>(Function->FindPropertyByName(TEXT("bMerged")));
			Events.Add(FString::Printf(TEXT("%s %s%s"), *Function->GetName(), *Message->ContainerPtrToValuePtr<FModularMessage>(Parameters)->Key.ToString(),
				Merged && Merged->GetPropertyValue_InContainer(Parameters) ? TEXT(" merged") : TEXT("")));
		}
		Super::ProcessEvent(Function, Parameters);
	}

	/** The events called since the last time it was asked, such as "OnMessageShown Locked, OnMessageHidden Locked". */
	FString TakeEvents() { return Events.Take(); }

private:
	FModularUITestEvents Events;
};


/** A key's icon, without an Image to draw it. */
UCLASS(NotBlueprintable, HideDropdown)
class UModularUITestKeyIcon : public UModularInputKeyWidget
{
	GENERATED_BODY()
};


/** A key of a message that lights up as the player uses it. */
UCLASS(NotBlueprintable, HideDropdown)
class UModularUITestMessageKey : public UModularMessageKeyWidget
{
	GENERATED_BODY()

public:
	/** What it shows, such as "R 'Reload'", or once it's lit up, "R lit 'Reload'". */
	FString Describe() const
	{
		const FString Words = WordsText->GetText().ToString();
		return KeyWidget->GetShownKey().ToString() + (HasPlayed() ? TEXT(" lit") : TEXT("")) + (Words.IsEmpty() ? FString() : FString::Printf(TEXT(" '%s'"), *Words));
	}

protected:
	virtual void NativeOnInitialized() override
	{
		Super::NativeOnInitialized();
		KeyWidget = WidgetTree->ConstructWidget<UModularUITestKeyIcon>();
		WordsText = WidgetTree->ConstructWidget<UTextBlock>();
		PressAnimation = MakeModularUITestAnimation(*this);
		WidgetTree->RootWidget = KeyWidget;
	}
};


/** Icons for the keys of the keyboard and mouse that tests use. */
UCLASS(NotBlueprintable, HideDropdown)
class UModularUITestKeyboardIcons : public UCommonInputBaseControllerData
{
	GENERATED_BODY()

public:
	UModularUITestKeyboardIcons()
	{
		InputType = ECommonInputType::MouseAndKeyboard;
		for (const FKey& Key : { EKeys::W, EKeys::A, EKeys::S, EKeys::D, EKeys::R, EKeys::LeftShift, EKeys::SpaceBar })
		{
			InputBrushDataMap.AddDefaulted_GetRef().Key = Key;
		}
	}
};


/** Icons for the keys of a gamepad that tests use. They're for the one in use, so a test sets Gamepad Name. */
UCLASS(NotBlueprintable, HideDropdown)
class UModularUITestGamepadIcons : public UCommonInputBaseControllerData
{
	GENERATED_BODY()

public:
	UModularUITestGamepadIcons()
	{
		InputType = ECommonInputType::Gamepad;
		for (const FKey& Key : { EKeys::Gamepad_Left2D, EKeys::Gamepad_FaceButton_Left })
		{
			InputBrushDataMap.AddDefaulted_GetRef().Key = Key;
		}
	}
};


/** An action of Common UI's own kind, for a project without Enhanced Input in its menus. */
USTRUCT()
struct FModularUITestActionRow : public FCommonInputActionDataBase
{
	GENERATED_BODY()

	FModularUITestActionRow() = default;

	explicit FModularUITestActionRow(const FKey& Key) { KeyboardInputTypeInfo.SetKey(Key); }
};


/**
 * Common UI's Accept and Back, for tests of menus: the project's own are in its settings, which a test can't count on. Both kinds of each, as
 * the project's settings say too which of them Common UI goes by.
 */
UCLASS(NotBlueprintable, HideDropdown)
class UModularUITestInputData : public UCommonUIInputData
{
	GENERATED_BODY()

public:
	UModularUITestInputData()
	{
		EnhancedInputClickAction = CreateDefaultSubobject<UInputAction>(TEXT("Accept"));
		EnhancedInputBackAction = CreateDefaultSubobject<UInputAction>(TEXT("Back"));

		UDataTable* Rows = CreateDefaultSubobject<UDataTable>(TEXT("Rows"));
		Rows->RowStruct = FModularUITestActionRow::StaticStruct();
		Rows->AddRow(TEXT("Accept"), FModularUITestActionRow(EKeys::Enter));
		Rows->AddRow(TEXT("Back"), FModularUITestActionRow(EKeys::Escape));
		DefaultClickAction.DataTable = Rows;
		DefaultClickAction.RowName = TEXT("Accept");
		DefaultBackAction.DataTable = Rows;
		DefaultBackAction.RowName = TEXT("Back");
	}
};


/** A button that counts its clicks. */
UCLASS(NotBlueprintable, HideDropdown)
class UModularUITestButton : public UModularButton
{
	GENERATED_BODY()

public:
	int32 Clicks = 0;

protected:
	virtual void NativeOnInitialized() override
	{
		// Common UI only listens for clicks on a button with something in it, and only one with a size can be under the mouse.
		USpacer* Filling = WidgetTree->ConstructWidget<USpacer>();
		Filling->SetSize(FVector2D(20.0, 10.0));
		WidgetTree->RootWidget = Filling;
		Super::NativeOnInitialized();
	}

	virtual void NativeOnClicked() override
	{
		++Clicks;
		Super::NativeOnClicked();
	}
};


/** A button with an icon, blue and green while the button is lit, and looks of its own for when it can't be used. */
UCLASS(NotBlueprintable, HideDropdown)
class UModularUITestLockableButton : public UModularButton
{
	GENERATED_BODY()

public:
	UImage& GetIcon() const { return *Icon; }

	/** It has those looks. Say so before it's on the screen. */
	bool bHasUnavailableStyles = true;

protected:
	virtual void NativeOnInitialized() override
	{
		UHorizontalBox* Row = WidgetTree->ConstructWidget<UHorizontalBox>();
		WidgetTree->RootWidget = Row;
		Icon = WidgetTree->ConstructWidget<UImage>();
		Row->AddChild(Icon);
		Label = WidgetTree->ConstructWidget<UModularTextBlock>();
		Row->AddChild(Label);

		IconColor = FLinearColor::Blue;
		LitIconColor = FLinearColor::Green;
		SetStyle(UModularUITestStyle::StaticClass());
		HighlightStyle = UModularUITestHighlightStyle::StaticClass();
		if (bHasUnavailableStyles)
		{
			UnavailableStyle = UModularUITestUnavailableStyle::StaticClass();
			UnavailableHighlightStyle = UModularUITestUnavailableHighlightStyle::StaticClass();
		}
		Super::NativeOnInitialized();
	}
};


/** A row of a settings page: a slider in a widget of its own, which takes no focus itself. */
UCLASS(NotBlueprintable, HideDropdown)
class UModularUITestRow : public UUserWidget
{
	GENERATED_BODY()

public:
	UPROPERTY(Transient)
	TObjectPtr<USlider> Slider;

protected:
	virtual void NativeOnInitialized() override
	{
		Slider = WidgetTree->ConstructWidget<USlider>();
		WidgetTree->RootWidget = Slider;
		Super::NativeOnInitialized();
	}
};


/** A tab, with nothing in it. */
UCLASS(NotBlueprintable, HideDropdown)
class UModularUITestTab : public UModularTabButton
{
	GENERATED_BODY()
};


/** A list of tabs. No key changes them until a test says so. */
UCLASS(NotBlueprintable, HideDropdown)
class UModularUITestTabList : public UModularTabListWidget
{
	GENERATED_BODY()

public:
	UModularUITestTabList(const FObjectInitializer& ObjectInitializer) : Super(ObjectInitializer)
	{
		TabButtonClass = UModularUITestTab::StaticClass();
	}

	void SetTabCount(int32 Count) { Tabs.SetNum(Count); }

	/** The keys for the next tab and the previous one, of Common UI's own kind, which works whatever the project's settings say. */
	void SetTabKeys(const FKey& Next, const FKey& Previous)
	{
		UDataTable* Rows = NewObject<UDataTable>(this);
		Rows->RowStruct = FModularUITestActionRow::StaticStruct();
		Rows->AddRow(TEXT("Next"), FModularUITestActionRow(Next));
		Rows->AddRow(TEXT("Previous"), FModularUITestActionRow(Previous));
		NextTabInputActionData.DataTable = Rows;
		NextTabInputActionData.RowName = TEXT("Next");
		PreviousTabInputActionData.DataTable = Rows;
		PreviousTabInputActionData.RowName = TEXT("Previous");
	}

protected:
	virtual void NativeOnInitialized() override
	{
		TabButtonPanel = WidgetTree->ConstructWidget<UHorizontalBox>();
		WidgetTree->RootWidget = TabButtonPanel;
		Super::NativeOnInitialized();
	}
};


/**
 * A menu with two buttons, and a line saying what the highlighted one does. It starts on the first, takes a tenth of a second to fade in, and
 * as long to fade out again as it closes. It keeps which of the events about its closing were called.
 */
UCLASS(NotBlueprintable, HideDropdown)
class UModularUITestMenu : public UModularActivatableWidget
{
	GENERATED_BODY()

public:
	UModularUITestMenu(const FObjectInitializer& ObjectInitializer) : Super(ObjectInitializer)
	{
		InputConfig = EModularUIInputMode::Menu;
		ConfirmDisplayName = INVTEXT("Select");
		FModularUITransition& Fade = OpenReveal.AddDefaulted_GetRef().Transition;
		Fade.Duration = 0.1f;
		Fade.Easing = EEasingFunc::Linear;
		Fade.bSlide = false;
	}

	/** Who gets input while it's open: the menu alone by default. Say so before it opens. */
	void SetInputMode(EModularUIInputMode Mode) { InputConfig = Mode; }

	/** Whether the game stands still while it's open: not by default. Say so before it opens. */
	void SetPausesGame(bool bPauses) { bPauseGame = bPauses; }

	virtual void ProcessEvent(UFunction* Function, void* Parameters) override
	{
		Super::ProcessEvent(Function, Parameters);
		const FString Name = Function->GetName();
		if (Name == TEXT("BP_GetDesiredFocusTarget"))
		{
			// Where the Blueprint of a menu says that it starts.
			CastFieldChecked<FObjectProperty>(Function->GetReturnProperty())->SetObjectPropertyValue_InContainer(Parameters, First);
		}
		else if (Name == TEXT("OnCloseStarted") || Name == TEXT("BP_OnDeactivated") || Name == TEXT("OnClosed"))
		{
			Events.Add(Name);
			if (Name == TEXT("OnClosed") && DoOnClosed)
			{
				const TFunction<void()> Do = MoveTemp(DoOnClosed);
				DoOnClosed = nullptr;
				Do();
			}
		}
	}

	/** What its Blueprint does on On Closed, the next time only. */
	TFunction<void()> DoOnClosed;

	/** Lays out each menu that's made while it's set, which has its buttons and its line by then. */
	static inline TFunction<void(UModularUITestMenu&)> LayOut;

	/** The line it shows. */
	FString GetDescription() const { return DescriptionText->GetText().ToString(); }

	/** One more button, for a page. */
	UModularUITestButton& MakeButton() { return *WidgetTree->ConstructWidget<UModularUITestButton>(); }

	/** Gives it a page for each list of buttons, and a tab for each page, named as every menu knows them. In Lay Out, as its designer does. */
	UModularUITestTabList& AddTabs(const TArray<TArray<UWidget*>>& Buttons)
	{
		UPanelWidget& Entries = *First->GetParent();
		UModularUITestTabList* Tabs = WidgetTree->ConstructWidget<UModularUITestTabList>();
		Tabs->SetTabCount(Buttons.Num());
		TabList = Tabs;
		Entries.AddChild(TabList);
		Entries.AddChild(&GetPages());
		for (const TArray<UWidget*>& OnPage : Buttons)
		{
			UVerticalBox* Page = WidgetTree->ConstructWidget<UVerticalBox>();
			for (UWidget* Button : OnPage)
			{
				Page->AddChild(Button);
			}
			Pages->AddChild(Page);
		}
		return *Tabs;
	}

	UModularTabListWidget& GetTabs() const { return *TabList; }

	/** Puts a page on it, beside its buttons, which is a widget of its own with two more. The first one added is open. */
	UModularUITestMenu& AddPage()
	{
		UModularUITestMenu* Page = WidgetTree->ConstructWidget<UModularUITestMenu>();
		Page->SetInputMode(EModularUIInputMode::Default);
		GetPages().AddChild(Page);
		if (!Pages->GetParent())
		{
			First->GetParent()->AddChild(Pages);
		}
		return *Page;
	}

	/** Gives it an animation of its own for its close, which takes ten seconds and shows nothing. */
	UWidgetAnimation& AddCloseAnimation()
	{
		CloseAnimation = MakeModularUITestAnimation(*this);
		CloseAnimation->MovieScene->SetPlaybackRange(0, CloseAnimation->MovieScene->GetTickResolution().AsFrameNumber(10.0).Value);
		return *CloseAnimation;
	}

	UCommonAnimatedSwitcher& GetPages()
	{
		if (!Pages)
		{
			Pages = WidgetTree->ConstructWidget<UModularPageSwitcher>();
		}
		return *Pages;
	}

	UPROPERTY(Transient)
	TObjectPtr<UModularUITestButton> First;

	UPROPERTY(Transient)
	TObjectPtr<UModularUITestButton> Second;

	FModularUITestEvents Events;

protected:
	virtual void NativeOnGamepadDisconnected() override { Events.Add(TEXT("NativeOnGamepadDisconnected")); }

	virtual void NativeOnInitialized() override
	{
		// A picture over the whole screen, so a test can tell whether the menu is drawn, and over it the buttons and the line.
		UOverlay* Root = WidgetTree->ConstructWidget<UOverlay>();
		WidgetTree->RootWidget = Root;
		UVerticalBox* Entries = WidgetTree->ConstructWidget<UVerticalBox>();
		for (UWidget* Part : std::initializer_list<UWidget*>{ WidgetTree->ConstructWidget<UImage>(), Entries })
		{
			UOverlaySlot* PartSlot = Root->AddChildToOverlay(Part);
			PartSlot->SetHorizontalAlignment(HAlign_Fill);
			PartSlot->SetVerticalAlignment(VAlign_Fill);
		}
		First = AddButton(*Entries, INVTEXT("Does the first thing."));
		Second = AddButton(*Entries, INVTEXT("Does the second thing."));
		DescriptionText = WidgetTree->ConstructWidget<UTextBlock>();
		Entries->AddChildToVerticalBox(DescriptionText);
		if (LayOut)
		{
			LayOut(*this);
		}

		Super::NativeOnInitialized();
	}

private:
	UModularUITestButton* AddButton(UVerticalBox& Entries, const FText& InDescription)
	{
		UModularUITestButton* Button = WidgetTree->ConstructWidget<UModularUITestButton>();
		Button->SetDescription(InDescription);
		Entries.AddChildToVerticalBox(Button)->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		return Button;
	}
};


/** The buttons a player sees in a panel with a question's answers, in their order. */
inline TArray<UModularUITestButton*> FindModularUITestAnswers(const UPanelWidget& Panel)
{
	TArray<UModularUITestButton*> Shown;
	for (UWidget* Child : Panel.GetAllChildren())
	{
		if (Child->IsVisible())
		{
			Shown.Add(CastChecked<UModularUITestButton>(Child));
		}
	}
	return Shown;
}


/** A question with its two answers, and a place for more. */
UCLASS(NotBlueprintable, HideDropdown)
class UModularUITestPrompt : public UModularPromptWidget
{
	GENERATED_BODY()

public:
	UModularUITestPrompt(const FObjectInitializer& ObjectInitializer) : Super(ObjectInitializer)
	{
		AnswerButtonClass = UModularUITestButton::StaticClass();
	}

	TArray<UModularUITestButton*> GetAnswers() const { return FindModularUITestAnswers(*AnswerPanel); }

	/** Whether it keeps a left-click on one of its answers from it. */
	bool KeepsClickFrom(const UWidget& Answer) const { return KeepsPressFromContent(MakeMouseEvent(Answer, 0.0, EKeys::LeftMouseButton)); }

	/** Presses the left mouse button on one of its answers. Whether it keeps the press from it. */
	bool KeepsPressOn(const UWidget& Answer)
	{
		return NativeOnPreviewMouseButtonDown(GetCachedGeometry(), MakeMouseEvent(Answer, 0.0, EKeys::LeftMouseButton)).IsEventHandled();
	}

	/** Moves the mouse over one of its answers, from left to right. */
	void PointAt(const UWidget& Answer)
	{
		for (const double Right : { -3.0, 3.0 })
		{
			NativeOnMouseMove(GetCachedGeometry(), MakeMouseEvent(Answer, Right, FKey()));
		}
	}

protected:
	virtual void NativeOnInitialized() override
	{
		AnswerPanel = WidgetTree->ConstructWidget<UHorizontalBox>();
		WidgetTree->RootWidget = AnswerPanel;
		ConfirmButton = WidgetTree->ConstructWidget<UModularUITestButton>();
		CancelButton = WidgetTree->ConstructWidget<UModularUITestButton>();
		AnswerPanel->AddChild(ConfirmButton);
		AnswerPanel->AddChild(CancelButton);
		Super::NativeOnInitialized();
	}

	/** The answer under the mouse. Slate only looks for it in real windows. */
	virtual UWidget* FindPointerTarget(const FPointerEvent& MouseEvent) const override
	{
		for (UModularUITestButton* Answer : GetAnswers())
		{
			if (Answer->GetCachedGeometry().IsUnderLocation(MouseEvent.GetScreenSpacePosition()))
			{
				return Answer;
			}
		}
		return nullptr;
	}

private:
	/** An event of the mouse, so many pixels to the right of an answer's middle. */
	static FPointerEvent MakeMouseEvent(const UWidget& Answer, double Right, const FKey& Button)
	{
		// The event only points at the buttons that are down.
		static const TSet<FKey> NoneDown;
		const FVector2D At = FVector2D(Answer.GetCachedGeometry().GetAbsolutePositionAtCoordinates(FVector2D(0.5, 0.5))) + FVector2D(Right, 0.0);
		return FPointerEvent(/*UserIndex*/ 0u, FSlateApplicationBase::CursorPointerIndex, At, At, NoneDown, Button, /*WheelDelta*/ 0.0f, FModifierKeysState());
	}
};


/** A context menu that asks in place of its entries, with two answers and a place for more. It's on a canvas, so it opens beside something. */
UCLASS(NotBlueprintable, HideDropdown)
class UModularUITestContextMenu : public UModularContextMenuWidget
{
	GENERATED_BODY()

public:
	UModularUITestContextMenu(const FObjectInitializer& ObjectInitializer) : Super(ObjectInitializer)
	{
		EntryButtonClass = UModularUITestButton::StaticClass();
		AnswerButtonClass = UModularUITestButton::StaticClass();
		OpenTransition.Duration = 0.0f;
	}

	TArray<UModularUITestButton*> GetAnswers() const { return FindModularUITestAnswers(*AnswerPanel); }

	/** The menu itself, which is as big as what's in it. */
	const UWidget& GetMenu() const { return *MenuPanel; }

	/** It asks in a dialog of its own from now on. */
	void AskInDialog()
	{
		PromptPresentation = EModularPromptPresentation::Dialog;
		PromptClass = UModularUITestPrompt::StaticClass();
		PromptLayer = ModularUIGameplayTags::UI_Layer_Modal;
	}

protected:
	virtual void NativeOnInitialized() override
	{
		UCanvasPanel* Canvas = WidgetTree->ConstructWidget<UCanvasPanel>();
		WidgetTree->RootWidget = Canvas;
		UVerticalBox* Panel = WidgetTree->ConstructWidget<UVerticalBox>();
		Canvas->AddChild(Panel);
		MenuPanel = Panel;
		EntryPanel = WidgetTree->ConstructWidget<UVerticalBox>();
		AnswerPanel = WidgetTree->ConstructWidget<UVerticalBox>();
		PromptPanel = AnswerPanel;
		ConfirmButton = WidgetTree->ConstructWidget<UModularUITestButton>();
		CancelButton = WidgetTree->ConstructWidget<UModularUITestButton>();
		AnswerPanel->AddChild(ConfirmButton);
		AnswerPanel->AddChild(CancelButton);
		Panel->AddChild(EntryPanel);
		Panel->AddChild(AnswerPanel);
		Super::NativeOnInitialized();
	}
};


/** Hears the answers to a question, as a Blueprint that asks it does. */
UCLASS(NotBlueprintable, HideDropdown)
class UModularUITestAsker : public UObject
{
	GENERATED_BODY()

public:
	/** From a dialog. */
	UFUNCTION()
	void HearAnswer(bool bConfirmed, int32 Count, FName Answer) { Events.Add((bConfirmed ? TEXT("Yes ") : TEXT("No ")) + Answer.ToString()); }

	/** From the two pins of the node that asks. */
	UFUNCTION()
	void HearConfirmed(int32 Count, FName Answer) { HearAnswer(true, Count, Answer); }

	UFUNCTION()
	void HearCancelled(int32 Count, FName Answer) { HearAnswer(false, Count, Answer); }

	/** From a context menu, about one of its entries. */
	UFUNCTION()
	void HearEntry(FName EntryId, int32 Count, FName Answer) { Events.Add(EntryId.ToString() + TEXT(" ") + Answer.ToString()); }

	FModularUITestEvents Events;
};

#endif // WITH_TESTS
