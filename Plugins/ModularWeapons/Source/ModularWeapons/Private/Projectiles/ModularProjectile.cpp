#include "Projectiles/ModularProjectile.h"

#include "CollisionQueryParams.h"
#include "CollisionShape.h"
#include "Components/MeshComponent.h"
#include "Components/SphereComponent.h"
#include "Engine/CollisionProfile.h"
#include "Engine/Level.h"
#include "Engine/OverlapResult.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/WorldSettings.h"
#include "Perception/AISense_Hearing.h"
#include "PhysicalMaterials/PhysicalMaterial.h"

#include "Actions/ModularWeaponAction.h"
#include "ModularDamageLibrary.h"
#include "ModularHitReceiverComponent.h"
#include "ModularWeapon.h"
#include "ModularWeaponCues.h"
#include "ModularWeaponDebug.h"
#include "ModularWeaponHits.h"
#include "ModularWeapons.h"
#include "ModularWeaponsLog.h"
#include "ModularWeaponsSettings.h"
#include "ModularWeaponsTags.h"
#include "ModularWeaponTrace.h"
#include "Projectiles/ModularProjectileMovement.h"

namespace
{
	/** How long one without an Initial Life Span can fly, in seconds, such as a rocket that was shot at the sky. */
	constexpr double LongestFlight = 60.0;

	/** The most parts a frame is split into, to look for someone near in each. */
	constexpr int32 MostLooks = 8;

	/** A time is up when no more than this is left of it, in seconds. */
	constexpr double TimeTolerance = 0.0001;

	/** One that bounces is only heard when it goes into something faster than this, in centimeters a second, so it doesn't rattle as it rolls. */
	constexpr double QuietSpeed = 50.0;

	/** How far an explosion starts from the surface it's at, in centimeters. */
	constexpr double DistanceOffSurface = 10.0;

	/** It's still at the surface it met last this far from where it touched it, in centimeters. Unreal stops it a little before, more at a high speed. */
	constexpr float SurfaceTolerance = 10.0f;

	/** It lies on what it met when that faces up at least this much, as the height of its normal. That's a slope of 45 degrees. */
	constexpr double FacesUp = 0.7;

	/**
	 * Tells of a hit: the attack that launched the projectile, as its costs can take something for each hit, or else the weapon. That one doesn't hear
	 * of what a projectile hits that someone else sent back.
	 */
	void TellOf(const FModularHit& Hit, UModularWeaponAction_Attack* Attack)
	{
		UModularWeapon* Weapon = Cast<UModularWeapon>(Hit.Source.SourceObject);
		if (Attack)
		{
			Attack->HandleHit(Hit);
		}
		else if (Weapon && Weapon->GetUser() == Hit.Source.User)
		{
			ModularWeaponHits::Tell(Weapon, Hit);
		}
	}

	/** Where an explosion starts: a little off the surface the projectile is at, or it would reach through a thin one, such as a door. */
	FVector FindBlastCenter(const TOptional<FHitResult>& Surface, const FVector& Location)
	{
		const double Distance = Surface ? (Location - Surface->ImpactPoint) | Surface->ImpactNormal : DistanceOffSurface;
		return Distance < DistanceOffSurface ? Location + Surface->ImpactNormal * (DistanceOffSurface - Distance) : Location;
	}

	/** Where an explosion plays: at the surface the projectile is at, so a burn mark lies flat there, or else in the air. */
	FHitResult FindBlastPlace(const TOptional<FHitResult>& Surface, const FVector& Location)
	{
		FHitResult Place(nullptr, nullptr, Location, FVector::UpVector);
		Place.bBlockingHit = true;
		return Surface.Get(Place);
	}

	/**
	 * What a projectile blocks while it lies still: nothing that moves, such as a character of any object type, an elevator or a door. Traces still
	 * find it, such as to pick it up. When it can be hit, so do shots, and other projectiles of its object type.
	 */
	FCollisionResponseContainer MakeRestingResponses(const USphereComponent& Collision, bool bCanBeHit)
	{
		FCollisionResponseContainer Responses = Collision.GetCollisionResponseToChannels();
		const ECollisionChannel WeaponChannel = GetDefault<UModularWeaponsSettings>()->WeaponChannel;
		for (int32 Index = 0; Index < UE_ARRAY_COUNT(Responses.EnumArray); ++Index)
		{
			const ECollisionChannel Channel = static_cast<ECollisionChannel>(Index);
			const bool bIsObjectType = UCollisionProfile::Get()->ConvertToObjectType(Channel) != ObjectTypeQuery_MAX;
			const bool bIsForHits = bCanBeHit && (Channel == WeaponChannel || Channel == Collision.GetCollisionObjectType());
			if (bIsObjectType && !bIsForHits && Responses.GetResponse(Channel) == ECR_Block)
			{
				Responses.SetResponse(Channel, ECR_Ignore);
			}
		}
		return Responses;
	}

