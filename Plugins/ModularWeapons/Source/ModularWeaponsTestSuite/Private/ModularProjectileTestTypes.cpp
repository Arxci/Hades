#include "ModularProjectileTestTypes.h"

#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/CollisionProfile.h"
#include "Engine/World.h"
#include "GameFramework/ProjectileMovementComponent.h"

TArray<FModularTestProjectileEvent> AModularTestProjectile::Told;
TArray<TWeakObjectPtr<AModularTestProjectile>> AModularTestProjectile::Started;
FModularTestProjectileSettings AModularTestProjectile::Settings;


AModularTestProjectile::AModularTestProjectile()
{
	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	Mesh->SetupAttachment(Collision);
	SetUp();
}

void AModularTestProjectile::SetUpAll(const FModularTestProjectileSettings& NewSettings)
{
	Settings = NewSettings;
	GetMutableDefault<AModularTestProjectile>()->SetUp();
}

void AModularTestProjectile::SetUp()
{
	WhenItHits = Settings.WhenItHits;
	MaxTargets = Settings.MaxTargets;
	Explosion = Settings.Explosion;
	OwnHitEffects = Settings.OwnHitEffects;
	ImpactCue = Settings.ImpactCue;
	ExplosionCue = Settings.ExplosionCue;
	InitialLifeSpan = Settings.LifeSpan;

	Collision->InitSphereRadius(Settings.Radius);
	Movement->InitialSpeed = Settings.InitialSpeed;
	Movement->MaxSpeed = Settings.MaxSpeed;
	Movement->ProjectileGravityScale = Settings.Gravity;
	Movement->Bounciness = Settings.Bounciness;
	Movement->Friction = Settings.Friction;
	Movement->SetAutoActivate(Settings.bAutoActivate);
	Mesh->SetCollisionProfileName(Settings.bMeshCollides ? UCollisionProfile::BlockAll_ProfileName : UCollisionProfile::NoCollision_ProfileName);
}

void AModularTestProjectile::BeginPlay()
{
	Started.Add(this);

	Super::BeginPlay();
}

void AModularTestProjectile::NotifyHit(UPrimitiveComponent* MyComp, AActor* Other, UPrimitiveComponent* OtherComp, bool bSelfMoved, FVector HitLocation, FVector HitNormal, FVector NormalImpulse,
	const FHitResult& Hit)
{
	Super::NotifyHit(MyComp, Other, OtherComp, bSelfMoved, HitLocation, HitNormal, NormalImpulse, Hit);

	if (const auto React = Settings.OnEventHit)
	{
		React(*this);
	}
}

FModularTestProjectileEvent& AModularTestProjectile::AddEvent() const
{
	FModularTestProjectileEvent& Event = Told.AddDefaulted_GetRef();
	Event.Place = GetActorLocation();
	Event.Time = GetWorld()->GetTimeSeconds();
	return Event;
}

void AModularTestProjectile::ProcessEvent(UFunction* Function, void* Parameters)
{
	static const FName BeginPlayEvent = TEXT("ReceiveBeginPlay");
	static const FName ImpactEvent = TEXT("OnImpact");
	static const FName ExplodedEvent = TEXT("OnExploded");

	Super::ProcessEvent(Function, Parameters);

	// Copies, as what the game does can set up other projectiles.
	const FName Event = Function->GetFName();
	if (Event == ImpactEvent)
	{
		const FHitResult HitResult = *static_cast<const FHitResult*>(Parameters);
		FModularTestProjectileEvent& Impact = AddEvent();
		Impact.HitResult = HitResult;
		Impact.Name = GetNameSafe(HitResult.GetActor());
		if (const auto React = Settings.OnImpact)
		{
			React(*this, HitResult);
		}
	}
	else if (Event == BeginPlayEvent)
	{
		if (const auto React = Settings.OnBeginPlay)
		{
			React(*this);
		}
	}
	else if (Event == ExplodedEvent)
	{
		AddEvent();
		if (const auto React = Settings.OnExploded)
		{
			React(*this);
		}
	}
}
