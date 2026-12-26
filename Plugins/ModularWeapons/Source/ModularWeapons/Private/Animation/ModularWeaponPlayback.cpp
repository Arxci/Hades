#include "Animation/ModularWeaponPlayback.h"

#include "Animation/ActiveMontageInstanceScope.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Animation/AnimNotifyQueue.h"
#include "Animation/AnimSingleNodeInstance.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/Actor.h"

#include "Actions/ModularWeaponAction.h"
#include "ModularWeapon.h"
#include "ModularWeaponComponent.h"
#include "ModularWeaponDefinition.h"
#include "ModularWeaponRules.h"
#include "ModularWeapons.h"
#include "ModularWeaponsLog.h"

namespace
{
	/** What plays montages on a mesh. Null without an Anim Class, also while a plain animation plays there. */
	UAnimInstance* FindMontagePlayer(const USkeletalMeshComponent* Mesh)
	{
		UAnimInstance* AnimInstance = Mesh ? Mesh->GetAnimInstance() : nullptr;
		return Cast<UAnimSingleNodeInstance>(AnimInstance) ? nullptr : AnimInstance;
	}

	/** Whether a montage played to its end. One that doesn't blend out by itself holds its last pose there. */
	bool HasPlayedToItsEnd(const FAnimMontageInstance& Instance)
	{
		if (!Instance.IsValid() || Instance.IsPlaying())
		{
			return false;
		}
		float Start = 0.0f;
		float End = 0.0f;
		Instance.Montage->GetSectionStartAndEndTime(Instance.Montage->GetSectionIndexFromPosition(Instance.GetPosition()), Start, End);
		return FMath::IsNearlyEqual(Instance.GetPosition(), End, UE_KINDA_SMALL_NUMBER);
	}

	/** Whether a place in a montage is in its Loop section. Its very end counts, where the next section begins. */
	bool IsInLoop(const UAnimMontage& Montage, float Position)
	{
		return Montage.GetSectionName(Montage.GetSectionIndexFromPosition(Position - UE_KINDA_SMALL_NUMBER)) == ModularWeaponSections::Loop;
	}

	/** Two places in an animation that are closer than this, in seconds, are the same one, for rounding errors. */
	constexpr double SamePlace = 0.001;

	/** From where to where the section goes that a place in a montage is in. */
	FFloatInterval FindSection(const UAnimMontage& Montage, double Position)
	{
		FFloatInterval Section(0.0f, 0.0f);
		Montage.GetSectionStartAndEndTime(Montage.GetSectionIndexFromPosition(static_cast<float>(Position)), Section.Min, Section.Max);
		return Section;
	}

	/** Until where a montage would go on without a jump, from the section it's in through those that follow it. */
	float FindEndOfSections(const FAnimMontageInstance& Instance)
	{
		int32 Section = Instance.Montage->GetSectionIndexFromPosition(Instance.GetPosition());
		while (Section != INDEX_NONE && Instance.GetNextSectionID(Section) == Section + 1)
		{
			++Section;
		}
		float Start = 0.0f;
		float End = 0.0f;
		Instance.Montage->GetSectionStartAndEndTime(Section, Start, End);
		return End;
	}
}

