#include "Messages/ModularMessageKeyWidget.h"

#include "Animation/WidgetAnimation.h"
#include "Components/TextBlock.h"
#include "Engine/World.h"
#include "InputAction.h"

#include "ModularUIInput.h"
#include "Widgets/ModularInputKeyWidget.h"

namespace
{
	void SetShown(UWidget* Widget, bool bShown)
	{
		if (Widget)
		{
			Widget->SetVisibility(bShown ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
		}
	}
}

void UModularMessageKeyWidget::SetIcon(const ModularUI::FMessageKeyIcon& Icon, TConstArrayView<FModularMessageKey> InTogether)
{
	Together = InTogether;
	if (KeyWidget)
	{
		KeyWidget->ShowKey(Icon.Key);
	}
	if (WordsText)
	{
		WordsText->SetText(Icon.Words);
	}
	SetShown(Gap, Icon.bGap);
	SetShown(WordsText, !Icon.Words.IsEmpty());
	SetShown(PlusSign, Icon.bPlus);
}

void UModularMessageKeyWidget::ShowInDesigner()
{
	SetShown(Gap, false);
	SetShown(PlusSign, false);
}

void UModularMessageKeyWidget::PlayShow(float Delay)
{
	ShowWait = ShowAnimation ? FMath::Max(0.0f, Delay) : -1.0f;

	// Its message comes in anew, so what the player did before doesn't count.
	DrawnSince = -1.0f;
}

void UModularMessageKeyWidget::Play(UWidgetAnimation* Animation)
{
	bHasPlayed = true;
	PlayAnimation(Animation);
}

void UModularMessageKeyWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);

	// Only runs in frames that draw it, as its animations do, so a key waits for its turn while its message is off the screen.
	if (ShowWait >= 0.0f)
	{
		ShowWait -= InDeltaTime;
		if (ShowWait < 0.0f)
		{
			Play(ShowAnimation);
		}
	}

	const UWorld* World = GetWorld();
	if (!PressAnimation || bPressed || !World)
	{
		return;
	}
	if (DrawnSince < 0.0f)
	{
		DrawnSince = static_cast<float>(World->GetRealTimeSeconds());
		return;
	}
	const ULocalPlayer* LocalPlayer = GetOwningLocalPlayer();
	if (ModularUI::GetTimeUsedTogether(Together, [LocalPlayer](const UInputAction* InputAction) { return ModularUI::GetLastUsedTime(LocalPlayer, InputAction); }) > DrawnSince)
	{
		// One the player has found needs no showing any more.
		bPressed = true;
		ShowWait = -1.0f;
		Play(PressAnimation);
	}
}
