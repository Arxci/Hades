#include "Parts/ModularWeaponRecoil.h"

#include "Camera/PlayerCameraManager.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"

#include "Actions/ModularWeaponAction.h"
#include "ModularWeapon.h"
#include "ModularWeaponComponent.h"
#include "ModularWeaponRules.h"

namespace
{
	/** How far it is from one view to another: up and to the right, in degrees. */
	FVector2D GetTurn(const FRotator& From, const FRotator& To)
	{
		const FRotator Turn = (To - From).GetNormalized();
		return FVector2D(Turn.Pitch, Turn.Yaw);
	}

	/** Turns a view as far as the player's camera lets it, and returns how far that was. */
	FVector2D TurnView(FRotator& View, const FVector2D& Turn, const APlayerController& Player)
	{
		const FRotator OldView = View;
		View += FRotator(Turn.X, Turn.Y, 0.0);
		if (APlayerCameraManager* Camera = Player.PlayerCameraManager)
		{
			Camera->LimitViewPitch(View, Camera->ViewPitchMin, Camera->ViewPitchMax);
		}
		return GetTurn(OldView, View);
	}

	/** Lets time pass for something that takes so many more seconds. Returns what's left of that time once it's over. */
	float PassTime(float& SecondsLeft, float Seconds)
	{
		const float Passed = FMath::Min(SecondsLeft, Seconds);
		SecondsLeft -= Passed;
		return Seconds - Passed;
	}
}


void UModularWeaponRecoil::Kick_Implementation(const FModularAttack& Attack)
{
}

void UModularWeaponRecoil::OnTick_Implementation(float DeltaSeconds)
{
}


void UModularWeaponRecoil_ViewKick::Kick_Implementation(const FModularAttack& Attack)
{
	const APlayerController* Player = FindPlayer();
	if (!Player)
	{
		return;
	}

	CatchUp(*Player);
	const double ToTheRight = FMath::FRandRange(-1.0, 1.0) * GetNumber(Sideways);
	KickLeft += FVector2D(GetNumber(Up), ToTheRight) * GetWeaponComponent()->GetTagMultiplier(Multipliers);
	KickSecondsLeft = FMath::Max(KickTime, 0.0f);

	// What comes back waits until the kick is over, and then has its whole time again.
	DelaySecondsLeft = FMath::Max(RecoveryDelay, 0.0f);
	RecoverySecondsLeft = RecoveryTime;
}

void UModularWeaponRecoil_ViewKick::OnTick_Implementation(float DeltaSeconds)
{
	APlayerController* Player = FindPlayer();
	if (!Player)
	{
		return;
	}

	CatchUp(*Player);
	if (KickLeft.IsZero() && RecoveryLeft.IsZero())
	{
		return;
	}

	// Only what the view really turned comes back, which is less where it can't go further.
	FRotator View = LastView + FRotator(Owed.X, Owed.Y, 0.0);
	const FVector2D Kicked = KickLeft * ModularWeaponRules::GetShareOfRest(DeltaSeconds, KickSecondsLeft);
	KickLeft -= Kicked;
	RecoveryLeft -= TurnView(View, Kicked, *Player) * Recovery;

	// The part of the frame after the kick and the delay are over already belongs to the way back.
	const float SecondsAfter = PassTime(DelaySecondsLeft, PassTime(KickSecondsLeft, DeltaSeconds));
	if (SecondsAfter > 0.0f)
	{
		const FVector2D Recovered = RecoveryLeft * ModularWeaponRules::GetShareOfRest(SecondsAfter, RecoverySecondsLeft);
		RecoveryLeft -= Recovered;
		RecoverySecondsLeft -= SecondsAfter;
		TurnView(View, Recovered, *Player);
	}

	// Unreal leaves out turns as tiny as those at a very high frame rate, so the next frame makes up for them. More than that is the game's own
	// limit.
	Player->SetControlRotation(View);
	const FRotator NewView = Player->GetControlRotation();
	const FVector2D LeftOut = GetTurn(NewView, View);
	Owed = LeftOut.GetAbsMax() < 0.01 ? LeftOut : FVector2D::ZeroVector;
	TellOthers(GetTurn(LastView, NewView));
	LastView = NewView;
}

APlayerController* UModularWeaponRecoil_ViewKick::FindPlayer() const
{
	const APawn* Pawn = Cast<APawn>(GetUser());
	return Pawn ? Cast<APlayerController>(Pawn->GetController()) : nullptr;
}

void UModularWeaponRecoil_ViewKick::CatchUp(const APlayerController& Player)
{
	const FRotator View = Player.GetControlRotation();
	const UModularWeaponComponent& Component = *GetWeaponComponent();
	if (LastTime < Component.GetLastFrameTime() - UE_KINDA_SMALL_NUMBER)
	{
		KickLeft = FVector2D::ZeroVector;
		RecoveryLeft = FVector2D::ZeroVector;
		Owed = FVector2D::ZeroVector;
	}
	else
	{
		const FVector2D PlayerTurned = GetTurn(LastView, View);
		RecoveryLeft.X = ModularWeaponRules::GetRecoveryLeft(RecoveryLeft.X, PlayerTurned.X);
		RecoveryLeft.Y = ModularWeaponRules::GetRecoveryLeft(RecoveryLeft.Y, PlayerTurned.Y);
	}
	LastView = View;
	LastTime = Component.GetTime();
}

void UModularWeaponRecoil_ViewKick::TellOthers(const FVector2D& Turned) const
{
	for (const UModularWeapon* Weapon : GetWeaponComponent()->GetWeapons())
	{
		for (UModularWeaponAction* Action : Weapon->GetActions())
		{
			const UModularWeaponAction_Attack* Attack = Cast<UModularWeaponAction_Attack>(Action);
			UModularWeaponRecoil_ViewKick* Other = Attack ? Cast<UModularWeaponRecoil_ViewKick>(Attack->Recoil) : nullptr;
			if (Other && Other != this)
			{
				Other->LastView += FRotator(Turned.X, Turned.Y, 0.0);
			}
		}
	}
}


#if WITH_EDITOR
#define LOCTEXT_NAMESPACE "ModularWeaponRecoil"

void UModularWeaponRecoil_ViewKick::Validate(FDataValidationContext& Context) const
{
	Super::Validate(Context);

	// Below 0 is fine here, as it turns the view down.
	const auto IsNothing = [](const FModularNumber& Number) { return Number.Value == 0.0f && !Number.Stat.IsValid(); };
	if (IsNothing(Up) && IsNothing(Sideways))
	{
		AddWarning(Context, LOCTEXT("NoKick", "Up and Sideways are 0, so it doesn't turn the view. Set how far each attack turns it, or clear the attack's Recoil."));
	}
}

#undef LOCTEXT_NAMESPACE
#endif // WITH_EDITOR
