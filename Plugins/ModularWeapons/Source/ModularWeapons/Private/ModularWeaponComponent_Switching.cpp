#include "ModularWeaponComponent.h"

#include "Engine/World.h"
#include "GameFramework/Actor.h"

#include "Actions/ModularWeaponAction.h"
#include "Animation/ModularWeaponPlayback.h"
#include "ModularWeapon.h"
#include "ModularWeaponDefinition.h"
#include "ModularWeapons.h"

// The part of the Weapon Component that takes weapons out and puts them away. Whoever hears of one can switch again, or take it away, so
// everything here looks again after it told something.


void UModularWeaponComponent::SwitchToWeapon(UModularWeapon* Weapon)
{
	if (bIsStopping)
	{
		// Every weapon goes now, such as with a user who dies. A game that takes out another one whenever an attack ends is right to ask here too.
		return;
	}
	if (!Weapon)
	{
		UE_LOG(LogModularWeapons, Warning, TEXT("[Weapons] %s was given no weapon to switch to. Pick one of Get Weapons, or call Put Away Weapon for empty hands."), *GetPathNameSafe(this));
		return;
	}
	if (!Weapons.Contains(Weapon))
	{
		UE_LOG(LogModularWeapons, Warning, TEXT("[Weapons] %s can't switch to %s, as they don't have it. Give it to them first, such as with Equip Weapon."), *GetNameSafe(GetOwner()), *GetNameSafe(Weapon->GetDefinition()));
		return;
	}

	StartSwitch(&FindTopWeapon(*Weapon));
}

void UModularWeaponComponent::PutAwayWeapon(UModularWeapon* Weapon)
{
	if (Weapon && !Weapons.Contains(Weapon))
	{
		return;
	}

	StartSwitch(nullptr);
	const int32 ThisSwitch = SwitchCount;
	const UModularWeapon* TopWeapon = Weapon ? &FindTopWeapon(*Weapon) : nullptr;
	for (UModularWeapon* Other : GetWeapons())
	{
		if (!Other->ParentWeapon && (!TopWeapon || Other == TopWeapon) && SwitchCount == ThisSwitch)
		{
			BeginPutAway(*Other);
		}
	}
}

void UModularWeaponComponent::StartSwitch(UModularWeapon* Weapon)
{
	++SwitchCount;
	NextWeapon = Weapon;
	UpdateSwitch();
}

UModularWeapon& UModularWeaponComponent::FindTopWeapon(UModularWeapon& Weapon)
{
	return Weapon.ParentWeapon ? FindTopWeapon(*Weapon.ParentWeapon) : Weapon;
}

UModularWeaponPlayback& UModularWeaponComponent::FindPlayback(UModularWeapon& Weapon)
{
	return *FindTopWeapon(Weapon).Playback;
}

void UModularWeaponComponent::TickWeapons()
{
	for (UModularWeapon* Weapon : GetWeapons())
	{
		if (!Weapons.Contains(Weapon))
		{
			continue;
		}
		if (Weapon->ParentWeapon)
		{
			CatchUpWithParent(*Weapon);
			continue;
		}
		if (Weapon->bWaitsToComeOut)
		{
			TryPlayDraw(*Weapon);
		}
		Weapon->Playback->Tick();
	}

	// After all of that, as something attached can have come out only now.
	for (UModularWeapon* Weapon : GetWeapons())
	{
		if (!Weapon->ParentWeapon && Weapon->State != EModularWeaponState::PutAway)
		{
			Weapon->Playback->MoveWeapon();
		}
	}
}

void UModularWeaponComponent::DrawWaitingWeapons()
{
	for (UModularWeapon* Weapon : GetWeapons())
	{
		if (Weapons.Contains(Weapon) && Weapon->bWaitsToComeOut)
		{
			TryPlayDraw(*Weapon);
		}
	}
}

void UModularWeaponComponent::UpdateSwitch()
{
	UModularWeapon* Target = NextWeapon;
	if (!Target)
	{
		return;
	}

	for (UModularWeapon* Other : GetWeapons())
	{
		if (Other != Target && !Other->ParentWeapon)
		{
			BeginPutAway(*Other);
			if (NextWeapon != Target)
			{
				// Either that was the last one and the switch is done, or whoever heard of it wants something else now.
				return;
			}
		}
	}
	if (Weapons.ContainsByPredicate([Target](const UModularWeapon* Other) { return Other != Target && !Other->ParentWeapon && Other->State != EModularWeaponState::PutAway; }))
	{
		return;
	}

	NextWeapon = nullptr;
	if (Target->State == EModularWeaponState::PutAway || Target->State == EModularWeaponState::PuttingAway)
	{
		BeginDraw(*Target);
	}
}

void UModularWeaponComponent::DrawAtOnce(const TArray<UModularWeapon*>& NewWeapons)
{
	for (UModularWeapon* Weapon : NewWeapons)
	{
		if (Weapons.Contains(Weapon) && Weapon->State == EModularWeaponState::PutAway)
		{
			BeginDraw(*Weapon, true);
		}
	}
}

void UModularWeaponComponent::BeginDraw(UModularWeapon& Weapon, bool bSkipDraw)
{
	Weapon.bWaitsToComeOut = true;
	Weapon.bSkipsDraw = bSkipDraw;
	SetState(Weapon, EModularWeaponState::Drawing);

	// Taken out again in the middle of being put away, it can still have them. They come back once it's ready.
	ClearCustomActions(Weapon, EModularWeaponState::Drawing);
	if (Weapon.State == EModularWeaponState::Drawing && Weapon.bWaitsToComeOut)
	{
		TryPlayDraw(Weapon);
	}
}