	void DrawBlast(const UWorld& World, const FVector& Center, float Radius, const TArray<FModularHit>& Hits)
	{
		if (ModularWeaponDebug::DrawnSeconds <= 0.0f)
		{
			return;
		}

		TArray<FHitResult> Reached;
		for (const FModularHit& Hit : Hits)
		{
			if (IsValid(Hit.Target))
			{
				Reached.Emplace(Hit.Target, nullptr, Hit.Target->GetActorLocation(), FVector::UpVector);
			}
		}
		ModularWeaponDebug::DrawArea(World, Center, Radius, FVector::UpVector, 180.0f, Reached);
	}
}


AModularProjectile::AModularProjectile()
{
	PrimaryActorTick.bCanEverTick = true;

	// It lets the Visibility channel through, or it would be a wall for the explosion of another, and the camera, which would jump.
	Collision = CreateDefaultSubobject<USphereComponent>(TEXT("Collision"));
	Collision->InitSphereRadius(5.0f);
	Collision->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Collision->SetCollisionObjectType(ECC_WorldDynamic);
	Collision->SetCollisionResponseToAllChannels(ECR_Block);
	Collision->SetCollisionResponseToChannel(ECC_Visibility, ECR_Ignore);
	Collision->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
	Collision->bReturnMaterialOnMove = true;

	// Nobody stands on it, and it doesn't change where an AI can walk.
	Collision->SetWalkableSlopeOverride(FWalkableSlopeOverride(WalkableSlope_Unwalkable, 0.0f));
	Collision->CanCharacterStepUpOn = ECB_No;
	Collision->SetCanEverAffectNavigation(false);
	SetRootComponent(Collision);

	Movement = CreateDefaultSubobject<UModularProjectileMovement>(TEXT("Movement"));
	Movement->SetUpdatedComponent(Collision);
}

void AModularProjectile::BeginPlay()
{
	// Before its Blueprint's Begin Play, which can ask who launched it, or launch it another way.
	const bool bWasLaunched = HitSource.Causer == this;
	if (bWasLaunched)
	{
		Movement->Activate();
	}
	else
	{
		FModularHitSource Source;
		Source.SourceObject = this;

		// Without an Initial Speed, what Unreal has there is a direction, 1 cm a second fast. So this one lies still, such as a mine.
		const bool bLiesStill = Movement->InitialSpeed <= 0.0f && Movement->Velocity.SizeSquared() < 1.01;
		Carry(Source, OwnHitEffects, bLiesStill ? FVector::ZeroVector : Movement->Velocity);
	}
	Start();

	Super::BeginPlay();
}

void AModularProjectile::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	StopIgnoring([](const AActor&) { return true; });

	Super::EndPlay(EndPlayReason);
}

void AModularProjectile::Launch(const FModularHitSource& Source, const TArray<FModularHitEffect>& HitEffects, FVector Velocity, float ExplosionRadius)
{
	if (bExploded || IsActorBeingDestroyed())
	{
		return;
	}

	const AActor* OldUser = HitSource.User;
	Carry(Source, HitEffects, Velocity);
	if (FlightTime > 0.0 && HitSource.User != OldUser)
	{
		// Someone else sends it back. It's theirs now, or it would still go through its Owner, who is mostly the one it came from.
		AActor* NewOwner = HitSource.User == this ? nullptr : HitSource.User.Get();
		APawn* Pawn = Cast<APawn>(NewOwner);
		SetOwner(NewOwner);
		SetInstigator(NewOwner && !Pawn ? NewOwner->GetInstigator() : Pawn);
	}
	if (ExplosionRadius > 0.0f)
	{
		Explosion.Radius = ExplosionRadius;
	}

	// One that is still being spawned starts at Begin Play.
	if (HasActorBegunPlay() || IsActorBeginningPlay())
	{
		// One that someone held until now can have its Movement's Auto Activate off.
		DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
		Movement->Activate();
		if (InitialLifeSpan > 0.0f)
		{
			SetLifeSpan(InitialLifeSpan);
		}
		Start();
	}
}

