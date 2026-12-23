#include "ModularDamageLibrary.h"

#include "AbilitySystemBlueprintLibrary.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "CollisionQueryParams.h"
#include "Components/PrimitiveComponent.h"
#include "Engine/OverlapResult.h"
#include "Engine/World.h"
#include "GameFramework/Controller.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerState.h"
#include "GameplayEffect.h"
#include "GameplayTagAssetInterface.h"
#include "UObject/ObjectKey.h"

#include "ModularDamage.h"
#include "ModularDamageLog.h"
#include "ModularDamageRules.h"
#include "ModularDamageSet.h"
#include "ModularDamageTags.h"
#include "ModularHitReceiverComponent.h"

namespace
{
	/** One place where a hit touches its target. A blast has one, and a shotgun one for each of its rays. */
	struct FHitPlace
	{
		/** Where, as far as the caller knows. */
		FHitResult HitResult;

		/** How far it is from where the hit started, for By Distance. */
		float Distance = 0.0f;

		/** The hit zone it's in, and what that zone multiplies amounts by. */
		FGameplayTag Zone;
		float ZoneMultiplier = 1.0f;

		/** What all the hit effects do here together, to tell which place counts the most. */
		float Total = 0.0f;
	};

	/** What one hit effect does in one hit zone, for all the places in it together. */
	struct FZoneAmount
	{
		FGameplayTag Zone;
		int32 Places = 0;

		/** The first of those places, for the log. */
		const FHitPlace* FirstPlace = nullptr;

		/** What it does there, before the user's multiplier and the target's, such as a bonus and a resistance. */
		float Amount = 0.0f;
		float Dealt = 1.0f;
		float Taken = 1.0f;
	};

	/** Someone a blast reaches, and what of them is nearest to its middle. */
	struct FBlastTarget
	{
		AActor* Actor = nullptr;
		UPrimitiveComponent* Part = nullptr;

		/** The nearest point of that part, and how far it is. */
		FVector Point = FVector::ZeroVector;
		float Distance = TNumericLimits<float>::Max();
	};

	/** How many hits are being applied right now, each one a reaction to the one before, such as thorns. */
	int32 HitsUnderWay = 0;

	/**
	 * Enough for a long row of barrels that set each other off, and few enough to stop two whose thorns answer each other before Unreal does: at
	 * 120 Blueprint calls within each other it stops every Blueprint until the next frame, and each of these hits can take 4 to 7 of them.
	 */
	constexpr int32 MaxHitsUnderWay = 16;

	/**
	 * Set once hits answered each other that deep: the rest of what the first of them set off is left out too. Without it, three who answer every
	 * hit with a blast would double their hits at each step, and the game would hang.
	 */
	bool bTooManyAnswers = false;

	/** An actor's name, for the log. */
	FString NameActor(const AActor* Actor)
	{
		return Actor ? Actor->GetName() : FString(TEXT("no one"));
	}

	/** An effect's name and what kind it is, such as GE_Damage_C (Damage.Type.Fire), for the log. */
	FString NameEffect(const UClass* Effect, const FGameplayTagContainer& Kinds)
	{
		const FString Name = Effect ? Effect->GetName() : FString(TEXT("No effect"));
		return Kinds.IsEmpty() ? Name : FString::Printf(TEXT("%s (%s)"), *Name, *Kinds.ToStringSimple());
	}

	/** Every kind a hit effect is of: its Kinds, and the asset tags its effect has on its own. */
	FGameplayTagContainer FindKinds(const FModularHitEffect& HitEffect)
	{
		FGameplayTagContainer Kinds = HitEffect.Kinds;
		if (HitEffect.Effect)
		{
			Kinds.AppendTags(HitEffect.Effect->GetDefaultObject<UGameplayEffect>()->GetAssetTags());
		}
		return Kinds;
	}

	/** The line of the log that tells how a hit effect's amount in one hit zone came about. */
	void LogZoneAmount(const FString& Name, const FModularHitEffect& HitEffect, const FZoneAmount& ZoneAmount, float Amount, const AActor* Target)
	{
		const FHitPlace& Place = *ZoneAmount.FirstPlace;
		const UPrimitiveComponent* Part = Place.HitResult.GetComponent();
		const FString From = ZoneAmount.Places > 1 ? FString::Printf(TEXT("from %d rays"), ZoneAmount.Places) : FString::Printf(TEXT("at %.0f cm"), Place.Distance);
		FString Where = TEXT("in no hit zone");
		if (!HitEffect.bUseHitZones)
		{
			Where = TEXT("with Use Hit Zones off");
		}
		else if (ZoneAmount.Zone.IsValid())
		{
			Where = TEXT("in hit zone ") + ZoneAmount.Zone.ToString();
		}
		else if (Part && Part->GetOwner() == Target)
		{
			// The names a hit zone would need to take it in.
			const FName Bone = Place.HitResult.BoneName;
			Where += FString::Printf(TEXT(" (component %s%s)"), *Part->GetName(), *(Bone.IsNone() ? FString() : TEXT(", bone ") + Bone.ToString()));
		}
		UE_LOG(LogModularDamage, Display, TEXT("[Damage]   %s: Amount %g, %s, %s, gives %g, x %g for the user's bonuses, x %g for the target's resistances: %g."),
			*Name, HitEffect.Amount, *From, *Where, ZoneAmount.Amount, ZoneAmount.Dealt, ZoneAmount.Taken, Amount);
	}