bool UModularWeaponPlayback::Play(const UModularWeapon& Weapon, const FModularWeaponAnimation& Animation, float SpeedMultiplier, const UObject& Listener, const FModularWeaponPlaybackEvents& Events)
{
	const float Speed = ModularWeaponRules::ClampSpeed(Weapon.GetNumber(Animation.Speed) * SpeedMultiplier);
	UAnimMontage* UserMontage = Animation.UserMontage.Get();
	UAnimationAsset* WeaponAnimation = Animation.WeaponAnimation.Get();

	const FPlay Old = Current;
	const int32 Number = ++LastNumber;
	Current = FPlay();
	Current.Number = Number;
	Current.Listener = &Listener;
	Current.Events = Events;
	Current.RoundTime = FMath::Max(Animation.Time, 0.0f) / Speed;
	Current.EndTime = GetTime() + Current.RoundTime;
	Current.Length = Current.RoundTime;
	Current.Marks.Swings.Emplace(0.0f, static_cast<float>(Current.Length));
	Current.Motion = Animation.Motion;
	Current.MotionSpeed = Speed;
	if (Ended.Listener == &Listener)
	{
		Ended = FPlay();
	}

	// From here on, each line can run the game's own code, such as what waits for a montage to end. It may play something else here, and then
	// that one counts.
	if (Old.Listener != &Listener)
	{
		Old.Events.OnEnded.ExecuteIfBound(true);
	}
	if (UserMontage && Current.Number == Number)
	{
		PlayOnUser(Weapon, *UserMontage, Speed);
	}
	if (WeaponAnimation && Current.Number == Number)
	{
		PlayOnWeapon(Weapon, *WeaponAnimation, Speed);
	}

	// After those, so Unreal blends from the old ones to the new ones.
	CutShort(Old);

	if (Events.CountRounds.IsBound() && Current.Number == Number)
	{
		BeginRounds();
	}
	if (Current.Number != Number)
	{
		return false;
	}

	// Round by round, it waits for the first Loop of the user's montage.
	if (Current.Motion.Poses.IsEmpty() || (Current.bByRound && Current.UserMontage.IsSet()))
	{
		EndMotion(GetTime(), true);
	}
	else
	{
		StartMotion(GetTime());
	}
	if (!Current.Motion.Poses.IsEmpty() && FindParts().IsEmpty() && ModularWeaponsLog::IsFirst(Weapon, *Weapon.GetDefinition(), TEXT("Motion")))
	{
		UE_LOG(LogModularWeapons, Warning, TEXT("[Weapons] A Motion of %s moves nothing, as the weapon has no mesh of its own on %s that can move. Give it one, such as in its Look, or clear the Motion."),
			*GetNameSafe(Weapon.GetDefinition()), *GetNameSafe(Weapon.GetUser()));
	}

	if (Current.UserMontage.IsSet() || Current.MomentTime.IsSet())
	{
		return Current.Marks.Moment.IsSet();
	}
	TickTime();
	return false;
}

void UModularWeaponPlayback::Stop(const UObject& Listener)
{
	if (Current.Listener == &Listener)
	{
		const FPlay Old = Current;
		Current = FPlay();
		CutShort(Old);
		EndMotion(GetTime(), true);
	}
}

void UModularWeaponPlayback::LetGo(const UObject& Listener)
{
	if (Current.Listener == &Listener)
	{
		// Nobody counts the rounds any more then, so none are left and it leaves its Loop.
		Current.Listener = nullptr;
		Current.Events = FModularWeaponPlaybackEvents();
		UpdateLoop();
	}
}

void UModularWeaponPlayback::Tick()
{
	if (Current.Number == 0)
	{
		return;
	}
	if (!Current.UserMontage.IsSet())
	{
		TickTime();
		return;
	}

	const FAnimMontageInstance* Instance = Current.UserMontage->Find();
	if (!Instance)
	{
		// Unreal says nothing when the mesh gets another Anim Class.
		Finish(true);
	}
	else if (HasPlayedToItsEnd(*Instance))
	{
		Finish(false);
	}
	else
	{
		WarnWhenUnseen();
		UpdateLoop();
	}
}

bool UModularWeaponPlayback::HandleWeaponMoment(const USkeletalMeshComponent* Mesh, const UAnimSequenceBase* Animation, const FAnimNotifyEventReference& EventReference)
{
	const FAnimMontageInstance* Instance = Current.UserMontage.IsSet() ? Current.UserMontage->Find() : nullptr;
	if (!Instance || Mesh->GetAnimInstance() != Current.UserMontage->AnimInstance)
	{
		return false;
	}

	// An animation inside a montage names itself, and only this tells which montage it plays in. A branching point comes without it.
	const UE::Anim::FAnimNotifyMontageInstanceContext* Context = EventReference.GetContextData<UE::Anim::FAnimNotifyMontageInstanceContext>();
	if (Context ? Context->MontageInstanceID != Current.UserMontage->InstanceID : Animation != Instance->Montage)
	{
		return false;
	}

	if (!Current.bByRound)
	{
		if (!Current.bMomentCame)
		{
			ReachMoment();
		}
	}
	else if (Instance->IsValid() && IsInLoop(*Instance->Montage, Context ? EventReference.GetCurrentAnimationTime() : Instance->GetPosition()))
	{
		// One that has ended in this frame, a long one, has no montage anymore. Its last round goes in as Unreal tells that its Loop ended.
		const int32 Number = Current.Number;
		PutRoundIn();
		if (Current.Number == Number)
		{
			UpdateLoop();
		}
	}
	return true;
}