void UModularWeaponComponent::TryPlayDraw(UModularWeapon& Weapon)
{
	const TArray<UModularWeapon*> Family = GetWithAttached(Weapon);
	if (Family.ContainsByPredicate([](const UModularWeapon* Member) { return !Member->IsReadyToDraw(); }))
	{
		if (!Weapon.bSkipsDraw && !Weapon.bCameOut)
		{
			// A mesh of its own can be there already, such as an item's.
			Weapon.Playback->WaitAtStart(Weapon.Definition->Draw.Motion);
		}
		return;
	}

	Weapon.bWaitsToComeOut = false;
	SetState(Weapon, EModularWeaponState::Drawing);
	for (UModularWeapon* Member : Family)
	{
		AddLook(*Member);
	}
	if (Weapon.State == EModularWeaponState::Drawing)
	{
		if (Weapon.bSkipsDraw)
		{
			FinishDraw(Weapon);
		}
		else
		{
			PlaySwitch(Weapon, Weapon.Definition->Draw, &ThisClass::FinishDraw);
		}
	}

	// Last, so whoever hears of it can use it right away when its Draw takes no time.
	if (Weapon.State == EModularWeaponState::Drawing || Weapon.State == EModularWeaponState::Ready)
	{
		Weapon.bCameOut = true;
		OnWeaponDrawn.Broadcast(this, &Weapon);
	}
}

void UModularWeaponComponent::FinishDraw(UModularWeapon& Weapon)
{
	for (UModularWeapon* Member : GetWithAttached(Weapon))
	{
		if (Member->State == EModularWeaponState::Drawing)
		{
			Member->State = EModularWeaponState::Ready;
			GrantActions(*Member, true);
		}
	}
}

void UModularWeaponComponent::BeginPutAway(UModularWeapon& Weapon, bool bAtOnce)
{
	// Nothing plays while the game is paused, so one that is on its way then is away at once too. Neither does one that nobody saw yet.
	const UWorld* World = GetWorld();
	const bool bPlaysNothing = bAtOnce || !Weapon.bCameOut || (World && World->IsPaused());
	if (Weapon.State == EModularWeaponState::PutAway || (Weapon.State == EModularWeaponState::PuttingAway && !bPlaysNothing))
	{
		return;
	}

	Weapon.bWaitsToComeOut = false;
	SetState(Weapon, EModularWeaponState::PuttingAway);
	for (UModularWeapon* Member : GetWithAttached(Weapon))
	{
		StopActions(*Member);
	}
	ClearCustomActions(Weapon, EModularWeaponState::PuttingAway);
	if (Weapon.State != EModularWeaponState::PuttingAway)
	{
		return;
	}

	if (bPlaysNothing)
	{
		FindPlayback(Weapon).Stop(Weapon);
		FinishPutAway(Weapon);
	}
	else
	{
		PlaySwitch(Weapon, Weapon.Definition->PutAway, &ThisClass::FinishPutAway);
	}
}

void UModularWeaponComponent::FinishPutAway(UModularWeapon& Weapon)
{
	if (Weapon.State != EModularWeaponState::PuttingAway)
	{
		return;
	}

	// What comes after its Weapon Moment, such as the hand moving back, plays on without the weapon.
	FindPlayback(Weapon).LetGo(Weapon);
	SetState(Weapon, EModularWeaponState::PutAway);
	for (UModularWeapon* Member : GetWithAttached(Weapon))
	{
		RemoveLook(*Member);
	}
	FindPlayback(Weapon).ResetMotion();
	if (Weapon.bCameOut)
	{
		Weapon.bCameOut = false;
		OnWeaponPutAway.Broadcast(this, &Weapon);
	}
	UpdateSwitch();
}

void UModularWeaponComponent::PlaySwitch(UModularWeapon& Weapon, const FModularWeaponAnimation& Animation, void (UModularWeaponComponent::*Finish)(UModularWeapon&))
{
	// Cut short, it's done all the same, so hands never get stuck.
	FModularWeaponPlaybackEvents Events;
	Events.OnMoment = FSimpleDelegate::CreateWeakLambda(&Weapon, [this, &Weapon, Finish]() { (this->*Finish)(Weapon); });
	Events.OnEnded = TDelegate<void(bool)>::CreateWeakLambda(&Weapon, [this, &Weapon, Finish](bool bInterrupted) { (this->*Finish)(Weapon); });
	FindPlayback(Weapon).Play(Weapon, Animation, 1.0f, Weapon, Events);
}

void UModularWeaponComponent::CatchUpWithParent(UModularWeapon& Weapon)
{
	const EModularWeaponState ParentState = Weapon.ParentWeapon->State;
	const bool bParentIsOut = ParentState == EModularWeaponState::Drawing || ParentState == EModularWeaponState::Ready;
	if (Weapon.State != EModularWeaponState::PutAway || !bParentIsOut || FindTopWeapon(Weapon).bWaitsToComeOut || !Weapon.IsReadyToDraw())
	{
		return;
	}

	Weapon.State = ParentState;
	AddLook(Weapon);

	// Its Look can have put it away as it appeared.
	if (Weapon.State == EModularWeaponState::Ready)
	{
		GrantActions(Weapon, true);
	}
}

void UModularWeaponComponent::SetState(UModularWeapon& Weapon, EModularWeaponState NewState)
{
	for (UModularWeapon* Member : GetWithAttached(Weapon))
	{
		Member->State = NewState;
	}
}

void UModularWeaponComponent::HandleWeaponMoment(const USkeletalMeshComponent* Mesh, const UAnimSequenceBase* Animation, const FAnimNotifyEventReference& EventReference)
{
	for (const UModularWeapon* Weapon : GetWeapons())
	{
		if (Weapon->Playback && Weapon->Playback->HandleWeaponMoment(Mesh, Animation, EventReference))
		{
			return;
		}
	}
}
