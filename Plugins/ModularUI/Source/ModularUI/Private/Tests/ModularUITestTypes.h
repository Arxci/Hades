#pragma once

#include "CoreMinimal.h"

#include "Animation/WidgetAnimation.h"
#include "Blueprint/WidgetTree.h"
#include "CommonInputBaseTypes.h"
#include "CommonUITypes.h"
#include "Components/HorizontalBox.h"
#include "Components/Image.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/Spacer.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Engine/DataTable.h"
#include "InputAction.h"
#include "InputCoreTypes.h"
#include "MovieScene.h"
#include "UObject/UnrealType.h"

#include "Messages/ModularMessageFeed.h"
#include "Messages/ModularMessageKeyWidget.h"
#include "ModularActivatableWidget.h"
#include "Widgets/ModularButton.h"
#include "Widgets/ModularInputKeyWidget.h"
#include "Widgets/ModularPageSwitcher.h"
#include "Widgets/ModularPromptWidget.h"
#include "Widgets/ModularTabButton.h"
#include "Widgets/ModularTabListWidget.h"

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
		// Common UI only listens for clicks on a button with something in it.
		WidgetTree->RootWidget = WidgetTree->ConstructWidget<USpacer>();
		Super::NativeOnInitialized();
	}

	virtual void NativeOnClicked() override
	{
		++Clicks;
		Super::NativeOnClicked();
	}
};


/** A tab, with nothing in it. */
UCLASS(NotBlueprintable, HideDropdown)
class UModularUITestTab : public UModularTabButton
{
	GENERATED_BODY()
};


/** A list of two tabs. */
UCLASS(NotBlueprintable, HideDropdown)
class UModularUITestTabList : public UModularTabListWidget
{
	GENERATED_BODY()

public:
	UModularUITestTabList(const FObjectInitializer& ObjectInitializer) : Super(ObjectInitializer)
	{
		Tabs.SetNum(2);
		TabButtonClass = UModularUITestTab::StaticClass();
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

	/** The line it shows. */
	FString GetDescription() const { return DescriptionText->GetText().ToString(); }

	/** Puts each of its buttons on a page of its own, with tabs to change between them. The first page is open. */
	UModularTabListWidget& AddTabs()
	{
		UPanelWidget& Entries = *First->GetParent();
		Entries.AddChild(&GetPages());
		Pages->AddChild(First);
		Pages->AddChild(Second);
		UModularUITestTabList* TabList = WidgetTree->ConstructWidget<UModularUITestTabList>();
		Entries.AddChild(TabList);
		TabList->SetLinkedSwitcher(Pages);
		return *TabList;
	}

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

	UModularPageSwitcher& GetPages()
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

	UPROPERTY(Transient)
	TObjectPtr<UModularPageSwitcher> Pages;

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


/** A question with its two answers. */
UCLASS(NotBlueprintable, HideDropdown)
class UModularUITestPrompt : public UModularPromptWidget
{
	GENERATED_BODY()

protected:
	virtual void NativeOnInitialized() override
	{
		UHorizontalBox* Answers = WidgetTree->ConstructWidget<UHorizontalBox>();
		WidgetTree->RootWidget = Answers;
		ConfirmButton = WidgetTree->ConstructWidget<UModularUITestButton>();
		CancelButton = WidgetTree->ConstructWidget<UModularUITestButton>();
		Answers->AddChild(ConfirmButton);
		Answers->AddChild(CancelButton);
		Super::NativeOnInitialized();
	}
};


/** Hears the answers to a question, as a Blueprint that asks it does. */
UCLASS(NotBlueprintable, HideDropdown)
class UModularUITestAsker : public UObject
{
	GENERATED_BODY()

public:
	UFUNCTION()
	void HearAnswer(bool bConfirmed, int32 Count) { Events.Add(bConfirmed ? TEXT("Yes") : TEXT("No")); }

	FModularUITestEvents Events;
};

#endif // WITH_TESTS
