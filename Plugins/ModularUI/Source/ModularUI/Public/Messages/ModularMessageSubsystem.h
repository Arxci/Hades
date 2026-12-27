#pragma once

#include "CoreMinimal.h"

#include "GameplayTagContainer.h"
#include "Subsystems/LocalPlayerSubsystem.h"

#include "Messages/ModularMessageTypes.h"

#include "ModularMessageSubsystem.generated.h"

class APlayerController;
class UModularMessageFeed;


DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FModularMessageShownSignature, const FModularMessage&, Message);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FModularMessageHiddenSignature, FGameplayTag, Channel, FName, Key);


/**
 * A local player's messages: anything sends one to a channel, such as "It's locked." to UI.Message.Notice or an item picked up to
 * UI.Message.Pickup, and every Modular Message Feed showing that channel shows it, in its own way. Senders never need to know what shows
 * their messages, so one game can show pickups at the side and another across the bottom, with the same code. The log warns when no feed
 * shows a channel.
 * A message with a key and no time, a Duration of 0 or its feed's Default Duration of 0, stays until it's hidden, such as what the player is
 * looking at; one sent again with the same key replaces it. Feeds made after it was sent, such as a HUD built later, still show it. One with
 * a time is only for the feeds on the screen as it's sent.
 */
UCLASS()
class MODULARUI_API UModularMessageSubsystem : public ULocalPlayerSubsystem
{
	GENERATED_BODY()

public:
	static UModularMessageSubsystem* Get(const ULocalPlayer* LocalPlayer);

	/** The subsystem of the local player the player controller belongs to. */
	static UModularMessageSubsystem* GetForPlayer(const APlayerController* PlayerController);

	/** Shows the message in every feed showing its channel. */
	UFUNCTION(BlueprintCallable, Category = "Modular UI|Messages")
	void ShowMessage(const FModularMessage& Message);

	/** Shows a line of text on a channel, such as "It's locked." on UI.Message.Notice. Duration below 0 uses each feed's. */
	UFUNCTION(BlueprintCallable, Category = "Modular UI|Messages", meta = (AutoCreateRefTerm = "Text"))
	void ShowText(UPARAM(meta = (Categories = "UI.Message")) FGameplayTag Channel, const FText& Text, float Duration = -1.0f);

	/** Hides the message with the key on the channel, wherever it shows, and forgets it if it was waiting. */
	UFUNCTION(BlueprintCallable, Category = "Modular UI|Messages")
	void HideMessage(UPARAM(meta = (Categories = "UI.Message")) FGameplayTag Channel, FName Key);

	/** Hides every message on the channel, and its children, and forgets those waiting. */
	UFUNCTION(BlueprintCallable, Category = "Modular UI|Messages")
	void ClearChannel(UPARAM(meta = (Categories = "UI.Message")) FGameplayTag Channel);

	/**
	 * Keeps every message on the screen this many times as long as it's set to show, such as 2 for a player who wants more time to read.
	 * One that stays until it's hidden still does. It counts from the next message on, until the game closes.
	 */
	UFUNCTION(BlueprintCallable, Category = "Modular UI|Messages")
	void SetMessageTime(float InMessageTime);

	UFUNCTION(BlueprintPure, Category = "Modular UI|Messages")
	float GetMessageTime() const { return MessageTime; }

	/** Whether a feed shows the channel. The first time none does, the log warns. */
	bool HasFeedFor(const FGameplayTag& Channel);

	/** Whether a feed has the message with the key: showing, going, waiting for its turn, or to come back once a newer one has gone. */
	bool HasMessage(const FGameplayTag& Channel, FName Key) const;

	/** Feeds register as they're made, to hear the channels they show, and get the messages already showing until hidden. */
	void RegisterFeed(UModularMessageFeed& Feed);
	void UnregisterFeed(UModularMessageFeed& Feed);

	/** A message was sent, whether or not a feed shows it, such as to play a sound for it. */
	UPROPERTY(BlueprintAssignable, Category = "Modular UI|Messages")
	FModularMessageShownSignature OnMessageShown;

	/** Hide Message was called for a key. */
	UPROPERTY(BlueprintAssignable, Category = "Modular UI|Messages")
	FModularMessageHiddenSignature OnMessageHidden;

private:
	/** The feeds showing the channel: a copy, as a feed's Blueprint can show messages of its own, or make feeds, as it shows one. */
	TArray<TWeakObjectPtr<UModularMessageFeed>> GetFeedsFor(const FGameplayTag& Channel) const;

	TArray<TWeakObjectPtr<UModularMessageFeed>> Feeds;

	/** Channels the log has warned about: something was sent to them, and no feed showed it. */
	TSet<FGameplayTag> WarnedChannels;

	float MessageTime = 1.0f;

	/**
	 * Keyed messages that stay until hidden, for feeds made after they were sent. Kept as a property, so what a message refers to, such as
	 * its Payload, is known to the garbage collector, which clears it should it be destroyed meanwhile.
	 */
	UPROPERTY(Transient)
	TArray<FModularMessage> Lasting;
};
