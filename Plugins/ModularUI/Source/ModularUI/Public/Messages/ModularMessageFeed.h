#pragma once

#include "CoreMinimal.h"

#include "Blueprint/UserWidget.h"
#include "Blueprint/UserWidgetPool.h"
#include "Containers/Ticker.h"
#include "GameplayTagContainer.h"

#include "Messages/ModularMessageEntryWidget.h"
#include "Messages/ModularMessageTypes.h"
#include "ModularUITransition.h"

#include "ModularMessageFeed.generated.h"

class UImage;
class UModularMessageKeyBar;
class UModularWipeBox;
class UPanelWidget;
class USizeBox;
class UTextBlock;
class UWidgetAnimation;


/** How a feed shows the messages of its channels. */
UENUM(BlueprintType)
enum class EModularMessageFeedMode : uint8
{
	/** Several at once, each going by itself, such as items picked up. Past Max Shown, the oldest goes early. */
	Stack,
	/** One at a time, each once the last one has gone, so none is missed, such as areas the player enters. */
	Queue,
	/** One at a time, a new one taking the place of the one shown at once, such as hints, or what the player is looking at. */
	Replace
};


/**
 * A message a feed shows, or is sending away. A struct the garbage collector sees, so what the message refers to, such as its Payload, is
 * cleared rather than left dangling should it be destroyed while the message shows.
 */
USTRUCT()
struct FModularShownMessage
{
	GENERATED_BODY()

	int32 Id = 0;

	UPROPERTY()
	FModularMessage Message;

	TWeakObjectPtr<UModularMessageEntryWidget> Entry;
	FTSTicker::FDelegateHandle Expiry;

	/** On Message Shown is to be called for it, once the feed is on the screen. */
	FTSTicker::FDelegateHandle Telling;

	/** On Message Shown has been called for it. */
	bool bTold = false;

	bool bHiding = false;
};


/**
 * Where an entry is in a feed that moves its entries itself: the box holding it in Entry Panel, in the order they came, and how it moves.
 * The box stays once its entry has gone, closing up, then goes too.
 */
USTRUCT()
struct FModularMessagePlace
{
	GENERATED_BODY()

	UPROPERTY()
	TObjectPtr<USizeBox> Box;

	/** Seconds since it came in. */
	float Age = 0.0f;

	/** Seconds since its entry went and it began closing up, or below 0 while it holds one. */
	float ClosingTime = -1.0f;

	/** Its size along the panel as it began closing up. */
	float ClosingFrom = 0.0f;

	/** How far it's drawn from where it's laid out, on screen along the panel, easing to none, so it moves to a new place rather than jumping. */
	float ShiftFrom = 0.0f;
	float ShiftTime = 0.0f;
};


/**
 * Shows the messages sent to its channels, such as items picked up stacking up at the side, which key reloads, a new objective across the
 * top of the screen, or what the player is looking at near the bottom. Place one for each way your game shows messages, in the HUD, or in
 * the root layout to show over menus too, and give each its Channels.
 * With an Entry Class, each message is an entry made in Entry Panel. Without one, the feed shows one message at a time in its own named
 * widgets, Title Text, Title Wipe, Message Text, Icon Image, Count Text and Key Bar, inside Message Panel.
 * Messages time out in real time, so they go while the game is paused too, and behind a menu that hides the feed, unless Wait While Hidden
 * is on. One that stays until it's hidden, with a key and no time, such as what the player is looking at, comes back after a newer message
 * took its place and has gone, unless it was hidden meanwhile. With the log category LogModularUI at Verbose, the log says as each message
 * shows and goes, and why it goes.
 */
UCLASS(Abstract, PrioritizeCategories = ("MessageFeed"))
class MODULARUI_API UModularMessageFeed : public UUserWidget
{
	GENERATED_BODY()

public:
	UModularMessageFeed(const FObjectInitializer& ObjectInitializer);

	/** Whether it shows messages of the channel: one of Channels lists it, or a parent of it. Empty Channels shows every channel. */
	bool ShowsChannel(const FGameplayTag& Channel) const;

	// What the Modular Message Subsystem calls.
	void ReceiveMessage(const FModularMessage& Message);
	void ReceiveHide(const FGameplayTag& Channel, FName Key);
	void ReceiveClear(const FGameplayTag& Channel);

	/** Whether the message stays here until it's hidden by its key: it has a key, and shows here with no time. */
	bool IsLasting(const FModularMessage& Message) const;

