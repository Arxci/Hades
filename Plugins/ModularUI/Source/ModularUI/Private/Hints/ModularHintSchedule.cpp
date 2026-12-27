#include "Hints/ModularHintSchedule.h"

#include "Algo/StableSort.h"
#include "InputAction.h"

#include "Hints/ModularHint.h"
#include "ModularUI.h"

void FModularHintSchedule::SetHints(TConstArrayView<TObjectPtr<const UModularHint>> Hints)
{
	for (const TObjectPtr<const UModularHint>& Hint : Hints)
	{
		if (Hint)
		{
			FindOrAdd(*Hint).bListed = true;
		}
	}

	// Something can have asked for one before, such as a level as it starts.
	Algo::StableSortBy(States, [Hints](const FModularHintState& State)
	{
		const int32 Index = Hints.IndexOfByKey(State.Hint);
		return Index != INDEX_NONE ? Index : Hints.Num();
	});
}

void FModularHintSchedule::Ask(const UModularHint& Hint)
{
	if (Done.Contains(&Hint))
	{
		UE_LOG(LogModularUI, Log, TEXT("[Modular UI] %s was asked for, and doesn't show: the player has used its keys, and it only shows Once."), *Hint.GetName());
		return;
	}

	FModularHintState& State = FindOrAdd(Hint);
	State.bAsked = true;

	// One that shows each time begins a new moment, so keys used before don't count.
	if (!Hint.bOnce)
	{
		State.bIsNow = false;
	}
}

void FModularHintSchedule::Hide(const UModularHint& Hint)
{
	const int32 Index = IndexOf(&Hint);
	if (Index == INDEX_NONE)
	{
		return;
	}
	States[Index].bAsked = false;
	if (Shown == &Hint)
	{
		if (ShownUntil < 0.0f)
		{
			GoUnused(States[Index]);
		}
		HideShown();
	}
}

void FModularHintSchedule::HideShown()
{
	Shown = nullptr;
	ShownUntil = -1.0f;
}

bool FModularHintSchedule::IsItsMoment(const UModularHint& Hint, const FGameplayTagContainer& PlayerTags) const
{
	return Hint.ShowWhile.IsMet(PlayerTags) && !PlayerTags.HasAny(NoHintsWhile);
}

void FModularHintSchedule::Update(const FNow& Now, TFunctionRef<float(const UInputAction*)> GetLastUsedTime, TFunctionRef<ECanShow(const UModularHint&)> CanShow)
{
	for (FModularHintState& State : States)
	{
		UpdateMoment(State, Now, GetLastUsedTime);
	}

	// The one showing is gone once its time is up. It goes a little after the player has used its keys, or else once its moment is over.
	int32 ShownIndex = IndexOf(Shown);
	if (ShownIndex != INDEX_NONE)
	{
		const bool bUsed = ShownUntil >= 0.0f;
		if (!Now.bLastStillThere || (bUsed ? Now.Time >= ShownUntil : !States[ShownIndex].bIsNow))
		{
			if (!bUsed)
			{
				GoUnused(States[ShownIndex]);
			}
			HideShown();
			ShownIndex = INDEX_NONE;
		}
	}

	const int32 NextIndex = FindNext(CanShow);
	if (NextIndex == ShownIndex)
	{
		return;
	}

	// A more urgent one takes the place of the one showing at once, which then comes back after it. Any other waits until the last has gone.
	HideShown();
	if (NextIndex != INDEX_NONE && (ShownIndex != INDEX_NONE ? NextIndex < ShownIndex : !Now.bLastStillThere))
	{
		Shown = States[NextIndex].Hint;
	}
}

int32 FModularHintSchedule::FindNext(TFunctionRef<ECanShow(const UModularHint&)> CanShow)
{
	for (int32 Index = 0; Index < States.Num(); ++Index)
	{
		FModularHintState& State = States[Index];
		if (!WantsToShow(State))
		{
			continue;
		}
		const ECanShow Answer = CanShow(*State.Hint);
		if (Answer != ECanShow::No)
		{
			return Answer == ECanShow::Yes ? Index : INDEX_NONE;
		}
		UE_CLOG(State.bAsked, LogModularUI, Log, TEXT("[Modular UI] %s was asked for, and can't show now: hints are off, or the device in use has no key for it."), *State.Hint->GetName());
		State.bAsked = false;
	}
	return INDEX_NONE;
}

