#pragma once

#include "CoreMinimal.h"

#include "Containers/Ticker.h"
#include "Engine/StreamableManager.h"
#include "GameplayTagContainer.h"
#include "InputCoreTypes.h"

#include "ModularUITransition.h"

#include "ModularMessageTypes.generated.h"

class UImage;
class UInputAction;
class UModularMessageKeyBar;
class UModularWipeBox;
class UTextBlock;
class UTexture2D;
class UUserWidget;
class UWidget;
class UWidgetAnimation;


/** A key a message shows, and what it does, such as the key that reloads, and "Reload". */
USTRUCT(BlueprintType)
struct MODULARUI_API FModularMessageKey
{
	GENERATED_BODY()

	/**
	 * The Enhanced Input action whose key shows: the key the player has bound to it, for the device in use. An action with a key for each
	 * way it goes, such as one that moves the player on W, A, S and D, shows them all.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Message")
	TObjectPtr<const UInputAction> InputAction;

	/** What the key does, such as "Reload". Empty joins the key to the next one with a plus sign, for keys pressed together. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Message")
	FText Words;

	/** Whether it's the same key with the same words. */
	bool IsSameAs(const FModularMessageKey& Other) const;
};


/**
 * Something to tell the player, sent to a channel: the feeds showing that channel show it, each in its own way, such as pickups stacking up
 * at the side, or an objective across the top of the screen. Anything can send one with the Modular Message Subsystem, without knowing what
 * shows it.
 */
USTRUCT(BlueprintType)
struct MODULARUI_API FModularMessage
{
	GENERATED_BODY()

	/** Which feeds show it: those whose Channels list this tag, or a parent of it, such as UI.Message.Pickup. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Message", meta = (Categories = "UI.Message"))
	FGameplayTag Channel;

	/**
	 * Tells the message apart, so it can be changed or hidden later, such as what the player is looking at, and so a message with the key of
	 * one shown replaces it. None for a one-off.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Message")
	FName Key;

	/** Such as an item's name, or a new objective. Its widget collapses while it's empty. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Message")
	FText Title;

	/** The message itself, such as "It's locked." Its widget collapses while it's empty. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Message", meta = (MultiLine = true))
	FText Body;

	/** Such as the icon of an item picked up. Loaded as it's shown, and collapsed without one. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Message")
	TSoftObjectPtr<UTexture2D> Icon;

	/** A count shown with it, such as how many were picked up. 0 shows none. Repeats a feed merges add theirs up. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Message", meta = (ClampMin = "0"))
	int32 Count = 0;

	/** The keys it shows, in this order, each with what it does, in a Key Bar. Its widget collapses while there's none for the device in use. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Message", meta = (TitleProperty = "Words"))
	TArray<FModularMessageKey> InputKeys;

	/** How long it shows, in seconds, in real time so it counts down while the game is paused. Below 0 uses the feed's; 0 shows it until it's hidden or replaced. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Message")
	float Duration = -1.0f;

	/** Higher comes first in a feed that queues, and stays longest in a full one. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Message")
	int32 Priority = 0;

	/** What kind of message it is within its channel, for entries to look different, such as a tag for warnings. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Message")
	FGameplayTag Style;

	/** Anything else an entry shows, such as an item definition. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Message")
	TObjectPtr<UObject> Payload;

	/** Whether it's the same message as Other, for a feed to merge repeats: the same Key, or without one, the same channel, text, icon and Input Keys. */
	bool IsRepeatOf(const FModularMessage& Other) const;
};


/** The named widgets a message shows in, such as a feed's entry or a feed that shows its one message itself. */
struct MODULARUI_API FModularMessageDisplay
{
	TWeakObjectPtr<UTextBlock> TitleText;
	TWeakObjectPtr<UTextBlock> MessageText;
	TWeakObjectPtr<UTextBlock> CountText;
	TWeakObjectPtr<UModularMessageKeyBar> KeyBar;

	/** What Count Text says. {Count} is the message's count. */
	FText CountFormat = INVTEXT("x{Count}");

	/** Count Text shows nothing for a count of 1, only for 2 and up. */
	bool bHideCountOfOne = false;

	/** Each icon keeps its own shape, as large as fits inside the Image Size Icon Image has in the designer. */
	bool bKeepIconShape = false;

	~FModularMessageDisplay();

	/** Also takes the Image Size it has in the designer, which Keep Icon Shape fits icons inside. */
	void SetIconImage(UImage* InIconImage);

	/** Fills the widgets in, collapsing those the message has nothing for. The icon loads first if it has to, hidden meanwhile. */
	void Show(const FModularMessage& Message);
	void CancelLoad();

private:
	TWeakObjectPtr<UImage> IconImage;
	FVector2D IconBox = FVector2D::ZeroVector;
	TSharedPtr<FStreamableHandle> IconHandle;
};


/**
 * Brings a message's widget in and out: Show Transition, the widget's Show Animation, a wipe of its title and its keys' own animations as it
 * shows, and Hide Transition, or the show reversed, and Hide Animation as it goes. Played from the core ticker, so it plays while the game is
 * paused, unless Play Show is given another.
 */
