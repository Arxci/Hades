#include "Hints/ModularHintComponent.h"

#include "CommonInputSubsystem.h"
#include "CommonInputTypeEnum.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "GameplayTagAssetInterface.h"
#include "InputAction.h"

#include "Hints/ModularHint.h"
#include "Messages/ModularMessageSubsystem.h"
#include "ModularUI.h"
#include "ModularUIGameplayTags.h"
#include "ModularUIInput.h"

namespace
{
	FName GetMessageKey(const UModularHint& Hint)
	{
		return FName(*Hint.GetPathName());
	}

	/** Adds the gameplay tags of the actor and its components. */
	void AddTagsOf(const AActor* Actor, FGameplayTagContainer& Tags)
	{
		if (!Actor)
		{
			return;
		}
		const auto Add = [&Tags](const UObject* Object)
		{
			if (const IGameplayTagAssetInterface* Tagged = Cast<IGameplayTagAssetInterface>(Object))
			{
				FGameplayTagContainer Owned;
				Tagged->GetOwnedGameplayTags(Owned);
				Tags.AppendTags(Owned);
			}
		};
		Add(Actor);
		Actor->ForEachComponent(/*bIncludeFromChildActors*/ false, [&Add](const UActorComponent* Component) { Add(Component); });
	}

	const TCHAR* DescribeDevice(ECommonInputType InputType)
	{
		switch (InputType)
		{
		case ECommonInputType::Gamepad: return TEXT("a gamepad");
		case ECommonInputType::Touch: return TEXT("a touch screen");
		default: return TEXT("the keyboard and mouse");
		}
	}
}

UModularHintComponent::UModularHintComponent(const FObjectInitializer& ObjectInitializer) : Super(ObjectInitializer)
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bAllowTickOnDedicatedServer = false;
}

UModularHintComponent* UModularHintComponent::Get(const AController* Controller)
{
	return Controller ? Controller->FindComponentByClass<UModularHintComponent>() : nullptr;
}

const ULocalPlayer* UModularHintComponent::GetLocalPlayer() const
{
	const APlayerController* PlayerController = Cast<APlayerController>(GetOwner());
	return PlayerController ? PlayerController->GetLocalPlayer() : nullptr;
}

void UModularHintComponent::BeginPlay()
{
	Super::BeginPlay();

	UE_CLOG(!GetOwner()->IsA<APlayerController>(), LogModularUI, Warning, TEXT("[Modular UI] %s isn't on a player controller, so its hints never show."), *GetPathName());
	Schedule.SetHints(Hints);
	Schedule.NoHintsWhile = NoHintsWhile;
	Schedule.ShowAgainAfter = ShowAgainAfter;
	Schedule.TimesShownAgain = TimesShownAgain;
	Schedule.StayAfterUse = StayAfterUse;
}

void UModularHintComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	// The messages belong to the local player, who stays.
	const UModularHint* Before = Schedule.GetShown();
	Schedule.HideShown();
	ShowChange(Before);

	Super::EndPlay(EndPlayReason);
}

void UModularHintComponent::AddPlayerTags_Implementation(FGameplayTagContainer& Tags) const
{
	if (const APlayerController* PlayerController = Cast<APlayerController>(GetOwner()))
	{
		AddTagsOf(PlayerController->GetPawn(), Tags);
		AddTagsOf(PlayerController->PlayerState, Tags);
		AddTagsOf(PlayerController, Tags);
	}
}

bool UModularHintComponent::IsItsMoment(const UModularHint& Hint) const
{
	FGameplayTagContainer Tags;
	AddPlayerTags(Tags);
	return Schedule.IsItsMoment(Hint, Tags);
}

void UModularHintComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	// Only for a player on this machine.
	const ULocalPlayer* LocalPlayer = GetLocalPlayer();
	UModularMessageSubsystem* Messages = UModularMessageSubsystem::Get(LocalPlayer);
	if (!Messages)
	{
		return;
	}

	FModularHintSchedule::FNow Now;
	AddPlayerTags(Now.Tags);
	Now.Time = static_cast<float>(GetWorld()->GetRealTimeSeconds());
	Now.DeltaTime = DeltaTime;
	Now.bLastStillThere = Messages->HasMessage(ModularUIGameplayTags::UI_Message_Hint, LastMessage);

	const UModularHint* Before = Schedule.GetShown();
	Schedule.Update(Now,
		[LocalPlayer](const UInputAction* InputAction) { return ModularUI::GetLastUsedTime(LocalPlayer, InputAction); },
		[this](const UModularHint& Hint) { return CanShow(Hint); });
	ShowChange(Before);
}