void AModularProjectile::Carry(const FModularHitSource& Source, const TArray<FModularHitEffect>& HitEffects, const FVector& Velocity)
{
	AActor* User = Source.User;
	if (!IsValid(User))
	{
		User = GetInstigator();
	}
	if (!IsValid(User))
	{
		User = GetOwner();
	}
	User = IsValid(User) ? UModularDamageLibrary::FindPawnOf(User) : this;

	// Launched again for the same user, it still belongs to their attack, and to the team they had: once they're dead or gone, they have none.
	const bool bHasSameUser = HitSource.Causer == this && (User == HitSource.User || (User == this && !IsValid(HitSource.User)));
	if (!bHasSameUser || Source.SourceObject != HitSource.SourceObject)
	{
		Attack = nullptr;
	}
	const FGenericTeamId TeamNow = User == this ? FGenericTeamId::NoTeam : UModularDamageLibrary::FindTeam(User);
	if (!bHasSameUser || TeamNow != FGenericTeamId::NoTeam)
	{
		Team = TeamNow;
	}

	HitSource = Source;
	HitSource.User = User;
	HitSource.Causer = this;
	HitSource.Team = Team;
	CarriedHitEffects = HitEffects;
	LaunchVelocity = Velocity;
}

void AModularProjectile::Start()
{
	Unsettle();
	Leaving = FindWhoToLeave();

	++LaunchCount;
	LaunchTime = GetWorld()->GetTimeSeconds();
	LaunchLocation = GetActorLocation();
	DrawnTo = LaunchLocation;
	LastImpact = FHitResult();
	Age = 0.0;
	FlightTime = 0.0;
	HitTargets.Reset();
	StuckTo.Reset();
	bIsStuck = false;

	StopIgnoring([](const AActor&) { return true; });
	for (const TWeakObjectPtr<AActor>& Left : Leaving)
	{
		IgnoreEachOther(*Left);
	}
	for (AActor* Carrier : { HitSource.User.Get(), UModularDamageLibrary::FindPawnOf(GetOwner()) })
	{
		if (IsValid(Carrier) && Carrier != this)
		{
			TArray<AActor*> Carried;
			Carrier->GetAttachedActors(Carried, true, true);
			Carried.Add(Carrier);
			for (AActor* Other : Carried)
			{
				IgnoreEachOther(*Other);
			}
		}
	}

	if (Movement)
	{
		Movement->SetUpdatedComponent(Collision);
		Movement->bShouldBounce = WhenItHits == EModularProjectileImpact::Bounce;
		if (Movement->MaxSpeed > 0.0f)
		{
			// A lower one would make the speed it's launched at do nothing.
			Movement->MaxSpeed = FMath::Max(Movement->MaxSpeed, static_cast<float>(LaunchVelocity.Size()));
		}
		Movement->Velocity = LaunchVelocity;
		Movement->UpdateComponentVelocity();
	}
}

void AModularProjectile::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	// In the frame it's launched in, it's still where it starts.
	if (LaunchCount == 0 || bExploded || IsActorBeingDestroyed() || GetWorld()->GetTimeSeconds() <= LaunchTime)
	{
		return;
	}
	if (bIsStuck && !StuckTo.IsValid())
	{
		// What it's in is gone, so a charge goes off, and an arrow is gone too. When the whole level is gone, that was only streamed out.
		if (StuckLevel.IsValid())
		{
			Explode();
		}
		Destroy();
		return;
	}

	const int32 ThisLaunch = LaunchCount;
	const double Shortest = DeltaSeconds / static_cast<double>(MostLooks);
	double Left = DeltaSeconds;
	while (Left > 0.0)
	{
		const double Step = FindStep(Left, Shortest);
		Left -= Step;
		Move(Step);
		if (IsOver(ThisLaunch))
		{
			return;
		}
		if (IsSetOff())
		{
			Explode();
			return;
		}
	}

	if (FlightTime >= LongestFlight && GetLifeSpan() <= 0.0f)
	{
		if (ModularWeaponsLog::IsFirst(*this, *GetClass(), TEXT("LongFlight")))
		{
			UE_LOG(LogModularWeapons, Warning, TEXT("[Weapons] %s still flew after %.0f seconds, so it's gone. Set its Initial Life Span to how long it may fly."), *GetNameSafe(GetClass()), LongestFlight);
		}
		Destroy();
	}
}

