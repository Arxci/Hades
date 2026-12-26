#include "ModularWeapon.h"

#include "Camera/PlayerCameraManager.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/AssetManager.h"
#include "Engine/StreamableManager.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"

#include "Actions/ModularWeaponAction.h"
#include "Animation/ModularWeaponPlayback.h"
#include "ModularWeaponComponent.h"
#include "ModularWeaponDefinition.h"
#include "ModularWeaponRules.h"

namespace
{
	/** The view of the player who looks through someone, when it draws first-person meshes in a way of their own. Null for everyone else. */
	const FMinimalViewInfo* FindFirstPersonView(const AActor* User)
	{
		const APawn* Pawn = Cast<APawn>(User);
		const APlayerController* Player = Pawn ? Cast<APlayerController>(Pawn->GetController()) : nullptr;
		if (!Player || !Player->IsLocalController() || !Player->PlayerCameraManager || Player->GetViewTarget() != Pawn)
		{
			return nullptr;
		}
		const FMinimalViewInfo& View = Player->PlayerCameraManager->GetCameraCacheView();
		return View.bUseFirstPersonParameters ? &View : nullptr;
	}

	/** Where the player sees a socket of a mesh, or the mesh itself for None. For everyone else it's where it really is. */
	FTransform GetPlaceAsSeen(const UMeshComponent& Mesh, FName Socket, const AActor* User)
	{
		FTransform Transform = Mesh.GetSocketTransform(Socket);
		const FMinimalViewInfo* View = Mesh.FirstPersonPrimitiveType == EFirstPersonPrimitiveType::FirstPerson ? FindFirstPersonView(User) : nullptr;
		if (View)
		{
			// Without the scale, as what starts there has its real size. On the screen it's the same place.
			Transform.SetLocation(View->TransformWorldToFirstPerson(Transform.GetLocation(), true));
		}
		return Transform;
	}
}


UModularWeaponComponent* UModularWeapon::GetWeaponComponent() const
{
	return GetTypedOuter<UModularWeaponComponent>();
}

AActor* UModularWeapon::GetUser() const
{
	const UModularWeaponComponent* Component = GetWeaponComponent();
	return Component ? Component->GetOwner() : nullptr;
}

UWorld* UModularWeapon::GetWorld() const
{
	const UModularWeaponComponent* Component = GetWeaponComponent();
	return Component ? Component->GetWorld() : nullptr;
}

void UModularWeapon::BeginDestroy()
{
	ReleaseAssets();

	Super::BeginDestroy();
}

FGameplayTagContainer UModularWeapon::GetWeaponTags() const
{
	return Definition ? Definition->Tags : FGameplayTagContainer();
}

UModularWeaponAction* UModularWeapon::FindAction(FGameplayTag Action) const
{
	const TObjectPtr<UModularWeaponAction>* Found = Action.IsValid() ? Actions.FindByPredicate([&Action](const UModularWeaponAction* Other) { return Other->Tag == Action; }) : nullptr;
	return Found ? *Found : nullptr;
}

float UModularWeapon::GetWeaponValue(FGameplayTag Value) const
{
	// One that never changed is still the one in Stats.
	const float* Kept = Values.Find(Value);
	return Kept ? *Kept : ModularWeaponRules::ClampKeptValue(Definition ? Definition->FindStat(Value, Level).Get(0.0f) : 0.0f);
}

void UModularWeapon::SetWeaponValue(FGameplayTag Value, float NewValue)
{
	if (!Value.IsValid())
	{
		return;
	}

	const float OldValue = GetWeaponValue(Value);
	const float ClampedValue = ModularWeaponRules::ClampKeptValue(NewValue);
	Values.Add(Value, ClampedValue);

	UModularWeaponComponent* Component = GetWeaponComponent();
	if (Component && ClampedValue != OldValue && Definition && Definition->Magazines.ContainsByPredicate([&Value](const FModularWeaponMagazine& Magazine) { return Magazine.Rounds == Value; }))
	{
		Component->NotifyAmmoChanged(*this);
	}
}

UMeshComponent* UModularWeapon::FindMeshWithSocket(FName Socket) const
{
	if (Socket.IsNone())
	{
		return nullptr;
	}

	TArray<UMeshComponent*> Meshes = FindMeshes();
	if (const AActor* User = GetUser())
	{
		Meshes.Add(GetWeaponComponent()->FindUserMesh());
		User->ForEachComponent<UMeshComponent>(false, [&Meshes](UMeshComponent* Mesh) { Meshes.Add(Mesh); });
	}
	UMeshComponent* const* Found = Meshes.FindByPredicate([Socket](const UMeshComponent* Mesh) { return Mesh && Mesh->DoesSocketExist(Socket); });
	return Found ? *Found : nullptr;
}