TArray<FModularWeaponSwingPart> UModularWeaponPlayback::TakeSwingParts(const UObject& Listener)
{
	const bool bHasEnded = Ended.Listener == &Listener;
	FPlay& Play = bHasEnded ? Ended : Current;
	TArray<FModularWeaponSwingPart> Parts;
	if (Play.Listener != &Listener)
	{
		return Parts;
	}

	const TArray<FPlayedBit> Bits = TakePlayedBits(Play, bHasEnded);
	double Played = 0.0;
	for (const FPlayedBit& Bit : Bits)
	{
		Played += Bit.End - Bit.Start;
	}

	double PlayedBefore = 0.0;
	const TArray<FFloatInterval>& Swings = Play.Marks.Swings;
	for (const FPlayedBit& Bit : Bits)
	{
		for (int32 Index = 0; Index < Swings.Num(); ++Index)
		{
			const double Start = FMath::Max<double>(Swings[Index].Min, Bit.Start);
			const double End = FMath::Min<double>(Swings[Index].Max, Bit.End);
			const bool bIsIn = Bit.Start >= Swings[Index].Min && Bit.Start < Swings[Index].Max;
			if (Played > 0.0 ? Start < End : bIsIn)
			{
				FModularWeaponSwingPart& Part = Parts.AddDefaulted_GetRef();
				if (Played > 0.0)
				{
					Part.Start = (PlayedBefore + Start - Bit.Start) / Played;
					Part.End = (PlayedBefore + End - Bit.Start) / Played;
				}
				Part.bIsNew = Index != Play.Swing || (Bit.bJumpedThere && Bit.Start <= Swings[Index].Min);
				Play.Swing = Index;
			}
		}
		PlayedBefore += Bit.End - Bit.Start;

		// The next time it comes to the one it has left, that is another swing. A rounding error can put it a moment before its start.
		if (Swings.IsValidIndex(Play.Swing) && (Bit.End < Swings[Play.Swing].Min - SamePlace || Bit.End >= Swings[Play.Swing].Max))
		{
			Play.Swing = INDEX_NONE;
		}
	}
	if (bHasEnded)
	{
		Ended = FPlay();
	}
	return Parts;
}

double UModularWeaponPlayback::GetEndTime(const UObject& Listener) const
{
	if (Current.Listener != &Listener)
	{
		return GetTime();
	}
	const FAnimMontageInstance* Instance = Current.UserMontage.IsSet() ? Current.UserMontage->Find() : nullptr;
	return Instance && Instance->IsValid() ? GetTime() + (FindEndOfSections(*Instance) - Instance->GetPosition()) / Current.Speed : Current.EndTime;
}

void UModularWeaponPlayback::MoveWeapon()
{
	if (Current.Section == ModularWeaponSections::End)
	{
		// The rounds are in, so what's left of the montage takes the weapon back.
		EndMotion(GetTime(), false);
	}

	const UModularWeaponAction_Aim* Aim = nullptr;
	UModularWeapon& TopWeapon = *CastChecked<UModularWeapon>(GetOuter());
	for (const UModularWeapon* Weapon : TopWeapon.GetWeaponComponent()->GetWithAttached(TopWeapon))
	{
		for (const UModularWeaponAction* Action : Weapon->GetActions())
		{
			Aim = !Aim && Action->IsRunning() ? Cast<UModularWeaponAction_Aim>(Action) : Aim;
		}
	}
	if (RaisedBy != Aim)
	{
		Mover.Raise(Aim ? Aim->RaisedPose : FModularWeaponPose(), (Aim ? Aim : RaisedBy.Get())->GetRaiseSeconds(), GetTime());
		RaisedBy = Aim;
	}

	if (Mover.HasToMove(GetTime()))
	{
		Mover.Move(FindParts(), GetTime());
	}
}

void UModularWeaponPlayback::WaitAtStart(const FModularWeaponMotion& Motion)
{
	FModularWeaponMotion Start = Motion;
	Start.Poses.RemoveAll([](const FModularWeaponTimedPose& Pose) { return Pose.Time > 0.0f; });
	Mover.Play(Start, 1.0, GetTime());
	MoveWeapon();
}

void UModularWeaponPlayback::ResetMotion()
{
	Mover.Reset();
	bMotionPlays = false;
	RaisedBy = nullptr;
}

