#include "ModularWeaponSwing.h"

#include "CollisionQueryParams.h"
#include "CollisionShape.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"

#include "Animation/ModularWeaponPlayback.h"
#include "ModularDamageLibrary.h"
#include "ModularWeapon.h"
#include "ModularWeaponComponent.h"
#include "ModularWeaponDebug.h"
#include "ModularWeaponDefinition.h"
#include "ModularWeapons.h"
#include "ModularWeaponsLog.h"
#include "ModularWeaponsSettings.h"
#include "ModularWeaponTrace.h"

using ModularWeaponRules::FBlade;
using ModularWeaponRules::FBladeWay;

namespace
{
	/** A mesh whose bones move for swings, also while nobody sees it. */
	struct FSwungMesh
	{
		/** Its own setting, which it gets back once the last swing on it is over. */
		EVisibilityBasedAnimTickOption OwnOption = EVisibilityBasedAnimTickOption::AlwaysTickPose;
		int32 Swings = 0;
	};

	/** All of them, as several swings can be on one mesh, such as with a blade in each hand. */
	TMap<TObjectKey<USkinnedMeshComponent>, FSwungMesh> SwungMeshes;

	void BeginSwingOn(USkinnedMeshComponent& Mesh)
	{
		FSwungMesh& Swung = SwungMeshes.FindOrAdd(TObjectKey<USkinnedMeshComponent>(&Mesh));
		if (Swung.Swings == 0)
		{
			Swung.OwnOption = Mesh.VisibilityBasedAnimTickOption;
			Mesh.VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
		}
		++Swung.Swings;
	}

	void EndSwingOn(TObjectKey<USkinnedMeshComponent> Key)
	{
		FSwungMesh& Swung = SwungMeshes.FindChecked(Key);
		--Swung.Swings;
		if (Swung.Swings > 0)
		{
			return;
		}

		// The mesh can be gone by now, and the game can have changed the setting in the meantime.
		USkinnedMeshComponent* Mesh = Key.ResolveObjectPtr();
		if (Mesh && Mesh->VisibilityBasedAnimTickOption == EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones)
		{
			Mesh->VisibilityBasedAnimTickOption = Swung.OwnOption;
		}
		SwungMeshes.Remove(Key);
	}

	/** What was touched: the actor, or the component when it has none, such as the brushes of a level. */
	const UObject* FindTouched(const FHitResult& HitResult)
	{
		const UObject* Actor = HitResult.GetActor();
		return Actor ? Actor : HitResult.GetComponent();
	}

	void Ignore(FCollisionQueryParams& Params, const UObject* Touched)
	{
		if (const AActor* Actor = Cast<AActor>(Touched))
		{
			Params.AddIgnoredActor(Actor);
		}
		else if (const UPrimitiveComponent* Component = Cast<UPrimitiveComponent>(Touched))
		{
			Params.AddIgnoredComponent(Component);
		}
	}

	/** Looks around a blade on its way. */
	class FBladeFinder
	{
	public:
		FBladeFinder(const UWorld& InWorld, const AActor* InUser, TConstArrayView<FModularWeaponHitEffect> InHitEffects)
			: World(InWorld)
			, User(InUser)
			, HitEffects(InHitEffects)
			, Channel(GetDefault<UModularWeaponsSettings>()->WeaponChannel)
			, Params(ModularWeaponTrace::MakeParams(InUser))
		{
		}

		/** Everything a blade touches on a bit of its way, in the order it gets there, and what's nearer to the eyes first at the same time. */
		TArray<FHitResult> Sweep(const FBlade& Blade, float Radius, const FVector& From, const FVector& To, const FVector& Eyes, TConstArrayView<TWeakObjectPtr<const UObject>> LeftOut) const;

		bool LetsPass(const FHitResult& HitResult) const { return ModularWeaponTrace::LetsPass(HitResult.GetActor(), User, HitEffects); }

		/** Whether something is between the eyes and where a target was touched, such as a wall or a shield. Other targets don't count. */
		bool IsBehindWall(const FHitResult& Target, const FVector& Eyes) const;

	private:
		const UWorld& World;
		const AActor* User;
		const TConstArrayView<FModularWeaponHitEffect> HitEffects;
		const ECollisionChannel Channel;
		const FCollisionQueryParams Params;
	};

