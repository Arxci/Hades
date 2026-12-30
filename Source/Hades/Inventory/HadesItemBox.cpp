#include "HadesItemBox.h"

#include "CommonActivatableWidget.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/AssetManager.h"
#include "Engine/StreamableManager.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"

#include "Hades/HadesGameplayTags.h"
#include "Hades/Interaction/HadesInteractableComponent.h"

#include "Layers/ModularUISubsystem.h"

AHadesItemBox::AHadesItemBox()
{
	PrimaryActorTick.bCanEverTick = false;

	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	SetRootComponent(Mesh);

	// Its marker shows only the key: an item box has no Prompt Title or Prompt Icon.
	Interactable = CreateDefaultSubobject<UHadesInteractableComponent>(TEXT("Interactable"));
}

void AHadesItemBox::BeginPlay()
{
	Super::BeginPlay();

	Interactable->OnStateTagChanged.AddDynamic(this, &ThisClass::HandleStateTagChanged);
	Interactable->OnInteractionCompleted.AddDynamic(this, &ThisClass::HandleInteractionCompleted);
}

void AHadesItemBox::HandleStateTagChanged(FGameplayTag Tag, bool bAdded)
{
	// Loaded only once the player opens it, the screen would come late the first time, with no input meanwhile.
	if (bAdded && Tag == HadesGameplayTags::Interactable_State_Nearby && !ScreenHandle && !ScreenClass.IsNull())
	{
		ScreenHandle = UAssetManager::GetStreamableManager().RequestAsyncLoad(ScreenClass.ToSoftObjectPath());
	}
}

void AHadesItemBox::HandleInteractionCompleted(AActor* Interactor)
{
	const APawn* Pawn = Cast<APawn>(Interactor);
	UModularUISubsystem* UI = Pawn ? UModularUISubsystem::GetForPlayer(Pawn->GetController<APlayerController>()) : nullptr;
	if (UI && !ScreenClass.IsNull())
	{
		UI->K2_PushStreamedWidgetToLayer(HadesGameplayTags::UI_Layer_GameMenu, ScreenClass);
	}
}
