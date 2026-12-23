#pragma once

#include "CoreMinimal.h"

#include "Components/PrimitiveComponent.h"
#include "Engine/EngineTypes.h"
#include "GameplayEffect.h"
#include "GameplayTagContainer.h"

#include "ModularDamageTags.h"
#include "ModularHitReceiverComponent.h"
#include "ModularHitTypes.h"

/** The rules hits follow, as plain functions that need no world, so tests can call them. */
namespace ModularDamageRules
{
	/** An amount or a multiplier kept at 0 or more. One that isn't a number counts as 0, and an endless one as the largest number there is. */
	inline float ClampAmount(float Amount)
	{
		return FMath::IsNaN(Amount) ? 0.0f : FMath::Clamp(Amount, 0.0f, MAX_flt);
	}

	/** What By Distance multiplies an amount by at a distance in centimeters. An empty curve keeps the full amount. */
	inline float GetDistanceMultiplier(const FRuntimeFloatCurve& ByDistance, float Distance)
	{
		const FRichCurve* Curve = ByDistance.GetRichCurveConst();
		return Curve->IsEmpty() ? 1.0f : Curve->Eval(Distance);
	}

	/** What a hit effect does at one place, before bonuses and resistances: its Amount, times strength, distance and hit zone. */
	inline float GetAmountAtPlace(const FModularHitEffect& HitEffect, float Strength, float Distance, float ZoneMultiplier)
	{
		// Each is kept at 0 or more on its own, so two below 0 never make an amount.
		const float Amount = ClampAmount(HitEffect.Amount) * ClampAmount(Strength) * ClampAmount(GetDistanceMultiplier(HitEffect.ByDistance, Distance));
		return ClampAmount(HitEffect.bUseHitZones ? Amount * ClampAmount(ZoneMultiplier) : Amount);
	}

	/** Whether a hit effect with this Chance works, for a roll from 0 to 1. At 1 it always does, even for a roll of exactly 1. */
	inline bool PassesChance(float Chance, float Roll)
	{
		return Chance >= 1.0f || Roll < Chance;
	}

	/** Whether Who takes in a target: the user, someone on the user's team, or anyone else. */
	inline bool MatchesWho(EModularHitWho Who, bool bIsUser, bool bIsOnUsersTeam)
	{
		switch (Who)
		{
		case EModularHitWho::Anyone:
			return true;
		case EModularHitWho::AnyoneButUser:
			return !bIsUser;
		case EModularHitWho::Enemies:
			return !bIsUser && !bIsOnUsersTeam;
		case EModularHitWho::Friends:
			return bIsUser || bIsOnUsersTeam;
		case EModularHitWho::User:
			return bIsUser;
		}
		return false;
	}

	/** The first zone that names a component, by the component's name or one of its tags. INDEX_NONE when none does. */
	inline int32 FindZoneByComponent(const TArray<FModularHitZone>& Zones, FName ComponentName, const TArray<FName>& ComponentTags)
	{
		return Zones.IndexOfByPredicate([ComponentName, &ComponentTags](const FModularHitZone& Zone)
		{
			return Zone.Components.ContainsByPredicate([ComponentName, &ComponentTags](FName Name)
			{
				return !Name.IsNone() && (Name == ComponentName || ComponentTags.Contains(Name));
			});
		});
	}

	/**
	 * The zone that names a bone, or else the nearest bone above it. INDEX_NONE when none does.
	 * @param GetParentBone Gives the bone above a bone, and None for the topmost.
	 */
	inline int32 FindZoneByBone(const TArray<FModularHitZone>& Zones, FName Bone, TFunctionRef<FName(FName)> GetParentBone)
	{
		for (; !Bone.IsNone(); Bone = GetParentBone(Bone))
		{
			const int32 Index = Zones.IndexOfByPredicate([Bone](const FModularHitZone& Zone) { return Zone.Bones.Contains(Bone); });
			if (Index != INDEX_NONE)
			{
				return Index;
			}
		}
		return INDEX_NONE;
	}