	/** Null for no one, for someone without an ability system, and for someone who was destroyed. */
	UAbilitySystemComponent* FindAbilitySystem(const AActor* Actor)
	{
		UAbilitySystemComponent* AbilitySystem = IsValid(Actor) ? UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Actor) : nullptr;
		return IsValid(AbilitySystem) ? AbilitySystem : nullptr;
	}

	/** The tags of an actor: its ability system's, and its own when its class keeps some. */
	FGameplayTagContainer FindTags(const AActor* Actor)
	{
		FGameplayTagContainer Tags;
		if (const IGameplayTagAssetInterface* TagOwner = Cast<IGameplayTagAssetInterface>(Actor))
		{
			TagOwner->GetOwnedGameplayTags(Tags);
		}
		if (const UAbilitySystemComponent* AbilitySystem = FindAbilitySystem(Actor))
		{
			Tags.AppendTags(AbilitySystem->GetOwnedGameplayTags());
		}
		return Tags;
	}

	/** Whether a team takes the target for a friend. Someone without a team has none: asked, Unreal would call two of them friends. */
	bool IsFriendOf(FGenericTeamId Team, const AActor* Target)
	{
		const FGenericTeamId TargetTeam = UModularDamageLibrary::FindTeam(Target);
		return Team != FGenericTeamId::NoTeam && TargetTeam != FGenericTeamId::NoTeam && FGenericTeamId::GetAttitude(Team, TargetTeam) == ETeamAttitude::Friendly;
	}

	/** What an attribute of the Damage Set multiplies a hit with these tags by. 1 for no one, and for someone without the set. */
	float FindMultiplier(const AActor* Actor, const FGameplayAttribute& Attribute, const FGameplayTagContainer& SourceTags, const FGameplayTagContainer& TargetTags)
	{
		bool bHasSet = false;
		const float Multiplier = UAbilitySystemBlueprintLibrary::EvaluateAttributeValueWithTags(FindAbilitySystem(Actor), Attribute, SourceTags, TargetTags, bHasSet);
		return bHasSet ? ModularDamageRules::ClampAmount(Multiplier) : 1.0f;
	}

	/** Starts what a hit effect does in a hit zone, with the multipliers that count for all of it. */
	FZoneAmount MakeZoneAmount(const FModularHitEffect& HitEffect, const FGameplayTagContainer& Kinds, FGameplayTag Zone, const FModularHit& Hit,
		const FGameplayTagContainer& UserAndSourceTags, const FGameplayTagContainer& TargetTags)
	{
		FZoneAmount ZoneAmount;
		ZoneAmount.Zone = Zone;
		if (HitEffect.CountsAs != EModularHitType::Neither)
		{
			FGameplayTagContainer SourceTags = UserAndSourceTags;
			SourceTags.AppendTags(Kinds);
			SourceTags.AddTag(Zone);

			const bool bDamage = HitEffect.CountsAs == EModularHitType::Damage;
			ZoneAmount.Dealt = FindMultiplier(Hit.Source.User, bDamage ? UModularDamageSet::GetDamageDealtAttribute() : UModularDamageSet::GetHealingDealtAttribute(), SourceTags, TargetTags);
			ZoneAmount.Taken = FindMultiplier(Hit.Target, bDamage ? UModularDamageSet::GetDamageTakenAttribute() : UModularDamageSet::GetHealingTakenAttribute(), SourceTags, TargetTags);
		}
		return ZoneAmount;
	}

	/** The places a hit touches its target, one for each ray. No rays are one place at distance 0, outside every hit zone. */
	TArray<FHitPlace> MakePlaces(AActor* Target, const TArray<FHitResult>& Rays)
	{
		const UModularHitReceiverComponent* Receiver = UModularHitReceiverComponent::FindHitReceiver(Target);
		TArray<FHitPlace> Places;
		for (const FHitResult& Ray : Rays)
		{
			FHitPlace& Place = Places.AddDefaulted_GetRef();
			Place.HitResult = Ray;
			Place.Distance = Ray.Distance;
			if (Receiver)
			{
				Place.Zone = Receiver->GetHitZone(Ray, Place.ZoneMultiplier);
			}
		}
		if (Places.IsEmpty())
		{
			Places.AddDefaulted();
		}
		return Places;
	}

	/** The hit a source makes on a target, with nothing worked out yet. Someone who was destroyed counts as no one. */
	FModularHit MakeHit(const FModularHitSource& Source, AActor* Target)
	{
		FModularHit Hit;
		Hit.Target = Target;
		Hit.Source = Source;
		Hit.Source.User = UModularDamageLibrary::FindPawnOf(Source.User);
		Hit.Source.Causer = UModularDamageLibrary::FindPawnOf(Source.Causer);
		if (!IsValid(Hit.Source.User))
		{
			Hit.Source.User = nullptr;
		}
		if (!IsValid(Hit.Source.Causer))
		{
			Hit.Source.Causer = Hit.Source.User;
		}
		return Hit;
	}

	/**
	 * Works out what a hit does, up to where the target's Hit Receiver is asked. Returns false when the target can't be hit, or none of the hit
	 * effects works on it.
	 * @param Hit Has its Target and Source, and gets the rest.
	 * @param OutStarted Gets every hit effect that works on the target, with the Amount it started with.
	 * @param bPreview Leaves out Chance and the log.
	 */
	bool WorkOutHit(const TArray<FModularHitEffect>& HitEffects, TArray<FHitPlace>& Places, bool bPreview, FModularHit& Hit, TArray<FModularHitAmount>& OutStarted)
	{
		const bool bLog = ModularDamageLog::bLogHits && !bPreview;
		const AActor* User = Hit.Source.User;
		const AActor* Target = Hit.Target;

		if (!UModularDamageLibrary::CanBeHit(Target))
		{
			UE_CLOG(bLog, LogModularDamage, Display, TEXT("[Damage]   Nothing happens, as it has no ability system and no Hit Receiver."));
			return false;
		}

		FGameplayTagContainer UserAndSourceTags = FindTags(User);
		UserAndSourceTags.AppendTags(Hit.Source.Tags);
		const FGameplayTagContainer TargetTags = FindTags(Target);

		bool bUsesHitZones = false;
		for (const FModularHitEffect& HitEffect : HitEffects)
		{
			const FGameplayTagContainer Kinds = FindKinds(HitEffect);
			const FString Name = bLog ? NameEffect(HitEffect.Effect, Kinds) : FString();
			if (!UModularDamageLibrary::MatchesWho(HitEffect.Who, Hit.Source, Target))
			{
				UE_CLOG(bLog, LogModularDamage, Display, TEXT("[Damage]   %s isn't for them: its Who is %s."), *Name, *UEnum::GetDisplayValueAsText(HitEffect.Who).ToString());
				continue;
			}
			if (!HitEffect.TargetRequirements.RequirementsMet(TargetTags))
			{
				UE_CLOG(bLog, LogModularDamage, Display, TEXT("[Damage]   %s doesn't work on them: its Target Requirements aren't met. Their tags are: %s."), *Name,
					*TargetTags.ToStringSimple());
				continue;
			}
			const float Roll = bPreview ? 0.0f : FMath::FRand();
			if (!bPreview && !ModularDamageRules::PassesChance(HitEffect.Chance, Roll))
			{
				UE_CLOG(bLog, LogModularDamage, Display, TEXT("[Damage]   %s doesn't work this time: it rolled %g with a Chance of %g."), *Name, Roll, HitEffect.Chance);
				continue;
			}
			bUsesHitZones |= HitEffect.bUseHitZones;

			// The places in one hit zone are added up, as the zone's tag decides which bonuses and resistances count.
			TArray<FZoneAmount> ZoneAmounts;
			for (FHitPlace& Place : Places)
			{
				const FGameplayTag Zone = HitEffect.bUseHitZones ? Place.Zone : FGameplayTag();
				int32 Index = ZoneAmounts.IndexOfByPredicate([&Zone](const FZoneAmount& Other) { return Other.Zone == Zone; });
				if (Index == INDEX_NONE)
				{
					Index = ZoneAmounts.Add(MakeZoneAmount(HitEffect, Kinds, Zone, Hit, UserAndSourceTags, TargetTags));
					ZoneAmounts[Index].FirstPlace = &Place;
				}

				FZoneAmount& ZoneAmount = ZoneAmounts[Index];
				const float Amount = ModularDamageRules::GetAmountAtPlace(HitEffect, Hit.Source.Strength, Place.Distance, Place.ZoneMultiplier);
				++ZoneAmount.Places;
				ZoneAmount.Amount += Amount;
				Place.Total += Amount * ZoneAmount.Dealt * ZoneAmount.Taken;
			}

			FModularHitAmount& HitAmount = Hit.Amounts.AddDefaulted_GetRef();
			HitAmount.Effect = HitEffect.Effect;
			HitAmount.CountsAs = HitEffect.CountsAs;
			HitAmount.Kinds = Kinds;
			OutStarted.Add_GetRef(HitAmount).Amount = HitEffect.Amount;
			for (const FZoneAmount& ZoneAmount : ZoneAmounts)
			{
				const float Amount = ModularDamageRules::ClampAmount(ZoneAmount.Amount * ZoneAmount.Dealt * ZoneAmount.Taken);
				HitAmount.Amount = ModularDamageRules::ClampAmount(HitAmount.Amount + Amount);
				if (bLog)
				{
					LogZoneAmount(Name, HitEffect, ZoneAmount, Amount, Target);
				}
			}
		}
		if (Hit.Amounts.IsEmpty())
		{
			UE_CLOG(bLog, LogModularDamage, Display, TEXT("[Damage]   Nothing happens, as none of the hit effects works on them."));
			return false;
		}

		// Where it landed is the place that did the most, or the first of several that did.
		int32 Most = 0;
		for (int32 Index = 1; Index < Places.Num(); ++Index)
		{
			if (Places[Index].Total > Places[Most].Total)
			{
				Most = Index;
			}
		}
		Hit.HitResult = Places[Most].HitResult;
		Hit.Zone = Places[Most].Zone;
		Hit.ZoneMultiplier = bUsesHitZones ? Places[Most].ZoneMultiplier : 1.0f;

		// When someone walks into a trap, the trap's own overlap gives a hit result that names the trap: Unreal only turns the directions around.
		const AActor* HitActor = Hit.HitResult.GetActor();
		const bool bNamesCauser = HitActor && HitActor == Hit.Source.Causer && HitActor != Target;
		if (bNamesCauser)
		{
			Hit.HitResult.Component = nullptr;
		}
		if (!HitActor || bNamesCauser)
		{
			Hit.HitResult.HitObjectHandle = FActorInstanceHandle(Hit.Target);
		}
		return true;
	}

	/**
	 * The context an effect of a hit gets: who is behind it, what did it, and where.
	 * @param BlastCenter The middle of a blast. Null for any other hit.
	 */
	FGameplayEffectContextHandle MakeHitContext(const FModularHit& Hit, const FVector* BlastCenter)
	{
		// Through the globals, as a project can have a context class of its own.
		FGameplayEffectContextHandle Context(UAbilitySystemGlobals::Get().AllocGameplayEffectContext());
		AActor* User = IsValid(Hit.Source.User) ? Hit.Source.User.Get() : nullptr;
		AActor* Causer = Hit.Source.Causer;
		Context.AddInstigator(User ? User : Causer, Causer);
		Context.AddSourceObject(Hit.Source.SourceObject);
		if (BlastCenter)
		{
			Context.AddOrigin(*BlastCenter);
		}
		// Without a place there's no hit result, as Unreal would play a cue at the world's origin instead of at the target. With one it's a blocking
		// hit, as Unreal leaves out the place of any other, such as where an overlap touched them.
		if (Hit.HitResult.bBlockingHit || !Hit.HitResult.ImpactPoint.IsZero())
		{
			FHitResult HitResult = Hit.HitResult;
			HitResult.bBlockingHit = true;
			Context.AddHitResult(HitResult);
		}
		return Context;
	}

	/** The world a hit happens in, from whatever of its source there is. */
	const UWorld* FindWorld(const FModularHitSource& Source)
	{
		const UObject* Objects[] = { Source.Causer, Source.User, Source.SourceObject };
		for (const UObject* Object : Objects)
		{
			if (const UWorld* World = Object ? Object->GetWorld() : nullptr)
			{
				return World;
			}
		}
		return nullptr;
	}

