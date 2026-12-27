#include "Messages/ModularMessageTypes.h"

#include "Animation/WidgetAnimation.h"
#include "Blueprint/UserWidget.h"
#include "Components/Image.h"
#include "Components/TextBlock.h"
#include "Engine/AssetManager.h"
#include "Engine/Texture2D.h"
#include "InputAction.h"

#include "Messages/ModularMessageKeyBar.h"
#include "Widgets/ModularWipeBox.h"

namespace
{
	void ShowText(UTextBlock* TextBlock, const FText& Text)
	{
		if (TextBlock)
		{
			TextBlock->SetText(Text);
			TextBlock->SetVisibility(Text.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
		}
	}

	/** With an Icon Box, as large as fits inside it in the texture's own shape; otherwise at the Image Size it has. */
	void ShowIcon(UImage& Image, UTexture2D& Texture, const FVector2D& IconBox)
	{
		Image.SetBrushFromTexture(&Texture, /*bMatchSize*/ false);
		if (IconBox.X > 0.0 && IconBox.Y > 0.0)
		{
			Image.SetDesiredSizeOverride(ModularUI::FitInside(FVector2D(Texture.GetSizeX(), Texture.GetSizeY()), IconBox));
		}
		Image.SetVisibility(ESlateVisibility::HitTestInvisible);
	}
}

// Helpers
FVector2D ModularUI::FitInside(const FVector2D& Size, const FVector2D& Box)
{
	if (Size.X <= 0.0 || Size.Y <= 0.0)
	{
		return Box;
	}
	const double Scale = FMath::Min(Box.X / Size.X, Box.Y / Size.Y);
	return Size * Scale;
}

void ModularUI::GetMessageListOffsets(TConstArrayView<FMessageListPlace> Places, bool bNewestFirst, TArray<float>& OutOffsets)
{
	const int32 Num = Places.Num();
	OutOffsets.SetNumZeroed(Num);

	// Where the panel lays each out: after those before it, in the order they came.
	TArray<float, TInlineAllocator<8>> LaidOutAt;
	LaidOutAt.SetNumUninitialized(Num);
	float Along = 0.0f;
	for (int32 Index = 0; Index < Num; ++Index)
	{
		LaidOutAt[Index] = Along;
		Along += Places[Index].LayoutSize;
	}

	// Where each is seen: after those seen before it, each taking the room it takes as seen.
	float Seen = 0.0f;
	for (int32 Step = 0; Step < Num; ++Step)
	{
		const int32 Index = bNewestFirst ? Num - 1 - Step : Step;
		OutOffsets[Index] = Seen - LaidOutAt[Index] + Places[Index].Carry;
		Seen += Places[Index].ShownSize;
	}
}

TConstArrayView<FModularMessageKey> ModularUI::GetKeysPressedTogether(TConstArrayView<FModularMessageKey> Keys, int32 Index)
{
	int32 First = Index;
	while (First > 0 && Keys[First - 1].Words.IsEmpty())
	{
		--First;
	}
	int32 Last = Index;
	while (Last + 1 < Keys.Num() && Keys[Last].Words.IsEmpty())
	{
		++Last;
	}
	return Keys.Slice(First, Last - First + 1);
}

float ModularUI::GetTimeUsedTogether(TConstArrayView<FModularMessageKey> Keys, TFunctionRef<float(const UInputAction*)> GetLastUsedTime)
{
	if (Keys.IsEmpty())
	{
		return -1.0f;
	}
	float First = GetLastUsedTime(Keys[0].InputAction);
	float Last = First;
	for (const FModularMessageKey& Key : Keys.RightChop(1))
	{
		const float Time = GetLastUsedTime(Key.InputAction);
		First = FMath::Min(First, Time);
		Last = FMath::Max(Last, Time);
	}
	return Last - First <= PressedTogetherTime ? First : -1.0f;
}

TArray<ModularUI::FMessageKeyIcon> ModularUI::ArrangeMessageKeys(TConstArrayView<FModularMessageKey> Keys, TConstArrayView<TArray<FKey>> KeysToShow)
{
	check(Keys.Num() == KeysToShow.Num());

	TArray<FMessageKeyIcon> Icons;
	int32 Num = 0;
	for (int32 First = 0; First < Keys.Num(); First += Num)
	{
		Num = GetKeysPressedTogether(Keys, First).Num();
		if (KeysToShow.Slice(First, Num).ContainsByPredicate([](const TArray<FKey>& Shown) { return Shown.IsEmpty(); }))
		{
			continue;
		}

		const int32 FirstIcon = Icons.Num();
		for (int32 Index = First; Index < First + Num; ++Index)
		{
			for (const FKey& Key : KeysToShow[Index])
			{
				FMessageKeyIcon& Icon = Icons.AddDefaulted_GetRef();
				Icon.Key = Key;
				Icon.Index = Index;
			}
			Icons.Last().bPlus = Index + 1 < First + Num;
		}
		Icons[FirstIcon].bGap = FirstIcon > 0;
		Icons.Last().Words = Keys[First + Num - 1].Words;
	}
	return Icons;
}

// Message
bool FModularMessageKey::IsSameAs(const FModularMessageKey& Other) const
{
	return InputAction == Other.InputAction && Words.EqualTo(Other.Words);
}

bool FModularMessage::IsRepeatOf(const FModularMessage& Other) const
{
	if (!Key.IsNone() || !Other.Key.IsNone())
	{
		return Key == Other.Key && Channel == Other.Channel;
	}
	if (Channel != Other.Channel || !Title.EqualTo(Other.Title) || !Body.EqualTo(Other.Body) || Icon != Other.Icon || Style != Other.Style || InputKeys.Num() != Other.InputKeys.Num())
	{
		return false;
	}
	for (int32 Index = 0; Index < InputKeys.Num(); ++Index)
	{
		if (!InputKeys[Index].IsSameAs(Other.InputKeys[Index]))
		{
			return false;
		}
	}
	return true;
}

// Display
FModularMessageDisplay::~FModularMessageDisplay()
{
	CancelLoad();
}

void FModularMessageDisplay::CancelLoad()
{
	if (IconHandle.IsValid() && IconHandle->IsLoadingInProgress())
	{
		IconHandle->CancelHandle();
	}
	IconHandle.Reset();
}

void FModularMessageDisplay::SetIconImage(UImage* InIconImage)
{
	IconImage = InIconImage;
	IconBox = InIconImage ? FVector2D(InIconImage->GetBrush().ImageSize) : FVector2D::ZeroVector;
}

void FModularMessageDisplay::Show(const FModularMessage& Message)
{
	ShowText(TitleText.Get(), Message.Title);
	ShowText(MessageText.Get(), Message.Body);
	const bool bShowsCount = Message.Count > (bHideCountOfOne ? 1 : 0);
	ShowText(CountText.Get(), bShowsCount ? FText::FormatNamed(CountFormat, TEXT("Count"), FText::AsNumber(Message.Count)) : FText::GetEmpty());

	if (UModularMessageKeyBar* Bar = KeyBar.Get())
	{
		Bar->SetKeys(Message.InputKeys);
	}

	CancelLoad();
	UImage* Image = IconImage.Get();
	if (!Image)
	{
		return;
	}
	if (Message.Icon.IsNull())
	{
		Image->SetVisibility(ESlateVisibility::Collapsed);
		return;
	}
	const FVector2D FitBox = bKeepIconShape ? IconBox : FVector2D::ZeroVector;
	if (UTexture2D* Loaded = Message.Icon.Get())
	{
		ShowIcon(*Image, *Loaded, FitBox);
		return;
	}

	// Hidden, not collapsed, while it loads, so the message doesn't change shape as the icon arrives.
	Image->SetVisibility(ESlateVisibility::Hidden);
	const TWeakObjectPtr<UImage> WeakImage = Image;
	const TSoftObjectPtr<UTexture2D> Icon = Message.Icon;
	IconHandle = UAssetManager::GetStreamableManager().RequestAsyncLoad(Icon.ToSoftObjectPath(), FStreamableDelegate::CreateLambda([WeakImage, Icon, FitBox]()
	{
		UImage* LoadedInto = WeakImage.Get();
		UTexture2D* Texture = Icon.Get();
		if (LoadedInto && Texture)
		{
			ShowIcon(*LoadedInto, *Texture, FitBox);
		}
	}));
}

// Motion
FModularMessageMotion::~FModularMessageMotion()
{
	StopTicker();
}

void FModularMessageMotion::Init(UUserWidget& InOwner, UWidget& InTarget, UWidgetAnimation* InShowAnimation, UWidgetAnimation* InHideAnimation, UModularWipeBox* InTitleWipe, UModularMessageKeyBar* InKeyBar)
{
	Owner = &InOwner;
	ShowAnimation = InShowAnimation;
	HideAnimation = InHideAnimation;
	TitleWipe = InTitleWipe;
	KeyBar = InKeyBar;
	Player.Init(&InTarget, &InTarget);
}

void FModularMessageMotion::PlayShow(const FModularUITransition& ShowTransition, FTSTicker& Ticker)
{
	Stop();
	Player.PlayIn(ShowTransition);
	if (UModularWipeBox* Wipe = TitleWipe.Get())
	{
		Wipe->SetShownWidth(0.0f);
		Wipe->WipeIn(ShowTransition.Delay, Ticker);
	}
	if (UModularMessageKeyBar* Bar = KeyBar.Get())
	{
		Bar->PlayShow(ShowTransition.HasEffect() ? ShowTransition.Delay + ShowTransition.Duration : 0.0f);
	}
	UUserWidget* OwnerWidget = Owner.Get();
	UWidgetAnimation* Show = ShowAnimation.Get();
	if (OwnerWidget && Show)
	{
		if (UWidgetAnimation* Hide = HideAnimation.Get())
		{
			OwnerWidget->StopAnimation(Hide);
		}
		OwnerWidget->PlayAnimation(Show);
	}
	StartTicker(Ticker);
}

void FModularMessageMotion::PlayHide(bool bHideReversesShow, const FModularUITransition& HideTransition, TFunction<void()>&& OnHidden)
{
	bHiding = true;
	AfterHidden = MoveTemp(OnHidden);
	if (bHideReversesShow)
	{
		Player.ReverseIn();
	}
	else
	{
		Player.PlayOut(HideTransition);
	}

	// Hide Animation, or else Show Animation going back from wherever it got to.
	UUserWidget* OwnerWidget = Owner.Get();
	UWidgetAnimation* Show = ShowAnimation.Get();
	UWidgetAnimation* Hide = HideAnimation.Get();
	AwaitedAnimation.Reset();
	if (OwnerWidget && Hide)
	{
		AwaitedAnimation = Hide;
		OwnerWidget->PlayAnimation(Hide);
	}
	else if (OwnerWidget && Show && bHideReversesShow)
	{
		AwaitedAnimation = Show;
		if (OwnerWidget->IsAnimationPlaying(Show))
		{
			OwnerWidget->ReverseAnimation(Show);
		}
		else
		{
			OwnerWidget->PlayAnimationReverse(Show);
		}
	}
	const UWidgetAnimation* Awaited = AwaitedAnimation.Get();
	AwaitedTime = Awaited ? Awaited->GetEndTime() - Awaited->GetStartTime() : 0.0f;
	StartTicker(FTSTicker::GetCoreTicker());
}

void FModularMessageMotion::Stop()
{
	StopTicker();
	Player.Stop();
	bHiding = false;
	AfterHidden = TFunction<void()>();
	AwaitedAnimation.Reset();
}

void FModularMessageMotion::StopTicker()
{
	FTSTicker::RemoveTicker(TickHandle);
	TickHandle = FTSTicker::FDelegateHandle();
}

void FModularMessageMotion::StartTicker(FTSTicker& Ticker)
{
	// One still coming in as it goes changes over.
	StopTicker();
	UUserWidget* OwnerWidget = Owner.Get();
	if (!OwnerWidget)
	{
		return;
	}

	TickHandle = Ticker.AddTicker(FTickerDelegate::CreateWeakLambda(OwnerWidget, [this](float DeltaTime)
	{
		const bool bMoving = Player.Advance(DeltaTime);
		UUserWidget* Animated = Owner.Get();
		const UWidgetAnimation* Awaited = AwaitedAnimation.Get();
		bool bAwaiting = Animated && Awaited && Animated->IsAnimationPlaying(Awaited);
		if (bAwaiting)
		{
			AwaitedTime -= DeltaTime;
			if (AwaitedTime <= 0.0f)
			{
				Animated->StopAnimation(Awaited);
				bAwaiting = false;
			}
		}
		if (bMoving || bAwaiting)
		{
			return true;
		}

		// Cleared before calling back, as hiding can show the widget again, with a ticker of its own.
		TickHandle = FTSTicker::FDelegateHandle();
		if (bHiding)
		{
			bHiding = false;
			TFunction<void()> OnHidden = MoveTemp(AfterHidden);
			AfterHidden = TFunction<void()>();
			if (OnHidden)
			{
				OnHidden();
			}
		}
		return false;
	}));
}