void UModularWeaponPlayback::StartMotion(double Time)
{
	if (Current.Motion.Poses.IsEmpty())
	{
		return;
	}

	// Taken out again while it was put away, it comes back from where it is, and not from where its Draw starts.
	const UModularWeapon& Weapon = *CastChecked<UModularWeapon>(GetOuter());
	Mover.Play(Current.Motion, Current.MotionSpeed, Time, Weapon.State == EModularWeaponState::Drawing && Weapon.bCameOut);
	bMotionPlays = true;

	// Not in the next frame, or one would show a weapon that has just come out in its own place.
	MoveWeapon();
}

void UModularWeaponPlayback::EndMotion(double Time, bool bCutShort)
{
	if (!bMotionPlays)
	{
		return;
	}
	bMotionPlays = false;
	if (bCutShort)
	{
		Mover.CutShort(Time);
	}
	else
	{
		Mover.Release(Time);
	}
}

TArray<USceneComponent*> UModularWeaponPlayback::FindParts() const
{
	TArray<UMeshComponent*> Meshes;
	UModularWeapon& TopWeapon = *CastChecked<UModularWeapon>(GetOuter());
	for (const UModularWeapon* Weapon : TopWeapon.GetWeaponComponent()->GetWithAttached(TopWeapon))
	{
		Weapon->GatherMeshes(Meshes);
	}

	TArray<USceneComponent*> Parts;
	const AActor* User = TopWeapon.GetUser();
	for (UMeshComponent* Mesh : Meshes)
	{
		// A mesh of the user's own hangs there itself. One inside another actor goes along with that.
		USceneComponent* Part = Mesh;
		while (Part->GetOwner() != User && Part->GetAttachParent() && Part->GetAttachParent()->GetOwner() != User)
		{
			Part = Part->GetAttachParent();
		}
		if (Part->Mobility == EComponentMobility::Movable)
		{
			Parts.AddUnique(Part);
		}
	}
	return Parts;
}

FAnimMontageInstance* UModularWeaponPlayback::FStartedMontage::Find() const
{
	return AnimInstance.IsValid() ? AnimInstance->GetMontageInstanceForID(InstanceID) : nullptr;
}

FAnimMontageInstance* UModularWeaponPlayback::FStartedMontage::FindWithSections() const
{
	FAnimMontageInstance* Instance = Find();
	if (!Instance || !Instance->IsValid() || Instance->IsStopped())
	{
		return nullptr;
	}
	const UAnimMontage& Playing = *Instance->Montage;
	const bool bHasSections = Playing.IsValidSectionName(ModularWeaponSections::Start) && Playing.IsValidSectionName(ModularWeaponSections::Loop)
		&& Playing.IsValidSectionName(ModularWeaponSections::End);
	return bHasSections ? Instance : nullptr;
}

UModularWeaponPlayback::FStartedMontage UModularWeaponPlayback::StartMontage(const USkeletalMeshComponent* Mesh, UAnimMontage& Montage, float Speed)
{
	FStartedMontage Started;
	UAnimInstance* AnimInstance = FindMontagePlayer(Mesh);
	if (AnimInstance && AnimInstance->Montage_Play(&Montage, Speed) > 0.0f)
	{
		const FAnimMontageInstance* Instance = AnimInstance->GetActiveInstanceForMontage(&Montage);
		Started.AnimInstance = AnimInstance;
		Started.Montage = &Montage;
		Started.InstanceID = Instance ? Instance->GetInstanceID() : INDEX_NONE;
	}
	return Started;
}