struct MODULARUI_API FModularMessageMotion
{
	~FModularMessageMotion();

	/**
	 * Owner plays the animations, and Target fades, slides and grows, such as the entry itself. As each message shows, and not again as a
	 * repeat merges into it, Title Wipe, if any, wipes in from nothing after Show Transition's Delay, and Key Bar, if any, plays its keys'
	 * animations once Show Transition is through.
	 */
	void Init(UUserWidget& InOwner, UWidget& InTarget, UWidgetAnimation* InShowAnimation, UWidgetAnimation* InHideAnimation, UModularWipeBox* InTitleWipe = nullptr, UModularMessageKeyBar* InKeyBar = nullptr);

	/** Comes in, moved on by Ticker, such as one that stands still while the message is off the screen. */
	void PlayShow(const FModularUITransition& ShowTransition, FTSTicker& Ticker = FTSTicker::GetCoreTicker());

	/**
	 * Goes, then calls On Hidden. With Hide Reverses Show, the show goes back from wherever it got to; otherwise Hide Transition plays. Always
	 * from the core ticker, so one sent away while it's off the screen has gone by the time it would be seen again. An animation stands still
	 * there, so it's waited for no longer than it takes.
	 */
	void PlayHide(bool bHideReversesShow, const FModularUITransition& HideTransition, TFunction<void()>&& OnHidden);

	/** Stops where it is, without calling back. */
	void Stop();

	bool IsHiding() const { return bHiding; }

private:
	void StartTicker(FTSTicker& Ticker);
	void StopTicker();

	TWeakObjectPtr<UUserWidget> Owner;
	TWeakObjectPtr<UWidgetAnimation> ShowAnimation;
	TWeakObjectPtr<UWidgetAnimation> HideAnimation;
	TWeakObjectPtr<UWidgetAnimation> AwaitedAnimation;
	TWeakObjectPtr<UModularWipeBox> TitleWipe;
	TWeakObjectPtr<UModularMessageKeyBar> KeyBar;
	FModularUITransitionPlayer Player;
	TFunction<void()> AfterHidden;
	FTSTicker::FDelegateHandle TickHandle;

	/** How much longer it waits for Awaited Animation at most. */
	float AwaitedTime = 0.0f;

	bool bHiding = false;
};


namespace ModularUI
{
	/** Size scaled to fit inside Box, keeping its shape: as large as fits, neither side past Box. Box, for a Size with no area. */
	MODULARUI_API FVector2D FitInside(const FVector2D& Size, const FVector2D& Box);

	/** One entry of a message feed that moves its entries itself, in the order its Entry Panel lays them out: the oldest first. */
	struct FMessageListPlace
	{
		/** Its size along the panel, as the panel lays it out. */
		float LayoutSize = 0.0f;
		/** The room it takes as seen, along the panel: less while it's still making room for itself. */
		float ShownSize = 0.0f;
		/** Added to where it's seen, such as to stay where it was as the panel moves. */
		float Carry = 0.0f;
	};

	/**
	 * How far to move each entry along its panel from where the panel lays it out, so they're seen one after another in order, the newest
	 * first or last, each taking its Shown Size. Out Offsets matches Places.
	 */
	MODULARUI_API void GetMessageListOffsets(TConstArrayView<FMessageListPlace> Places, bool bNewestFirst, TArray<float>& OutOffsets);

	/** Keys pressed together were used together when no more than this many seconds lie between them. */
	inline constexpr float PressedTogetherTime = 1.0f;

	/** The keys pressed together with the one at Index, itself included, in their order: each without Words goes with the next. */
	MODULARUI_API TConstArrayView<FModularMessageKey> GetKeysPressedTogether(TConstArrayView<FModularMessageKey> Keys, int32 Index);

	/**
	 * When the player last used these keys, all of them together: the first of the times Get Last Used Time answers for their Input Actions,
	 * if no more than Pressed Together Time lies between those. Below 0 when they haven't.
	 */
	MODULARUI_API float GetTimeUsedTogether(TConstArrayView<FModularMessageKey> Keys, TFunctionRef<float(const UInputAction*)> GetLastUsedTime);

	/** One icon among a message's keys, as a Modular Message Key shows it. */
	struct FMessageKeyIcon
	{
		FKey Key;
		/** Which of the message's Input Keys it's an icon of. */
		int32 Index = 0;
		/** It starts something new after what's before it, so a gap keeps the two apart. */
		bool bGap = false;
		/** What the key does, after the last icon it has. */
		FText Words;
		/** It's pressed together with the next one. */
		bool bPlus = false;

		/** Whether it shows the same but for the Words. */
		bool LooksLike(const FMessageKeyIcon& Other) const { return Key == Other.Key && Index == Other.Index && bGap == Other.bGap && bPlus == Other.bPlus; }
	};

	/**
	 * The icons a message shows for its Input Keys, side by side in their order. Keys To Show has the keys that show for each of them, on the
	 * device in use. Keys pressed together show only when each of them has one, as one alone does nothing.
	 */
	MODULARUI_API TArray<FMessageKeyIcon> ArrangeMessageKeys(TConstArrayView<FModularMessageKey> Keys, TConstArrayView<TArray<FKey>> KeysToShow);
}
