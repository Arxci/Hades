#include "HadesWeaponComponent.h"

#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"

#include "Hades/HadesGameplayTags.h"
#include "Hades/Player/HadesPlayerSettings.h"

UHadesWeaponComponent::UHadesWeaponComponent()
{
	UserMesh = TEXT("ArmsMesh");
}

void UHadesWeaponComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	// Asked each frame, so the player's choice counts at once, whenever they make it and whenever they take over the hero.
	const APawn* Pawn = Cast<APawn>(GetOwner());
	const APlayerController* Player = Pawn ? Cast<APlayerController>(Pawn->GetController()) : nullptr;
	const UHadesPlayerSettings* Settings = Player ? UHadesPlayerSettings::Get(Player->GetLocalPlayer()) : nullptr;
	bToggleAim = Settings && Settings->IsInputToggleEnabled(HadesGameplayTags::Input_Aim);

	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
}