TArray<UMeshComponent*> UModularWeapon::FindMeshes() const
{
	TArray<UMeshComponent*> Meshes;
	for (const UModularWeapon* Weapon = this; Weapon; Weapon = Weapon->ParentWeapon)
	{
		Weapon->GatherMeshes(Meshes);
	}
	return Meshes;
}

UMeshComponent* UModularWeapon::FindMesh() const
{
	const TArray<UMeshComponent*> Meshes = FindMeshes();
	return Meshes.IsEmpty() ? nullptr : Meshes[0];
}

USkeletalMeshComponent* UModularWeapon::FindSkeletalMesh() const
{
	TArray<UMeshComponent*> Meshes;
	GatherMeshes(Meshes);
	UMeshComponent* const* Found = Meshes.FindByPredicate([](const UMeshComponent* Mesh) { return Mesh && Mesh->IsA<USkeletalMeshComponent>(); });
	return Found ? CastChecked<USkeletalMeshComponent>(*Found) : nullptr;
}

bool UModularWeapon::HasMesh(const UMeshComponent* Mesh) const
{
	TArray<UMeshComponent*> Meshes;
	GatherMeshes(Meshes);
	return Meshes.Contains(Mesh);
}

FTransform UModularWeapon::GetWeaponSocketTransform(FName Socket, bool bAsSeen) const
{
	const UMeshComponent* Mesh = FindMeshWithSocket(Socket);
	if (!Mesh)
	{
		FVector Start = FVector::ZeroVector;
		FVector Direction = FVector::ForwardVector;
		if (const UModularWeaponComponent* Component = GetWeaponComponent())
		{
			Component->FindAim(Start, Direction);
		}
		return FTransform(Direction.Rotation(), Start);
	}
	return bAsSeen ? GetPlaceAsSeen(*Mesh, Socket, GetUser()) : Mesh->GetSocketTransform(Socket);
}

FTransform UModularWeapon::FindCuePlace(FName Socket, UMeshComponent*& OutMesh) const
{
	OutMesh = FindMeshWithSocket(Socket);
	if (OutMesh)
	{
		return GetPlaceAsSeen(*OutMesh, Socket, GetUser());
	}

	OutMesh = FindMesh();
	return OutMesh ? GetPlaceAsSeen(*OutMesh, NAME_None, GetUser()) : GetWeaponSocketTransform(NAME_None);
}

float UModularWeapon::GetNumber(const FModularNumber& Number) const
{
	// A stat found nowhere counts as 1, so a gun without stats still shoots.
	const float Multiplier = Number.Stat.IsValid() ? FindStat(Number.Stat).Get(1.0f) : 1.0f;
	return ModularWeaponRules::MakeSafe(Number.Value * Multiplier);
}

FModularHitEffect UModularWeapon::GetHitEffect(const FModularWeaponHitEffect& HitEffect) const
{
	const auto Multiply = [this](float Number, const FGameplayTag& Stat)
	{
		FModularNumber Counted = Number;
		Counted.Stat = Stat;
		return GetNumber(Counted);
	};

	FModularHitEffect Result = HitEffect;
	Result.Amount = Multiply(HitEffect.Amount, HitEffect.AmountStat);
	Result.Chance = Multiply(HitEffect.Chance, HitEffect.ChanceStat);
	return Result;
}

TArray<FModularHitEffect> UModularWeapon::GetHitEffects(const TArray<FModularWeaponHitEffect>& HitEffects) const
{
	TArray<FModularHitEffect> Results;
	Results.Reserve(HitEffects.Num());
	for (const FModularWeaponHitEffect& HitEffect : HitEffects)
	{
		const FModularHitEffect Result = GetHitEffect(HitEffect);
		if (Result.Amount != 0.0f || HitEffect.Amount == 0.0f)
		{
			Results.Add(Result);
		}
	}
	return Results;
}

FModularHitSource UModularWeapon::MakeHitSource(float Strength) const
{
	FModularHitSource Source;
	Source.User = GetUser();
	Source.Causer = Source.User;
	Source.SourceObject = const_cast<UModularWeapon*>(this);
	Source.Tags = GetWeaponTags();
	Source.Level = static_cast<float>(Level);
	Source.Strength = Strength;
	return Source;
}