	TArray<FHitResult> FBladeFinder::Sweep(const FBlade& Blade, float Radius, const FVector& From, const FVector& To, const FVector& Eyes, TConstArrayView<TWeakObjectPtr<const UObject>> LeftOut) const
	{
		FCollisionQueryParams SweepParams = Params;
		for (const TWeakObjectPtr<const UObject>& Other : LeftOut)
		{
			Ignore(SweepParams, Other.Get());
		}

		// A blade that stands still goes a millimeter, or Unreal wouldn't find what it only just touches.
		const float HalfLength = static_cast<float>(Blade.GetLength() * 0.5);
		const bool bIsPoint = HalfLength < 0.1f;
		const FCollisionShape Shape = bIsPoint ? FCollisionShape::MakeSphere(Radius) : FCollisionShape::MakeCapsule(Radius, HalfLength + Radius);
		const FQuat Rotation = bIsPoint ? FQuat::Identity : FRotationMatrix::MakeFromZ(Blade.End - Blade.Start).ToQuat();
		const FVector End = From.Equals(To, 0.1) ? From + FVector(0.0, 0.0, 0.1) : To;

		TArray<FHitResult> Touched;
		FHitResult HitResult;
		while (World.SweepSingleByChannel(HitResult, From, End, Rotation, Channel, Shape, SweepParams))
		{
			// Something that comes although it's left out would come forever.
			const UObject* Found = FindTouched(HitResult);
			if (!Found || Touched.ContainsByPredicate([Found](const FHitResult& Other) { return FindTouched(Other) == Found; }))
			{
				break;
			}
			Touched.Add(HitResult);
			Ignore(SweepParams, Found);
		}
		Touched.StableSort([&Eyes](const FHitResult& First, const FHitResult& Second)
		{
			return First.Time == Second.Time ? FVector::DistSquared(Eyes, First.ImpactPoint) < FVector::DistSquared(Eyes, Second.ImpactPoint) : First.Time < Second.Time;
		});
		return Touched;
	}

	bool FBladeFinder::IsBehindWall(const FHitResult& Target, const FVector& Eyes) const
	{
		FCollisionQueryParams SightParams = Params;
		Ignore(SightParams, FindTouched(Target));

		TArray<const UObject*> Passed;
		FHitResult HitResult;
		while (World.LineTraceSingleByChannel(HitResult, Eyes, Target.ImpactPoint, Channel, SightParams))
		{
			const UObject* Found = FindTouched(HitResult);
			const bool bIsWall = !UModularDamageLibrary::CanBeHit(HitResult.GetActor()) && !LetsPass(HitResult);
			if (bIsWall || !Found || Passed.Contains(Found))
			{
				// One that the target only leans on isn't in between.
				return FVector::DistSquared(HitResult.ImpactPoint, Target.ImpactPoint) > 1.0;
			}
			Passed.Add(Found);
			Ignore(SightParams, Found);
		}
		return false;
	}
}


FModularWeaponSwing::FModularWeaponSwing(const UModularWeapon& InWeapon, FName InStartSocket, FName InEndSocket, UActorComponent* InCaller)
	: Weapon(&InWeapon)
	, Caller(InCaller)
	, StartSocket(InStartSocket)
	, EndSocket(InEndSocket)
{
	// The montage that says when it can hit plays on this one, which isn't always one that the blade is on.
	USkeletalMeshComponent* UserMesh = InWeapon.GetWeaponComponent()->FindUserMesh();
	if (UserMesh && InCaller)
	{
		InCaller->AddTickPrerequisiteComponent(UserMesh);
	}
	Skip();

	const UModularWeaponDefinition* Definition = InWeapon.GetDefinition();
	for (const FName Socket : { StartSocket, EndSocket })
	{
		if (!Definition || InWeapon.FindMeshWithSocket(Socket) || !ModularWeaponsLog::IsFirst(InWeapon, *Definition, Socket))
		{
			continue;
		}
		if (Socket.IsNone())
		{
			UE_LOG(LogModularWeapons, Warning, TEXT("[Weapons] %s swings with an empty Start Socket or End Socket, so it hits nobody. Name a socket for each end of the blade."), *Definition->GetName());
		}
		else
		{
			UE_LOG(LogModularWeapons, Warning, TEXT("[Weapons] No mesh of %s or of %s has a socket or a bone named %s, so its swings hit nobody. Add that socket, or correct the Start Socket or End Socket that names it."),
				*Definition->GetName(), *GetNameSafe(InWeapon.GetUser()), *Socket.ToString());
		}
	}
}

FModularWeaponSwing::~FModularWeaponSwing()
{
	for (const TObjectKey<USkinnedMeshComponent>& Mesh : MovingMeshes)
	{
		EndSwingOn(Mesh);
	}
}

void FModularWeaponSwing::Skip()
{
	LastPlace = FindPlace();
}

TArray<TArray<FHitResult>> FModularWeaponSwing::Follow(float Radius, TConstArrayView<FModularWeaponSwingPart> Parts, TConstArrayView<FModularWeaponHitEffect> HitEffects, int32 MaxTargets)
{
	const TOptional<FPlace> OldPlace = LastPlace;
	Skip();

	// On another mesh than before, such as after an attachment changed, there's no way from there to here.
	const bool bHasWay = OldPlace && LastPlace && OldPlace->StartMesh == LastPlace->StartMesh && OldPlace->EndMesh == LastPlace->EndMesh;
	TArray<TArray<FHitResult>> Results;
	for (const FModularWeaponSwingPart& Part : Parts)
	{
		if (Part.bIsNew)
		{
			Met.Reset();
			TargetsHit = 0;
		}
		Results.Add(bHasWay ? FindHits(FBladeWay(OldPlace->Blade, LastPlace->Blade), Radius, Part, HitEffects, MaxTargets) : TArray<FHitResult>());
	}
	return Results;
}

