#include "ModularUITextSubsystem.h"

#include "Engine/LocalPlayer.h"
#include "GameFramework/PlayerController.h"

UModularUITextSubsystem* UModularUITextSubsystem::Get(const ULocalPlayer* LocalPlayer)
{
	return LocalPlayer ? LocalPlayer->GetSubsystem<UModularUITextSubsystem>() : nullptr;
}

UModularUITextSubsystem* UModularUITextSubsystem::GetForPlayer(const APlayerController* PlayerController)
{
	return PlayerController ? Get(PlayerController->GetLocalPlayer()) : nullptr;
}

void UModularUITextSubsystem::SetTextScale(float InTextScale)
{
	// Never 0, which would leave nothing to read.
	const float NewTextScale = FMath::Max(InTextScale, 0.1f);
	if (TextScale != NewTextScale)
	{
		TextScale = NewTextScale;
		OnTextScaleChanged.Broadcast(TextScale);
	}
}