int32 UModularWeapon::GetRounds(const FModularWeaponMagazine& Magazine) const
{
	return ModularWeaponRules::ToCount(GetWeaponValue(Magazine.Rounds));
}

int32 UModularWeapon::GetMagazineSize(const FModularWeaponMagazine& Magazine) const
{
	return ModularWeaponRules::ToCount(GetNumber(Magazine.Size));
}

int32 UModularWeapon::CountSpareAmmo(FGameplayTag Ammo) const
{
	const UModularWeaponComponent* Component = GetWeaponComponent();
	return Component ? Component->CountSpareAmmo(Ammo) : 0;
}

int32 UModularWeapon::TakeSpareAmmo(FGameplayTag Ammo, int32 Count) const
{
	UModularWeaponComponent* Component = GetWeaponComponent();
	return Component ? Component->TakeSpareAmmo(Ammo, Count) : 0;
}

int32 UModularWeapon::LoadRounds(const FModularWeaponMagazine& Magazine, int32 Count)
{
	UModularWeaponComponent* Component = GetWeaponComponent();
	return Component ? Component->LoadRoundsAtOnce(*this, Magazine, Count) : 0;
}

TOptional<float> UModularWeapon::FindStat(FGameplayTag Stat) const
{
	return Definition ? Definition->FindStat(Stat, Level) : TOptional<float>();
}

void UModularWeapon::ExplainStat(FGameplayTag Stat, TArray<FString>& OutLines) const
{
	const TOptional<float> Listed = Definition ? Definition->FindStat(Stat, Level) : TOptional<float>();
	if (Listed.IsSet())
	{
		OutLines.Add(FString::Printf(TEXT("%s from the Stats of %s, at level %d"), *FString::SanitizeFloat(*Listed), *GetNameSafe(Definition), Level));
	}
}

void UModularWeapon::GatherMeshes(TArray<UMeshComponent*>& OutMeshes) const
{
	if (IsValid(LookActor))
	{
		LookActor->ForEachComponent<UMeshComponent>(true, [&OutMeshes](UMeshComponent* Mesh) { OutMeshes.Add(Mesh); });
	}
}

bool UModularWeapon::UseUpOne()
{
	// Without an item there's only this one.
	const bool bWasThere = !bUsedUp;
	bUsedUp = true;
	return bWasThere;
}

void UModularWeapon::InitializeValues()
{
	for (const FModularWeaponMagazine& Magazine : Definition->Magazines)
	{
		// Kept from now on, so a larger magazine later brings no rounds of its own.
		const TOptional<float> Listed = Definition->FindStat(Magazine.Rounds, Level);
		if (Magazine.Rounds.IsValid())
		{
			Values.Add(Magazine.Rounds, Listed.IsSet() ? ModularWeaponRules::ClampKeptValue(*Listed) : static_cast<float>(GetMagazineSize(Magazine)));
		}
	}
}

bool UModularWeapon::IsReadyToDraw() const
{
	// An asset that is gone doesn't hold it up.
	return !LoadedAssets.IsValid() || LoadedAssets->HasLoadCompleted();
}

void UModularWeapon::SetUp(const UModularWeaponDefinition& InDefinition, int32 InLevel, UModularWeapon* InParentWeapon)
{
	Definition = &InDefinition;
	Level = FMath::Max(InLevel, 1);
	ParentWeapon = InParentWeapon;
	for (const UModularWeaponAction* Action : InDefinition.Actions)
	{
		if (Action)
		{
			Actions.Add(DuplicateObject<UModularWeaponAction>(Action, this));
		}
	}
	InitializeValues();
}

void UModularWeapon::LoadAssets(bool bAtOnce)
{
	TArray<FSoftObjectPath> Paths;
	Definition->GatherAssets(Paths);
	if (!Paths.IsEmpty())
	{
		FStreamableManager& Manager = UAssetManager::GetStreamableManager();
		LoadedAssets = bAtOnce ? Manager.RequestSyncLoad(Paths) : Manager.RequestAsyncLoad(Paths);
	}
}

void UModularWeapon::ReleaseAssets()
{
	if (LoadedAssets.IsValid() && LoadedAssets->IsLoadingInProgress())
	{
		LoadedAssets->CancelHandle();
	}
	LoadedAssets.Reset();
}
