#include "Messages/ModularMessageFeed.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "CommonInputSubsystem.h"
#include "CommonInputTypeEnum.h"
#include "Components/SizeBox.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/LocalPlayer.h"
#include "EnhancedInputSubsystems.h"
#include "EnhancedPlayerInput.h"
#include "GameFramework/PlayerController.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "InputModifiers.h"
#include "Misc/AutomationTest.h"
#include "PlayerMappableKeySettings.h"
#include "Tests/AutomationCommon.h"
#include "UObject/StrongObjectPtr.h"
#include "Widgets/SOverlay.h"

#include "Hints/ModularHint.h"
#include "Hints/ModularHintComponent.h"
#include "Messages/ModularMessageKeyBar.h"
#include "Messages/ModularMessageSubsystem.h"
#include "ModularUIGameplayTags.h"
#include "Tests/ModularUITestScreen.h"
#include "Tests/ModularUITestTypes.h"

BEGIN_DEFINE_SPEC(FModularMessageFeedSpec, "ModularUI.MessageFeed", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
	TUniquePtr<FTestWorldWrapper> World;
	TStrongObjectPtr<ULocalPlayer> LocalPlayer;
	APlayerController* Player = nullptr;
	UModularMessageSubsystem* Messages = nullptr;

	TArray<TStrongObjectPtr<UModularMessageFeed>> Feeds;

	/** What the feeds are in, such as a HUD, which can hide with everything in it. */
	TSharedPtr<SOverlay> HUD;
	TUniquePtr<FModularUITestScreen> Screen;

	/** One of the feed's settings, or its widgets, as its Blueprint would give it. */
	template<typename ValueType>
	static ValueType& Get(UModularMessageFeed& Feed, const TCHAR* Name)
	{
		return *FindFProperty<FProperty>(UModularMessageFeed::StaticClass(), Name)->ContainerPtrToValuePtr<ValueType>(&Feed);
	}

	/** A feed for a test to set up. It shows one notice at a time, each coming in and going at once, and its time is that of the frames drawn. */
	UModularUITestFeed& MakeFeed(float DefaultDuration = 3.0f);

	/** Puts the feed on the screen, or takes it off for good, as a HUD does with all its widgets. */
	void Place(UModularMessageFeed& Feed);
	void Remove(UModularMessageFeed& Feed);

	/** Sends a notice that says its key. */
	void Send(FName Key, float Duration);

	/** Draws the screen, so many seconds after the last time, and takes away what has gone by then. */
	void Pass(float Seconds);

	/** Checks something half a second later, without a frame drawn until then. */
	static void CheckLater(const FDoneDelegate& Done, TFunction<void()>&& Check);

	void TestThere(const TCHAR* When, FName Key, bool bThere);

	// The player's keys.
	UInputMappingContext* Mapped = nullptr;
	UInputAction& MakeAction(EInputActionValueType ValueType = EInputActionValueType::Boolean);

	/** Gives the action a key, which the modifiers turn or flip. */
	void Map(UInputAction& Action, const FKey& Key, std::initializer_list<UClass*> Modifiers = {});

	/** Has the player use keys of these actions, all in one frame. */
	void Use(std::initializer_list<const UInputAction*> Actions);

	/** Gives the keys these tests use their icons, or takes those away again. */
	static void SetIcons(bool bThere);

	/** Sends a notice with keys, each with its words. */
	void SendKeys(std::initializer_list<TPair<const UInputAction*, const TCHAR*>> Keys);

	/** The keys the feed shows, such as "R 'Reload'". */
	static FString GetKeys(UModularMessageFeed& Feed);

	// A hint with one key, R, and the feed it shows in.
	UModularHint* Hint = nullptr;
	UModularHintComponent* Hints = nullptr;
	UModularMessageFeed* HintFeed = nullptr;
	void AddHint(const FText& Words);

	/** Lets some time pass for the hint, but none for the message on its way out, which goes at once. */
	void PassForHints(float Seconds);
END_DEFINE_SPEC(FModularMessageFeedSpec)

UModularUITestFeed& FModularMessageFeedSpec::MakeFeed(float DefaultDuration)
{
	UModularUITestFeed* Feed = NewObject<UModularUITestFeed>(World->GetTestWorld());
	Feeds.Emplace(Feed);
	Feed->SetPlayerContext(FLocalPlayerContext(Player));
	Feed->WidgetTree = NewObject<UWidgetTree>(Feed);
	USizeBox* Panel = NewObject<USizeBox>(Feed->WidgetTree);
	Feed->WidgetTree->RootWidget = Panel;
	UModularMessageKeyBar* KeyBar = NewObject<UModularMessageKeyBar>(Feed->WidgetTree);
	*FindFProperty<FProperty>(UModularMessageKeyBar::StaticClass(), TEXT("KeyClass"))->ContainerPtrToValuePtr<TSubclassOf<UModularMessageKeyWidget>>(KeyBar) = UModularUITestMessageKey::StaticClass();
	Panel->AddChild(KeyBar);
	Get<TObjectPtr<UModularMessageKeyBar>>(*Feed, TEXT("KeyBar")) = KeyBar;
	Get<TObjectPtr<UWidget>>(*Feed, TEXT("MessagePanel")) = Panel;
	Get<TObjectPtr<UTextBlock>>(*Feed, TEXT("MessageText")) = NewObject<UTextBlock>(Feed->WidgetTree);

	Get<FGameplayTagContainer>(*Feed, TEXT("Channels")).AddTag(ModularUIGameplayTags::UI_Message_Notice);
	Get<float>(*Feed, TEXT("DefaultDuration")) = DefaultDuration;
	Get<bool>(*Feed, TEXT("bWaitWhileHidden")) = true;
	Get<FModularUITransition>(*Feed, TEXT("ShowTransition")).Duration = 0.0f;
	Get<FModularUITransition>(*Feed, TEXT("HideTransition")).Duration = 0.0f;
	return *Feed;
}

void FModularMessageFeedSpec::Place(UModularMessageFeed& Feed)
{
	Feed.Initialize();
	HUD->AddSlot()
	[
		Feed.TakeWidget()
	];
}

void FModularMessageFeedSpec::Remove(UModularMessageFeed& Feed)
{
	HUD->RemoveSlot(Feed.TakeWidget());
}

void FModularMessageFeedSpec::Send(FName Key, float Duration)
{
	FModularMessage Message;
	Message.Channel = ModularUIGameplayTags::UI_Message_Notice;
	Message.Key = Key;
	Message.Body = FText::FromName(Key);
	Message.Duration = Duration;
	Messages->ShowMessage(Message);
}

void FModularMessageFeedSpec::Pass(float Seconds)
{
	Screen->Draw(Seconds);

	// A message goes on the core ticker, which this gives a frame of no time.
	FTSTicker::GetCoreTicker().Tick(0.0f);
}

void FModularMessageFeedSpec::CheckLater(const FDoneDelegate& Done, TFunction<void()>&& Check)
{
	FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([Done, Check = MoveTemp(Check)](float)
	{
		Check();
		Done.Execute();
		return false;
	}), 0.5f);
}

