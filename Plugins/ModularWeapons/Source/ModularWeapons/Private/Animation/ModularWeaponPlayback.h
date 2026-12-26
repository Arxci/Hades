#pragma once

#include "CoreMinimal.h"

#include "UObject/Object.h"

#include "Animation/ModularWeaponMarks.h"
#include "Animation/ModularWeaponMover.h"
#include "ModularWeaponTypes.h"

#include "ModularWeaponPlayback.generated.h"

class UAnimationAsset;
class UAnimInstance;
class UAnimMontage;
class UAnimSequenceBase;
class UModularWeapon;
class UModularWeaponAction_Aim;
class USceneComponent;
class USkeletalMeshComponent;
struct FAnimMontageInstance;
struct FAnimNotifyEventReference;


/** The sections a montage needs to play one round at a time: Start, then Loop once for each round, then End. */
namespace ModularWeaponSections
{
	inline const FName Start = TEXT("Start");
	inline const FName Loop = TEXT("Loop");
	inline const FName End = TEXT("End");
}


/** What to tell whoever plays an animation. */
struct FModularWeaponPlaybackEvents
{
	/** It reached its Weapon Moment. One that never came comes right before the end, unless something cut it short. */
	FSimpleDelegate OnMoment;

	/** It ended. Interrupted, something cut it short. */
	TDelegate<void(bool)> OnEnded;

	/**
	 * The rounds still to go, to play one round at a time: On Moment is told once for each, until none are left. It has to get to 0 at some point.
	 * Unbound, it all plays once.
	 */
	TDelegate<int32()> CountRounds;
};


/** A part of the time from one frame to the next in which a swing can hit. */
struct FModularWeaponSwingPart
{
	/** From where to where in that time: 0 is the frame before, and 1 is now. */
	double Start = 0.0;
	double End = 1.0;

	/** Another swing begins with it, which can hit everyone again. */
	bool bIsNew = false;
};


/**
 * Plays an animation of a weapon on its user and on the weapon, and tells when its Weapon Moment comes and when it ends. A weapon and what's
 * attached to it share one, so only one of their animations plays at a time.
 */
UCLASS()
class UModularWeaponPlayback : public UObject
{
	GENERATED_BODY()

public:
	/**
	 * Plays an animation instead of what still plays. Whoever played that hears that it was cut short, unless it's them again.
	 * Returns whether a Weapon Moment lies ahead. An animation that takes no time has ended already then.
	 * @param Weapon The weapon it's of, which can be one that's attached.
	 */
	bool Play(const UModularWeapon& Weapon, const FModularWeaponAnimation& Animation, float SpeedMultiplier, const UObject& Listener, const FModularWeaponPlaybackEvents& Events);

	/** Cuts short what plays for someone, without telling them. */
	void Stop(const UObject& Listener);

	/** Lets what plays for someone go on to its end, without telling them any more. */
	void LetGo(const UObject& Listener);

	/** Ends what is over. The Weapon Component calls it each frame. */
	void Tick();

	/** Takes a Weapon Moment notify, if it's one of the montage that plays now. */
	bool HandleWeaponMoment(const USkeletalMeshComponent* Mesh, const UAnimSequenceBase* Animation, const FAnimNotifyEventReference& EventReference);

	/**
	 * When a swing could hit since the last time someone asked, in order, by the marks in what plays for them. The last bit of an animation that has
	 * ended by itself in the meantime counts too. It goes by where the animation is and not by its notifies, as Unreal sends those only once a frame.
	 */
	TArray<FModularWeaponSwingPart> TakeSwingParts(const UObject& Listener);

	/** When what plays for someone ends, as far as that can be told now. It's now when nothing does. */
	double GetEndTime(const UObject& Listener) const;

	/** Moves the weapon as a whole, by the Motion of what plays and by its Aim. The Weapon Component calls it each frame while it's out. */
	void MoveWeapon();

	/** Keeps the weapon where its Draw starts, such as below the view, until that can play. */
	void WaitAtStart(const FModularWeaponMotion& Motion);

	/** Leaves the weapon in its own place, as it's away. */
	void ResetMotion();

private:
	/** A montage that was started here. Unreal gives each start a number, which tells it from the same montage started again. */
	struct FStartedMontage
	{
		TWeakObjectPtr<UAnimInstance> AnimInstance;
		TWeakObjectPtr<const UAnimMontage> Montage;
		int32 InstanceID = INDEX_NONE;

		FAnimMontageInstance* Find() const;

		/** Only one with a Start, a Loop and an End that isn't blending out. Unreal would play that one again as its sections change. */
		FAnimMontageInstance* FindWithSections() const;
	};

	/** What plays now. */
	struct FPlay
	{
		/** Tells it from what played before. 0 is nothing. */
		int32 Number = 0;

		TWeakObjectPtr<const UObject> Listener;
		FModularWeaponPlaybackEvents Events;
		bool bMomentCame = false;

		/** It's over when this is. Without one, it's over at its End Time. */
		TOptional<FStartedMontage> UserMontage;
		double EndTime = 0.0;

		/** When its Weapon Moment comes, once its montage gave way to another weapon's. */
		TOptional<double> MomentTime;