double AModularProjectile::FindStep(double Left, double Shortest) const
{
	double Step = Left;
	if (Explosion.Radius > 0.0f && Explosion.WhenNear > 0.0f)
	{
		// Half of When Near at most, so a fast one doesn't pass someone between two looks.
		const double Speed = IsMoved() ? Movement->Velocity.Size() : 0.0;
		if (Speed * Step > Explosion.WhenNear * 0.5)
		{
			Step = FMath::Min(FMath::Max(Explosion.WhenNear * 0.5 / Speed, Shortest), Left);
		}
	}
	if (Explosion.Radius > 0.0f)
	{
		for (const double Time : { static_cast<double>(Explosion.AfterSeconds), static_cast<double>(Explosion.ArmingTime) })
		{
			if (Time - Age > TimeTolerance)
			{
				Step = FMath::Min(Step, Time - Age);
			}
		}
	}
	return Step;
}

void AModularProjectile::Move(double Seconds)
{
	Age += Seconds;
	if (IsMoved())
	{
		if (!Movement->Velocity.IsNearlyZero())
		{
			FlightTime += Seconds;
		}
		const int32 ThisLaunch = LaunchCount;
		Movement->TickComponent(static_cast<float>(Seconds), LEVELTICK_All, nullptr);
		if (IsOver(ThisLaunch))
		{
			return;
		}

		ModularWeaponDebug::DrawFlight(*GetWorld(), DrawnTo, GetActorLocation());
		DrawnTo = GetActorLocation();
		LeaveBehind();
	}

	if (LiesStill())
	{
		Settle();
	}
	else
	{
		Unsettle();
	}
}

void AModularProjectile::Settle()
{
	if (FlyingResponses)
	{
		return;
	}
	FlyingResponses = Collision->GetCollisionResponseToChannels();
	Collision->SetCollisionResponseToChannels(MakeRestingResponses(*Collision, UModularDamageLibrary::CanBeHit(this)));

	const TOptional<FHitResult> Surface = FindSurface();
	if (AActor* Ground = Surface ? Surface->GetActor() : nullptr)
	{
		IgnoreEachOther(*Ground);
	}

	// One that came to rest goes along with what it lies on, such as an elevator. One that was only placed there doesn't.
	UPrimitiveComponent* Part = LastImpact.GetComponent();
	if (!IsMoved() && IsValid(Part) && Part->Mobility == EComponentMobility::Movable && Surface && Surface->GetComponent() == Part && !Collision->GetAttachParent())
	{
		AttachedAt = GetActorTransform();
		AttachToComponent(Part, FAttachmentTransformRules::KeepWorldTransform, LastImpact.BoneName);
	}
}

void AModularProjectile::Unsettle()
{
	if (FlyingResponses)
	{
		Collision->SetCollisionResponseToChannels(*FlyingResponses);
		FlyingResponses.Reset();
	}
}

AModularProjectile::EMeeting AModularProjectile::Meet(const FHitResult& Met, float Seconds)
{
	AActor* Other = Met.GetActor();
	if (Other && GoesThrough(*Other))
	{
		IgnoreEachOther(*Other);
		return EMeeting::GoThrough;
	}

	// Where it really hits them, and how it goes on, is settled before the first line that runs the game's own code. That can destroy it, launch it
	// again, or remove what it hit.
	const int32 ThisLaunch = LaunchCount;
	const double SpeedInto = FMath::Max(-(Movement->Velocity | Met.Normal), 0.0);
	const TOptional<FHitResult> Body = IsNewTarget(Other) ? FindBody(Met) : TOptional<FHitResult>();
	FHitResult HitResult = Body.Get(Met);
	HitResult.Distance = static_cast<float>(FVector::Dist(LaunchLocation, HitResult.ImpactPoint));
	Other = HitResult.GetActor();
	const bool bIsNewTarget = IsNewTarget(Other);
	if (bIsNewTarget)
	{
		HitTargets.Add(Other);
	}
	const bool bGoesOn = bIsNewTarget && HitTargets.Num() < MaxTargets;
	if (bGoesOn)
	{
		IgnoreEachOther(*Met.GetActor());
		IgnoreEachOther(*Other);
	}
	LastImpact = HitResult;
	ModularWeaponDebug::DrawFlight(*GetWorld(), DrawnTo, HitResult.Location, &HitResult);
	DrawnTo = HitResult.Location;

	if (Body && !bGoesOn && WhenItHits != EModularProjectileImpact::Bounce)
	{
		SetActorLocation(HitResult.Location, false, nullptr, ETeleportType::TeleportPhysics);
		if (IsOver(ThisLaunch))
		{
			return EMeeting::Stop;
		}
	}
	if (bIsNewTarget && Explosion.Radius <= 0.0f)
	{
		HitTarget(*Other, HitResult);
		if (IsOver(ThisLaunch))
		{
			return EMeeting::Stop;
		}
	}

	// One that rolls goes into the ground a little in every frame, as fast as gravity made it since the last one.
	const double RollingSpeed = FMath::Abs(Movement->GetGravityZ()) * Seconds * 1.1;
	const bool bIsQuiet = WhenItHits == EModularProjectileImpact::Bounce && !bIsNewTarget && SpeedInto <= FMath::Max(QuietSpeed, RollingSpeed);
	if (!bIsQuiet)
	{
		ModularWeaponCues::PlayAt(FindWhoStays(), MakeSource(), ImpactCue, HitResult, static_cast<float>(SpeedInto));
		OnImpact(HitResult);
		if (IsOver(ThisLaunch))
		{
			return EMeeting::Stop;
		}
	}

	if (bGoesOn)
	{
		return EMeeting::GoThrough;
	}
	switch (WhenItHits)
	{
	case EModularProjectileImpact::Bounce:
		return EMeeting::Bounce;

	case EModularProjectileImpact::Stick:
		StickTo(HitResult);
		return EMeeting::Stop;

	case EModularProjectileImpact::Explode:
		Explode();
		break;

	default:
		break;
	}
	Destroy();
	return EMeeting::Stop;
}