void UModularHintComponent::ShowHint(const UModularHint& Hint)
{
	Schedule.Ask(Hint);

	// One that's showing already shows for its full time again.
	if (Schedule.GetShown() == &Hint)
	{
		Send(Hint);
	}
}

void UModularHintComponent::HideHint(const UModularHint& Hint)
{
	const UModularHint* Before = Schedule.GetShown();
	Schedule.Hide(Hint);
	ShowChange(Before);
}

void UModularHintComponent::SetHintText(const UModularHint& Hint, FName Gap, const FText& Text)
{
	TMap<FName, FText>& Texts = Schedule.GetTexts(Hint);
	const FText* Before = Texts.Find(Gap);
	if (Before && Before->EqualTo(Text))
	{
		return;
	}
	Texts.Add(Gap, Text);
	if (Schedule.GetShown() == &Hint)
	{
		Send(Hint);
	}
}

void UModularHintComponent::SetHintsShown(bool bShown)
{
	bHintsShown = bShown;
	if (!bHintsShown)
	{
		const UModularHint* Before = Schedule.GetShown();
		Schedule.HideShown();
		ShowChange(Before);
	}
}

void UModularHintComponent::ShowChange(const UModularHint* Before)
{
	const UModularHint* Shown = Schedule.GetShown();
	if (Shown == Before)
	{
		return;
	}
	if (UModularMessageSubsystem* Messages = Before ? UModularMessageSubsystem::Get(GetLocalPlayer()) : nullptr)
	{
		Messages->HideMessage(ModularUIGameplayTags::UI_Message_Hint, GetMessageKey(*Before));
	}
	if (Shown)
	{
		Send(*Shown);
	}
}

void UModularHintComponent::Send(const UModularHint& Hint)
{
	UModularMessageSubsystem* Messages = UModularMessageSubsystem::Get(GetLocalPlayer());
	if (!Messages)
	{
		return;
	}

	FFormatNamedArguments Texts;
	for (const TPair<FName, FText>& Text : Schedule.GetTexts(Hint))
	{
		Texts.Add(Text.Key.ToString(), Text.Value);
	}

	LastMessage = GetMessageKey(Hint);
	FModularMessage Message;
	Message.Channel = ModularUIGameplayTags::UI_Message_Hint;
	Message.Key = LastMessage;
	Message.Duration = Hint.LongestTime;
	Message.InputKeys = Hint.Keys;
	for (FModularMessageKey& Key : Message.InputKeys)
	{
		Key.Words = FText::Format(Key.Words, Texts);
	}
	Messages->ShowMessage(Message);
}

FModularHintSchedule::ECanShow UModularHintComponent::CanShow(const UModularHint& Hint)
{
	if (!bHintsShown)
	{
		return FModularHintSchedule::ECanShow::No;
	}
	UModularMessageSubsystem* Messages = UModularMessageSubsystem::Get(GetLocalPlayer());
	if (!Messages || !Messages->HasFeedFor(ModularUIGameplayTags::UI_Message_Hint))
	{
		return FModularHintSchedule::ECanShow::NotYet;
	}
	return HasKeysToShow(Hint) ? FModularHintSchedule::ECanShow::Yes : FModularHintSchedule::ECanShow::No;
}

bool UModularHintComponent::HasKeysToShow(const UModularHint& Hint)
{
	const ULocalPlayer* LocalPlayer = GetLocalPlayer();
	const FModularMessageKey* Missing = Hint.Keys.FindByPredicate([LocalPlayer](const FModularMessageKey& Key) { return ModularUI::FindKeysToShow(LocalPlayer, Key.InputAction).IsEmpty(); });
	if (!Missing)
	{
		return true;
	}

	const UCommonInputSubsystem* CommonInput = UCommonInputSubsystem::Get(LocalPlayer);
	const ECommonInputType InputType = CommonInput ? CommonInput->GetCurrentInputType() : ECommonInputType::MouseAndKeyboard;
	bool bLogged = false;
	HintsWithoutKey.Add(TPair<FObjectKey, ECommonInputType>(&Hint, InputType), &bLogged);
	UE_CLOG(!bLogged, LogModularUI, Warning, TEXT("[Modular UI] %s doesn't show with %s: %s has no key there, or its key has no icon in the platform's Common Input controller data."),
		*Hint.GetName(), DescribeDevice(InputType), Missing->InputAction ? *Missing->InputAction->GetName() : TEXT("one of its Keys has no Input Action, so it"));
	return false;
}
