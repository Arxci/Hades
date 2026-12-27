#include "HadesObjectiveComponent.h"

#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"

#include "Hades/Hades.h"
#include "Hades/HadesGameplayTags.h"

#include "Messages/ModularMessageSubsystem.h"
#include "Messages/ModularMessageTypes.h"
#include "ModularUIGameplayTags.h"

UHadesObjectiveComponent::UHadesObjectiveComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

UHadesObjectiveComponent* UHadesObjectiveComponent::Find(const UObject* WorldContextObject)
{
	const APlayerController* Player = UGameplayStatics::GetPlayerController(WorldContextObject, 0);
	return Player ? Player->FindComponentByClass<UHadesObjectiveComponent>() : nullptr;
}

void UHadesObjectiveComponent::SetObjective(const UObject* WorldContextObject, const FText& Objective)
{
	if (UHadesObjectiveComponent* Component = Find(WorldContextObject))
	{
		Component->Set(Objective);
	}
	else
	{
		UE_LOG(LogHadesUI, Warning, TEXT("[Objective] \"%s\" can't be the objective: there's no player with an Objective Component yet."), *Objective.ToString());
	}
}

void UHadesObjectiveComponent::FinishObjective(const UObject* WorldContextObject)
{
	if (UHadesObjectiveComponent* Component = Find(WorldContextObject))
	{
		Component->Finish();
	}
}

FText UHadesObjectiveComponent::GetObjective(const UObject* WorldContextObject)
{
	const UHadesObjectiveComponent* Component = Find(WorldContextObject);
	return Component ? Component->CurrentObjective : FText::GetEmpty();
}

void UHadesObjectiveComponent::Set(const FText& Objective)
{
	if (Objective.IsEmpty())
	{
		UE_LOG(LogHadesUI, Warning, TEXT("[Objective] Set Objective was given no text, so the objective stays as it is. Finish Objective ends it."));
		return;
	}

	++MessageNumber;
	CurrentObjective = Objective;
	Show(Objective, /*Duration: the feed's*/ -1.0f, FGameplayTag());
}

void UHadesObjectiveComponent::Finish()
{
	if (CurrentObjective.IsEmpty())
	{
		return;
	}

	Show(CurrentObjective, DoneDuration, HadesGameplayTags::UI_MessageStyle_Done);
	CurrentObjective = FText::GetEmpty();
}

void UHadesObjectiveComponent::Show(const FText& Objective, float Duration, const FGameplayTag& Style) const
{
	if (UModularMessageSubsystem* Messages = UModularMessageSubsystem::GetForPlayer(Cast<APlayerController>(GetOwner())))
	{
		FModularMessage Message;
		Message.Channel = ModularUIGameplayTags::UI_Message_Objective;
		Message.Key = GetMessageKey();
		Message.Title = Objective;
		Message.Duration = Duration;
		Message.Style = Style;
		Messages->ShowMessage(Message);
	}
}