void FModularMessageFeedSpec::TestThere(const TCHAR* When, FName Key, bool bThere)
{
	TestEqual(FString::Printf(TEXT("%s, whether '%s' is there"), When, *Key.ToString()), Messages->HasMessage(ModularUIGameplayTags::UI_Message_Notice, Key), bThere);
}

UInputAction& FModularMessageFeedSpec::MakeAction(EInputActionValueType ValueType)
{
	UInputAction* Action = NewObject<UInputAction>(Player);
	Action->ValueType = ValueType;

	// One that players can rebind, so it's known which way each of its keys goes.
	UPlayerMappableKeySettings* KeySettings = NewObject<UPlayerMappableKeySettings>(Action);
	KeySettings->Name = Action->GetFName();
	FindFProperty<FObjectProperty>(UInputAction::StaticClass(), TEXT("PlayerMappableKeySettings"))->SetObjectPropertyValue_InContainer(Action, KeySettings);
	return *Action;
}

void FModularMessageFeedSpec::Map(UInputAction& Action, const FKey& Key, std::initializer_list<UClass*> Modifiers)
{
	FEnhancedActionKeyMapping& Mapping = Mapped->MapKey(&Action, Key);
	for (UClass* Modifier : Modifiers)
	{
		Mapping.Modifiers.Add(NewObject<UInputModifier>(Mapped, Modifier));
	}
	FModifyContextOptions Options;
	Options.bForceImmediately = true;
	LocalPlayer->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>()->AddMappingContext(Mapped, 0, Options);
}

