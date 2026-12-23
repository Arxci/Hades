#include "ModularSwingTestWorld.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Animation/AnimComposite.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Animation/AnimNotifies/AnimNotify.h"
#include "Animation/AnimNotifies/AnimNotifyState.h"
#include "Animation/Skeleton.h"
#include "Components/BoxComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Misc/AutomationTest.h"
#include "UObject/Package.h"

#include "Actions/ModularWeaponAction.h"
#include "ModularWeaponsTags.h"
#include "Parts/ModularWeaponDelivery.h"
#include "Parts/ModularWeaponTrigger.h"

namespace
{
	const FName BladeStart = TEXT("BladeStart");
	const FName BladeEnd = TEXT("BladeEnd");

	template <typename T>
	T& MakeEmptySwingAnimation(FName Name, float Length)
	{
		UPackage* Package = GetTransientPackage();
		T* Animation = NewObject<T>(Package, MakeUniqueObjectName(Package, T::StaticClass(), Name));
		Animation->SetSkeleton(LoadObject<USkeleton>(nullptr, TEXT("/Engine/EngineMeshes/SkeletalCube_Skeleton.SkeletalCube_Skeleton")));
		Animation->SetCompositeLength(Length);
		return *Animation;
	}
}


FVector FModularSwingTestWorld::At(double Angle, double Distance, double Height)
{
	return FRotator(0.0, Angle, 0.0).RotateVector(FVector(Distance, 0.0, Height));
}

UModularWeaponDefinition& FModularSwingTestWorld::MakeKnife(FName Name)
{
	UModularWeaponDefinition& Weapon = MakeWeapon(Name);
	AddAttack<UModularWeaponDelivery_Swing>(Weapon);
	UModularWeaponAction_Attack& Attack = *CastChecked<UModularWeaponAction_Attack>(Weapon.Actions[0]);
	Attack.Trigger = &MakePart<UModularWeaponTrigger_Press>(Attack);
	Attack.Trigger->TimeBetweenAttacks = TimeBetweenSwings;
	Attack.Animation.Time = SwingTime;
	return Weapon;
}

UModularTestWeaponComponent& FModularSwingTestWorld::AddSwinger()
{
	return AddSwinger(MakeKnife());
}

UModularTestWeaponComponent& FModularSwingTestWorld::AddSwinger(const UModularWeaponDefinition& Weapon, FName Name, const FVector& Place)
{
	UModularTestWeaponComponent& Weapons = AddShooter({ MakeStart(Weapon) }, Place);
	AModularTestShooter& User = GetShooter(Weapons);
	User.Rename(*Name.ToString());
	AddPart(User, TEXT("Torso"), FVector::ZeroVector, FVector(30.0, 30.0, 80.0));
	AddBlade(User);
	return Weapons;
}

UModularTestMesh& FModularSwingTestWorld::AddBlade(AActor& User, double Handle, double Tip)
{
	// The mesh is at the user's middle, so its sockets are where they are seen from there.
	UModularTestMesh& Blade = AddSocket(User, BladeStart, FTransform::Identity);
	Blade.Sockets.Add(BladeStart, FTransform(FVector(Handle, 0.0, 0.0)));
	Blade.Sockets.Add(BladeEnd, FTransform(FVector(Tip, 0.0, 0.0)));
	return Blade;
}

UModularTestMesh& FModularSwingTestWorld::GetBlade(const UModularWeaponComponent& Weapons)
{
	return *Weapons.GetOwner()->FindComponentByClass<UModularTestMesh>();
}

void FModularSwingTestWorld::Point(UModularTestMesh& Blade, double Angle)
{
	for (TPair<FName, FTransform>& Socket : Blade.Sockets)
	{
		const FVector Place = Socket.Value.GetLocation();
		Socket.Value.SetLocation(At(Angle, Place.Size2D(), Place.Z));
		Socket.Value.SetRotation(FRotator(0.0, Angle, 0.0).Quaternion());
	}
}

void FModularSwingTestWorld::Play(double Seconds, double FrameRate, TFunctionRef<void(double Time)> Move)
{
	// 0.15 seconds at 20 frames a second are 3 frames, also when a rounding error makes it a tiny bit more.
	const int32 Frames = FMath::CeilToInt32(Seconds * FrameRate - UE_KINDA_SMALL_NUMBER);
	for (int32 Frame = 1; Frame <= Frames; ++Frame)
	{
		Move(FMath::Min(Seconds, Frame / FrameRate));
		Tick(static_cast<float>(1.0 / FrameRate));
	}
}