#if !UE_BUILD_SHIPPING
	/** Whether this is the first warning about a class in a world. A warning about a setup mistake asks it, so an automatic weapon doesn't fill the log. */
	bool IsFirstWarning(const UWorld* World, const UClass* Class)
	{
		static TSet<TPair<TObjectKey<UWorld>, TObjectKey<UClass>>> Warned;
		bool bWarnedBefore = false;
		Warned.Add(MakeTuple(TObjectKey<UWorld>(World), TObjectKey<UClass>(Class)), &bWarnedBefore);
		return !bWarnedBefore;
	}

	/** Warns about an effect that does the same whatever its amount is. */
	void WarnIfAmountIsIgnored(const FModularHitAmount& HitAmount, const UWorld* World)
	{
		if (HitAmount.Amount > 0.0f && ModularDamageRules::IgnoresAmount(*HitAmount.Effect->GetDefaultObject<UGameplayEffect>()) && IsFirstWarning(World, HitAmount.Effect))
		{
			UE_LOG(LogModularDamage, Warning, TEXT("[Damage] %s was given an amount of %g, but it can't take it, so it does the same whatever the Amount, the distance, the bonuses and the resistances are. In the effect, give a modifier a Set By Caller magnitude with the Data Tag %s."),
				*GetNameSafe(HitAmount.Effect), HitAmount.Amount, *ModularDamageTags::Hit_Amount.GetTag().ToString());
		}
	}

	/** Warns about a hit that can never do anything, such as from a trap whose Hit Effects are still empty. */
	void WarnIfNoHitEffects(const FModularHitSource& Source, const TArray<FModularHitEffect>& HitEffects)
	{
		if (HitEffects.IsEmpty() && IsFirstWarning(FindWorld(Source), Source.Causer ? Source.Causer->GetClass() : nullptr))
		{
			UE_LOG(LogModularDamage, Warning, TEXT("[Damage] A hit by %s has no Hit Effects, so it does nothing. Add at least one, such as GE_Damage with an Amount of 20. For a Blueprint node, they are in the variable on its Hit Effects pin."),
				*NameActor(Source.Causer));
		}
	}

	/** Warns about damage or healing without an Effect that lands on someone without a Hit Receiver, as then nothing ever comes of it. */
	void WarnIfEffectIsMissing(const FModularHit& Hit)
	{
		const FModularHitAmount* Lost = Hit.Amounts.FindByPredicate([](const FModularHitAmount& HitAmount) { return !HitAmount.Effect && HitAmount.CountsAs != EModularHitType::Neither; });
		if (Lost && IsFirstWarning(Hit.Target->GetWorld(), Hit.Source.Causer ? Hit.Source.Causer->GetClass() : nullptr))
		{
			UE_LOG(LogModularDamage, Warning, TEXT("[Damage] A hit by %s gives %s an amount of %g without an Effect, so nothing happens, as they have no Hit Receiver that hears of it either. Pick an Effect in its Hit Effects, such as GE_Damage."),
				*NameActor(Hit.Source.Causer), *NameActor(Hit.Target), Lost->Amount);
		}
	}