void UModularWeaponPlayback::PlayOnUser(const UModularWeapon& Weapon, UAnimMontage& Montage, float Speed)
{
	const int32 Number = Current.Number;
	const USkeletalMeshComponent* Mesh = Weapon.GetWeaponComponent()->FindUserMesh();
	if (const UAnimInstance* AnimInstance = FindMontagePlayer(Mesh))
	{
		for (const UModularWeapon* Other : Weapon.GetWeaponComponent()->GetWeapons())
		{
			if (Other->Playback && Other->Playback != this)
			{
				Other->Playback->GiveWay(*AnimInstance, Montage);
			}
		}
	}

	const FStartedMontage Started = StartMontage(Mesh, Montage, Speed);
	FAnimMontageInstance* Instance = Started.Find();
	if (!Instance)
	{
		if (ModularWeaponsLog::IsFirst(Weapon, *Weapon.GetDefinition(), TEXT("UserMontage")))
		{
			UE_LOG(LogModularWeapons, Warning, TEXT("[Weapons] %s can't play %s of %s, so it takes its Time instead. The Weapon Component's User Mesh needs an Anim Class, and the skeleton the montage is made for."),
				*GetNameSafe(Weapon.GetUser()), *Montage.GetName(), *GetNameSafe(Weapon.GetDefinition()));
		}
		return;
	}
	if (Current.Number != Number)
	{
		Instance->Stop(Montage.BlendOut);
		return;
	}

	Current.UserMontage = Started;
	Current.Marks = FModularWeaponMarks(Montage);
	Current.Speed = FMath::Max<double>(Speed * Montage.RateScale, UE_KINDA_SMALL_NUMBER);
	Instance->OnMontageBlendingOutStarted.BindUObject(this, &ThisClass::HandleBlendingOut, Number);
	Instance->OnMontageEnded.BindUObject(this, &ThisClass::HandleEnded, Number);
}

void UModularWeaponPlayback::PlayOnWeapon(const UModularWeapon& Weapon, UAnimationAsset& Animation, float Speed)
{
	USkeletalMeshComponent* Mesh = Weapon.FindSkeletalMesh();
	UAnimMontage* Montage = Cast<UAnimMontage>(&Animation);
	const TCHAR* Problem = nullptr;
	if (!Mesh)
	{
		Problem = TEXT("has no skeletal mesh to play it on. Give it one, such as in its Look, or clear its Weapon Animation.");
	}
	else if (Montage && !FindMontagePlayer(Mesh))
	{
		Problem = TEXT("has no Anim Class to play the montage. Give its mesh one, or pick a plain animation.");
	}
	else if (!Montage && FindMontagePlayer(Mesh))
	{
		Problem = TEXT("has an Anim Class, which plays only montages. Pick a montage, or clear the Anim Class of its mesh.");
	}
	if (Problem)
	{
		if (ModularWeaponsLog::IsFirst(Weapon, *Weapon.GetDefinition(), TEXT("WeaponAnimation")))
		{
			UE_LOG(LogModularWeapons, Warning, TEXT("[Weapons] %s doesn't play on the weapon, as %s %s"), *Animation.GetName(), *GetNameSafe(Weapon.GetDefinition()), Problem);
		}
		return;
	}

	if (Montage)
	{
		const int32 Number = Current.Number;
		const FStartedMontage Started = StartMontage(Mesh, *Montage, Speed);
		if (Current.Number == Number)
		{
			Current.WeaponMontage = Started;
		}
		else if (FAnimMontageInstance* Instance = Started.Find())
		{
			Instance->Stop(Montage->BlendOut);
		}
		return;
	}
	Mesh->PlayAnimation(&Animation, false);
	Mesh->SetPlayRate(Speed);
	Current.WeaponMesh = Mesh;
	Current.WeaponAnimation = &Animation;
}

void UModularWeaponPlayback::BeginRounds()
{
	const int32 Number = Current.Number;
	FAnimMontageInstance* OnUser = Current.UserMontage.IsSet() ? Current.UserMontage->FindWithSections() : nullptr;
	Current.bByRound = OnUser || !Current.UserMontage.IsSet();
	if (!Current.bByRound)
	{
		// It has no Loop to play for each round, so it plays once, for a single one.
		Current.Events.CountRounds.Unbind();
	}
	if (OnUser)
	{
		OnUser->OnMontageSectionChanged.BindUObject(this, &ThisClass::HandleSectionChanged, Number);

		// A plain animation on the weapon plays with each Loop, so it waits for the first one.
		Rewind(Current, false);
	}

	// The sections follow each other as they should here, however the montage itself has them, such as with a Loop that leads back to itself.
	for (const FStartedMontage& Started : { Current.UserMontage.Get(FStartedMontage()), Current.WeaponMontage })
	{
		if (FAnimMontageInstance* Instance = Started.FindWithSections())
		{
			Instance->SetNextSectionName(ModularWeaponSections::Start, ModularWeaponSections::Loop);
			Instance->SetNextSectionName(ModularWeaponSections::Loop, ModularWeaponSections::End);
			Instance->SetNextSectionName(ModularWeaponSections::End, NAME_None);
			if (Instance->GetCurrentSection() != ModularWeaponSections::Start)
			{
				Instance->JumpToSectionName(ModularWeaponSections::Start);
			}
		}
	}
	if (Current.Number == Number)
	{
		UpdateLoop();
	}
}