void FModularSwingTestWorld::Turn(UModularTestMesh& Blade, double From, double To, double Seconds, double FrameRate)
{
	const TWeakObjectPtr<UModularTestMesh> Turned = &Blade;
	Play(Seconds, FrameRate, [&Turned, From, To, Seconds](double Time)
	{
		if (Turned.IsValid())
		{
			Point(*Turned, FMath::Lerp(From, To, Time / Seconds));
		}
	});
}

FString FModularSwingTestWorld::Swing(UModularTestWeaponComponent& Weapons, double From, double To, double Seconds, double FrameRate)
{
	UModularTestMesh& Blade = GetBlade(Weapons);
	Point(Blade, From);
	Weapons.StartAction(ModularWeaponsTags::Weapon_Action_Attack);
	Turn(Blade, From, To, Seconds, FrameRate);
	TickFor(TimeBetweenSwings + 0.1 - Seconds, static_cast<float>(1.0 / FrameRate));
	return TakeHits(Weapons);
}

USkeletalMeshComponent& FModularSwingTestWorld::AddBody(UModularTestWeaponComponent& Weapons, const TCHAR* Mesh)
{
	AActor& User = *Weapons.GetOwner();
	USkeletalMeshComponent& Body = *NewObject<USkeletalMeshComponent>(&User, TEXT("Body"));
	Body.SetSkeletalMeshAsset(LoadObject<USkeletalMesh>(nullptr, Mesh));
	Body.SetupAttachment(User.GetRootComponent());
	Body.RegisterComponent();
	Body.SetAnimInstanceClass(UAnimInstance::StaticClass());
	Weapons.UserMesh = Body.GetFName();
	return Body;
}

UAnimMontage& FModularSwingTestWorld::MakeSwingMontage(float Length)
{
	UAnimMontage& Montage = MakeEmptySwingAnimation<UAnimMontage>(TEXT("SwingMontage"), Length);
	SwingAnimations.Emplace(&Montage);

	// Every montage has a section, also one that a designer added none to.
	AddSection(Montage, TEXT("Default"), 0.0f);
	return Montage;
}

void FModularSwingTestWorld::AddSection(UAnimMontage& Montage, FName Name, float Start)
{
	FCompositeSection& Section = Montage.CompositeSections.AddDefaulted_GetRef();
	Section.SectionName = Name;
	Section.Link(&Montage, Start);
}

UAnimComposite& FModularSwingTestWorld::MakeSwingAnimation(float Length)
{
	UAnimComposite& Animation = MakeEmptySwingAnimation<UAnimComposite>(TEXT("SwingAnimation"), Length);
	SwingAnimations.Emplace(&Animation);
	return Animation;
}

UAnimMontage& FModularSwingTestWorld::MakeSwingMontageOf(UAnimSequenceBase& Animation, float PlayRate)
{
	UAnimMontage& Montage = MakeSwingMontage(Animation.GetPlayLength() / PlayRate);
	Montage.SetSkeleton(Animation.GetSkeleton());
	FAnimSegment& Segment = Montage.SlotAnimTracks[0].AnimTrack.AnimSegments.AddDefaulted_GetRef();
	Segment.SetAnimReference(&Animation, true);
	Segment.AnimPlayRate = PlayRate;
	return Montage;
}

void FModularSwingTestWorld::AddNotify(UAnimSequenceBase& Animation, TSubclassOf<UAnimNotify> Notify, float Time)
{
	FAnimNotifyEvent& Event = Animation.Notifies.AddDefaulted_GetRef();
	Event.NotifyName = Notify->GetFName();
	Event.Notify = NewObject<UAnimNotify>(&Animation, Notify);
	Event.Link(&Animation, Time);
	Animation.RefreshCacheData();
}

void FModularSwingTestWorld::AddNotifyState(UAnimSequenceBase& Animation, TSubclassOf<UAnimNotifyState> State, float Start, float End)
{
	FAnimNotifyEvent& Event = Animation.Notifies.AddDefaulted_GetRef();
	Event.NotifyName = State->GetFName();
	Event.NotifyStateClass = NewObject<UAnimNotifyState>(&Animation, State);
	Event.Link(&Animation, Start);
	Event.SetDuration(End - Start);
	Event.EndLink.Link(&Animation, End);
	Animation.RefreshCacheData();
}

#endif // WITH_DEV_AUTOMATION_TESTS