	/** Whether the message with the key is here: showing, going, waiting for its turn, or to come back once a newer one has gone. */
	bool HasMessage(const FGameplayTag& Channel, FName Key) const;

	/** Hides every message shown, and forgets those waiting. */
	UFUNCTION(BlueprintCallable, Category = "Message Feed")
	void ClearMessages();

	/** How many messages show now, those going included. */
	UFUNCTION(BlueprintPure, Category = "Message Feed")
	int32 GetNumShown() const { return Shown.Num(); }

	//~ Begin UWidget Interface
	virtual void ReleaseSlateResources(bool bReleaseChildren) override;
	//~ End UWidget Interface

protected:
	//~ Begin UUserWidget Interface
	virtual void NativeOnInitialized() override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
#if WITH_EDITOR
	virtual void ValidateCompiledWidgetTree(const UWidgetTree& BlueprintWidgetTree, class IWidgetCompilerLog& CompileLog) const override;
#endif
	//~ End UUserWidget Interface

	/**
	 * A message started showing, or with Merged, a repeat merged into one showing, such as to play a sound. With Wait While Hidden, it's
	 * called once the feed is on the screen, and not at all for a message that goes before that.
	 */
	UFUNCTION(BlueprintImplementableEvent, Category = "Message Feed")
	void OnMessageShown(const FModularMessage& Message, bool bMerged);

	/** A message started to go, one that On Message Shown was called for. */
	UFUNCTION(BlueprintImplementableEvent, Category = "Message Feed")
	void OnMessageHidden(const FModularMessage& Message);

	/** The channels it shows, and their children, such as UI.Message.Pickup. Empty shows every channel. */
	UPROPERTY(EditAnywhere, Category = "Message Feed", meta = (Categories = "UI.Message"))
	FGameplayTagContainer Channels;

	/** Stack shows several at once, Queue one after another, and Replace one at a time, the newest at once. */
	UPROPERTY(EditAnywhere, Category = "Message Feed")
	EModularMessageFeedMode Mode = EModularMessageFeedMode::Replace;

	/**
	 * How long a message shows, in seconds, when it doesn't say: one with a Duration below 0. 0 shows it until it's hidden or replaced. A
	 * message's own Duration, such as 0 for what the player is looking at, always comes first.
	 */
	UPROPERTY(EditAnywhere, Category = "Message Feed", meta = (ClampMin = "0", Units = "s"))
	float DefaultDuration = 3.0f;

	/**
	 * While the feed is off the screen, such as behind a menu that hides the HUD, time stands still for its messages, and a new one comes in
	 * once the feed is back. Off, their time runs on, so one can go without having been seen. One hidden meanwhile is gone either way.
	 */
	UPROPERTY(EditAnywhere, Category = "Message Feed")
	bool bWaitWhileHidden = false;

	/**
	 * A message the same as one showing joins it instead of showing again, such as a second herb picked up: its count adds up, and it shows
	 * for its full time again. A message with the key of one showing always takes its place.
	 */
	UPROPERTY(EditAnywhere, Category = "Message Feed")
	bool bMergeRepeats = true;

	/** The most shown at once. A new one past it sends the oldest of the lowest priority away early. */
	UPROPERTY(EditAnywhere, Category = "Message Feed", meta = (ClampMin = "1", EditCondition = "Mode == EModularMessageFeedMode::Stack", EditConditionHides))
	int32 MaxShown = 4;

	/** The most waiting at once. Past it, the newest of the lowest priority is dropped. */
	UPROPERTY(EditAnywhere, Category = "Message Feed", meta = (ClampMin = "0", EditCondition = "Mode == EModularMessageFeedMode::Queue", EditConditionHides))
	int32 MaxWaiting = 8;

	// Entries
	/** Made in Entry Panel for each message. None shows one message at a time in the feed's own widgets. */
	UPROPERTY(EditAnywhere, Category = "Message Feed|Entries")
	TSubclassOf<UModularMessageEntryWidget> EntryClass;

	/** Holds the entries, such as a Vertical Box, after anything else in it: the newest last, or with Newest First, first. */
	UPROPERTY(BlueprintReadOnly, Category = "Message Feed|Entries", meta = (BindWidgetOptional))
	TObjectPtr<UPanelWidget> EntryPanel;

	/**
	 * The newest entry first in Entry Panel, at its top or left, the others moving along to make room for it. Off, the newest is last. For
	 * an Entry Panel that's a Vertical Box or Horizontal Box; anything else in it stays before the entries.
	 */
	UPROPERTY(EditAnywhere, Category = "Message Feed|Entries")
	bool bNewestFirst = false;

