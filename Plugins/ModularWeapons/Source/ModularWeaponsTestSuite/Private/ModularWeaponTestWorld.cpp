#include "ModularWeaponTestWorld.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "AbilitySystemComponent.h"
#include "GameFramework/PlayerState.h"
#include "Misc/AutomationTest.h"


UModularTestWeaponComponent& FModularWeaponTestWorld::AddUser(const TArray<FModularStartingWeapon>& StartingWeapons, const FVector& Place)
{
	return AddWeaponComponent(AddCharacter(Place), StartingWeapons);
}

UModularTestWeaponComponent& FModularWeaponTestWorld::AddPlayerUser(const TArray<FModularStartingWeapon>& StartingWeapons, const FVector& Place)
{
	AModularTestPlayer& Player = AddPlayer(Place);
	GetAbilitySystem(Player).InitAbilityActorInfo(Player.GetPlayerState(), &Player);
	return AddWeaponComponent(Player, StartingWeapons);
}

UModularTestWeaponComponent& FModularWeaponTestWorld::AddWeaponComponent(AActor& Actor, const TArray<FModularStartingWeapon>& StartingWeapons)
{
	UModularTestWeaponComponent* Component = NewObject<UModularTestWeaponComponent>(&Actor);
	Component->StartingWeapons = StartingWeapons;
	Component->RegisterComponent();
	return *Component;
}

UModularWeapon& FModularWeaponTestWorld::GetWeapon(const UModularWeaponComponent& Component, int32 Index)
{
	const TArray<UModularWeapon*> Weapons = Component.GetWeapons();
	if (Weapons.IsValidIndex(Index))
	{
		return *Weapons[Index];
	}
	Test.AddError(FString::Printf(TEXT("There's no weapon %d, only %d of them."), Index, Weapons.Num()));
	return *NewObject<UModularWeapon>();
}

UModularWeaponDefinition& FModularWeaponTestWorld::MakeWeapon(FName Name)
{
	UPackage* Package = GetTransientPackage();
	UModularWeaponDefinition* Weapon = NewObject<UModularWeaponDefinition>(Package, MakeUniqueObjectName(Package, UModularWeaponDefinition::StaticClass(), Name));
	Assets.Emplace(Weapon);
	return *Weapon;
}

UModularWeaponDefinition& FModularWeaponTestWorld::MakeGun(FName Name, float MagazineSize)
{
	UModularWeaponDefinition& Weapon = MakeWeapon(Name);
	AddMagazine(Weapon, ModularWeaponTestTags::Rounds, MagazineSize, ModularWeaponTestTags::Ammo_Bullet);
	return Weapon;
}

void FModularWeaponTestWorld::AddStat(UModularWeaponDefinition& Weapon, FGameplayTag Stat, float Number)
{
	FModularWeaponStat& Added = Weapon.Stats.AddDefaulted_GetRef();
	Added.Stat = Stat;
	Added.Number = Number;
}

void FModularWeaponTestWorld::AddMagazine(UModularWeaponDefinition& Weapon, FGameplayTag Rounds, const FModularNumber& Size, FGameplayTag Ammo)
{
	FModularWeaponMagazine& Added = Weapon.Magazines.AddDefaulted_GetRef();
	Added.Rounds = Rounds;
	Added.Size = Size;
	Added.Ammo = Ammo;
}

FModularNumber FModularWeaponTestWorld::MakeNumber(float Value, FGameplayTag Stat)
{
	FModularNumber Number = Value;
	Number.Stat = Stat;
	return Number;
}

FModularStartingWeapon FModularWeaponTestWorld::MakeStart(const UModularWeaponDefinition& Weapon, bool bDrawn, int32 Level)
{
	FModularStartingWeapon Start;
	Start.Weapon = &Weapon;
	Start.bDrawn = bDrawn;
	Start.Level = Level;
	return Start;
}

void FModularWeaponTestWorld::Tick(float Seconds)
{
	Wrapper.TickTestWorld(Seconds);
}

void FModularWeaponTestWorld::TickFor(double Seconds, float FrameTime)
{
	const int32 Frames = FMath::CeilToInt32(Seconds / FrameTime - UE_KINDA_SMALL_NUMBER);
	for (int32 Frame = 0; Frame < Frames; ++Frame)
	{
		Tick(FrameTime);
	}
}

double FModularWeaponTestWorld::GetTime() const
{
	return Wrapper.GetTestWorld()->GetTimeSeconds();
}

#endif // WITH_DEV_AUTOMATION_TESTS