void UModularWeaponPlayback::PutRoundIn()
{
	if (CountRoundsLeft() > 0)
	{
		++Current.RoundsDone;
		ReachMoment();
	}
}

int32 UModularWeaponPlayback::CountRoundsLeft() const
{
	// Once it ends, a round that turns up has to wait for the next time.
	const bool bIsEnding = Current.Section == ModularWeaponSections::End;
	return !bIsEnding && Current.Events.CountRounds.IsBound() ? Current.Events.CountRounds.Execute() : 0;
}

void UModularWeaponPlayback::UpdateLoop()
{
	if (!Current.bByRound)
	{
		return;
	}

	// The Loop that plays now takes care of one of them, unless its round is in already.
	const int32 RoundsLeft = CountRoundsLeft();
	const bool bIsRoundIn = Current.RoundsDone > Current.LoopsDone;
	const bool bLoopsAgain = RoundsLeft > (bIsRoundIn ? 0 : 1);
	FAnimMontageInstance* OnUser = Current.UserMontage.IsSet() ? Current.UserMontage->FindWithSections() : nullptr;
	for (FAnimMontageInstance* Instance : { OnUser, Current.WeaponMontage.FindWithSections() })
	{
		if (Instance)
		{
			Instance->SetNextSectionName(ModularWeaponSections::Start, RoundsLeft > 0 ? ModularWeaponSections::Loop : ModularWeaponSections::End);
			Instance->SetNextSectionName(ModularWeaponSections::Loop, bLoopsAgain ? ModularWeaponSections::Loop : ModularWeaponSections::End);
		}
	}

	// This Loop has nothing to put in, such as after a pick-up that filled the magazine. A long frame can begin one like that too.
	if (RoundsLeft <= 0 && !bIsRoundIn && OnUser && OnUser->GetCurrentSection() == ModularWeaponSections::Loop)
	{
		const int32 Number = Current.Number;
		Current.Section = ModularWeaponSections::End;
		OnUser->JumpToSectionName(ModularWeaponSections::End);

		// Whoever hears of that can play something else.
		FAnimMontageInstance* OnWeapon = Current.Number == Number ? Current.WeaponMontage.FindWithSections() : nullptr;
		if (OnWeapon && OnWeapon->GetCurrentSection() != ModularWeaponSections::End)
		{
			OnWeapon->JumpToSectionName(ModularWeaponSections::End);
		}
	}
}

void UModularWeaponPlayback::TickTime()
{
	const int32 Number = Current.Number;
	if (!Current.bMomentCame && Current.MomentTime.IsSet() && ModularWeaponRules::IsDue(GetTime(), *Current.MomentTime))
	{
		ReachMoment();
	}
	while (Current.Number == Number && ModularWeaponRules::IsDue(GetTime(), Current.EndTime))
	{
		PutRoundIn();
		if (Current.Number != Number)
		{
			return;
		}

		if (CountRoundsLeft() > 0)
		{
			Current.EndTime += Current.RoundTime;
			UpdateLoop();
			Rewind(Current, true);
			StartMotion(Current.EndTime - Current.RoundTime);
		}
		else
		{
			Finish(false);
		}
	}
}

void UModularWeaponPlayback::GiveWay(const UAnimInstance& AnimInstance, const UAnimMontage& NewMontage)
{
	const FAnimMontageInstance* Instance = Current.UserMontage.IsSet() ? Current.UserMontage->Find() : nullptr;
	if (!Instance || !Instance->IsValid() || Current.UserMontage->AnimInstance != &AnimInstance)
	{
		return;
	}

	// Unreal also plays only one at a time that moves its user.
	const UAnimMontage& Montage = *Instance->Montage;
	if (Montage.GetGroupName() != NewMontage.GetGroupName() && !(Montage.HasRootMotion() && NewMontage.HasRootMotion()))
	{
		return;
	}

	const float Position = Instance->GetPosition();
	Current.UserMontage.Reset();
	if (Current.bByRound)
	{
		// The round it's at begins anew.
		float LoopStart = 0.0f;
		float LoopEnd = 0.0f;
		Montage.GetSectionStartAndEndTime(Montage.GetSectionIndex(ModularWeaponSections::Loop), LoopStart, LoopEnd);
		Current.RoundTime = (LoopEnd - LoopStart) / Current.Speed;
		Current.EndTime = GetTime() + Current.RoundTime;
		if (CountRoundsLeft() > 0)
		{
			Rewind(Current, true);
			StartMotion(GetTime());
		}
		return;
	}

	// A swing in a section that it doesn't go on to never comes.
	const float End = FindEndOfSections(*Instance);
	Current.Marks.Swings.RemoveAll([End](const FFloatInterval& Swing) { return Swing.Min >= End; });
	for (FFloatInterval& Swing : Current.Marks.Swings)
	{
		Swing.Max = FMath::Min(Swing.Max, End);
	}
	Current.Length = End;
	Current.EndTime = GetTime() + (Current.Length - Position) / Current.Speed;
	if (Current.Marks.Moment.IsSet() && !Current.bMomentCame)
	{
		// One it has only just passed comes now, as Unreal still has to tell of it, and nobody hears that anymore.
		Current.MomentTime = GetTime() + FMath::Max(*Current.Marks.Moment - Position, 0.0f) / Current.Speed;
	}
}