void AModularProjectile::HitTarget(AActor& Target, const FHitResult& HitResult)
{
	if (!HasHitEffects())
	{
		return;
	}

	// Copies, as the target can send it back, and it carries something else then.
	UModularWeaponAction_Attack* const LaunchedBy = Attack;
	const TArray<FModularHitEffect> HitEffects = CarriedHitEffects;
	FModularHit Hit;
	if (UModularDamageLibrary::ApplyHit(MakeSource(), HitEffects, &Target, { HitResult }, Hit))
	{
		TellOf(Hit, LaunchedBy);
	}
}

void AModularProjectile::StickTo(const FHitResult& HitResult)
{
	UPrimitiveComponent* Part = HitResult.GetComponent();
	if (!IsValid(Part))
	{
		// Its hit broke what it was in, so a charge goes off, and an arrow is gone too.
		Explode();
		Destroy();
		return;
	}

	const int32 ThisLaunch = LaunchCount;
	StuckTo = Part;
	StuckLevel = Part->GetComponentLevel();
	bIsStuck = true;
	AttachedAt = GetActorTransform();
	AttachToComponent(Part, FAttachmentTransformRules::KeepWorldTransform, HitResult.BoneName);
	if (!IsOver(ThisLaunch))
	{
		Movement->StopSimulating(HitResult);
	}
}

void AModularProjectile::Explode()
{
	if (LaunchCount == 0 || Explosion.Radius <= 0.0f || bExploded || IsActorBeingDestroyed())
	{
		return;
	}

	// Only once, also when its blast sets off another one that would hit it back. Without collision it's in no blast.
	bExploded = true;
	const UWorld& World = *GetWorld();
	const TOptional<FHitResult> Surface = FindSurface();
	const FVector Center = FindBlastCenter(Surface, GetActorLocation());
	const FHitResult Place = FindBlastPlace(Surface, GetActorLocation());
	SetActorEnableCollision(false);

	TArray<FModularHit> Hits;
	if (HasHitEffects())
	{
		Hits = UModularDamageLibrary::ApplyHitsInRadius(MakeSource(), CarriedHitEffects, Center, Explosion.Radius, Explosion.bBlockedByWalls, Explosion.WallChannel);
	}
	DrawBlast(World, Center, Explosion.Radius, Hits);
	for (const FModularHit& Hit : Hits)
	{
		TellOf(Hit, Attack);
	}

	ModularWeaponCues::PlayAt(FindWhoStays(), MakeSource(), ExplosionCue, Place, Explosion.Radius);
	if (Explosion.Loudness > 0.0f)
	{
		const FGameplayTag NoiseTag = Attack ? Attack->Tag : FGameplayTag(ModularWeaponsTags::Weapon_Action_Attack);
		UAISense_Hearing::ReportNoiseEvent(this, Center, Explosion.Loudness, &FindWhoStays(), 0.0f, NoiseTag.GetTagName());
	}
	if (!IsActorBeingDestroyed())
	{
		OnExploded();
	}
	Destroy();
}

