#include "ModularTargetTestWorld.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "AIController.h"
#include "Components/BoxComponent.h"
#include "Components/SphereComponent.h"
#include "Engine/CollisionProfile.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"

#include "ModularHitReceiverComponent.h"


UModularTestWeaponComponent& FModularTargetTestWorld::AddShooter(const TArray<FModularStartingWeapon>& StartingWeapons, const FVector& Place)
{
	AModularTestShooter& Shooter = AddCharacter<AModularTestShooter>(Place);
	NewObject<UModularHitReceiverComponent>(&Shooter)->RegisterComponent();
	return AddWeaponComponent(Shooter, StartingWeapons);
}

AModularTestShooter& FModularTargetTestWorld::GetShooter(const UModularWeaponComponent& Weapons)
{
	return *CastChecked<AModularTestShooter>(Weapons.GetOwner());
}

AModularTestCamera& FModularTargetTestWorld::AddPlayerController(const UModularWeaponComponent& Weapons)
{
	APlayerController& Player = *Wrapper.GetTestWorld()->SpawnActorDeferred<APlayerController>(APlayerController::StaticClass(), FTransform::Identity);
	Player.PlayerCameraManagerClass = AModularTestCamera::StaticClass();

	// As Unreal does when someone starts to play.
	Player.SetAsLocalPlayerController();
	Player.FinishSpawning(FTransform::Identity);
	Player.Possess(&GetShooter(Weapons));

	Test.TestTrue(TEXT("The player plays here"), Player.IsLocalController());
	Test.TestTrue(TEXT("The player looks through the shooter"), Player.GetViewTarget() == &GetShooter(Weapons));

	AModularTestCamera& Camera = *CastChecked<AModularTestCamera>(Player.PlayerCameraManager);
	Camera.Look(GetShooter(Weapons).GetPawnViewLocation(), FRotator::ZeroRotator);
	return Camera;
}

AAIController& FModularTargetTestWorld::AddAIController(const UModularWeaponComponent& Weapons)
{
	AAIController& Controller = *Wrapper.GetTestWorld()->SpawnActor<AAIController>();
	Controller.Possess(&GetShooter(Weapons));
	return Controller;
}

UModularTestWeaponComponent_Turret& FModularTargetTestWorld::AddTurret(const TArray<FModularStartingWeapon>& StartingWeapons, FName Barrel)
{
	AActor& Turret = AddCharacter(FVector::ZeroVector);
	UModularTestWeaponComponent_Turret* Weapons = NewObject<UModularTestWeaponComponent_Turret>(&Turret);
	Weapons->StartingWeapons = StartingWeapons;
	Weapons->Barrel = Barrel;
	Weapons->RegisterComponent();
	return *Weapons;
}

UModularWeaponAction_Attack& FModularTargetTestWorld::GetAttack(const UModularWeaponComponent& Weapons)
{
	return *CastChecked<UModularWeaponAction_Attack>(GetWeapon(Weapons).GetActions()[0]);
}

FModularAttack FModularTargetTestWorld::MakeAttack(const UModularWeaponComponent& Weapons, float Strength)
{
	FModularAttack Attack;
	Attack.Weapon = &GetWeapon(Weapons);
	Attack.Action = &GetAttack(Weapons);
	Attack.Strength = Strength;
	Weapons.FindAim(Attack.AimStart, Attack.AimDirection);
	return Attack;
}

FString FModularTargetTestWorld::Deliver(UModularTestWeaponComponent& Weapons, float Strength)
{
	const FModularAttack Attack = MakeAttack(Weapons, Strength);
	Attack.Action->Delivery->Deliver(Attack);
	return TakeHits(Weapons);
}

FString FModularTargetTestWorld::TakeHits(UModularTestWeaponComponent& Weapons)
{
	const TArray<FModularHit> Hits = MoveTemp(Weapons.Hits);
	Weapons.Hits.Reset();
	return FString::JoinBy(Hits, TEXT(", "), [](const FModularHit& Hit) { return FString::Printf(TEXT("%s %g"), *GetNameSafe(Hit.Target), Hit.GetTotal(EModularHitType::Damage)); });
}

UModularTestMesh& FModularTargetTestWorld::AddSocket(AActor& Actor, FName Socket, const FTransform& Offset)
{
	UModularTestMesh* Mesh = NewObject<UModularTestMesh>(&Actor);
	Mesh->Sockets.Add(Socket, FTransform::Identity);
	Mesh->SetupAttachment(Actor.GetRootComponent());
	Mesh->SetRelativeTransform(Offset);
	Mesh->RegisterComponent();
	return *Mesh;
}

AActor& FModularTargetTestWorld::AddTarget(FName Name, const FVector& Place, const FVector& HalfSize)
{
	AActor& Target = AddWall(Name, Place, HalfSize);
	NewObject<UModularHitReceiverComponent>(&Target)->RegisterComponent();
	return Target;
}

AActor& FModularTargetTestWorld::AddWall(FName Name, const FVector& Place, const FVector& HalfSize)
{
	FActorSpawnParameters Parameters;
	Parameters.Name = Name;
	AActor& Wall = *Wrapper.GetTestWorld()->SpawnActor<AActor>(Parameters);
	Wall.SetRootComponent(&AddPart(Wall, TEXT("Body"), Place, HalfSize));
	return Wall;
}

AModularTestShooter& FModularTargetTestWorld::AddFighter(FName Name, const FVector& Place, uint8 Team)
{
	AModularTestShooter& Fighter = AddCharacter<AModularTestShooter>(Place);
	Fighter.Rename(*Name.ToString());
	NewObject<UModularHitReceiverComponent>(&Fighter)->RegisterComponent();
	AddPart(Fighter, TEXT("Body"), FVector::ZeroVector, FVector(50.0));
	SetTeam(Fighter, Team);
	return Fighter;
}

void FModularTargetTestWorld::SetTeam(APawn& Pawn, uint8 Team)
{
	AAIController& Controller = *Wrapper.GetTestWorld()->SpawnActor<AAIController>();
	Controller.Possess(&Pawn);
	Controller.SetGenericTeamId(FGenericTeamId(Team));
}

void FModularTargetTestWorld::Attach(AActor& Actor, AActor& Parent)
{
	Actor.AttachToActor(&Parent, FAttachmentTransformRules::KeepWorldTransform);
}

UBoxComponent& FModularTargetTestWorld::AddPart(AActor& Actor, FName Name, const FVector& Offset, const FVector& HalfSize)
{
	UBoxComponent* Part = NewObject<UBoxComponent>(&Actor, Name);
	Part->InitBoxExtent(HalfSize);
	Part->SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);
	Part->SetupAttachment(Actor.GetRootComponent());
	Part->SetRelativeLocation(Offset);
	Part->RegisterComponent();
	return *Part;
}

USphereComponent& FModularTargetTestWorld::AddTrigger(AActor& Actor, float Radius)
{
	USphereComponent* Trigger = NewObject<USphereComponent>(&Actor);
	Trigger->InitSphereRadius(Radius);
	Trigger->SetCollisionProfileName(TEXT("OverlapAll"));
	Trigger->SetupAttachment(Actor.GetRootComponent());
	Trigger->RegisterComponent();
	return *Trigger;
}

FString FModularTargetTestWorld::GetNames(const TArray<FHitResult>& HitResults)
{
	return FString::JoinBy(HitResults, TEXT(", "), [](const FHitResult& HitResult) { return GetNameSafe(HitResult.GetActor()); });
}

#endif // WITH_DEV_AUTOMATION_TESTS