		/** What plays on the weapon: a montage, or a plain animation on this mesh. */
		FStartedMontage WeaponMontage;
		TWeakObjectPtr<USkeletalMeshComponent> WeaponMesh;
		TWeakObjectPtr<UAnimationAsset> WeaponAnimation;

		/** It plays one round at a time. Without a montage on the user, each round takes this long, and its End Time is that of the next one. */
		bool bByRound = false;
		double RoundTime = 0.0;

		/** How the weapon moves as a whole, and how fast. Round by round, it goes through that again with each of them. */
		FModularWeaponMotion Motion;
		double MotionSpeed = 1.0;

		/** The section the user's montage last went to. */
		FName Section;

		/** The rounds that went in, and how often the user's montage came to the end of its Loop. */
		int32 RoundsDone = 0;
		int32 LoopsDone = 0;

		/** What the user's montage marks. Without one, a swing can hit for as long as it plays. */
		FModularWeaponMarks Marks;

		/**
		 * How fast its own time goes, and how long it is in that while it plays without a montage on the user. It's the speed it started with, and not
		 * the one of a montage that stands still for a moment, such as in a hit stop.
		 */
		double Speed = 1.0;
		double Length = 0.0;

		/** Where it was, in its own time, when someone last asked for its swings, and which of them it was in then. */
		double AskedAt = 0.0;
		int32 Swing = INDEX_NONE;

		/**
		 * Where the last update of the user's montage had come to by then. The game can have sent it elsewhere after that, such as by a notify, and
		 * nothing has played from there yet.
		 */
		double Reached = 0.0;
		bool bWasSent = false;
	};

	/** A bit of an animation that played, in the animation's own time. */
	struct FPlayedBit
	{
		double Start = 0.0;
		double End = 0.0;

		/** It doesn't go on from the bit before it, such as at the start of a section, or where the game has sent it. */
		bool bJumpedThere = false;
	};

	/** Finds nothing afterwards when the mesh can't play montages. */
	static FStartedMontage StartMontage(const USkeletalMeshComponent* Mesh, UAnimMontage& Montage, float Speed);
	void PlayOnUser(const UModularWeapon& Weapon, UAnimMontage& Montage, float Speed);
	void PlayOnWeapon(const UModularWeapon& Weapon, UAnimationAsset& Animation, float Speed);

	/** Goes round by round from here, unless the user's montage doesn't have the sections for it. That one plays once, for a single round. */
	void BeginRounds();

	/** Puts one round in, if any are left. */
	void PutRoundIn();
	int32 CountRoundsLeft() const;

	/** Sends the montages back into their Loop, or on to their End, by how many rounds are left. */
	void UpdateLoop();

	/** Reaches the Weapon Moment of what plays without a montage on the user, goes on with its next round, or ends it. */
	void TickTime();

	/**
	 * Goes on by time from here when another weapon starts a montage that takes the place of the one on the user. Unreal plays one at a time in a
	 * slot group, and a shot or a reload isn't lost because of that, such as with a pistol in each hand.
	 */
	void GiveWay(const UAnimInstance& AnimInstance, const UAnimMontage& NewMontage);

	/** Takes a plain animation on the weapon back to its first frame, to play again from there or to wait. */
	static void Rewind(const FPlay& Play, bool bPlaysAgain);

	/** Says so when the montage on the user stands still because nobody sees them. */
	void WarnWhenUnseen() const;

	/** Ends what is left of something that played, but for what the new one has replaced already. */
	void CutShort(const FPlay& Old) const;

	/** Goes through the Motion of what plays now, from this time on. */
	void StartMotion(double Time);

	/** Goes back from the Motion of what is over. From one that was cut short, it does so at once, and else after its last pose. */
	void EndMotion(double Time, bool bCutShort);

	/** What hangs on the user, of the weapon and of what's attached to it: a mesh of its own, or the actor it's in, such as a Look. */
	TArray<USceneComponent*> FindParts() const;

	/** What has played since the last time someone asked for it, in order. One of no length is an animation that stands still, such as in a hit stop. */
	TArray<FPlayedBit> TakePlayedBits(FPlay& Play, bool bHasEnded) const;

	void ReachMoment();
	void Finish(bool bInterrupted);
	void HandleSectionChanged(UAnimMontage* Montage, FName Section, bool bLooped, int32 Number);
	void HandleBlendingOut(UAnimMontage* Montage, bool bInterrupted, int32 Number);
	void HandleEnded(UAnimMontage* Montage, bool bInterrupted, int32 Number);

	/** Whether what a montage tells is about the one on the user now, and not about one from before. */
	bool IsUserMontage(int32 Number) const { return Current.Number == Number && Current.UserMontage.IsSet(); }
	double GetTime() const;

	FPlay Current;

	/** What last ended by itself, for a swing that still has to look at its last bit. */
	FPlay Ended;
	int32 LastNumber = 0;

	FModularWeaponMover Mover;

	/** It goes through the Motion of something that isn't over yet. */
	bool bMotionPlays = false;

	/** The Aim that raises the weapon. It's kept until the weapon goes back down, also when it was taken away with what's attached. */
	UPROPERTY(Transient)
	TObjectPtr<const UModularWeaponAction_Aim> RaisedBy;
};
