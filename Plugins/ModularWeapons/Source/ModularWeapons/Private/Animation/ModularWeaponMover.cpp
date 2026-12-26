#include "Animation/ModularWeaponMover.h"

#include "Components/SceneComponent.h"
#include "GameFramework/Actor.h"

#include "ModularWeaponTypes.h"

namespace
{
	/** The nearest turn at which a weapon stands as it does in its own place, such as 360 degrees for one that was spun around. */
	FVector FindUprightTurn(const FVector& Turn)
	{
		return Turn.GridSnap(360.0);
	}
}


FModularWeaponMover::FWay::FWay(const FWay& Old, double Time)
	: Moves(Time, Old.Moves.GetPlace(Time), Old.Moves.GetSpeed(Time))
	, Turns(Time, Old.Turns.GetPlace(Time) - FindUprightTurn(Old.Turns.GetPlace(Time)), Old.Turns.GetSpeed(Time))
{
}

void FModularWeaponMover::FWay::Add(double Time, const FModularWeaponPose& Pose)
{
	Moves.Add(Time, Pose.Move);
	Turns.Add(Time, Pose.Turn.Euler());
}

FQuat FModularWeaponMover::FWay::GetTurn(double Time) const
{
	return FRotator::MakeFromEuler(Turns.GetPlace(Time)).Quaternion();
}

void FModularWeaponMover::Play(const FModularWeaponMotion& Played, double Speed, double Time, bool bFromHere)
{
	// By their times, in whatever order they are listed.
	TArray<FModularWeaponTimedPose> Poses = Played.Poses;
	Poses.StableSort([](const FModularWeaponTimedPose& Left, const FModularWeaponTimedPose& Right) { return Left.Time < Right.Time; });

	Motion = FWay(Motion, Time);
	ReturnSeconds = FMath::Max(Played.ReturnTime, 0.0f) / Speed;
	for (const FModularWeaponTimedPose& Pose : Poses)
	{
		if (Pose.Time > 0.0f || !bFromHere)
		{
			Motion.Add(Time + FMath::Max(Pose.Time, 0.0f) / Speed, Pose);
		}
	}
}

void FModularWeaponMover::Release(double Time)
{
	const auto GoHome = [this, Time](ModularWeaponRules::FPlaceWay& Way, const FVector& Home)
	{
		if (Time > Way.GetEndTime())
		{
			// It has stayed there until now.
			Way.Add(Time, Way.GetEnd());
		}
		Way.Add(Way.GetEndTime() + ReturnSeconds, Home, Way.IsOnLastBit(Time));
	};
	GoHome(Motion.Moves, FVector::ZeroVector);
	GoHome(Motion.Turns, FindUprightTurn(Motion.Turns.GetEnd()));
}

void FModularWeaponMover::CutShort(double Time)
{
	Motion = FWay(Motion, Time);
	Motion.Add(Time + ReturnSeconds, FModularWeaponPose());
}

void FModularWeaponMover::Raise(const FModularWeaponPose& Pose, double Seconds, double Time)
{
	Raised = FWay(Raised, Time);
	Raised.Add(Time + Seconds, Pose);
}

bool FModularWeaponMover::HasToMove(double Time) const
{
	const auto IsAway = [Time](const FWay& Way) { return !Way.Moves.GetPlace(Time).IsZero() || !Way.Turns.GetPlace(Time).IsZero(); };
	return Mount.IsValid() || IsAway(Motion) || IsAway(Raised);
}

void FModularWeaponMover::Move(const TArray<USceneComponent*>& Parts, double Time)
{
	if (Parts.IsEmpty())
	{
		return;
	}

	// The first part can hang elsewhere by now, such as one that was made anew.
	const USceneComponent& First = *Parts[0];
	USceneComponent* Mounted = Mount.Get();
	const bool bIsMounted = Mounted && First.GetAttachParent() == Mounted;
	USceneComponent* Parent = bIsMounted ? Mounted->GetAttachParent() : First.GetAttachParent();
	const FName Socket = bIsMounted ? Mounted->GetAttachSocketName() : First.GetAttachSocketName();
	if (!Parent)
	{
		return;
	}
	if (!Mounted)
	{
		AActor* User = Parent->GetOwner();
		Mounted = NewObject<USceneComponent>(User, MakeUniqueObjectName(User, USceneComponent::StaticClass(), TEXT("WeaponMotion")), RF_Transient);
		Mounted->SetupAttachment(Parent, Socket);
		Mounted->RegisterComponent();
		Mount = Mounted;
	}
	else if (!bIsMounted)
	{
		Mounted->AttachToComponent(Parent, FAttachmentTransformRules::KeepRelativeTransform, Socket);
	}
	for (USceneComponent* Part : Parts)
	{
		if (Part->GetAttachParent() == Parent && Part->GetAttachSocketName() == Socket)
		{
			Part->AttachToComponent(Mounted, FAttachmentTransformRules::KeepRelativeTransform);
		}
	}

	// A giant's weapon moves as far as the giant is large. The scale of a single bone doesn't count, as some skeletons have a strange one.
	const FVector Unscaled = FTransform::GetSafeScaleReciprocal(Parent->GetSocketTransform(Socket, RTS_Component).GetScale3D());
	const FVector Moved = (Motion.Moves.GetPlace(Time) + Raised.Moves.GetPlace(Time)) * Unscaled;
	const FQuat Turned = Motion.GetTurn(Time) * Raised.GetTurn(Time);
	const FVector Origin = First.GetRelativeLocation();
	Mounted->SetRelativeLocationAndRotation(Origin + Moved - Turned.RotateVector(Origin), Turned);
}

void FModularWeaponMover::Reset()
{
	if (USceneComponent* Mounted = Mount.Get())
	{
		// A copy, as each of them leaves the list.
		const TArray<TObjectPtr<USceneComponent>> Parts = Mounted->GetAttachChildren();
		for (USceneComponent* Part : Parts)
		{
			if (IsValid(Part) && Mounted->GetAttachParent())
			{
				Part->AttachToComponent(Mounted->GetAttachParent(), FAttachmentTransformRules::KeepRelativeTransform, Mounted->GetAttachSocketName());
			}
		}
		Mounted->DestroyComponent();
	}
	*this = FModularWeaponMover();
}