#endif

	/** Applies the effects of a hit to its target, as Modify Hit left them. The amount of one that is refused becomes 0, as it did nothing. */
	void ApplyEffects(FModularHit& Hit, const TArray<FModularHitAmount>& Started, const FVector* BlastCenter)
	{
		for (FModularHitAmount& HitAmount : Hit.Amounts)
		{
			if (!HitAmount.Effect)
			{
				continue;
			}
			if (ModularDamageRules::CameDownToZero(HitAmount, Started))
			{
				UE_CLOG(ModularDamageLog::bLogHits, LogModularDamage, Display, TEXT("[Damage]   %s isn't applied, as its amount came down to 0."), *NameEffect(HitAmount.Effect, HitAmount.Kinds));
				continue;
			}

			// Looked up for each effect, as the one before can have destroyed the target or the user.
			UAbilitySystemComponent* TargetAbilitySystem = FindAbilitySystem(Hit.Target);
			if (!TargetAbilitySystem)
			{
				UE_CLOG(ModularDamageLog::bLogHits, LogModularDamage, Display, TEXT("[Damage]   %s isn't applied, as %s has no ability system, or is gone."), *NameEffect(HitAmount.Effect, HitAmount.Kinds),
					*NameActor(Hit.Target));
				continue;
			}

#if !UE_BUILD_SHIPPING
			WarnIfAmountIsIgnored(HitAmount, TargetAbilitySystem->GetWorld());
#endif

			// The user's ability system makes and applies it when there is one, as a project's own class can change what it gives out.
			UAbilitySystemComponent* UserAbilitySystem = FindAbilitySystem(Hit.Source.User);
			UAbilitySystemComponent* Maker = UserAbilitySystem ? UserAbilitySystem : TargetAbilitySystem;
			const FGameplayEffectSpecHandle Spec = Maker->MakeOutgoingSpec(HitAmount.Effect, Hit.Source.Level, MakeHitContext(Hit, BlastCenter));
			if (Spec.IsValid())
			{
				Spec.Data->SetSetByCallerMagnitude(ModularDamageTags::Hit_Amount, HitAmount.Amount);
				Spec.Data->AppendDynamicAssetTags(HitAmount.Kinds);
			}
			if (!Spec.IsValid() || !Maker->ApplyGameplayEffectSpecToTarget(*Spec.Data, TargetAbilitySystem).WasSuccessfullyApplied())
			{
				UE_CLOG(ModularDamageLog::bLogHits, LogModularDamage, Display, TEXT("[Damage]   %s isn't applied, as the ability system of %s refuses it, such as for an immunity."),
					*NameEffect(HitAmount.Effect, HitAmount.Kinds), *NameActor(Spec.IsValid() ? Hit.Target.Get() : Maker->GetOwner()));
				HitAmount.Amount = 0.0f;
				continue;
			}
			UE_CLOG(ModularDamageLog::bLogHits, LogModularDamage, Display, TEXT("[Damage]   %s is applied with %g."), *NameEffect(HitAmount.Effect, HitAmount.Kinds), HitAmount.Amount);
		}
	}

	/**
	 * The one path every hit takes: it's worked out, the target's Hit Receiver is asked, its effects are applied, and the receiver is told. Returns
	 * whether it landed, and the hit as the target got it.
	 * @param BlastCenter The middle of a blast. Null for any other hit.
	 */
	bool LandHit(const FModularHitSource& Source, const TArray<FModularHitEffect>& HitEffects, AActor* Target, TArray<FHitPlace>& Places, const FVector* BlastCenter, FModularHit& OutHit)
	{
		FModularHit Hit = MakeHit(Source, Target);
		OutHit = FModularHit();

#if !UE_BUILD_SHIPPING
		WarnIfNoHitEffects(Hit.Source, HitEffects);
#endif

		if (HitsUnderWay == 0)
		{
			bTooManyAnswers = false;
		}
		if (bTooManyAnswers)
		{
			return false;
		}
		if (HitsUnderWay >= MaxHitsUnderWay)
		{
			bTooManyAnswers = true;
			UE_LOG(LogModularDamage, Warning, TEXT("[Damage] A hit on %s is left out, with everything else the first hit still sets off, as hits answer each other %d deep. Let whatever explodes when it's hit do so only once, such as with Do Once, and in a long chain a moment later, such as with a Delay. Give the hits of whatever hits back, such as thorns, a kind of their own, and ask Hit Has Kind before hitting back."),
				*NameActor(Target), HitsUnderWay);
			return false;
		}
		TGuardValue<int32> CountThisHit(HitsUnderWay, HitsUnderWay + 1);

		UE_CLOG(ModularDamageLog::bLogHits, LogModularDamage, Display, TEXT("[Damage] A hit on %s by %s, credited to %s. Strength %g, level %g, %s."), *NameActor(Target), *NameActor(Hit.Source.Causer),
			*NameActor(Hit.Source.User), Hit.Source.Strength, Hit.Source.Level, *(Hit.Source.Tags.IsEmpty() ? FString(TEXT("no tags")) : TEXT("tags: ") + Hit.Source.Tags.ToStringSimple()));

		TArray<FModularHitAmount> Started;
		if (!WorkOutHit(HitEffects, Places, false, Hit, Started))
		{
			return false;
		}

		UModularHitReceiverComponent* Receiver = UModularHitReceiverComponent::FindHitReceiver(Target);
#if !UE_BUILD_SHIPPING
		if (!Receiver)
		{
			WarnIfEffectIsMissing(Hit);
		}
#endif
		if (Receiver)
		{
			if (!Receiver->ModifyHit(Hit))
			{
				UE_CLOG(ModularDamageLog::bLogHits, LogModularDamage, Display, TEXT("[Damage]   Modify Hit refused it."));
				return false;
			}
			for (FModularHitAmount& HitAmount : Hit.Amounts)
			{
				HitAmount.Amount = ModularDamageRules::ClampAmount(HitAmount.Amount);
			}
			UE_CLOG(ModularDamageLog::bLogHits, LogModularDamage, Display, TEXT("[Damage]   After Modify Hit: damage %g, healing %g, other %g."), Hit.GetTotal(EModularHitType::Damage),
				Hit.GetTotal(EModularHitType::Healing), Hit.GetTotal(EModularHitType::Neither));
		}

		ApplyEffects(Hit, Started, BlastCenter);

		// Modify Hit or an effect can have destroyed the target, and its receiver with it.
		if (IsValid(Receiver))
		{
			Receiver->OnHitReceived.Broadcast(Receiver, Hit);
		}
		OutHit = MoveTemp(Hit);
		return true;
	}

	/** The point of a part's collision nearest to another point, which is that point itself when it's inside. */
	FVector FindNearestPoint(const UPrimitiveComponent& Part, const FVector& Point)
	{
		float SquaredDistance = 0.0f;
		FVector Nearest = Point;
		// A part welded to one that moves by physics would answer for that one, so its own body is asked.
		const bool bKnown = Part.BodyInstance.WeldParent ? Part.BodyInstance.GetSquaredDistanceToBody(Point, SquaredDistance, Nearest)
			: Part.GetSquaredDistanceToCollision(Point, SquaredDistance, Nearest);
		if (bKnown)
		{
			return Nearest;
		}
		// Unreal can't tell for collision made of triangles, so the box around the part has to do.
		return Part.Bounds.GetBox().GetClosestPointTo(Point);
	}

	/** Whether a part belongs to its actor's body: it's more than a trigger, or one of their hit zones, such as a box around a tail. */
	bool IsBodyPart(const UPrimitiveComponent& Part)
	{
		const UModularHitReceiverComponent* Receiver = UModularHitReceiverComponent::FindHitReceiver(Part.GetOwner());
		return !ModularDamageRules::IsTrigger(Part) || (Receiver && Receiver->IsInHitZone(Part));
	}

	/** Whether an actor has a part with collision that is more than a trigger. */
	bool HasBody(const AActor& Actor)
	{
		bool bHasBody = false;
		Actor.ForEachComponent<UPrimitiveComponent>(false, [&bHasBody](const UPrimitiveComponent* Part)
		{
			bHasBody |= Part->IsQueryCollisionEnabled() && IsBodyPart(*Part);
		});
		return bHasBody;
	}

	/** Whether any of a part is within an angle of the line a blast goes along, seen from its middle, such as in a flame. */
	bool IsWithinAngle(const UPrimitiveComponent& Part, const FVector& Center, const FVector& Direction, float Radius, float Angle)
	{
		const double Radians = FMath::DegreesToRadians(static_cast<double>(FMath::Max(Angle, 0.0f)));
		const double Cosine = FMath::Cos(Radians);
		const double Sine = Angle < 90.0f ? FMath::Sin(Radians) : 1.0;

		// A ball around a point of that line touches the edge of the angle when it's Sine times as large as the point is far away. These balls fill
		// the angle, so the part is in it when it touches one. How far it is from them only falls and then rises along the line, so each step
		// leaves out the half where it rises.
		double Near = 0.0;
		double Far = Radius / FMath::Max(Cosine, 0.1);
		for (int32 Step = 0; Step < 10; ++Step)
		{
			const double Along = (Near + Far) * 0.5;
			const FVector OnLine = Center + Direction * Along;
			const FVector Nearest = FindNearestPoint(Part, OnLine);
			const FVector FromCenter = Nearest - Center;
			if (FVector::DotProduct(FromCenter, Direction) >= FromCenter.Size() * Cosine - UE_KINDA_SMALL_NUMBER)
			{
				return true;
			}

			const FVector ToLine = OnLine - Nearest;
			if (FVector::DotProduct(ToLine, Direction) > ToLine.Size() * Sine)
			{
				Far = Along;
			}
			else
			{
				Near = Along;
			}
		}
		return false;
	}

	/** The world of a blast. Null for one that can't reach anyone, after a warning. */
	const UWorld* FindBlastWorld(const FModularHitSource& Source, float Radius)
	{
		const UWorld* World = FindWorld(Source);
		if (!World)
		{
			UE_LOG(LogModularDamage, Warning, TEXT("[Damage] A hit in a radius has no Causer and no User, so it doesn't know its world and hits no one. Give it a Causer, such as Self."));
			return nullptr;
		}
		if (Radius <= 0.0f)
		{
			UE_LOG(LogModularDamage, Warning, TEXT("[Damage] %s hits in a radius of %g, which reaches no one. Give it a Radius above 0, such as 300."), *NameActor(Source.Causer), Radius);
			return nullptr;
		}
		return World;
	}

	/**
	 * Whoever a blast reaches, nearest first. Whoever makes it never shields anyone from it, nor does what they carry, such as the shield of someone
	 * who shouts. Its Causer is only reached with bHitsCauser.
	 * @param Angle How far it reaches to each side of Direction, in degrees. 180 is all around.
	 */
	TArray<FBlastTarget> FindBlastTargets(const UWorld& World, const FModularHitSource& Source, const FVector& Center, float Radius, const FVector& Direction, float Angle,
		bool bBlockedByWalls, ECollisionChannel WallChannel, bool bHitsCauser)
	{
		// Without a Causer the user makes it, such as someone who shouts.
		const AActor* Maker = UModularDamageLibrary::FindPawnOf(Source.Causer ? Source.Causer : Source.User);
		TArray<AActor*> CarriedByMaker;
		if (Maker)
		{
			Maker->GetAttachedActors(CarriedByMaker, true, true);
		}
		FCollisionQueryParams OverlapParams(SCENE_QUERY_STAT(ModularBlastTargets), false);
		if (Source.Causer && !bHitsCauser)
		{
			OverlapParams.AddIgnoredActor(Maker);
		}
		TArray<FOverlapResult> Overlaps;
		World.OverlapMultiByObjectType(Overlaps, Center, FQuat::Identity, FCollisionObjectQueryParams(FCollisionObjectQueryParams::AllObjects), FCollisionShape::MakeSphere(Radius), OverlapParams);

		// The blast can touch several parts of one actor, such as a capsule, a mesh and a helmet.
		TMap<AActor*, TArray<UPrimitiveComponent*>> PartsByActor;
		for (const FOverlapResult& Overlap : Overlaps)
		{
			AActor* Actor = Overlap.GetActor();
			UPrimitiveComponent* Part = Overlap.GetComponent();
			if (Part && UModularDamageLibrary::CanBeHit(Actor))
			{
				PartsByActor.FindOrAdd(Actor).AddUnique(Part);
			}
		}

		TArray<FBlastTarget> Targets;
		for (TPair<AActor*, TArray<UPrimitiveComponent*>>& ActorAndParts : PartsByActor)
		{
			AActor* Actor = ActorAndParts.Key;
			TArray<UPrimitiveComponent*>& Parts = ActorAndParts.Value;

			// A trigger around someone, such as the sphere that picks things up, isn't a part of them, unless triggers are all they have.
			if (HasBody(*Actor))
			{
				Parts.RemoveAll([](const UPrimitiveComponent* Part) { return !IsBodyPart(*Part); });
			}
			const auto IsPartWithinAngle = [&](const UPrimitiveComponent* Part) { return IsWithinAngle(*Part, Center, Direction, Radius, Angle); };
			if (Parts.IsEmpty() || (Angle < 180.0f && !Parts.ContainsByPredicate(IsPartWithinAngle)))
			{
				continue;
			}

			FCollisionQueryParams WallParams(SCENE_QUERY_STAT(ModularBlastWalls), true);
			WallParams.AddIgnoredActor(Maker);
			WallParams.AddIgnoredActors(CarriedByMaker);
			WallParams.AddIgnoredActor(Actor);
			const auto IsLineFree = [&World, &Center, WallChannel, &WallParams](const FVector& Point)
			{
				// The first 5 centimeters don't count, as a blast often starts in the surface of a floor or a wall, such as where a rocket hit.
				const FVector Start = Center + (Point - Center).GetClampedToMaxSize(5.0);
				return !World.LineTraceTestByChannel(Start, Point, WallChannel, WallParams);
			};

			FBlastTarget Target;
			Target.Actor = Actor;
			bool bReached = !bBlockedByWalls;
			for (UPrimitiveComponent* Part : Parts)
			{
				const FVector Nearest = FindNearestPoint(*Part, Center);
				const float Distance = static_cast<float>(FVector::Dist(Center, Nearest));
				if (Distance < Target.Distance)
				{
					Target.Part = Part;
					Target.Point = Nearest;
					Target.Distance = Distance;
				}
				bReached = bReached || IsLineFree(Nearest) || IsLineFree(Part->Bounds.Origin);
			}
			if (!bReached)
			{
				UE_CLOG(ModularDamageLog::bLogHits, LogModularDamage, Display, TEXT("[Damage]   %s is behind a wall."), *NameActor(Actor));
				continue;
			}
			Targets.Add(Target);
		}
		Targets.StableSort([](const FBlastTarget& One, const FBlastTarget& Other) { return One.Distance < Other.Distance; });
		return Targets;
	}

	/**
	 * Hits everyone a blast reaches, nearest first. Returns each hit as its target got it.
	 * @param bHitsCauser Whether what did it is in its own blast too, such as someone who shouts. A barrel that explodes isn't.
	 */
	TArray<FModularHit> LandBlast(const FModularHitSource& Source, const TArray<FModularHitEffect>& HitEffects, const FVector& Center, float Radius, bool bBlockedByWalls,
		ECollisionChannel WallChannel, bool bHitsCauser)
	{
		const UWorld* World = FindBlastWorld(Source, Radius);
		if (!World)
		{
			return {};
		}
#if !UE_BUILD_SHIPPING
		WarnIfNoHitEffects(Source, HitEffects);
#endif

		// Copies, as the reaction of one target can change what the caller passed before the next is hit.
		const FModularHitSource SameSource = Source;
		const TArray<FModularHitEffect> SameHitEffects = HitEffects;
		const FVector SameCenter = Center;

		// All targets are found before the first is hit, as a hit can destroy others, or the wall in front of them.
		UE_CLOG(ModularDamageLog::bLogHits, LogModularDamage, Display, TEXT("[Damage] A blast by %s at %s, with a radius of %g."), *NameActor(Source.Causer), *Center.ToCompactString(), Radius);
		TArray<FModularHit> Hits;
		for (const FBlastTarget& Target : FindBlastTargets(*World, SameSource, SameCenter, Radius, FVector::ForwardVector, 180.0f, bBlockedByWalls, WallChannel, bHitsCauser))
		{
			TArray<FHitPlace> Places;
			Places.AddDefaulted_GetRef().Distance = Target.Distance;
			FModularHit Hit;
			if (LandHit(SameSource, SameHitEffects, Target.Actor, Places, &SameCenter, Hit))
			{
				Hits.Add(MoveTemp(Hit));
			}
		}
		return Hits;
	}

	/** Who really is behind a hit from a Blueprint node: the User, or else the Causer's Instigator. No one for a barrel that was placed in a level. */
	AActor* FindWhoIsBehind(AActor* Causer, AActor* User)
	{
		if (IsValid(User))
		{
			return UModularDamageLibrary::FindPawnOf(User);
		}
		// A Causer that was destroyed still knows, such as a grenade that goes just before its blast.
		AActor* Instigator = Causer ? Causer->GetInstigator() : nullptr;
		return IsValid(Instigator) ? Instigator : nullptr;
	}

	/** The source of a hit from a Blueprint node. With no one behind it, the Causer itself gets the credit. */
	FModularHitSource MakeSource(AActor* Causer, AActor* User, const FGameplayTagContainer& Tags, float Level, float Strength)
	{
		Causer = UModularDamageLibrary::FindPawnOf(Causer);
		AActor* WhoIsBehind = FindWhoIsBehind(Causer, User);
		FModularHitSource Source;
		Source.User = WhoIsBehind ? WhoIsBehind : Causer;
		Source.Causer = Causer;
		Source.SourceObject = Causer;
		Source.Tags = Tags;
		Source.Level = Level;
		Source.Strength = Strength;
		return Source;
	}
}