void UModularWeaponPlayback::Rewind(const FPlay& Play, bool bPlaysAgain)
{
	USkeletalMeshComponent* Mesh = Play.WeaponMesh.Get();
	const UAnimSingleNodeInstance* Player = Mesh ? Mesh->GetSingleNodeInstance() : nullptr;
	if (!Player || Player->GetAnimationAsset() != Play.WeaponAnimation)
	{
		return;
	}

	Mesh->SetPosition(0.0f, false);
	if (bPlaysAgain)
	{
		Mesh->Play(false);
	}
	else
	{
		Mesh->Stop();
	}
}

void UModularWeaponPlayback::WarnWhenUnseen() const
{
	// Unreal counts a mesh as seen for a second after it was drawn. One that has only just appeared wasn't drawn yet, and that's no mistake.
	const USkeletalMeshComponent* Mesh = Current.UserMontage->AnimInstance->GetSkelMeshComponent();
	const AActor* User = Mesh->GetOwner();
	if (Mesh->VisibilityBasedAnimTickOption != EVisibilityBasedAnimTickOption::OnlyTickPoseWhenRendered || Mesh->bRecentlyRendered || User->GetGameTimeSinceCreation() <= 1.0f)
	{
		return;
	}
	if (ModularWeaponsLog::IsFirst(*User, *User->GetClass(), TEXT("OnlyTickPoseWhenRendered")))
	{
		UE_LOG(LogModularWeapons, Warning, TEXT("[Weapons] %s stands still in the middle of %s, as nobody sees them and their mesh only moves while it's seen. What it's for waits until then, such as a reload. Set the mesh's Visibility Based Anim Tick Option to Only Tick Montages when Not Rendered."),
			*GetNameSafe(User), *GetNameSafe(Current.UserMontage->Find()->Montage));
	}
}

void UModularWeaponPlayback::CutShort(const FPlay& Old) const
{
	for (const FStartedMontage& Started : { Old.UserMontage.Get(FStartedMontage()), Old.WeaponMontage })
	{
		FAnimMontageInstance* Instance = Started.Find();
		if (Instance && Instance->IsActive())
		{
			Instance->Stop(Instance->Montage->BlendOut);
		}
	}

	// A plain animation has nothing to blend to, so it goes back to its first frame.
	if (Old.WeaponMesh != Current.WeaponMesh)
	{
		Rewind(Old, false);
	}
}