void FModularMessageFeedSpec::Use(std::initializer_list<const UInputAction*> Actions)
{
	World->TickTestWorld(0.1f);
	UEnhancedPlayerInput* Input = CastChecked<UEnhancedPlayerInput>(Player->PlayerInput);
	for (const UInputAction* Action : Actions)
	{
		Input->InjectInputForAction(Action, FInputActionValue(true));
	}
	Input->ProcessInputStack({}, 0.1f, /*bGamePaused*/ false);
	World->TickTestWorld(0.1f);
}

void FModularMessageFeedSpec::SetIcons(bool bThere)
{
	for (UClass* Icons : { UModularUITestKeyboardIcons::StaticClass(), UModularUITestGamepadIcons::StaticClass() })
	{
		if (bThere)
		{
			UCommonInputPlatformSettings::Get()->AddControllerDataEntry(Icons);
		}
		else
		{
			UCommonInputPlatformSettings::Get()->RemoveControllerDataEntry(Icons);
		}
	}
}

void FModularMessageFeedSpec::SendKeys(std::initializer_list<TPair<const UInputAction*, const TCHAR*>> Keys)
{
	FModularMessage Message;
	Message.Channel = ModularUIGameplayTags::UI_Message_Notice;
	Message.Key = TEXT("Keys");
	Message.Duration = 0.0f;
	for (const TPair<const UInputAction*, const TCHAR*>& Key : Keys)
	{
		FModularMessageKey& New = Message.InputKeys.AddDefaulted_GetRef();
		New.InputAction = Key.Key;
		New.Words = FText::FromString(Key.Value);
	}
	Messages->ShowMessage(Message);
}

FString FModularMessageFeedSpec::GetKeys(UModularMessageFeed& Feed)
{
	const UModularMessageKeyBar* KeyBar = Get<TObjectPtr<UModularMessageKeyBar>>(Feed, TEXT("KeyBar"));
	const TArray<TObjectPtr<UModularMessageKeyWidget>>& Keys = *FindFProperty<FArrayProperty>(UModularMessageKeyBar::StaticClass(), TEXT("KeyWidgets"))
		->ContainerPtrToValuePtr<TArray<TObjectPtr<UModularMessageKeyWidget>>>(KeyBar);
	return FString::JoinBy(Keys, TEXT(" "), [](const UModularMessageKeyWidget* Key) { return CastChecked<UModularUITestMessageKey>(Key)->Describe(); });
}

void FModularMessageFeedSpec::AddHint(const FText& Words)
{
	HintFeed = &MakeFeed();
	Get<FGameplayTagContainer>(*HintFeed, TEXT("Channels")).AddTag(ModularUIGameplayTags::UI_Message_Hint);
	Place(*HintFeed);

	UInputAction& Action = MakeAction();
	Map(Action, EKeys::R);
	Hint = NewObject<UModularHint>(Player);
	Hint->LongestTime = 0.0f;
	FModularMessageKey& Key = Hint->Keys.AddDefaulted_GetRef();
	Key.InputAction = &Action;
	Key.Words = Words;
	Hints = NewObject<UModularHintComponent>(Player);
	Hints->RegisterComponent();
}

void FModularMessageFeedSpec::PassForHints(float Seconds)
{
	World->TickTestWorld(Seconds);
	FTSTicker::GetCoreTicker().Tick(0.0f);
}