bool UModularDamageLibrary::ApplyHitToTarget(AActor* Target, const TArray<FModularHitEffect>& HitEffects, AActor* Causer, AActor* User, const FHitResult& HitResult,
	const FGameplayTagContainer& Tags, float Level, float Strength)
{
	FModularHit Hit;
	return ApplyHit(MakeSource(Causer, User, Tags, Level, Strength), HitEffects, Target, { HitResult }, Hit);
}

TArray<AActor*> UModularDamageLibrary::ApplyHitInRadius(FVector Center, float Radius, const TArray<FModularHitEffect>& HitEffects, AActor* Causer, AActor* User,
	const FGameplayTagContainer& Tags, bool bBlockedByWalls, ECollisionChannel WallChannel, float Level, float Strength)
{
	Causer = FindPawnOf(Causer);
	const bool bHitsCauser = FindWhoIsBehind(Causer, User) == Causer;
	TArray<AActor*> Targets;
	for (const FModularHit& Hit : LandBlast(MakeSource(Causer, User, Tags, Level, Strength), HitEffects, Center, Radius, bBlockedByWalls, WallChannel, bHitsCauser))
	{
		Targets.Add(Hit.Target);
	}
	return Targets;
}

float UModularDamageLibrary::PreviewHitAmount(AActor* Target, const FModularHitEffect& HitEffect, AActor* Causer, AActor* User, const FHitResult& HitResult,
	const FGameplayTagContainer& Tags, float Strength)
{
	FModularHit Hit = MakeHit(MakeSource(Causer, User, Tags, 1.0f, Strength), Target);
	TArray<FHitPlace> Places = MakePlaces(Target, { HitResult });
	TArray<FModularHitAmount> Started;
	return WorkOutHit({ HitEffect }, Places, true, Hit, Started) ? Hit.Amounts[0].Amount : 0.0f;
}