TArray<UModularWeaponPlayback::FPlayedBit> UModularWeaponPlayback::TakePlayedBits(FPlay& Play, bool bHasEnded) const
{
	const double Last = Play.AskedAt;
	const bool bWasSent = Play.bWasSent;
	Play.bWasSent = false;
	if (!Play.UserMontage.IsSet())
	{
		// Past its end too, so the bit that is still in it gets its right share of the frame.
		Play.AskedAt = Play.Length - (Play.EndTime - GetTime()) * Play.Speed;
		return { FPlayedBit{ Last, Play.AskedAt, bWasSent } };
	}

	const UAnimMontage* Montage = Play.UserMontage->Montage.Get();
	if (Montage && bHasEnded)
	{
		// Unreal has let go of it already. In its last update it came to the end of its section.
		const double SectionEnd = FindSection(*Montage, Last).Max;
		return SectionEnd - Last > SamePlace ? TArray<FPlayedBit>{ FPlayedBit{ Last, SectionEnd, bWasSent } } : TArray<FPlayedBit>();
	}

	const FAnimMontageInstance* Instance = Play.UserMontage->Find();
	if (!Montage || !Instance)
	{
		return {};
	}

	const double Position = Instance->GetPosition();
	const double UpdateStart = Instance->GetPreviousPosition();
	const double Reached = UpdateStart + Instance->GetDeltaMoved();
	const bool bStoodStill = Reached == Play.Reached;
	Play.AskedAt = Position;
	Play.Reached = Reached;
	if (bStoodStill)
	{
		return { FPlayedBit{ Position, Position, bWasSent || Position != Last } };
	}

	// Its last update went on from Update Start. That's further along when there were several since then, such as with a Tick Interval, and somewhere
	// else when the game sent it there.
	const FFloatInterval Section = FindSection(*Montage, UpdateStart);
	const bool bGoesOn = UpdateStart > Last - SamePlace && Section.Min == FindSection(*Montage, Last).Min;
	const double Start = bGoesOn ? Last : UpdateStart;
	const bool bJumpedThere = bWasSent || !bGoesOn;
	if (FMath::IsNearlyEqual(Reached, Position, SamePlace))
	{
		return { FPlayedBit{ Start, Position, bJumpedThere } };
	}

	// It moved further than its section goes, so it went on in the next one, or in the same one again.
	if (Reached > Section.Max - SamePlace)
	{
		return { FPlayedBit{ Start, Section.Max, bJumpedThere }, FPlayedBit{ FindSection(*Montage, Position).Min, Position, true } };
	}

	// If not, the game has sent it elsewhere after that update. What it played until then counts, and what it plays from there on comes next time.
	Play.bWasSent = true;
	return { FPlayedBit{ Start, Reached, bJumpedThere } };
}

void UModularWeaponPlayback::ReachMoment()
{
	Current.bMomentCame = true;

	// A copy, as whoever hears of it can play something else here.
	const FSimpleDelegate OnMoment = Current.Events.OnMoment;
	OnMoment.ExecuteIfBound();
}

void UModularWeaponPlayback::Finish(bool bInterrupted)
{
	if (!bInterrupted && !Current.bMomentCame && !Current.bByRound)
	{
		const int32 Number = Current.Number;
		ReachMoment();
		if (Current.Number != Number)
		{
			return;
		}
	}

	// The montage on the weapon can still be in its Loop. Without anyone who counts the rounds, it goes on to its End.
	const FPlay Old = Current;
	Current.Events = FModularWeaponPlaybackEvents();
	UpdateLoop();
	Current = FPlay();
	Ended = bInterrupted ? FPlay() : Old;
	Ended.Events = FModularWeaponPlaybackEvents();
	EndMotion(bInterrupted || Old.UserMontage.IsSet() ? GetTime() : Old.EndTime, bInterrupted);
	Old.Events.OnEnded.ExecuteIfBound(bInterrupted);
	if (bInterrupted)
	{
		CutShort(Old);
	}
}

void UModularWeaponPlayback::HandleSectionChanged(UAnimMontage* Montage, FName Section, bool bLooped, int32 Number)
{
	if (IsUserMontage(Number) && Current.Section == ModularWeaponSections::Loop)
	{
		// Without a Weapon Moment in it, the round of this Loop goes in at its end.
		++Current.LoopsDone;
		if (Current.RoundsDone < Current.LoopsDone)
		{
			PutRoundIn();
		}
	}
	if (IsUserMontage(Number))
	{
		Current.Section = Section;
		UpdateLoop();
	}
	if (IsUserMontage(Number) && Current.Section == ModularWeaponSections::Loop)
	{
		Rewind(Current, true);
		StartMotion(GetTime());
	}
}

void UModularWeaponPlayback::HandleBlendingOut(UAnimMontage* Montage, bool bInterrupted, int32 Number)
{
	// One that blends out by itself still plays to its end.
	if (bInterrupted)
	{
		HandleEnded(Montage, true, Number);
	}
}

void UModularWeaponPlayback::HandleEnded(UAnimMontage* Montage, bool bInterrupted, int32 Number)
{
	if (IsUserMontage(Number))
	{
		Finish(bInterrupted);
	}
}

double UModularWeaponPlayback::GetTime() const
{
	return CastChecked<UModularWeapon>(GetOuter())->GetWeaponComponent()->GetTime();
}
