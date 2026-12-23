#include "ModularWeaponAnimationTestWorld.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Animation/AnimComposite.h"
#include "Animation/AnimMontage.h"
#include "Animation/Skeleton.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "GameFramework/PlayerState.h"
#include "GameFramework/WorldSettings.h"
#include "Misc/AutomationTest.h"

#include "Animation/ModularWeaponNotifies.h"

namespace
{
	/** Small, and nothing in the editor uses it. */
	constexpr TCHAR UnloadedAsset[] = TEXT("/Engine/EngineMeshes/ParticleCube.ParticleCube");

	/** Makes an empty animation or montage for the test meshes, this long. */
	template <typename T>
	T& MakeEmptyAnimation(FName Name, float Length)
	{
		UPackage* Package = GetTransientPackage();
		T* Animation = NewObject<T>(Package, MakeUniqueObjectName(Package, T::StaticClass(), Name));
		Animation->SetSkeleton(LoadObject<USkeleton>(nullptr, TEXT("/Engine/EngineMeshes/SkeletalCube_Skeleton.SkeletalCube_Skeleton")));
		Animation->SetCompositeLength(Length);
		return *Animation;
	}
}

FModularWeaponAnimationTestWorld::~FModularWeaponAnimationTestWorld()
{
	// The editor keeps every asset that was loaded. Without this flag, it goes with the test's world.
	if (UObject* Loaded = FSoftObjectPath(UnloadedAsset).ResolveObject())
	{
		Loaded->ClearFlags(RF_Standalone);
	}
}

UModularTestWeaponComponent& FModularWeaponAnimationTestWorld::AddAnimatedUser(const TArray<FModularStartingWeapon>& StartingWeapons, const FVector& Place)
{
	AActor& User = AddCharacter(Place);
	AddMesh(User);
	return AddWeaponComponent(User, StartingWeapons);
}

USkeletalMeshComponent& FModularWeaponAnimationTestWorld::AddMesh(AActor& Actor, FName Name, TSubclassOf<UAnimInstance> AnimClass)
{
	USkeletalMeshComponent* Mesh = NewObject<USkeletalMeshComponent>(&Actor, Name);
	Mesh->SetSkeletalMeshAsset(LoadObject<USkeletalMesh>(nullptr, TEXT("/Engine/EngineMeshes/SkeletalCube.SkeletalCube")));
	Mesh->SetupAttachment(Actor.GetRootComponent());
	Mesh->RegisterComponent();
	if (AnimClass)
	{
		Mesh->SetAnimInstanceClass(AnimClass);
	}
	return *Mesh;
}

UAnimMontage& FModularWeaponAnimationTestWorld::MakeMontage(float Length, const TArray<float>& Moments)
{
	UAnimMontage& Montage = MakeEmptyAnimation<UAnimMontage>(TEXT("Montage"), Length);
	Animations.Emplace(&Montage);

	// Every montage has a section, also one a designer added none to.
	FCompositeSection& Section = Montage.CompositeSections.AddDefaulted_GetRef();
	Section.SectionName = TEXT("Default");
	Section.Link(&Montage, 0.0f);
	for (const float Moment : Moments)
	{
		AddMoment(Montage, Moment);
	}
	return Montage;
}

UAnimMontage& FModularWeaponAnimationTestWorld::MakeMontageOf(UAnimSequenceBase& Animation)
{
	UAnimMontage& Montage = MakeMontage(Animation.GetPlayLength());
	Montage.SlotAnimTracks[0].AnimTrack.AnimSegments.AddDefaulted_GetRef().SetAnimReference(&Animation, true);
	return Montage;
}

UAnimComposite& FModularWeaponAnimationTestWorld::MakeAnimation(float Length, const TArray<float>& Moments)
{
	UAnimComposite& Animation = MakeEmptyAnimation<UAnimComposite>(TEXT("Animation"), Length);
	Animations.Emplace(&Animation);
	for (const float Moment : Moments)
	{
		AddMoment(Animation, Moment);
	}
	return Animation;
}

void FModularWeaponAnimationTestWorld::AddMoment(UAnimSequenceBase& Animation, float Time, EMontageNotifyTickType::Type TickType, float Chance)
{
	FAnimNotifyEvent& Event = Animation.Notifies.AddDefaulted_GetRef();
	Event.NotifyName = TEXT("Weapon Moment");
	Event.Notify = NewObject<UModularAnimNotify_WeaponMoment>(&Animation);
	Event.MontageTickType = TickType;
	Event.NotifyTriggerChance = Chance;
	Event.Link(&Animation, Time);
	Animation.RefreshCacheData();
}

bool FModularWeaponAnimationTestWorld::IsPlaying(const UModularWeaponComponent& Component, const UAnimMontage& Montage)
{
	const USkeletalMeshComponent* Mesh = Component.GetOwner()->FindComponentByClass<USkeletalMeshComponent>();
	const UAnimInstance* AnimInstance = Mesh ? Mesh->GetAnimInstance() : nullptr;
	return AnimInstance && AnimInstance->Montage_IsActive(&Montage);
}

FString FModularWeaponAnimationTestWorld::DescribeWeapons(const UModularWeaponComponent& Component)
{
	TArray<FString> Weapons;
	for (const UModularWeapon* Weapon : Component.GetWeapons())
	{
		const FString State = StaticEnum<EModularWeaponState>()->GetNameStringByValue(static_cast<int64>(Weapon->GetState()));
		Weapons.Add(Weapon->GetDefinition()->GetFName().GetPlainNameString() + TEXT(" ") + State);
	}
	return FString::Join(Weapons, TEXT(", "));
}

TArray<AActor*> FModularWeaponAnimationTestWorld::GetLooks(const UModularWeaponComponent& Component)
{
	TArray<AActor*> Looks;
	Component.GetOwner()->GetAttachedActors(Looks);
	return Looks;
}

FSoftObjectPath FModularWeaponAnimationTestWorld::GetUnloadedAsset()
{
	const FSoftObjectPath Asset(UnloadedAsset);
	if (Asset.ResolveObject())
	{
		Test.AddError(FString::Printf(TEXT("%s is in memory already, so this test can't see how a weapon waits for it."), UnloadedAsset));
	}
	return Asset;
}

void FModularWeaponAnimationTestWorld::SetPaused(bool bPaused)
{
	Wrapper.GetTestWorld()->GetWorldSettings()->SetPauserPlayerState(bPaused ? &AddActor<APlayerState>() : nullptr);
}

double FModularWeaponAnimationTestWorld::GetTimeUntil(TFunctionRef<bool()> IsSo)
{
	const double Start = GetTime();
	for (int32 Frame = 0; Frame < 600 && !IsSo(); ++Frame)
	{
		Tick();
	}
	return GetTime() - Start;
}

#endif // WITH_DEV_AUTOMATION_TESTS