float UModularDamageLibrary::GetHitDamage(const FModularHit& Hit)
{
	return Hit.GetTotal(EModularHitType::Damage);
}

float UModularDamageLibrary::GetHitHealing(const FModularHit& Hit)
{
	return Hit.GetTotal(EModularHitType::Healing);
}

bool UModularDamageLibrary::HitHasKind(const FModularHit& Hit, FGameplayTag Kind)
{
	return Hit.HasKind(Kind);
}

void UModularDamageLibrary::ScaleHitDamage(FModularHit& Hit, float Multiplier)
{
	Hit.Scale(EModularHitType::Damage, Multiplier);
}

bool UModularDamageLibrary::ApplyHit(const FModularHitSource& Source, const TArray<FModularHitEffect>& HitEffects, AActor* Target, const TArray<FHitResult>& Rays, FModularHit& OutHit)
{
	TArray<FHitPlace> Places = MakePlaces(Target, Rays);
	return LandHit(Source, HitEffects, Target, Places, nullptr, OutHit);
}

TArray<FModularHit> UModularDamageLibrary::ApplyHitsInRadius(const FModularHitSource& Source, const TArray<FModularHitEffect>& HitEffects, const FVector& Center, float Radius,
	bool bBlockedByWalls, ECollisionChannel WallChannel)
{
	return LandBlast(Source, HitEffects, Center, Radius, bBlockedByWalls, WallChannel, FindPawnOf(Source.Causer) == FindPawnOf(Source.User));
}

