#include "ModularProjectileTestWorld.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Engine/World.h"
#include "EngineUtils.h"
#include "Misc/AutomationTest.h"
#include "Perception/AIPerceptionComponent.h"
#include "Perception/AISense_Hearing.h"
#include "Perception/AISenseConfig_Hearing.h"

#include "Parts/ModularWeaponDelivery.h"

const FVector FModularProjectileTestWorld::Eyes = FVector(0.0, 0.0, 64.0);


FModularProjectileTestWorld::FModularProjectileTestWorld(FAutomationTestBase& InTest)
	: FModularTargetTestWorld(InTest)
{
	SetProjectiles(FModularTestProjectileSettings());
	TakeStarted();
	TakeTold();
}

FModularProjectileTestWorld::~FModularProjectileTestWorld()
{
	// Every test shares the class, so nothing of this one stays on it.
	SetProjectiles(FModularTestProjectileSettings());
	TakeStarted();
	TakeTold();
}

void FModularProjectileTestWorld::SetProjectiles(const FModularTestProjectileSettings& Settings)
{
	AModularTestProjectile::SetUpAll(Settings);
}

UModularWeaponDefinition& FModularProjectileTestWorld::MakeLauncher(FName Name)
{
	UModularWeaponDefinition& Weapon = MakeWeapon(Name);
	AddAttack<UModularWeaponDelivery_Projectile>(Weapon).Projectile = AModularTestProjectile::StaticClass();
	return Weapon;
}

UModularTestWeaponComponent& FModularProjectileTestWorld::AddLauncher(const FVector& Muzzle)
{
	return AddLauncher(MakeLauncher(TEXT("Bow")), Muzzle);
}

UModularTestWeaponComponent& FModularProjectileTestWorld::AddLauncher(const UModularWeaponDefinition& Weapon, const FVector& Muzzle)
{
	UModularTestWeaponComponent& Weapons = AddShooter({ MakeStart(Weapon) });
	GetShooter(Weapons).Rename(TEXT("Hero"));
	AddSocket(*Weapons.GetOwner(), TEXT("Muzzle"), FTransform(Muzzle));
	return Weapons;
}

AModularTestProjectile& FModularProjectileTestWorld::Launch(UModularTestWeaponComponent& Weapons, float Strength)
{
	TakeStarted();
	const FModularAttack Attack = MakeAttack(Weapons, Strength);
	Attack.Action->Delivery->Deliver(Attack);

	const TArray<AModularTestProjectile*> Launched = TakeStarted();
	if (Launched.Num() == 1 && Launched[0])
	{
		return *Launched[0];
	}
	Test.AddError(FString::Printf(TEXT("The attack launched %d projectiles instead of one that stays."), Launched.Num()));
	return Spawn(FVector(0.0, 0.0, -100000.0));
}

FString FModularProjectileTestWorld::Shoot(UModularTestWeaponComponent& Weapons, double Seconds, double FrameRate)
{
	Launch(Weapons);
	TickFor(Seconds, static_cast<float>(1.0 / FrameRate));
	return TakeHits(Weapons);
}

AModularTestProjectile& FModularProjectileTestWorld::Spawn(const FVector& Place, const FRotator& Facing, AActor* From, APawn* By)
{
	FActorSpawnParameters Parameters;
	Parameters.Owner = From;
	Parameters.Instigator = By;
	return *Wrapper.GetTestWorld()->SpawnActor<AModularTestProjectile>(Place, Facing, Parameters);
}

FModularHitEffect FModularProjectileTestWorld::MakeDamage(float Amount)
{
	FModularHitEffect HitEffect;
	HitEffect.Amount = Amount;
	return HitEffect;
}

TArray<AModularTestProjectile*> FModularProjectileTestWorld::TakeStarted()
{
	TArray<AModularTestProjectile*> Found;
	for (const TWeakObjectPtr<AModularTestProjectile>& Projectile : AModularTestProjectile::Started)
	{
		Found.Add(Projectile.Get());
	}
	AModularTestProjectile::Started.Reset();
	return Found;
}