	/**
	 * How long entries take to move, easing out, as one goes and they close up the gap it leaves, or one comes in and pushes them along. 0
	 * moves them at once. For an Entry Panel that's a Vertical Box or Horizontal Box; anything else in it stays before the entries.
	 */
	UPROPERTY(EditAnywhere, Category = "Message Feed|Entries", meta = (ClampMin = "0", Units = "s"))
	float EntryMoveTime = 0.0f;

	// Without an Entry Class
	/** Holds the feed's own message widgets, shown only while a message is, and moved by the transitions. Without it, the whole feed is. */
	UPROPERTY(BlueprintReadOnly, Category = "Message Feed|Single Message", meta = (BindWidgetOptional))
	TObjectPtr<UWidget> MessagePanel;

	UPROPERTY(BlueprintReadOnly, Category = "Message Feed|Single Message", meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> TitleText;

	/** Wipes in from nothing as each message shows, after Show Transition's Delay, and not again as a repeat merges in. Put Title Text in it. */
	UPROPERTY(BlueprintReadOnly, Category = "Message Feed|Single Message", meta = (BindWidgetOptional))
	TObjectPtr<UModularWipeBox> TitleWipe;

	/** The message's Body. */
	UPROPERTY(BlueprintReadOnly, Category = "Message Feed|Single Message", meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> MessageText;

	/** At the Image Size set in the designer, or with Keep Icon Shape, in the icon's own shape inside that size. */
	UPROPERTY(BlueprintReadOnly, Category = "Message Feed|Single Message", meta = (BindWidgetOptional))
	TObjectPtr<UImage> IconImage;

	/** The message's Count, in Count Format. Collapsed for 0, and with Hide Count Of One, for 1. */
	UPROPERTY(BlueprintReadOnly, Category = "Message Feed|Single Message", meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> CountText;

	/** The message's Input Keys, each with what it does. Collapsed while there's none to show. */
	UPROPERTY(BlueprintReadOnly, Category = "Message Feed|Single Message", meta = (BindWidgetOptional))
	TObjectPtr<UModularMessageKeyBar> KeyBar;

	/** What Count Text says. {Count} is the message's count. */
	UPROPERTY(EditAnywhere, Category = "Message Feed|Single Message", meta = (EditCondition = "EntryClass == nullptr", EditConditionHides))
	FText CountFormat = INVTEXT("x{Count}");

	/** Count Text shows nothing for a count of 1, only for 2 and up. */
	UPROPERTY(EditAnywhere, Category = "Message Feed|Single Message", meta = (EditCondition = "EntryClass == nullptr", EditConditionHides))
	bool bHideCountOfOne = false;

	/** Each icon keeps its own shape, as large as fits inside Icon Image's Image Size. Center Icon Image in a box of that size. */
	UPROPERTY(EditAnywhere, Category = "Message Feed|Single Message", meta = (EditCondition = "EntryClass == nullptr", EditConditionHides))
	bool bKeepIconShape = false;

	/** How the message comes in, on Message Panel or the feed. */
	UPROPERTY(EditAnywhere, Category = "Message Feed|Single Message", meta = (EditCondition = "EntryClass == nullptr", EditConditionHides))
	FModularUITransition ShowTransition;

	/** The message goes by playing Show Transition backwards. Off, it plays Hide Transition. */
	UPROPERTY(EditAnywhere, Category = "Message Feed|Single Message", meta = (EditCondition = "EntryClass == nullptr", EditConditionHides))
	bool bHideReversesShow = false;

	/**
	 * How the message goes, on Message Panel or the feed. Shown while Hide Reverses Show is off, which would play Show Transition backwards
	 * instead.
	 */
	UPROPERTY(EditAnywhere, Category = "Message Feed|Single Message", meta = (EditCondition = "EntryClass == nullptr && !bHideReversesShow", EditConditionHides))
	FModularUITransition HideTransition;

	/**
	 * Played from the start as each message shows, whatever its Duration: one that ends with the message faded out takes it off the screen
	 * then, even one that stays until it's hidden. Name an animation ShowAnimation to use one.
	 */
	UPROPERTY(Transient, BlueprintReadOnly, Category = "Message Feed|Single Message", meta = (BindWidgetAnimOptional))
	TObjectPtr<UWidgetAnimation> ShowAnimation;

	/** Played as a message goes, which waits for it. Name an animation HideAnimation to use one. */
	UPROPERTY(Transient, BlueprintReadOnly, Category = "Message Feed|Single Message", meta = (BindWidgetAnimOptional))
	TObjectPtr<UWidgetAnimation> HideAnimation;

private:
	using FShownMessage = FModularShownMessage;

	bool UsesEntries() const;
	UWidget* GetSingleMessageWidget();

	FShownMessage* FindShown(int32 Id);
	FShownMessage* FindRepeat(const FModularMessage& Message);
	int32 CountShowing() const;

	/** How long the message shows here: its own Duration, or Default Duration, times the player's Message Time. 0 until it's hidden. */
	float GetDuration(const FModularMessage& Message) const;

	/** What moves its messages on: with Wait While Hidden, its own ticker, which only runs while the feed is drawn, or else the core one. */
	FTSTicker& GetTicker();

	void Show(const FModularMessage& Message);
	void Merge(FShownMessage& Into, const FModularMessage& Repeat);

	/** Sends the message away, for Why, which the log says. */
	void Hide(int32 Id, const TCHAR* Why);
	void RemoveShown(int32 Id);
	void Wait(const FModularMessage& Message);

	/** Once one has gone: the next waiting in a queue, or else one a newer message took the place of, as there's room. */
	void ShowNextWaiting();
	void StartExpiry(FShownMessage& Message);

	/** Has On Message Shown called: at once, or with Wait While Hidden, as the feed is next drawn. */
	void TellShown(FShownMessage& Message);
	void CallOnMessageShown(int32 Id);

	/** A newer message is taking the place of one showing: one that stays until hidden comes back once there's room again. */
	void Displace(const FShownMessage& Message);

	/** Drops every message shown and waiting at once, without hiding them. Those to come back stay. */
	void Reset();

	// Entries the feed moves itself, with Newest First or an Entry Move Time.
	bool MovesEntries() const;
	bool IsEntryPanelVertical() const;
	float GetAlongPanel(const FVector2D& Size) const;

	/** Puts the entry in a box at the end of Entry Panel. */
	void AddPlace(UModularMessageEntryWidget& Entry);

	/** Once the new entry shows what it says, those already in Entry Panel stay where they're seen, and move to their new places from there. */
	void MakeRoom(UModularMessageEntryWidget& Entry);

	/** Takes the entry out of its box, which closes up. */
	void ClosePlace(UModularMessageEntryWidget& Entry);

	/** Places every entry for this frame, Delta Time on. Run each frame, and at once after a change, with 0. */
	void ArrangePlaces(float DeltaTime);

	/** Learns from where Entry Panel and its entries were last drawn how they move as it changes size, and which way it lays them out. */
	void WatchEntryPanel();

	void RemovePlace(int32 Index);
	void ClearPlaces();
	void StartArranging();
	bool TickArranging(float DeltaTime);

	UPROPERTY(Transient)
	TArray<FModularShownMessage> Shown;

	UPROPERTY(Transient)
	TArray<FModularMessage> Waiting;

	int32 NextId = 0;

	/** With Wait While Hidden: runs in frames that draw the feed. */
	FTSTicker DrawnTicker;

	/** Messages that stay until hidden, which newer ones took the place of, the newest last, to come back once there's room. */
	UPROPERTY(Transient)
	TArray<FModularMessage> Displaced;

	UPROPERTY(Transient)
	FUserWidgetPool EntryPool;

	/** With Newest First or an Entry Move Time: each entry's place in Entry Panel, in the order they came. */
	UPROPERTY(Transient)
	TArray<FModularMessagePlace> Places;

	/** Boxes for places, kept to use again. */
	UPROPERTY(Transient)
	TArray<TObjectPtr<USizeBox>> FreeBoxes;

	FTSTicker::FDelegateHandle ArrangeTicker;

	/**
	 * How far the side of Entry Panel the entries start from moves on screen as the panel grows, for each pixel it grows: 0 while it stays
	 * put, such as the top of a Vertical Box placed at the top, and -1 while the other side does, such as for one placed at the bottom.
	 * Learnt as the panel changes size.
	 */
	float StartShift = 0.0f;

	/** 1 while Entry Panel lays entries out rightward or downward, -1 for a Horizontal Box laying them out leftward, right to left. */
	float LayoutSign = 1.0f;

	// Where Entry Panel was last drawn, on screen: the side the entries start from, its size along it, and its scale.
	double LastPanelStart = 0.0;
	double LastPanelSize = 0.0;
	float LastScale = 0.0f;

	FModularMessageDisplay SingleDisplay;
	FModularMessageMotion SingleMotion;
};