TArray<FHitResult> UModularDamageLibrary::FindTargetsInArea(const FModularHitSource& Source, const FVector& Center, float Radius, const FVector& Direction, float Angle,
	bool bBlockedByWalls, ECollisionChannel WallChannel)
{
	const UWorld* World = FindBlastWorld(Source, Radius);
	if (!World)
	{
		return {};
	}

	const FVector Forward = Direction.GetSafeNormal(UE_SMALL_NUMBER, FVector::ForwardVector);
	const bool bHitsCauser = FindPawnOf(Source.Causer) == FindPawnOf(Source.User);
	TArray<FHitResult> HitResults;
	for (const FBlastTarget& Target : FindBlastTargets(*World, Source, Center, Radius, Forward, Angle, bBlockedByWalls, WallChannel, bHitsCauser))
	{
		FHitResult& HitResult = HitResults.Emplace_GetRef(Center, Target.Point);
		HitResult.bBlockingHit = true;
		HitResult.HitObjectHandle = FActorInstanceHandle(Target.Actor);
		HitResult.Component = Target.Part;
		HitResult.Distance = Target.Distance;
		HitResult.Location = Target.Point;
		HitResult.ImpactPoint = Target.Point;
		HitResult.Normal = (Center - Target.Point).GetSafeNormal(UE_SMALL_NUMBER, -Forward);
		HitResult.ImpactNormal = HitResult.Normal;
		if (const FBodyInstance* Body = Target.Part ? Target.Part->GetBodyInstance() : nullptr)
		{
			HitResult.PhysMaterial = Body->GetSimplePhysicalMaterial();
		}
	}
	return HitResults;
}