void FModularHintSchedule::UpdateMoment(FModularHintState& State, const FNow& Now, TFunctionRef<float(const UInputAction*)> GetLastUsedTime)
{
	const UModularHint& Hint = *State.Hint;

	// What the player used since the last time counts, if that was in its moment: using a key can end the moment, such as by reloading.
	if (State.bIsNow && !State.bUsedAll)
	{
		State.Used.SetNumZeroed(Hint.Keys.Num());
		for (int32 Index = 0; Index < Hint.Keys.Num(); ++Index)
		{
			State.Used[Index] = State.Used[Index] || ModularUI::GetTimeUsedTogether(ModularUI::GetKeysPressedTogether(Hint.Keys, Index), GetLastUsedTime) > State.Since;
		}
		if (!State.Used.Contains(false))
		{
			State.bUsedAll = true;
			State.bAsked = false;
			if (Shown == &Hint)
			{
				ShownUntil = Now.Time + StayAfterUse;
			}
			if (Hint.bOnce)
			{
				Done.Add(&Hint);
			}
			UE_LOG(LogModularUI, Verbose, TEXT("[Modular UI] %s: the player has used all its keys."), *Hint.GetName());
		}
	}

	State.WaitLeft = FMath::Max(0.0f, State.WaitLeft - Now.DeltaTime);
	const bool bWasNow = State.bIsNow;
	const bool bItsMoment = IsItsMoment(Hint, Now.Tags);
	State.bIsNow = bItsMoment && !Hint.Keys.IsEmpty() && !Done.Contains(&Hint) && (State.bAsked || ShowsByItself(State));
	if (!State.bIsNow)
	{
		UE_CLOG(State.bAsked && !bWasNow && !bItsMoment, LogModularUI, Log, TEXT("[Modular UI] %s was asked for, and doesn't show: the player's gameplay tags don't match its Show While, or one of them is in No Hints While."), *Hint.GetName());
		State.bAsked = false;
		return;
	}
	if (bWasNow)
	{
		State.Lasted += Now.DeltaTime;
		return;
	}

	// A new moment. One that shows each time starts over.
	State.Since = Now.Time;
	State.Lasted = 0.0f;
	if (!Hint.bOnce)
	{
		State.Used.Reset();
		State.bUsedAll = false;
		State.TimesUnused = 0;
		State.WaitLeft = 0.0f;
	}
}

void FModularHintSchedule::GoUnused(FModularHintState& State) const
{
	++State.TimesUnused;
	State.WaitLeft = ShowAgainAfter;
	State.bAsked = false;
	State.bIsNow = State.bIsNow && ShowsByItself(State);
	UE_LOG(LogModularUI, Verbose, TEXT("[Modular UI] %s went before the player had used all its keys. Times so far: %d."), *State.Hint->GetName(), State.TimesUnused);
}

bool FModularHintSchedule::ShowsByItself(const FModularHintState& State)
{
	return State.bListed && !State.Hint->ShowWhile.IsEmpty();
}

bool FModularHintSchedule::WantsToShow(const FModularHintState& State) const
{
	// The one showing goes on until it goes, which Update sees to first.
	if (State.Hint == Shown)
	{
		return true;
	}
	return State.bIsNow && !State.bUsedAll && (State.bAsked || (State.Lasted >= State.Hint->ShowAfter && State.WaitLeft <= 0.0f && State.TimesUnused <= TimesShownAgain));
}

FModularHintState& FModularHintSchedule::FindOrAdd(const UModularHint& Hint)
{
	const int32 Index = IndexOf(&Hint);
	if (Index != INDEX_NONE)
	{
		return States[Index];
	}
	UE_CLOG(Hint.Keys.IsEmpty(), LogModularUI, Warning, TEXT("[Modular UI] %s has no Keys, so it never shows. Add the key it teaches."), *Hint.GetName());
	FModularHintState& State = States.AddDefaulted_GetRef();
	State.Hint = &Hint;
	return State;
}

int32 FModularHintSchedule::IndexOf(const UModularHint* Hint) const
{
	return Hint ? States.IndexOfByPredicate([Hint](const FModularHintState& State) { return State.Hint == Hint; }) : INDEX_NONE;
}