TOptional<FModularWeaponSwing::FPlace> FModularWeaponSwing::FindPlace()
{
	const UModularWeapon* SwungWeapon = Weapon.Get();
	UMeshComponent* StartMesh = SwungWeapon ? SwungWeapon->FindMeshWithSocket(StartSocket) : nullptr;
	UMeshComponent* EndMesh = SwungWeapon ? SwungWeapon->FindMeshWithSocket(EndSocket) : nullptr;
	if (!StartMesh || !EndMesh)
	{
		return {};
	}

	MoveBones(*StartMesh);
	MoveBones(*EndMesh);

	FPlace Place;
	const FTransform Start = StartMesh->GetSocketTransform(StartSocket);
	Place.Blade.Start = Start.GetLocation();
	Place.Blade.Rotation = Start.GetRotation();
	Place.Blade.End = EndMesh->GetSocketLocation(EndSocket);
	Place.StartMesh = StartMesh;
	Place.EndMesh = EndMesh;
	return Place;
}

void FModularWeaponSwing::MoveBones(UMeshComponent& Mesh)
{
	for (USceneComponent* Component = &Mesh; Component; Component = Component->GetAttachParent())
	{
		USkinnedMeshComponent* Skinned = Cast<USkinnedMeshComponent>(Component);
		const TObjectKey<USkinnedMeshComponent> Key(Skinned);
		if (!Skinned || MovingMeshes.Contains(Key))
		{
			continue;
		}
		MovingMeshes.Add(Key);
		BeginSwingOn(*Skinned);
		if (Caller.IsValid())
		{
			Caller->AddTickPrerequisiteComponent(Skinned);
		}
	}
}

TArray<FHitResult> FModularWeaponSwing::FindHits(const FBladeWay& Way, float Radius, const FModularWeaponSwingPart& Part, TConstArrayView<FModularWeaponHitEffect> HitEffects, int32 MaxTargets)
{
	TArray<FHitResult> HitResults;
	const UWorld* World = Weapon->GetWorld();
	if (!World)
	{
		return HitResults;
	}

	// Something that isn't a pawn has no eyes, such as a trap, and sees from its blade.
	const APawn* Pawn = Cast<APawn>(Weapon->GetUser());
	const auto FindEyes = [&Way, Pawn](double Share) { return Pawn ? Pawn->GetPawnViewLocation() : Way.GetBladeAt(Share).Start; };
	const FBladeFinder Finder(*World, Weapon->GetUser(), HitEffects);

	// Unreal takes a shape without any thickness for a line, and one that thin would slip through between two frames.
	const float Thickness = FMath::Max(Radius, 1.0f);
	const double OldLength = Way.GetBladeAt(Part.Start).GetLength();
	const double NewLength = Way.GetBladeAt(Part.End).GetLength();
	const int32 Steps = ModularWeaponRules::CountSwingSteps(Way.GetAngle() * (Part.End - Part.Start), FMath::Abs(NewLength - OldLength), FMath::Max(OldLength, NewLength), Thickness);
	TArray<TWeakObjectPtr<const UObject>> LeftOut = Met;
	for (int32 Step = 0; Step < Steps; ++Step)
	{
		const double Start = FMath::Lerp(Part.Start, Part.End, static_cast<double>(Step) / Steps);
		const double End = FMath::Lerp(Part.Start, Part.End, static_cast<double>(Step + 1) / Steps);
		const double Middle = (Start + End) * 0.5;
		const FBlade Held = Way.GetBladeAt(Middle);
		const int32 HitsBefore = HitResults.Num();
		for (const FHitResult& Touched : Finder.Sweep(Held, Thickness, Way.GetBladeAt(Start).GetMiddle(), Way.GetBladeAt(End).GetMiddle(), FindEyes(Middle), LeftOut))
		{
			if (Finder.LetsPass(Touched))
			{
				LeftOut.Add(FindTouched(Touched));
				continue;
			}

			// A target that is out of reach now can still be hit later in the swing, such as past the end of a wall.
			const FVector Eyes = FindEyes(FMath::Lerp(Start, End, static_cast<double>(Touched.Time)));
			const bool bIsTarget = UModularDamageLibrary::CanBeHit(Touched.GetActor());
			if (bIsTarget && ((MaxTargets > 0 && TargetsHit >= MaxTargets) || Finder.IsBehindWall(Touched, Eyes)))
			{
				continue;
			}
			TargetsHit += bIsTarget ? 1 : 0;
			Met.Add(FindTouched(Touched));
			LeftOut.Add(FindTouched(Touched));
			HitResults.Add_GetRef(Touched).Distance = static_cast<float>(FVector::Dist(Eyes, Touched.ImpactPoint));
		}
		ModularWeaponDebug::DrawBlade(*World, Held.Start, Held.End, Thickness, MakeArrayView(HitResults).RightChop(HitsBefore));
	}
	return HitResults;
}