bool UModularDamageLibrary::CanBeHit(const AActor* Actor)
{
	return IsValid(Actor) && (UModularHitReceiverComponent::FindHitReceiver(Actor) || FindAbilitySystem(Actor));
}

bool UModularDamageLibrary::MatchesWho(EModularHitWho Who, const AActor* User, const AActor* Target)
{
	return IsValid(Target) && ModularDamageRules::MatchesWho(Who, Target == User, IsFriendOf(FindTeam(User), Target));
}

bool UModularDamageLibrary::MatchesWho(EModularHitWho Who, const FModularHitSource& Source, const AActor* Target)
{
	const FGenericTeamId Team = Source.Team == FGenericTeamId::NoTeam ? FindTeam(Source.User) : Source.Team;
	return IsValid(Target) && ModularDamageRules::MatchesWho(Who, Target == Source.User, IsFriendOf(Team, Target));
}

bool UModularDamageLibrary::WorksOn(const FModularHitEffect& HitEffect, const FModularHitSource& Source, const AActor* Target)
{
	return MatchesWho(HitEffect.Who, Source, Target) && HitEffect.TargetRequirements.RequirementsMet(FindTags(Target));
}

AActor* UModularDamageLibrary::FindPawnOf(AActor* Actor)
{
	const AController* Controller = Cast<AController>(Actor);
	const APlayerState* PlayerState = Cast<APlayerState>(Actor);
	AActor* Pawn = nullptr;
	if (Controller)
	{
		Pawn = Controller->GetPawn();
	}
	else if (PlayerState)
	{
		Pawn = PlayerState->GetPawn();
	}
	return Pawn ? Pawn : Actor;
}

FGenericTeamId UModularDamageLibrary::FindTeam(const AActor* Actor)
{
	const FGenericTeamId Team = FGenericTeamId::GetTeamIdentifier(Actor);
	const APawn* Pawn = Cast<APawn>(Actor);
	return Team == FGenericTeamId::NoTeam && Pawn ? FGenericTeamId::GetTeamIdentifier(Pawn->GetController()) : Team;
}