void FModularMessageFeedSpec::Define()
{
	BeforeEach([this]()
	{
		World = MakeUnique<FTestWorldWrapper>();
		if (!TestTrue(TEXT("The test has a world"), World->CreateTestWorld(EWorldType::Game) && World->BeginPlayInTestWorld()))
		{
			return;
		}

		// Through the viewport, the player finds the world, such as to hear that they use another device now.
		UGameViewportClient* Viewport = NewObject<UGameViewportClient>(GEngine);
		Viewport->Init(GEngine->GetWorldContextFromWorldChecked(World->GetTestWorld()), World->GetTestWorld()->GetGameInstance());
		LocalPlayer.Reset(NewObject<ULocalPlayer>(GEngine));
		LocalPlayer->PlayerAdded(Viewport, PLATFORMUSERID_NONE);
		Messages = UModularMessageSubsystem::Get(LocalPlayer.Get());

		// Nothing shows in the viewport, so the controller's tick, which reads input from there, stays off.
		Player = World->GetTestWorld()->SpawnActor<APlayerController>();
		Player->SetActorTickEnabled(false);
		Player->Player = LocalPlayer.Get();
		Player->PlayerInput = NewObject<UEnhancedPlayerInput>(Player);
		LocalPlayer->PlayerController = Player;
		Mapped = NewObject<UInputMappingContext>(Player);

		HUD = SNew(SOverlay);
		Screen = MakeUnique<FModularUITestScreen>(HUD.ToSharedRef());
	});

	AfterEach([this]()
	{
		// The widgets hold on to the world, so they go first.
		Screen.Reset();
		HUD.Reset();
		Feeds.Reset();
		Player->Player = nullptr;
		LocalPlayer->PlayerController = nullptr;
		LocalPlayer->PlayerRemoved();
		LocalPlayer.Reset();
		World->DestroyTestWorld(true);
		World->ForwardErrorMessages(this);
		World.Reset();
	});

	Describe("How long a message shows", [this]()
	{
		It("is until it's hidden with a Duration of 0, whatever the feed's Default Duration is", [this]()
		{
			Place(MakeFeed(3.0f));
			Send(TEXT("Kept"), 0.0f);
			Pass(10.0f);
			Pass(10.0f);
			TestThere(TEXT("After 20 seconds"), TEXT("Kept"), true);

			Messages->HideMessage(ModularUIGameplayTags::UI_Message_Notice, TEXT("Kept"));
			Pass(0.0f);
			TestThere(TEXT("Once it's hidden"), TEXT("Kept"), false);
		});

		It("is the feed's Default Duration with a Duration below 0, and its own otherwise", [this]()
		{
			Place(MakeFeed(3.0f));
			Send(TEXT("Default"), -1.0f);
			Pass(2.5f);
			TestThere(TEXT("Just before 3 seconds are over"), TEXT("Default"), true);
			Pass(0.5f);
			TestThere(TEXT("After 3 seconds"), TEXT("Default"), false);

			Send(TEXT("Own"), 1.0f);
			Pass(0.5f);
			TestThere(TEXT("Just before its own second is over"), TEXT("Own"), true);
			Pass(0.5f);
			TestThere(TEXT("After its own second"), TEXT("Own"), false);
		});

		It("starts over when it's sent again while it shows", [this]()
		{
			UModularMessageFeed& Feed = MakeFeed();
			Place(Feed);
			Messages->ShowText(ModularUIGameplayTags::UI_Message_Notice, INVTEXT("It's locked."), 1.0f);
			Pass(0.75f);
			Messages->ShowText(ModularUIGameplayTags::UI_Message_Notice, INVTEXT("It's locked."), 1.0f);
			TestEqual(TEXT("How many show"), Feed.GetNumShown(), 1);
			Pass(0.75f);
			TestEqual(TEXT("How many show one and a half seconds after the first"), Feed.GetNumShown(), 1);
			Pass(0.25f);
			TestEqual(TEXT("How many show one second after the second"), Feed.GetNumShown(), 0);
		});

		It("is longer by the player's Message Time, but for one that stays until it's hidden", [this]()
		{
			Place(MakeFeed(2.0f));
			Messages->SetMessageTime(3.0f);
			Send(TEXT("Default"), -1.0f);
			Pass(5.5f);
			TestThere(TEXT("Just before three times 2 seconds are over"), TEXT("Default"), true);
			Pass(0.5f);
			TestThere(TEXT("After three times 2 seconds"), TEXT("Default"), false);

			Send(TEXT("Kept"), 0.0f);
			Pass(100.0f);
			TestThere(TEXT("After 100 seconds"), TEXT("Kept"), true);
		});

		It("is never without end because of a Message Time of 0", [this]()
		{
			Place(MakeFeed());
			Messages->SetMessageTime(0.0f);
			Send(TEXT("Own"), 1.0f);
			Pass(1.0f);
			TestThere(TEXT("After a second"), TEXT("Own"), false);
		});
	});

	Describe("A feed made after a message was sent", [this]()
	{
		It("shows it if it stays until it's hidden there, and not if it has a time", [this]()
		{
			AddExpectedMessagePlain(TEXT("Something was sent to UI.Message.Notice, and no feed shows it now"), ELogVerbosity::Warning, EAutomationExpectedMessageFlags::Contains, 1);
			Send(TEXT("Kept"), 0.0f);
			Send(TEXT("Default"), -1.0f);
			Send(TEXT("Own"), 5.0f);

			UModularMessageFeed& Endless = MakeFeed(0.0f);
			Place(Endless);
			TestThere(TEXT("In a feed with a Default Duration of 0"), TEXT("Kept"), true);
			TestThere(TEXT("In a feed with a Default Duration of 0"), TEXT("Default"), true);
			TestThere(TEXT("In a feed with a Default Duration of 0"), TEXT("Own"), false);
			Remove(Endless);

			Place(MakeFeed(3.0f));
			TestThere(TEXT("In a feed with a Default Duration of 3"), TEXT("Kept"), true);
			TestThere(TEXT("In a feed with a Default Duration of 3"), TEXT("Default"), false);
		});

		It("shows what stays because its feed said so, such as in a HUD made again", [this]()
		{
			UModularMessageFeed& First = MakeFeed(0.0f);
			Place(First);
			Send(TEXT("Default"), -1.0f);
			Pass(10.0f);
			Remove(First);
			TestThere(TEXT("Without a feed"), TEXT("Default"), false);

			Place(MakeFeed(0.0f));
			TestThere(TEXT("In the next one"), TEXT("Default"), true);
		});

		It("doesn't show one that has gone", [this]()
		{
			UModularMessageFeed& First = MakeFeed(1.0f);
			Place(First);
			Send(TEXT("Hidden"), 0.0f);
			Messages->HideMessage(ModularUIGameplayTags::UI_Message_Notice, TEXT("Hidden"));
			Send(TEXT("Default"), -1.0f);
			Pass(1.0f);
			Remove(First);

			UModularMessageFeed& Second = MakeFeed(0.0f);
			Place(Second);
			TestEqual(TEXT("How many show in the next one"), Second.GetNumShown(), 0);
		});
	});

	It("isn't needed to send a message, and the log warns once for each channel without one", [this]()
	{
		AddExpectedMessagePlain(TEXT("Something was sent to UI.Message.Notice, and no feed shows it now"), ELogVerbosity::Warning, EAutomationExpectedMessageFlags::Contains, 1);
		AddExpectedMessagePlain(TEXT("Something was sent to UI.Message.Pickup, and no feed shows it now"), ELogVerbosity::Warning, EAutomationExpectedMessageFlags::Contains, 1);
		Messages->ShowText(ModularUIGameplayTags::UI_Message_Notice, INVTEXT("It's locked."));
		Messages->ShowText(ModularUIGameplayTags::UI_Message_Notice, INVTEXT("It's locked."));
		Messages->ShowText(ModularUIGameplayTags::UI_Message_Pickup, INVTEXT("Rope"));
	});

	It("has a message while it shows, goes, waits for its turn, or is to come back", [this]()
	{
		UModularMessageFeed& Feed = MakeFeed();
		Place(Feed);
		Send(TEXT("Kept"), 0.0f);
		Send(TEXT("Newer"), 1.0f);
		TestThere(TEXT("Showing"), TEXT("Newer"), true);
		TestThere(TEXT("With a newer one in its place"), TEXT("Kept"), true);
		TestThere(TEXT("Never sent"), TEXT("Other"), false);
		TestFalse(TEXT("On another channel, it's there"), Messages->HasMessage(ModularUIGameplayTags::UI_Message_Pickup, TEXT("Kept")));
		Pass(1.0f);
		TestThere(TEXT("With its time up"), TEXT("Newer"), false);
		TestThere(TEXT("Back again"), TEXT("Kept"), true);
		TestEqual(TEXT("How many show"), Feed.GetNumShown(), 1);

		Messages->HideMessage(ModularUIGameplayTags::UI_Message_Notice, TEXT("Kept"));
		TestThere(TEXT("On its way out"), TEXT("Kept"), true);
		Pass(0.0f);
		TestThere(TEXT("Gone"), TEXT("Kept"), false);

		Get<EModularMessageFeedMode>(Feed, TEXT("Mode")) = EModularMessageFeedMode::Queue;
		Send(TEXT("First"), 1.0f);
		Send(TEXT("Second"), 1.0f);
		TestThere(TEXT("Waiting"), TEXT("Second"), true);

		Messages->ShowText(ModularUIGameplayTags::UI_Message_Notice, INVTEXT("It's locked."));
		TestThere(TEXT("One without a key"), NAME_None, false);
	});

	It("gets no hint without a key for the device in use, and the log says so once for each device", [this]()
	{
		AddExpectedMessagePlain(TEXT("Swim doesn't show with the keyboard and mouse: IA_Swim has no key there"), ELogVerbosity::Warning, EAutomationExpectedMessageFlags::Contains, 1);
		AddExpectedMessagePlain(TEXT("Swim doesn't show with a gamepad: IA_Swim has no key there"), ELogVerbosity::Warning, EAutomationExpectedMessageFlags::Contains, 1);
		UModularMessageFeed& Feed = MakeFeed();
		Get<FGameplayTagContainer>(Feed, TEXT("Channels")).AddTag(ModularUIGameplayTags::UI_Message_Hint);
		Place(Feed);

		Hint = NewObject<UModularHint>(Player, TEXT("Swim"));
		Hint->Keys.AddDefaulted_GetRef().InputAction = NewObject<UInputAction>(Player, TEXT("IA_Swim"));
		Hints = NewObject<UModularHintComponent>(Player);
		Hints->RegisterComponent();
		for (const ECommonInputType Device : { ECommonInputType::MouseAndKeyboard, ECommonInputType::Gamepad })
		{
			UCommonInputSubsystem::Get(LocalPlayer.Get())->SetCurrentInputType(Device);
			for (int32 Times = 0; Times < 2; ++Times)
			{
				Hints->ShowHint(*Hint);
				PassForHints(0.1f);
			}
			TestEqual(TEXT("How many show"), Feed.GetNumShown(), 0);
		}
	});

	Describe("With keys that have icons", [this]()
	{
		BeforeEach([this]()
		{
			UCommonInputSubsystem* CommonInput = UCommonInputSubsystem::Get(LocalPlayer.Get());
			GetMutableDefault<UModularUITestGamepadIcons>()->GamepadName = CommonInput->GetCurrentGamepadName();
			CommonInput->SetCurrentInputType(ECommonInputType::MouseAndKeyboard);
			SetIcons(true);
		});

		AfterEach([this]()
		{
			SetIcons(false);
		});

		It("a message shows the player's own, for the device in use, and follows as that changes", [this]()
		{
			UInputAction& Move = MakeAction(EInputActionValueType::Axis2D);
			UClass* Turn = UInputModifierSwizzleAxis::StaticClass();
			UClass* Flip = UInputModifierNegate::StaticClass();
			Map(Move, EKeys::S, { Turn, Flip });
			Map(Move, EKeys::W, { Turn });
			Map(Move, EKeys::D);
			Map(Move, EKeys::A, { Flip });
			Map(Move, EKeys::Gamepad_Left2D);
			UInputAction& Reload = MakeAction();
			Map(Reload, EKeys::Gamepad_FaceButton_Left);
			Map(Reload, EKeys::R);

			UModularMessageFeed& Feed = MakeFeed();
			Place(Feed);
			SendKeys({ { &Move, TEXT("Move") }, { &Reload, TEXT("Reload") } });
			TestEqual(TEXT("With the keyboard"), GetKeys(Feed), TEXT("W A S D 'Move' R 'Reload'"));
			UCommonInputSubsystem::Get(LocalPlayer.Get())->SetCurrentInputType(ECommonInputType::Gamepad);
			TestEqual(TEXT("With a gamepad"), GetKeys(Feed), TEXT("Gamepad_Left2D 'Move' Gamepad_FaceButton_Left 'Reload'"));
		});

		It("one lights up for what the player does while it shows, and not for what they did before", [this]()
		{
			UInputAction& Reload = MakeAction();
			Map(Reload, EKeys::R);
			UModularMessageFeed& Feed = MakeFeed();
			Place(Feed);
			SendKeys({ { &Reload, TEXT("Reload") } });
			Pass(0.1f);
			HUD->SetVisibility(EVisibility::Collapsed);
			Messages->HideMessage(ModularUIGameplayTags::UI_Message_Notice, TEXT("Keys"));
			Pass(0.1f);
			Use({ &Reload });
			SendKeys({ { &Reload, TEXT("Reload") } });
			HUD->SetVisibility(EVisibility::Visible);
			Pass(0.1f);
			Pass(0.1f);
			TestEqual(TEXT("Shown again after the player used it"), GetKeys(Feed), TEXT("R 'Reload'"));

			Use({ &Reload });
			Pass(0.1f);
			TestEqual(TEXT("Used while it shows"), GetKeys(Feed), TEXT("R lit 'Reload'"));
		});

		It("those pressed together light up together", [this]()
		{
			UInputAction& Sprint = MakeAction();
			Map(Sprint, EKeys::LeftShift);
			UInputAction& Jump = MakeAction();
			Map(Jump, EKeys::SpaceBar);
			UModularMessageFeed& Feed = MakeFeed();
			Place(Feed);
			SendKeys({ { &Sprint, TEXT("") }, { &Jump, TEXT("Dodge") } });
			Pass(0.1f);
			Use({ &Sprint });
			Pass(0.1f);
			TestEqual(TEXT("With one of them used"), GetKeys(Feed), TEXT("LeftShift SpaceBar 'Dodge'"));
			Use({ &Sprint, &Jump });
			Pass(0.1f);
			TestEqual(TEXT("With both used"), GetKeys(Feed), TEXT("LeftShift lit SpaceBar lit 'Dodge'"));
		});

		It("a hint fills the gaps in its words, and follows as those change", [this]()
		{
			AddHint(INVTEXT("Use {Item}"));
			Hints->SetHintText(*Hint, TEXT("Item"), INVTEXT("Herb"));
			Hints->ShowHint(*Hint);
			PassForHints(0.1f);
			TestEqual(TEXT("At first"), GetKeys(*HintFeed), TEXT("R 'Use Herb'"));
			Hints->SetHintText(*Hint, TEXT("Item"), INVTEXT("Medkit"));
			TestEqual(TEXT("With another item"), GetKeys(*HintFeed), TEXT("R 'Use Medkit'"));
		});

		It("a hint goes when it's hidden, and with hints turned off, and none comes back from then", [this]()
		{
			AddHint(INVTEXT("Reload"));
			Hints->ShowHint(*Hint);
			PassForHints(0.1f);
			TestEqual(TEXT("How many show"), HintFeed->GetNumShown(), 1);
			Hints->HideHint(*Hint);
			PassForHints(0.1f);
			TestEqual(TEXT("How many show once it's hidden"), HintFeed->GetNumShown(), 0);

			Hints->ShowHint(*Hint);
			PassForHints(0.1f);
			TestEqual(TEXT("How many show asked for again"), HintFeed->GetNumShown(), 1);
			Hints->SetHintsShown(false);
			PassForHints(0.1f);
			TestEqual(TEXT("How many show with hints off"), HintFeed->GetNumShown(), 0);
			Hints->ShowHint(*Hint);
			PassForHints(0.1f);
			Hints->SetHintsShown(true);
			PassForHints(0.1f);
			TestEqual(TEXT("How many show with hints on again, asked for while they were off"), HintFeed->GetNumShown(), 0);
		});

		It("a hint stays for a moment once the player has used its key, then goes", [this]()
		{
			AddHint(INVTEXT("Reload"));
			Hints->ShowHint(*Hint);
			PassForHints(0.1f);
			Use({ Hint->Keys[0].InputAction });
			PassForHints(0.2f);
			TestEqual(TEXT("How many show 0.2 seconds later"), HintFeed->GetNumShown(), 1);
			PassForHints(0.2f);
			TestEqual(TEXT("How many show 0.4 seconds later"), HintFeed->GetNumShown(), 0);
		});
	});

	Describe("Off the screen", [this]()
	{
		It("time stands still for its messages with Wait While Hidden, and a new one waits", [this]()
		{
			Place(MakeFeed());
			Send(TEXT("Before"), 1.0f);
			Pass(0.5f);
			HUD->SetVisibility(EVisibility::Collapsed);
			Pass(60.0f);
			TestThere(TEXT("A minute later"), TEXT("Before"), true);
			HUD->SetVisibility(EVisibility::Visible);
			Pass(0.25f);
			TestThere(TEXT("Back, with a quarter of a second left"), TEXT("Before"), true);
			Pass(0.25f);
			TestThere(TEXT("Back, with its time up"), TEXT("Before"), false);

			HUD->SetVisibility(EVisibility::Collapsed);
			Send(TEXT("Meanwhile"), 1.0f);
			Pass(60.0f);
			HUD->SetVisibility(EVisibility::Visible);
			Pass(0.5f);
			TestThere(TEXT("Sent off the screen, half a second after it's back"), TEXT("Meanwhile"), true);
			Pass(0.5f);
			TestThere(TEXT("Sent off the screen, a second after it's back"), TEXT("Meanwhile"), false);
		});

		It("a message that's hidden goes with Wait While Hidden, too", [this]()
		{
			Place(MakeFeed());
			Send(TEXT("Kept"), 0.0f);
			Pass(1.0f);
			HUD->SetVisibility(EVisibility::Collapsed);
			Messages->HideMessage(ModularUIGameplayTags::UI_Message_Notice, TEXT("Kept"));
			Pass(1.0f);
			TestThere(TEXT("Off the screen"), TEXT("Kept"), false);
		});

		LatentIt("a message that's hidden goes with a Hide Animation, too, which stands still there", [this](const FDoneDelegate& Done)
		{
			UModularMessageFeed& Feed = MakeFeed();
			Get<TObjectPtr<UWidgetAnimation>>(Feed, TEXT("HideAnimation")) = MakeModularUITestAnimation(Feed);
			Place(Feed);
			Send(TEXT("Kept"), 0.0f);
			Messages->HideMessage(ModularUIGameplayTags::UI_Message_Notice, TEXT("Kept"));
			TestThere(TEXT("On its way out"), TEXT("Kept"), true);
			CheckLater(Done, [this]() { TestThere(TEXT("Half a second later"), TEXT("Kept"), false); });
		});

		LatentIt("time runs on for its messages without Wait While Hidden", [this](const FDoneDelegate& Done)
		{
			UModularMessageFeed& Feed = MakeFeed();
			Get<bool>(Feed, TEXT("bWaitWhileHidden")) = false;
			Place(Feed);
			Send(TEXT("Own"), 0.1f);
			CheckLater(Done, [this]() { TestThere(TEXT("Half a second later"), TEXT("Own"), false); });
		});

		It("a message's events wait for it to be seen with Wait While Hidden, such as for a sound", [this]()
		{
			UModularUITestFeed& Feed = MakeFeed();
			Place(Feed);
			HUD->SetVisibility(EVisibility::Collapsed);
			Send(TEXT("Seen"), 0.0f);
			Send(TEXT("Seen"), 0.0f);
			Pass(1.0f);
			TestEqual(TEXT("Off the screen"), Feed.TakeEvents(), TEXT(""));
			HUD->SetVisibility(EVisibility::Visible);
			Pass(1.0f);
			TestEqual(TEXT("On it"), Feed.TakeEvents(), TEXT("OnMessageShown Seen"));

			Send(TEXT("Seen"), 0.0f);
			Pass(1.0f);
			Messages->HideMessage(ModularUIGameplayTags::UI_Message_Notice, TEXT("Seen"));
			Pass(1.0f);
			TestEqual(TEXT("Sent again there, then hidden"), Feed.TakeEvents(), TEXT("OnMessageShown Seen merged, OnMessageHidden Seen"));

			HUD->SetVisibility(EVisibility::Collapsed);
			Send(TEXT("Missed"), 0.0f);
			Messages->HideMessage(ModularUIGameplayTags::UI_Message_Notice, TEXT("Missed"));
			Pass(1.0f);
			HUD->SetVisibility(EVisibility::Visible);
			Pass(1.0f);
			TestEqual(TEXT("One hidden before it was seen"), Feed.TakeEvents(), TEXT(""));
		});

		It("a message's events come at once without Wait While Hidden", [this]()
		{
			UModularUITestFeed& Feed = MakeFeed();
			Get<bool>(Feed, TEXT("bWaitWhileHidden")) = false;
			Place(Feed);
			HUD->SetVisibility(EVisibility::Collapsed);
			Send(TEXT("Own"), 0.0f);
			Messages->HideMessage(ModularUIGameplayTags::UI_Message_Notice, TEXT("Own"));
			TestEqual(TEXT("Off the screen"), Feed.TakeEvents(), TEXT("OnMessageShown Own, OnMessageHidden Own"));
		});
	});
}

#endif // WITH_DEV_AUTOMATION_TESTS
