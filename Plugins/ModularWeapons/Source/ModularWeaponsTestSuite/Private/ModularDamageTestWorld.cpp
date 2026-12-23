#include "ModularDamageTestWorld.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "AIController.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SphereComponent.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerState.h"
#include "Misc/AutomationTest.h"
#include "UObject/Package.h"

#include "ModularDamage.h"
#include "ModularDamageLibrary.h"
#include "ModularDamageSet.h"
#include "ModularWeapons.h"

namespace
{
	/** Puts a new part on an actor, at a place in the world. */
	UPrimitiveComponent& AddTestPart(AActor& Actor, UPrimitiveComponent& Part, const FVector& Place, FName Profile)
	{
		Part.SetCollisionProfileName(Profile);
		if (USceneComponent* Root = Actor.GetRootComponent())
		{
			Part.SetupAttachment(Root);
			Part.SetRelativeLocation(Place - Root->GetComponentLocation());
		}
		else
		{
			Actor.SetRootComponent(&Part);
			Part.SetRelativeLocation(Place);
		}
		Part.RegisterComponent();
		return Part;
	}
}

FModularDamageTestWorld::FModularDamageTestWorld(FAutomationTestBase& InTest)
	: Test(InTest)
{
	verify(Wrapper.CreateTestWorld(EWorldType::Game) && Wrapper.BeginPlayInTestWorld());
}

FModularDamageTestWorld::~FModularDamageTestWorld()
{
	// Everything in it goes too, so a test that leaves something behind is found out.
	Wrapper.DestroyTestWorld(true);
	Wrapper.ForwardErrorMessages(&Test);

	// The warnings of others are left alone, as every project has its own.
	FAutomationTestExecutionInfo Results;
	Test.GetExecutionInfo(Results);
	for (const FAutomationExecutionEntry& Entry : Results.GetEntries())
	{
		const bool bIsOurs = Entry.Event.Message.StartsWith(LogModularDamage.GetCategoryName().ToString())
			|| Entry.Event.Message.StartsWith(LogModularWeapons.GetCategoryName().ToString());
		if (bIsOurs && Entry.Event.Type == EAutomationEventType::Warning)
		{
			Test.AddError(FString::Printf(TEXT("A warning this test doesn't expect: %s"), *Entry.Event.Message));
		}
	}
}

AModularTestPlayer& FModularDamageTestWorld::AddPlayer(const FVector& Place)
{
	APlayerState& PlayerState = AddActor<APlayerState>();
	AddAbilitySystem(PlayerState);
	AModularTestPlayer& Player = AddActor<AModularTestPlayer>();
	AddCapsule(Player, Place);
	Player.SetPlayerState(&PlayerState);
	return Player;
}

void FModularDamageTestWorld::AddController(APawn& Pawn, uint8 Team)
{
	AAIController& Controller = AddActor<AAIController>();
	Controller.SetGenericTeamId(FGenericTeamId(Team));
	Controller.Possess(&Pawn);
}

UPrimitiveComponent& FModularDamageTestWorld::AddBox(AActor& Actor, const FVector& Place, const FVector& HalfSize, FName Profile, FName Name)
{
	UBoxComponent* Box = NewObject<UBoxComponent>(&Actor, Name);
	Box->InitBoxExtent(HalfSize);
	return AddTestPart(Actor, *Box, Place, Profile);
}

UPrimitiveComponent& FModularDamageTestWorld::AddSphere(AActor& Actor, const FVector& Place, float Radius, FName Profile)
{
	USphereComponent* Sphere = NewObject<USphereComponent>(&Actor);
	Sphere->InitSphereRadius(Radius);
	return AddTestPart(Actor, *Sphere, Place, Profile);
}

UPrimitiveComponent& FModularDamageTestWorld::AddCapsule(AActor& Actor, const FVector& Place)
{
	UCapsuleComponent* Capsule = NewObject<UCapsuleComponent>(&Actor);
	Capsule->InitCapsuleSize(40.0f, 90.0f);
	return AddTestPart(Actor, *Capsule, Place, TEXT("Pawn"));
}

void FModularDamageTestWorld::AddAbilitySystem(AActor& Actor, bool bWithDamageSet)
{
	UAbilitySystemComponent* AbilitySystem = NewObject<UAbilitySystemComponent>(&Actor);
	AbilitySystem->RegisterComponent();
	AbilitySystem->AddAttributeSetSubobject(NewObject<UModularTestSet>(&Actor));
	if (bWithDamageSet)
	{
		AbilitySystem->AddAttributeSetSubobject(NewObject<UModularDamageSet>(&Actor));
	}
}

UModularTestHitReceiver& FModularDamageTestWorld::AddReceiver(AActor& Actor, const TArray<FModularHitZone>& Zones)
{
	UModularTestHitReceiver* Receiver = NewObject<UModularTestHitReceiver>(&Actor);
	Receiver->SetHitZones(Zones);
	Receiver->RegisterComponent();
	return *Receiver;
}