TOptional<FHitResult> AModularProjectile::FindSurface() const
{
	FHitResult Surface = LastImpact;
	const USceneComponent* Holder = Collision->GetAttachParent();
	if (Holder && Holder == LastImpact.GetComponent())
	{
		// That can have moved since, and took it along.
		const FTransform Since = AttachedAt.Inverse() * GetActorTransform();
		Surface.Location = Since.TransformPosition(LastImpact.Location);
		Surface.ImpactPoint = Since.TransformPosition(LastImpact.ImpactPoint);
		Surface.Normal = Since.TransformVectorNoScale(LastImpact.Normal);
		Surface.ImpactNormal = Since.TransformVectorNoScale(LastImpact.ImpactNormal);
	}
	const FVector Location = GetActorLocation();
	if (Surface.bBlockingHit && Surface.Location.Equals(Location, SurfaceTolerance))
	{
		return Surface;
	}

	FCollisionQueryParams Params(SCENE_QUERY_STAT(ModularProjectileSurface), false, this);
	TArray<AActor*> Carried;
	GetAttachedActors(Carried, true, true);
	Params.AddIgnoredActors(Carried);
	const FCollisionShape Reach = FCollisionShape::MakeSphere(Collision->GetScaledSphereRadius() + SurfaceTolerance);
	TArray<FOverlapResult> Overlaps;
	GetWorld()->OverlapMultiByChannel(Overlaps, Location, FQuat::Identity, Explosion.WallChannel, Reach, Params);

	// The nearest is the one it takes the most to get Reach out of. The way out goes straight off its surface.
	FMTDResult Nearest;
	for (const FOverlapResult& Overlap : Overlaps)
	{
		UPrimitiveComponent* Part = Overlap.GetComponent();
		const FBodyInstance* Body = Part && Overlap.bBlockingHit ? Part->GetBodyInstance(NAME_None, true, Overlap.ItemIndex) : nullptr;
		FMTDResult WayOut;
		if (Body && Body->OverlapTest(Location, FQuat::Identity, Reach, &WayOut) && WayOut.Distance > Nearest.Distance)
		{
			Nearest = WayOut;
			Surface = FHitResult(Overlap.GetActor(), Part, Location - WayOut.Direction * (Reach.GetSphereRadius() - WayOut.Distance), WayOut.Direction);
			Surface.bBlockingHit = true;
			Surface.PhysMaterial = Body->GetSimplePhysicalMaterial();
		}
	}
	return Nearest.Distance > 0.0f ? Surface : TOptional<FHitResult>();
}

TArray<TWeakObjectPtr<AActor>> AModularProjectile::FindWhoToLeave() const
{
	// It's in whoever holds a shield it hit, too.
	TArray<AActor*> Known;
	const auto AddWithHolders = [&Known](AActor* Actor)
	{
		for (; Actor; Actor = Actor->GetAttachParentActor())
		{
			Known.AddUnique(Actor);
		}
	};
	AddWithHolders(LastImpact.GetActor());
	for (const TWeakObjectPtr<AActor>& Target : HitTargets)
	{
		AddWithHolders(Target.Get());
	}
	for (const TWeakObjectPtr<AActor>& Left : Leaving)
	{
		AddWithHolders(Left.Get());
	}
	Known.RemoveAll([](const AActor* Actor) { return !UModularDamageLibrary::CanBeHit(Actor); });
	if (Known.IsEmpty())
	{
		return {};
	}

	// One that lies on something it has hit, such as a crate, doesn't fall through it when it's kicked. So that only counts when it's in there.
	const bool bLiesOnIt = WhenItHits == EModularProjectileImpact::Bounce && LastImpact.ImpactNormal.Z >= FacesUp;
	const TArray<AActor*> Touched = FindTouched(bLiesOnIt ? -1.0f : SurfaceTolerance);
	TArray<TWeakObjectPtr<AActor>> Found;
	for (AActor* Actor : Known)
	{
		if (Touched.Contains(Actor))
		{
			Found.Add(Actor);
		}
	}
	return Found;
}

