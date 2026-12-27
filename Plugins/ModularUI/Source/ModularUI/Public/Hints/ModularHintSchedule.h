#pragma once

#include "CoreMinimal.h"

#include "GameplayTagContainer.h"

#include "ModularHintSchedule.generated.h"

class UInputAction;
class UModularHint;


/** How a player is getting on with a hint. */
USTRUCT()
struct FModularHintState
{
	GENERATED_BODY()

	UPROPERTY()
	TObjectPtr<const UModularHint> Hint;

	/** What fills the gaps in its words, such as {Item}. */
	TMap<FName, FText> Texts;

	/** One of the component's Hints, which shows by itself when its moment comes, rather than only when asked for. */
	bool bListed = false;

	/** Asked for, and it hasn't gone since. */
	bool bAsked = false;

	/** Its moment is now, since when, and for how many seconds. */
	bool bIsNow = false;
	float Since = 0.0f;
	float Lasted = 0.0f;

	/** Which of its Keys the player has used in its moment, and whether that's all of them. */
	TArray<bool> Used;
	bool bUsedAll = false;

	/** How often it went without its keys having been used, and seconds until it may come back since. */
	int32 TimesUnused = 0;
	float WaitLeft = 0.0f;
};


/** Decides which of a player's hints shows, for a Modular Hint Component: it's told what the player has and does, and needs no game running. */
USTRUCT()
struct MODULARUI_API FModularHintSchedule
{
	GENERATED_BODY()

	/** What it's told each time it decides. */
	struct FNow
	{
		/** The player's gameplay tags. */
		FGameplayTagContainer Tags;
		/** The time, on the clock that Get Last Used Time answers in, and seconds since the last time it decided. */
		float Time = 0.0f;
		float DeltaTime = 0.0f;
		/** The hint it last showed is still on the screen, or on its way out. */
		bool bLastStillThere = false;
	};

	/** Whether a hint can show, once it's its turn. */
	enum class ECanShow : uint8
	{
		Yes,
		/** There's no way to show it, such as without a key on the device in use. One that was asked for is forgotten, as that was for now. */
		No,
		/** There's nowhere to show a hint yet, such as before the HUD is made. One that was asked for waits. */
		NotYet
	};

	/** The hints that show by themselves, the most urgent first. They come before any other. */
	void SetHints(TConstArrayView<TObjectPtr<const UModularHint>> Hints);

	/**
	 * Decides what shows now, see Get Shown. Get Last Used Time answers when the player last used an input action, and Can Show whether a hint
	 * can show, asked only once it's a hint's turn.
	 */
	void Update(const FNow& Now, TFunctionRef<float(const UInputAction*)> GetLastUsedTime, TFunctionRef<ECanShow(const UModularHint&)> CanShow);

	/** Shows the hint at the next update, after any more urgent one, unless the player is done with it. */
	void Ask(const UModularHint& Hint);

	/** Takes the hint off, if it's the one showing, as if its time were up. One asked for no longer is. */
	void Hide(const UModularHint& Hint);

	/** Takes off whatever shows, without it counting as having been seen. */
	void HideShown();

	/** Whether these gameplay tags of the player make now the hint's moment. */
	bool IsItsMoment(const UModularHint& Hint, const FGameplayTagContainer& PlayerTags) const;

	/** The hint to show now, or null. */
	const UModularHint* GetShown() const { return Shown; }

	/** What fills the gaps in a hint's words. */
	TMap<FName, FText>& GetTexts(const UModularHint& Hint) { return FindOrAdd(Hint).Texts; }

	/** It's no hint's moment while the player has any of these gameplay tags. */
	FGameplayTagContainer NoHintsWhile;

	/** How long one that went unused stays away, and how often it comes back at most. */
	float ShowAgainAfter = 60.0f;
	int32 TimesShownAgain = 3;

	/** How long the one showing stays once the player has used its keys. */
	float StayAfterUse = 0.3f;

private:
	FModularHintState& FindOrAdd(const UModularHint& Hint);
	int32 IndexOf(const UModularHint* Hint) const;

	void UpdateMoment(FModularHintState& State, const FNow& Now, TFunctionRef<float(const UInputAction*)> GetLastUsedTime);
	void GoUnused(FModularHintState& State) const;

	/** Whether it shows when its moment comes, without being asked for. */
	static bool ShowsByItself(const FModularHintState& State);
	bool WantsToShow(const FModularHintState& State) const;

	/** The most urgent hint that wants to show and can, or none. */
	int32 FindNext(TFunctionRef<ECanShow(const UModularHint&)> CanShow);

	/** The most urgent first, those only ever asked for last. Transient, so what's saved is only which hints are done: the rest begins anew. */
	UPROPERTY(Transient)
	TArray<FModularHintState> States;

	UPROPERTY(Transient)
	TObjectPtr<const UModularHint> Shown;

	/** When the one showing goes, as the player has used its keys. Below 0 before. */
	float ShownUntil = -1.0f;

	/** Hints with Once whose keys the player has used, which never show again. */
	UPROPERTY(SaveGame)
	TSet<TObjectPtr<const UModularHint>> Done;
};