	/**
	 * Whether an amount came down to 0, so its effect isn't applied, such as fire on someone immune to it. An amount that started at 0 didn't,
	 * such as a stun's, nor did one whose effect Modify Hit added.
	 * @param Started Every hit effect that works on the target, with the Amount it started with.
	 */
	inline bool CameDownToZero(const FModularHitAmount& Amount, const TArray<FModularHitAmount>& Started)
	{
		if (Amount.Amount > 0.0f)
		{
			return false;
		}
		const FModularHitAmount* Same = Started.FindByPredicate([&Amount](const FModularHitAmount& Other) { return Other.Effect == Amount.Effect && Other.Kinds == Amount.Kinds; });
		if (Same)
		{
			return Same->Amount > 0.0f;
		}
		// Modify Hit can have changed its kinds, such as to tell others that a burn was blocked.
		return Started.ContainsByPredicate([&Amount](const FModularHitAmount& Other) { return Other.Effect == Amount.Effect && Other.Amount > 0.0f; });
	}

	/**
	 * Whether a part is only a trigger, such as the sphere around someone that picks things up or sees others: it overlaps some of the engine's own
	 * kinds of objects and blocks none, or it's only there to notice pawns, as with Unreal's profile OverlapOnlyPawn, which blocks the world.
	 */
	inline bool IsTrigger(const UPrimitiveComponent& Part)
	{
		// A pawn's own capsule can let other pawns through too, but its kind of object says that it's a body.
		const FCollisionResponseContainer& Responses = Part.GetCollisionResponseToChannels();
		const ECollisionChannel Kind = Part.GetCollisionObjectType();
		if (Part.GetCollisionEnabled() == ECollisionEnabled::QueryOnly && (Kind == ECC_WorldStatic || Kind == ECC_WorldDynamic) && Responses.GetResponse(ECC_Pawn) == ECR_Overlap)
		{
			return true;
		}

		bool bOverlaps = false;
		for (const ECollisionChannel Channel : { ECC_WorldStatic, ECC_WorldDynamic, ECC_Pawn, ECC_PhysicsBody, ECC_Vehicle, ECC_Destructible })
		{
			const ECollisionResponse Response = Responses.GetResponse(Channel);
			if (Response == ECR_Block)
			{
				return false;
			}
			bOverlaps |= Response == ECR_Overlap;
		}
		return bOverlaps;
	}

	/**
	 * Whether an effect can't take a hit's amount, although it changes something, such as a fixed 30 damage. A Set By Caller magnitude with
	 * Hit.Amount takes it, and a Custom Calculation Class or an Execution might.
	 */
	inline bool IgnoresAmount(const UGameplayEffect& Effect)
	{
		const auto MightTakeAmount = [](const FGameplayEffectModifierMagnitude& Magnitude)
		{
			const EGameplayEffectMagnitudeCalculation Type = Magnitude.GetMagnitudeCalculationType();
			return Type == EGameplayEffectMagnitudeCalculation::CustomCalculationClass
				|| (Type == EGameplayEffectMagnitudeCalculation::SetByCaller && Magnitude.GetSetByCallerFloat().DataTag == ModularDamageTags::Hit_Amount);
		};

		if (Effect.Modifiers.IsEmpty() || !Effect.Executions.IsEmpty())
		{
			return false;
		}
		if (Effect.DurationPolicy == EGameplayEffectDurationType::HasDuration && (MightTakeAmount(Effect.DurationMagnitude) || MightTakeAmount(Effect.MaxDurationMagnitude)))
		{
			return false;
		}
		return !Effect.Modifiers.ContainsByPredicate([&MightTakeAmount](const FGameplayModifierInfo& Modifier) { return MightTakeAmount(Modifier.ModifierMagnitude); });
	}
}