void AModularProjectile::LeaveBehind()
{
	if (Leaving.IsEmpty())
	{
		return;
	}
	const TArray<AActor*> Touched = FindTouched(SurfaceTolerance);
	for (int32 Index = Leaving.Num() - 1; Index >= 0; --Index)
	{
		const AActor* Left = Leaving[Index].Get();
		if (!Touched.Contains(Left))
		{
			Leaving.RemoveAt(Index);
			StopIgnoring([this, Left](const AActor& Other)
			{
				const bool bWasLeft = Left && (&Other == Left || Other.IsAttachedTo(Left));
				return bWasLeft && !GoesThrough(Other) && !HitTargets.Contains(&Other);
			});
		}
	}
}

TArray<AActor*> AModularProjectile::FindTouched(float Margin) const
{
	const FCollisionShape Shape = FCollisionShape::MakeSphere(FMath::Max(Collision->GetScaledSphereRadius() + Margin, 0.1f));
	TArray<FOverlapResult> Overlaps;
	GetWorld()->OverlapMultiByChannel(Overlaps, Collision->GetComponentLocation(), FQuat::Identity, Collision->GetCollisionObjectType(), Shape,
		FCollisionQueryParams(SCENE_QUERY_STAT(ModularProjectileTouched), false, this), FCollisionResponseParams(Collision->GetCollisionResponseToChannels()));
	TArray<AActor*> Touched;
	for (const FOverlapResult& Overlap : Overlaps)
	{
		if (Overlap.bBlockingHit && Overlap.GetActor())
		{
			Touched.AddUnique(Overlap.GetActor());
		}
	}
	return Touched;
}

bool AModularProjectile::GoesThrough(const AActor& Other) const
{
	const auto IsWith = [&Other](const TWeakObjectPtr<AActor>& Whom)
	{
		const AActor* Actor = Whom.Get();
		return Actor && (&Other == Actor || Other.IsAttachedTo(Actor));
	};
	if (IsWith(HitSource.User.Get()) || IsWith(UModularDamageLibrary::FindPawnOf(GetOwner())) || Leaving.ContainsByPredicate(IsWith))
	{
		return true;
	}

	// Several of one attack start at the same place.
	const AModularProjectile* Projectile = Cast<AModularProjectile>(&Other);
	const bool bLeftTogether = Projectile && Projectile->HitSource.User == HitSource.User && Projectile->LaunchTime == LaunchTime;
	return bLeftTogether || Other.IsAttachedTo(this) || ModularWeaponTrace::LetsPass(&Other, MakeSource(), CarriedHitEffects);
}

bool AModularProjectile::IsNewTarget(const AActor* Actor) const
{
	return HitTargets.Num() < FMath::Max(MaxTargets, 1) && UModularDamageLibrary::CanBeHit(Actor) && !HitTargets.Contains(Actor);
}

TOptional<FHitResult> AModularProjectile::FindBody(const FHitResult& Met) const
{
	const AActor* Target = Met.GetActor();
	const UPrimitiveComponent* Outside = Met.GetComponent();
	const UModularHitReceiverComponent* HitReceiver = UModularHitReceiverComponent::FindHitReceiver(Target);
	if (!Outside || Outside->IsA<UMeshComponent>() || (HitReceiver && HitReceiver->IsInHitZone(*Outside)))
	{
		return {};
	}

	const FModularHitSource Source = MakeSource();
	FModularProjectileSweep Sweep;
	Sweep.Start = Met.Location;
	Sweep.End = Met.Location + Movement->Velocity.GetSafeNormal() * Outside->Bounds.SphereRadius * 2.0;
	Sweep.Radius = Collision->GetScaledSphereRadius();
	Sweep.Params = ModularWeaponTrace::MakeParams(Source.User);
	Sweep.Params.AddIgnoredActor(this);
	Sweep.Params.AddIgnoredComponent(Outside);
	Sweep.Source = Source;
	Sweep.HitEffects = CarriedHitEffects;

	// By what shots hit, and then by what it hits itself, as either can be all that a body blocks.
	FHitResult Found;
	const auto FindPart = [this, &Sweep, &Found, Target]()
	{
		return ModularWeaponTrace::FindInTheWay(*GetWorld(), Sweep, Found) && Found.GetActor() && (Found.GetActor() == Target || Found.GetActor()->IsAttachedTo(Target));
	};
	Sweep.Channel = GetDefault<UModularWeaponsSettings>()->WeaponChannel;
	if (FindPart())
	{
		return Found;
	}
	Sweep.Channel = Collision->GetCollisionObjectType();
	Sweep.Responses.CollisionResponse = Collision->GetCollisionResponseToChannels();
	return FindPart() ? Found : TOptional<FHitResult>();
}