void FModularDamageTestWorld::AddMultiplier(AActor& Actor, const FGameplayAttribute& Attribute, float Multiplier, FGameplayTag SourceTag, FGameplayTag TargetTag)
{
	UGameplayEffect* Effect = NewObject<UGameplayEffect>(GetTransientPackage());
	Effect->DurationPolicy = EGameplayEffectDurationType::Infinite;

	FGameplayModifierInfo& Modifier = Effect->Modifiers.AddDefaulted_GetRef();
	Modifier.Attribute = Attribute;
	Modifier.ModifierOp = EGameplayModOp::MultiplyCompound;
	Modifier.ModifierMagnitude = FGameplayEffectModifierMagnitude(FScalableFloat(Multiplier));
	Modifier.SourceTags.RequireTags.AddTag(SourceTag);
	Modifier.TargetTags.RequireTags.AddTag(TargetTag);

	UAbilitySystemComponent& AbilitySystem = GetAbilitySystem(Actor);
	AbilitySystem.ApplyGameplayEffectToSelf(Effect, 1.0f, AbilitySystem.MakeEffectContext());
}

TSharedRef<TArray<FGameplayEffectSpec>> FModularDamageTestWorld::RecordEffects(AActor& Actor)
{
	const TSharedRef<TArray<FGameplayEffectSpec>> Effects = MakeShared<TArray<FGameplayEffectSpec>>();
	GetAbilitySystem(Actor).OnGameplayEffectAppliedDelegateToSelf.AddLambda([Effects](UAbilitySystemComponent*, const FGameplayEffectSpec& Spec, FActiveGameplayEffectHandle)
	{
		Effects->Add(Spec);
	});
	return Effects;
}

void FModularDamageTestWorld::TestAmount(const FString& What, float Expected, AActor& Target, const FModularHitEffect& HitEffect, const FModularHitSource& Source,
	const TArray<FHitResult>& Rays)
{
	const float SumBefore = GetSum(Target);

	// A preview takes one place, so a shot with several rays has one for each.
	const TArray<FHitResult> Places = Rays.IsEmpty() ? TArray<FHitResult>{ FHitResult() } : Rays;
	float Preview = 0.0f;
	for (const FHitResult& Place : Places)
	{
		Preview += UModularDamageLibrary::PreviewHitAmount(&Target, HitEffect, Source.Causer, Source.User, Place, Source.Tags, Source.Strength);
	}
	Test.TestEqual(What + TEXT(", in a preview"), Preview, Expected, 0.01f);

	FModularHit Hit;
	UModularDamageLibrary::ApplyHit(Source, { HitEffect }, &Target, Rays, Hit);
	Test.TestEqual(What, GetSum(Target) - SumBefore, Expected, 0.01f);
	Test.TestEqual(What + TEXT(", as its caller hears it"), Hit.GetTotal(HitEffect.CountsAs), Expected, 0.01f);
}

UAbilitySystemComponent& FModularDamageTestWorld::GetAbilitySystem(const AActor& Actor)
{
	UAbilitySystemComponent* AbilitySystem = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(&Actor);
	check(AbilitySystem);
	return *AbilitySystem;
}

float FModularDamageTestWorld::GetSum(const AActor& Actor)
{
	return GetAbilitySystem(Actor).GetNumericAttribute(UModularTestSet::GetSumAttribute());
}

int32 FModularDamageTestWorld::CountEffects(const AActor& Actor, TSubclassOf<UGameplayEffect> Effect)
{
	return GetAbilitySystem(Actor).GetGameplayEffectCount(Effect, nullptr);
}

FModularHitEffect FModularDamageTestWorld::MakeHitEffect(float Amount, FGameplayTag Kind, TSubclassOf<UGameplayEffect> Effect)
{
	FModularHitEffect HitEffect;
	HitEffect.Effect = Effect;
	HitEffect.Amount = Amount;
	HitEffect.Kinds.AddTag(Kind);
	return HitEffect;
}

FRuntimeFloatCurve FModularDamageTestWorld::MakeFading()
{
	FRuntimeFloatCurve Curve;
	Curve.GetRichCurve()->AddKey(0.0f, 1.0f);
	Curve.GetRichCurve()->AddKey(1000.0f, 0.0f);
	return Curve;
}

FModularHitZone FModularDamageTestWorld::MakeZone(FGameplayTag Tag, float Multiplier, const TArray<FName>& Bones, const TArray<FName>& Components)
{
	FModularHitZone Zone;
	Zone.Zone = Tag;
	Zone.Bones = Bones;
	Zone.Components = Components;
	Zone.Multiplier = Multiplier;
	return Zone;
}

FModularHitSource FModularDamageTestWorld::MakeSource(AActor& User, FGameplayTag Tag)
{
	FModularHitSource Source;
	Source.User = &User;
	Source.Causer = &User;
	Source.SourceObject = &User;
	Source.Tags.AddTag(Tag);
	return Source;
}

FHitResult FModularDamageTestWorld::MakeRay(UPrimitiveComponent& Part, float Distance, FName Bone)
{
	FHitResult Ray;
	Ray.bBlockingHit = true;
	Ray.Component = &Part;
	Ray.HitObjectHandle = FActorInstanceHandle(Part.GetOwner());
	Ray.BoneName = Bone;
	Ray.Distance = Distance;
	Ray.ImpactPoint = Part.GetComponentLocation();
	return Ray;
}

#endif // WITH_DEV_AUTOMATION_TESTS