int32 FModularProjectileTestWorld::CountProjectiles() const
{
	int32 Count = 0;
	for (TActorIterator<AModularTestProjectile> Projectile(Wrapper.GetTestWorld()); Projectile; ++Projectile)
	{
		++Count;
	}
	return Count;
}

TArray<FModularTestProjectileEvent> FModularProjectileTestWorld::TakeTold()
{
	const TArray<FModularTestProjectileEvent> Told = MoveTemp(AModularTestProjectile::Told);
	AModularTestProjectile::Told.Reset();
	return Told;
}

FString FModularProjectileTestWorld::TakeEvents()
{
	return FString::JoinBy(TakeTold(), TEXT(", "), [](const FModularTestProjectileEvent& Event)
	{
		return Event.HitResult ? FString::Printf(TEXT("%s at %.0f"), *Event.Name, Event.HitResult->ImpactPoint.X)
			: FString::Printf(TEXT("explodes at %.0f"), FMath::GridSnap(Event.Place.X, 10.0));
	});
}

UModularTestHitReceiver& FModularProjectileTestWorld::AddListener(FName Name, const FVector& Place, const FVector& HalfSize)
{
	return AddReceiver(AddWall(Name, Place, HalfSize));
}

UModularTestHitReceiver& FModularProjectileTestWorld::AddPerson(FName Name, const FVector& Place, uint8 Team)
{
	AModularTestShooter& Person = AddCharacter<AModularTestShooter>(Place);
	Person.Rename(*Name.ToString());
	AddPart(Person, TEXT("Body"), FVector::ZeroVector, FVector(50.0));
	SetTeam(Person, Team);
	return AddReceiver(Person);
}

FString FModularProjectileTestWorld::TakeReceived(UModularTestHitReceiver& Receiver)
{
	const TArray<FModularHit> Hits = MoveTemp(Receiver.Received);
	Receiver.Received.Reset();
	return FString::JoinBy(Hits, TEXT(", "), [](const FModularHit& Hit)
	{
		return FString::Printf(TEXT("%s %g by %s"), *GetNameSafe(Hit.Target), Hit.GetTotal(EModularHitType::Damage), *GetNameSafe(Hit.Source.User));
	});
}

FString FModularProjectileTestWorld::Walk(AActor& Actor, const FVector& Place)
{
	FHitResult Stop;
	Actor.SetActorLocation(Place, true, &Stop);
	return Stop.bBlockingHit ? GetNameSafe(Stop.GetActor()) : TEXT("None");
}

UAIPerceptionComponent& FModularProjectileTestWorld::AddEars(const FVector& Place)
{
	AActor& Listener = AddCharacter(Place);
	if (!Listener.GetWorld()->GetAISystem())
	{
		// Unreal only gives one to the worlds of real maps.
		Listener.GetWorld()->CreateAISystem();
	}
	UAIPerceptionComponent& Ears = *NewObject<UAIPerceptionComponent>(&Listener);
	UAISenseConfig_Hearing& Hearing = *NewObject<UAISenseConfig_Hearing>(&Ears);
	Hearing.HearingRange = 100000.0f;
	Hearing.DetectionByAffiliation = FAISenseAffiliationFilter(true, true, true);
	Ears.ConfigureSense(Hearing);
	Ears.RegisterComponent();
	return Ears;
}

FName FModularProjectileTestWorld::TakeNoise(UAIPerceptionComponent& Ears, const AActor& Noisy)
{
	// Unreal passes a noise on in one of the next frames.
	TickFor(0.1);
	const FActorPerceptionInfo* Heard = Ears.GetActorInfo(Noisy);
	const FName Tag = Heard ? Heard->LastSensedStimuli[UAISense::GetSenseID<UAISense_Hearing>()].Tag : NAME_None;
	Ears.ForgetAll();
	return Tag;
}

#endif // WITH_DEV_AUTOMATION_TESTS