bool AModularProjectile::IsSetOff() const
{
	if (Explosion.Radius <= 0.0f)
	{
		return false;
	}
	const bool bIsTimeUp = Explosion.AfterSeconds > 0.0f && Age + TimeTolerance >= Explosion.AfterSeconds;
	const bool bIsArmed = Explosion.WhenNear > 0.0f && Age + TimeTolerance >= Explosion.ArmingTime;
	return bIsTimeUp || (bIsArmed && IsSomeoneNear());
}

bool AModularProjectile::IsSomeoneNear() const
{
	const FModularHitSource Source = MakeSource();
	const FVector Center = FindBlastCenter(FindSurface(), GetActorLocation());
	const TArray<FHitResult> Found = UModularDamageLibrary::FindTargetsInArea(Source, Center, Explosion.WhenNear, FVector::UpVector, 180.0f, Explosion.bBlockedByWalls, Explosion.WallChannel);
	return Found.ContainsByPredicate([this, &Source](const FHitResult& HitResult)
	{
		// Never who set it, also when the blast can hurt them. Without Hit Effects, such as a smoke mine, that's anyone else.
		const APawn* Pawn = Cast<APawn>(HitResult.GetActor());
		return Pawn && Pawn != Source.User && (CarriedHitEffects.IsEmpty()
			|| CarriedHitEffects.ContainsByPredicate([&Source, Pawn](const FModularHitEffect& HitEffect) { return UModularDamageLibrary::WorksOn(HitEffect, Source, Pawn); }));
	});
}

bool AModularProjectile::IsOver(int32 Launched) const
{
	return bExploded || IsActorBeingDestroyed() || LaunchCount != Launched;
}

bool AModularProjectile::IsMoved() const
{
	return IsValid(Movement) && Movement->IsRegistered() && !Movement->HasStoppedSimulation();
}

bool AModularProjectile::LiesStill() const
{
	// One that was only placed isn't stopped, as something can still push it.
	const auto IsAboutToMove = [this]()
	{
		return !Movement->Velocity.IsNearlyZero() || !FMath::IsNearlyZero(Movement->GetGravityZ()) || (Movement->bIsHomingProjectile && Movement->HomingTargetComponent.IsValid());
	};
	return !IsMoved() || !IsAboutToMove();
}

void AModularProjectile::IgnoreEachOther(AActor& Other)
{
	IgnoredActors.AddUnique(&Other);
	Collision->IgnoreActorWhenMoving(&Other, true);
	Other.ForEachComponent<UPrimitiveComponent>(false, [this](UPrimitiveComponent* Part)
	{
		if (Part->Mobility == EComponentMobility::Movable)
		{
			Part->IgnoreActorWhenMoving(this, true);
		}
	});
}

void AModularProjectile::StopIgnoring(TFunctionRef<bool(const AActor&)> Whom)
{
	IgnoredActors.RemoveAll([this, &Whom](const TWeakObjectPtr<AActor>& Ignored)
	{
		AActor* Other = Ignored.Get();
		if (Other && !Whom(*Other))
		{
			return false;
		}
		if (Other)
		{
			Collision->IgnoreActorWhenMoving(Other, false);
			Other->ForEachComponent<UPrimitiveComponent>(false, [this](UPrimitiveComponent* Part) { Part->IgnoreActorWhenMoving(this, false); });
		}
		return true;
	});
}

FModularHitSource AModularProjectile::MakeSource() const
{
	FModularHitSource Source = HitSource;
	if (!IsValid(Source.User))
	{
		Source.User = const_cast<AModularProjectile*>(this);
	}
	return Source;
}

bool AModularProjectile::HasOwnEvents() const
{
	return GetClass()->IsFunctionImplementedInScript(GET_FUNCTION_NAME_CHECKED(AModularProjectile, OnImpact))
		|| GetClass()->IsFunctionImplementedInScript(GET_FUNCTION_NAME_CHECKED(AModularProjectile, OnExploded));
}

bool AModularProjectile::HasHitEffects() const
{
	// Without any, a hit only says that it does nothing. That's wrong for one that does something itself, and a weapon's data validation says it already.
	return !CarriedHitEffects.IsEmpty() || !(HasOwnEvents() || Cast<UModularWeapon>(HitSource.SourceObject));
}

AActor& AModularProjectile::FindWhoStays() const
{
	AActor* User = HitSource.User;
	return IsValid(User) && User != this ? *User : *GetWorld()->GetWorldSettings();
}
