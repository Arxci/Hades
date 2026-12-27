#include "Messages/ModularMessageSubsystem.h"

#include "Engine/LocalPlayer.h"
#include "GameFramework/PlayerController.h"

#include "Messages/ModularMessageFeed.h"
#include "ModularUI.h"

UModularMessageSubsystem* UModularMessageSubsystem::Get(const ULocalPlayer* LocalPlayer)
{
	return LocalPlayer ? LocalPlayer->GetSubsystem<UModularMessageSubsystem>() : nullptr;
}

UModularMessageSubsystem* UModularMessageSubsystem::GetForPlayer(const APlayerController* PlayerController)
{
	return PlayerController ? Get(PlayerController->GetLocalPlayer()) : nullptr;
}

void UModularMessageSubsystem::ShowMessage(const FModularMessage& Message)
{
	if (!Message.Channel.IsValid())
	{
		UE_LOG(LogModularUI, Warning, TEXT("[Modular UI] A message without a channel can't be shown: \"%s\"."), *Message.Body.ToString());
		return;
	}

	// One that stays until hidden is kept for feeds made later, in place of any with its key. The feeds tell, as one without a Duration of
	// its own stays as long as each says. With no feed yet, it's kept for the one made later to tell.
	const TArray<TWeakObjectPtr<UModularMessageFeed>> Listening = GetFeedsFor(Message.Channel);
	if (!Message.Key.IsNone())
	{
		Lasting.RemoveAll([&Message](const FModularMessage& Kept) { return Kept.Key == Message.Key && Kept.Channel == Message.Channel; });
		const bool bLasts = Listening.IsEmpty()
			? Message.Duration <= 0.0f
			: Listening.ContainsByPredicate([&Message](const TWeakObjectPtr<UModularMessageFeed>& Feed) { return Feed->IsLasting(Message); });
		if (bLasts)
		{
			Lasting.Add(Message);
		}
	}

	if (!HasFeedFor(Message.Channel))
	{
		UE_LOG(LogModularUI, Verbose, TEXT("[Modular UI] No feed shows \"%s%s\"."), *Message.Title.ToString(), *Message.Body.ToString());
	}
	for (const TWeakObjectPtr<UModularMessageFeed>& WeakFeed : Listening)
	{
		if (UModularMessageFeed* Feed = WeakFeed.Get())
		{
			Feed->ReceiveMessage(Message);
		}
	}

	OnMessageShown.Broadcast(Message);
}

void UModularMessageSubsystem::ShowText(FGameplayTag Channel, const FText& Text, float Duration)
{
	FModularMessage Message;
	Message.Channel = Channel;
	Message.Body = Text;
	Message.Duration = Duration;
	ShowMessage(Message);
}

void UModularMessageSubsystem::HideMessage(FGameplayTag Channel, FName Key)
{
	if (Key.IsNone())
	{
		return;
	}

	Lasting.RemoveAll([Channel, Key](const FModularMessage& Kept) { return Kept.Key == Key && Kept.Channel == Channel; });
	for (const TWeakObjectPtr<UModularMessageFeed>& WeakFeed : GetFeedsFor(Channel))
	{
		if (UModularMessageFeed* Feed = WeakFeed.Get())
		{
			Feed->ReceiveHide(Channel, Key);
		}
	}
	OnMessageHidden.Broadcast(Channel, Key);
}

void UModularMessageSubsystem::ClearChannel(FGameplayTag Channel)
{
	Lasting.RemoveAll([Channel](const FModularMessage& Kept) { return Kept.Channel.MatchesTag(Channel); });
	const TArray<TWeakObjectPtr<UModularMessageFeed>> Listening = Feeds;
	for (const TWeakObjectPtr<UModularMessageFeed>& WeakFeed : Listening)
	{
		if (UModularMessageFeed* Feed = WeakFeed.Get())
		{
			Feed->ReceiveClear(Channel);
		}
	}
}

void UModularMessageSubsystem::SetMessageTime(float InMessageTime)
{
	// Never 0, which would turn every message into one that stays until it's hidden.
	MessageTime = FMath::Max(InMessageTime, 0.1f);
}

TArray<TWeakObjectPtr<UModularMessageFeed>> UModularMessageSubsystem::GetFeedsFor(const FGameplayTag& Channel) const
{
	return Feeds.FilterByPredicate([&Channel](const TWeakObjectPtr<UModularMessageFeed>& Feed) { return Feed.IsValid() && Feed->ShowsChannel(Channel); });
}

bool UModularMessageSubsystem::HasFeedFor(const FGameplayTag& Channel)
{
	if (!GetFeedsFor(Channel).IsEmpty())
	{
		return true;
	}

	bool bWarned = false;
	WarnedChannels.Add(Channel, &bWarned);
	UE_CLOG(!bWarned, LogModularUI, Warning, TEXT("[Modular UI] Something was sent to %s, and no feed shows it now. Add the tag to the Channels of a Modular Message Feed, and place that feed in a widget on the screen, such as the HUD. If there is one, the message was sent before it was on the screen. This is logged once for each channel."), *Channel.ToString());
	return false;
}

bool UModularMessageSubsystem::HasMessage(const FGameplayTag& Channel, FName Key) const
{
	return !Key.IsNone() && Feeds.ContainsByPredicate([&Channel, Key](const TWeakObjectPtr<UModularMessageFeed>& Feed) { return Feed.IsValid() && Feed->HasMessage(Channel, Key); });
}

void UModularMessageSubsystem::RegisterFeed(UModularMessageFeed& Feed)
{
	if (Feeds.Contains(&Feed))
	{
		return;
	}
	Feeds.RemoveAll([](const TWeakObjectPtr<UModularMessageFeed>& Registered) { return !Registered.IsValid(); });
	Feeds.Add(&Feed);

	// What's already showing until hidden, such as what the player looks at as the HUD is built. A copy, as the feed's Blueprint can show
	// messages of its own as it shows them.
	const TArray<FModularMessage> Kept = Lasting;
	for (const FModularMessage& Message : Kept)
	{
		if (Feed.ShowsChannel(Message.Channel) && Feed.IsLasting(Message))
		{
			Feed.ReceiveMessage(Message);
		}
	}
}

void UModularMessageSubsystem::UnregisterFeed(UModularMessageFeed& Feed)
{
	Feeds.RemoveAll([&Feed](const TWeakObjectPtr<UModularMessageFeed>& Registered) { return !Registered.IsValid() || Registered.Get() == &Feed; });
}
