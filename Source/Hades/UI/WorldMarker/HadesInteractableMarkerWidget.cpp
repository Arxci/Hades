#include "HadesInteractableMarkerWidget.h"

#include "Animation/WidgetAnimation.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Image.h"
#include "Components/PanelWidget.h"
#include "Components/TextBlock.h"
#include "Engine/AssetManager.h"
#include "Engine/Texture2D.h"
#include "Materials/MaterialInstanceDynamic.h"

#if WITH_EDITOR
#include "Editor/WidgetCompilerLog.h"
#endif

#include "Hades/HadesGameplayTags.h"
#include "Hades/Character/Hero/HadesHeroCharacter.h"
#include "Hades/Input/HadesInputConfig.h"
#include "Hades/Interaction/HadesInteractableComponent.h"

#include "Messages/ModularMessageTypes.h"
#include "Widgets/ModularInputKeyWidget.h"
#include "Widgets/ModularWipeBox.h"
#include "WorldMarkers/ModularWorldMarker.h"

#define LOCTEXT_NAMESPACE "HadesInteractableMarkerWidget"

namespace
{
	// The marker's timings, counted in frames at 60 a second, as they were measured.
	constexpr float Frame = 1.0f / 60.0f;

	// The awareness icon appears: it fades in evenly while the flash grows and brightens, holds, and fades. A picture's chevron drops 8 onto
	// the anchor meanwhile.
	constexpr float AwareInTime = 23.0f * Frame;
	constexpr float FlashRiseTime = 7.5f * Frame;
	constexpr float FlashHoldEnd = 10.5f * Frame;
	constexpr float FlashPeak = 0.45f;
	constexpr float FlashStartScale = 0.45f;
	constexpr float PictureDropTime = 7.0f * Frame;
	constexpr float ChevronDrop = 8.0f;

	// The marker goes: everything showing fades out evenly.
	constexpr float LeaveTime = 4.0f * Frame;

	// The interactable becomes the target: the chevron fades in from 35% and drops onto the anchor over frames 1 to 5, the key and the label
	// fade in over frames 5 to 11, the name wipes in from frame 6, and the glow rises to its peak at 0.75 s.
	constexpr float ChevronInStart = 1.0f * Frame;
	constexpr float ChevronInTime = 4.0f * Frame;
	constexpr float ChevronInFrom = 0.35f;
	constexpr float KeyInStart = 5.0f * Frame;
	constexpr float KeyInEnd = 11.0f * Frame;
	constexpr float WipeStart = 6.0f * Frame;
	constexpr float GlowInStrength = 0.35f;
	constexpr float GlowPeakTime = 0.75f;

	// The interactable stops being the target: the key, its glow and the label fade out, the chevron holds and then fades out, and the
	// awareness icon appears again from frame 6.
	constexpr float UnfocusFadeTime = 3.0f * Frame;
	constexpr float ChevronHoldTime = 4.0f * Frame;
	constexpr float AwareReturnDelay = 6.0f * Frame;

	// While the target, the glow goes down to 60% and back every second, evenly, and the key bounces slightly.
	constexpr float PulsePeriod = 1.0f;
	constexpr float PulseLow = 0.6f;
	constexpr float BouncePeriod = 1.2f;

	// Pinned to the screen edge, the label fades out.
	constexpr float LabelPinFadeTime = 0.1f;

	// While interaction is off.
	constexpr float DisabledKeyOpacity = 0.4f;
	constexpr float DisabledIconOpacity = 0.5f;

	float EaseOut(float Alpha)
	{
		return 1.0f - FMath::Square(1.0f - FMath::Clamp(Alpha, 0.0f, 1.0f));
	}

	float AwareCurve(float Time)
	{
		return FMath::Clamp(Time / AwareInTime, 0.0f, 1.0f);
	}

	float ChevronCurve(float Time)
	{
		return Time < ChevronInStart ? 0.0f : FMath::Lerp(ChevronInFrom, 1.0f, FMath::Clamp((Time - ChevronInStart) / ChevronInTime, 0.0f, 1.0f));
	}

	/** The key's and the label's fade-in: one measured step a frame from frame 5 to frame 11. */
	float KeyCurve(float Time)
	{
		static constexpr float Steps[] = { 0.0f, 0.24f, 0.49f, 0.74f, 0.84f, 0.92f, 1.0f };
		const float Step = (Time - KeyInStart) / Frame;
		if (Step <= 0.0f)
		{
			return 0.0f;
		}
		if (Step >= 6.0f)
		{
			return 1.0f;
		}
		const int32 Index = FMath::FloorToInt(Step);
		return FMath::Lerp(Steps[Index], Steps[Index + 1], Step - static_cast<float>(Index));
	}

	/** In with the key, to Glow In Strength, then rising to its peak, easing out; from there it pulses. */
	float GlowCurve(float Time)
	{
		if (Time < GlowPeakTime)
		{
			return KeyCurve(Time) * FMath::Lerp(GlowInStrength, 1.0f, EaseOut((Time - KeyInEnd) / (GlowPeakTime - KeyInEnd)));
		}
		const float Phase = FMath::Fmod(Time - GlowPeakTime, PulsePeriod) / PulsePeriod;
		const float Down = Phase < 0.5f ? Phase * 2.0f : (1.0f - Phase) * 2.0f;
		return FMath::Lerp(1.0f, PulseLow, Down);
	}

	float GetFlashOpacity(float Time)
	{
		if (Time < FlashRiseTime)
		{
			return FlashPeak * Time / FlashRiseTime;
		}
		if (Time < FlashHoldEnd)
		{
			return FlashPeak;
		}
		return FlashPeak * FMath::Clamp(1.0f - (Time - FlashHoldEnd) / (AwareInTime - FlashHoldEnd), 0.0f, 1.0f);
	}

	float GetFlashScale(float Time)
	{
		return FMath::Lerp(FlashStartScale, 1.0f, EaseOut(Time / FlashRiseTime));
	}

	/** The key's slight double bounce, eased between its keys, at its normal size for the rest of each Bounce Period. */
	float BounceCurve(float Time)
	{
		static constexpr float Times[] = { 0.25f, 0.35f, 0.45f, 0.55f, 0.65f };
		static constexpr float Scales[] = { 1.0f, 1.03f, 1.0f, 1.03f, 1.0f };
		for (int32 Index = 0; Index < 4; ++Index)
		{
			if (Time >= Times[Index] && Time < Times[Index + 1])
			{
				const float Alpha = (Time - Times[Index]) / (Times[Index + 1] - Times[Index]);
				return FMath::Lerp(Scales[Index], Scales[Index + 1], FMath::SmoothStep(0.0f, 1.0f, Alpha));
			}
		}
		return 1.0f;
	}

	/** The earliest time on Curve, up to End, at which it has reached Value. Curves only rise up to End. */
	float FindCurveTime(float (*Curve)(float), float Value, float End)
	{
		if (Value <= 0.0f)
		{
			return 0.0f;
		}
		if (Curve(End) <= Value)
		{
			return End;
		}
		float Low = 0.0f;
		float High = End;
		for (int32 Step = 0; Step < 24; ++Step)
		{
			const float Middle = (Low + High) * 0.5f;
			if (Curve(Middle) >= Value)
			{
				High = Middle;
			}
			else
			{
				Low = Middle;
			}
		}
		return High;
	}

	void SetPartOpacity(UWidget* Widget, float Opacity)
	{
		if (Widget && Widget->GetRenderOpacity() != Opacity)
		{
			Widget->SetRenderOpacity(Opacity);
		}
	}

	void SetPartScale(UWidget* Widget, float Scale)
	{
		const FVector2D NewScale(Scale, Scale);
		if (Widget && Widget->GetRenderTransform().Scale != NewScale)
		{
			Widget->SetRenderScale(NewScale);
		}
	}

	void SetPartTranslation(UWidget* Widget, const FVector2D& Translation)
	{
		if (Widget && !Widget->GetRenderTransform().Translation.Equals(Translation, 0.01))
		{
			Widget->SetRenderTranslation(Translation);
		}
	}

	/** With a Box, as large as fits inside it in the texture's own shape; otherwise at the Image Size the image has. */
	void ShowTexture(UImage& Image, UTexture2D& Texture, const FVector2D& Box)
	{
		Image.SetBrushFromTexture(&Texture, /*bMatchSize*/ false);
		if (Box.X > 0.0 && Box.Y > 0.0)
		{
			Image.SetDesiredSizeOverride(ModularUI::FitInside(FVector2D(Texture.GetSizeX(), Texture.GetSizeY()), Box));
		}
		Image.SetVisibility(ESlateVisibility::HitTestInvisible);
	}

	void CancelLoad(TSharedPtr<FStreamableHandle>& Handle)
	{
		if (Handle.IsValid() && Handle->IsLoadingInProgress())
		{
			Handle->CancelHandle();
		}
		Handle.Reset();
	}
}

// Parts
void UHadesInteractableMarkerWidget::FPart::Init(float (*InCurve)(float), float InCurveEnd, bool bInMovesAfterEnd)
{
	Curve = InCurve;
	CurveEnd = InCurveEnd;
	bMovesAfterEnd = bInMovesAfterEnd;
}

void UHadesInteractableMarkerWidget::FPart::FadeIn(float InDelay, float ZeroStart)
{
	if (!Curve)
	{
		return;
	}

	// Carries on from the opacity it has, at the place on its curve that has it, so nothing jumps.
	CurveStart = Value > 0.0f ? FindCurveTime(Curve, Value, CurveEnd) : ZeroStart;
	Elapsed = 0.0f;
	Delay = InDelay;
	Motion = EMotion::In;
}

void UHadesInteractableMarkerWidget::FPart::FadeOut(float InFadeTime, float InDelay)
{
	if (Value <= 0.0f)
	{
		Set(0.0f);
		return;
	}

	From = Value;
	FadeTime = InFadeTime;
	Elapsed = 0.0f;
	Delay = InDelay;
	Motion = EMotion::Out;
}

void UHadesInteractableMarkerWidget::FPart::Set(float InValue)
{
	Value = InValue;
	Motion = EMotion::Hold;
}

void UHadesInteractableMarkerWidget::FPart::Advance(float DeltaTime)
{
	if (Motion == EMotion::Hold)
	{
		return;
	}

	Elapsed += DeltaTime;
	if (Elapsed < Delay)
	{
		return;
	}

	if (Motion == EMotion::In)
	{
		const float CurveTime = GetCurveTime();
		Value = Curve(CurveTime);
		if (!bMovesAfterEnd && CurveTime >= CurveEnd)
		{
			Value = 1.0f;
			Motion = EMotion::Hold;
		}
		return;
	}

	const float Alpha = FadeTime > 0.0f ? (Elapsed - Delay) / FadeTime : 1.0f;
	if (Alpha >= 1.0f)
	{
		Value = 0.0f;
		Motion = EMotion::Hold;
		return;
	}
	Value = From * (1.0f - Alpha);
}

float UHadesInteractableMarkerWidget::FPart::GetCurveTime() const
{
	return CurveStart + FMath::Max(Elapsed - Delay, 0.0f);
}

void UHadesInteractableMarkerWidget::FSlide::Start(float InFrom, float InDelay, float InTime)
{
	From = InFrom;
	Elapsed = 0.0f;
	Delay = InDelay;
	Time = InTime;
}

void UHadesInteractableMarkerWidget::FSlide::Advance(float DeltaTime)
{
	if (From == 0.0f)
	{
		return;
	}

	Elapsed += DeltaTime;
	if (Elapsed >= Delay + Time)
	{
		From = 0.0f;
	}
}

float UHadesInteractableMarkerWidget::FSlide::GetOffset() const
{
	if (From == 0.0f)
	{
		return 0.0f;
	}
	return From * (1.0f - (Time > 0.0f ? EaseOut((Elapsed - Delay) / Time) : 1.0f));
}

// Widget
UHadesInteractableMarkerWidget::UHadesInteractableMarkerWidget(const FObjectInitializer& ObjectInitializer) : Super(ObjectInitializer)
{
	// Laid out at a 1920 x 1080 HUD, at the size it was measured: the key's centre is the widget's, 46.8 above the anchor.
	MarkerScale = 1.0f;
	AnchorAlignment = FVector2D(0.5, 0.5);
	ScreenOffset = FVector2D(0.0, -46.8);

	// The awareness icon fades just before each screen edge, corners included. The target's prompt is pinned instead, the key 65 from the
	// left and right edges and 65.2 from the top, with room for the chevron to turn around it, and the chevron 18 above the bottom edge.
	EdgeMode = EModularWorldMarkerEdgeMode::Fade;
	EdgeFadeShape = EModularWorldMarkerEdgeFadeShape::Rectangle;
	EdgeFadeStart = 0.85f;
	EdgeFadeEnd = 0.95f;
	EdgePadding = FMargin(65.0f, 112.0f, 65.0f, 18.0f);

	// Each part fades itself, so the marker as a whole only fades when its target is let go while pinned to the screen edge.
	FadeInTime = 0.0f;
	FadeOutTime = 0.2f;
	bShowEdgeArrowOnScreen = true;

	Aware.Init(&AwareCurve, AwareInTime);
	PromptChevron.Init(&ChevronCurve, ChevronInStart + ChevronInTime);
	Key.Init(&KeyCurve, KeyInEnd);
	Glow.Init(&GlowCurve, GlowPeakTime, /*bInMovesAfterEnd*/ true);
	LabelFade.Init(&KeyCurve, KeyInEnd);
}

UHadesInteractableComponent* UHadesInteractableMarkerWidget::GetInteractable() const
{
	return Cast<UHadesInteractableComponent>(GetContextObject());
}

#if WITH_EDITOR
void UHadesInteractableMarkerWidget::ValidateCompiledWidgetTree(const UWidgetTree& BlueprintWidgetTree, IWidgetCompilerLog& CompileLog) const
{
	Super::ValidateCompiledWidgetTree(BlueprintWidgetTree, CompileLog);

	// Only where the Blueprint has a designer of its own.
	if (!BlueprintWidgetTree.RootWidget)
	{
		return;
	}

	const UWidget* FoundRingIcon = BlueprintWidgetTree.FindWidget(GET_MEMBER_NAME_CHECKED(ThisClass, RingIcon));
	const UImage* FoundPictureIcon = Cast<UImage>(BlueprintWidgetTree.FindWidget(GET_MEMBER_NAME_CHECKED(ThisClass, PictureIcon)));
	const UWidget* FoundEdgeArrow = BlueprintWidgetTree.FindWidget(GET_MEMBER_NAME_CHECKED(ThisClass, EdgeArrow));
	const UWidget* FoundChevron = BlueprintWidgetTree.FindWidget(GET_MEMBER_NAME_CHECKED(ThisClass, Chevron));
	const UWidget* FoundKeySize = BlueprintWidgetTree.FindWidget(GET_MEMBER_NAME_CHECKED(ThisClass, KeySize));
	const UWidget* FoundKeyWidget = BlueprintWidgetTree.FindWidget(GET_MEMBER_NAME_CHECKED(ThisClass, KeyWidget));
	const UWidget* FoundLabel = BlueprintWidgetTree.FindWidget(GET_MEMBER_NAME_CHECKED(ThisClass, Label));
	const UImage* FoundIconImage = Cast<UImage>(BlueprintWidgetTree.FindWidget(GET_MEMBER_NAME_CHECKED(ThisClass, IconImage)));
	const UWidget* FoundTitleWipe = BlueprintWidgetTree.FindWidget(GET_MEMBER_NAME_CHECKED(ThisClass, TitleWipe));
	const UWidget* FoundTitleText = BlueprintWidgetTree.FindWidget(GET_MEMBER_NAME_CHECKED(ThisClass, TitleText));

	const auto IsInside = [](const UWidget* Widget, const UWidget* Container)
	{
		for (const UWidget* Parent = Widget ? Widget->GetParent() : nullptr; Parent; Parent = Parent->GetParent())
		{
			if (Parent == Container)
			{
				return true;
			}
		}
		return false;
	};

	// The awareness icon.
	if (!FoundRingIcon)
	{
		CompileLog.Warning(LOCTEXT("NoRingIcon", "There's no widget named RingIcon, so an interactable without a Marker Picture shows no awareness icon while the player is nearby."));
	}
	if (!FoundPictureIcon)
	{
		CompileLog.Warning(LOCTEXT("NoPictureIcon", "There's no Image named PictureIcon, so an interactable with a Marker Picture shows RingIcon instead of its picture."));
	}
	if (!BlueprintWidgetTree.FindWidget(GET_MEMBER_NAME_CHECKED(ThisClass, Flash)))
	{
		CompileLog.Warning(LOCTEXT("NoFlash", "There's no widget named Flash, so the ring appears without its flash."));
	}
	if (FoundPictureIcon && !BlueprintWidgetTree.FindWidget(GET_MEMBER_NAME_CHECKED(ThisClass, PictureFlash)))
	{
		CompileLog.Warning(LOCTEXT("NoPictureFlash", "There's no widget named PictureFlash, so a Marker Picture appears without its flash. Put one centred on PictureIcon, behind it."));
	}

	// The chevron, which turns around the key inside Edge Arrow.
	if (!FoundChevron)
	{
		CompileLog.Warning(LOCTEXT("NoChevron", "There's no widget named Chevron, so nothing points at the interactable under the key or under its picture."));
	}
	else if (!FoundEdgeArrow || !IsInside(FoundChevron, FoundEdgeArrow))
	{
		CompileLog.Warning(LOCTEXT("ChevronOutsideEdgeArrow", "Chevron isn't inside a widget named EdgeArrow, so it doesn't turn toward the interactable while the prompt is pinned to the screen edge. Put it in a Size Box named EdgeArrow, centred on the key."));
	}

	// The key.
	if (!FoundKeyWidget)
	{
		CompileLog.Warning(LOCTEXT("NoKeyWidget", "There's no Modular Input Key Widget named KeyWidget, so the prompt shows no key."));
	}
	if (!FoundKeySize || (FoundKeyWidget && !IsInside(FoundKeyWidget, FoundKeySize)))
	{
		CompileLog.Warning(LOCTEXT("KeyOutsideKeySize", "KeyWidget isn't inside a widget named KeySize, so the key shows all the time, even with the awareness icon. Put it in a Size Box named KeySize, at the key's size."));
	}
	if (!BlueprintWidgetTree.FindWidget(GET_MEMBER_NAME_CHECKED(ThisClass, KeyGlow)))
	{
		CompileLog.Warning(LOCTEXT("NoKeyGlow", "There's no widget named KeyGlow, so nothing glows behind the key."));
	}

	// The label.
	if (!FoundTitleText)
	{
		CompileLog.Warning(LOCTEXT("NoTitleText", "There's no Text Block named TitleText, so the label shows no name."));
	}
	else if (!FoundTitleWipe || !IsInside(FoundTitleText, FoundTitleWipe))
	{
		CompileLog.Warning(LOCTEXT("TitleOutsideTitleWipe", "TitleText isn't inside a Modular Wipe Box named TitleWipe, so the name shows at once instead of wiping in."));
	}
	if (!FoundIconImage)
	{
		CompileLog.Warning(LOCTEXT("NoIconImage", "There's no Image named IconImage, so the label shows no icon."));
	}
	else if (FoundIconImage->GetBrush().GetImageSize().X <= 0.0f || FoundIconImage->GetBrush().GetImageSize().Y <= 0.0f)
	{
		CompileLog.Warning(LOCTEXT("IconImageNoSize", "IconImage's Image Size is 0, so icons show at their texture's size. Set it to the most room an icon takes, such as 74 x 37."));
	}
	const UWidget* LabelPart = FoundTitleText ? FoundTitleText : static_cast<const UWidget*>(FoundIconImage);
	if (LabelPart && (!FoundLabel || !IsInside(LabelPart, FoundLabel)))
	{
		CompileLog.Warning(LOCTEXT("LabelPartsOutsideLabel", "TitleText and IconImage aren't inside a widget named Label, so the label shows all the time, even with the awareness icon and while pinned to the screen edge. Put the band, IconImage and TitleText in an Overlay named Label."));
	}
}
#endif

void UHadesInteractableMarkerWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();

	// The most room an icon or a picture takes is the Image Size its Image has in the designer.
	IconBox = IconImage ? FVector2D(IconImage->GetBrush().GetImageSize()) : FVector2D::ZeroVector;
	PictureBox = PictureIcon ? FVector2D(PictureIcon->GetBrush().GetImageSize()) : FVector2D::ZeroVector;
}

void UHadesInteractableMarkerWidget::NativeDestruct()
{
	FTSTicker::GetCoreTicker().RemoveTicker(TickHandle);
	TickHandle = FTSTicker::FDelegateHandle();

	CancelLoad(PictureHandle);
	CancelLoad(IconHandle);
	ShownPicture.Reset();
	ShownIcon.Reset();

	// Taken out of the layer, so the next marker it's handed, even this one again, starts afresh.
	ShownMarker.Reset();

	Super::NativeDestruct();
}

void UHadesInteractableMarkerWidget::OnAnimationFinished_Implementation(const UWidgetAnimation* Animation)
{
	Super::OnAnimationFinished_Implementation(Animation);

	if (Animation == CompleteAnimation)
	{
		bRingHeldFull = false;
		SetRingProgress(GetProgress());
	}
}

// Context
void UHadesInteractableMarkerWidget::NativeOnContextChanged()
{
	// Handed another marker, or its last one again, by the layer, which hides it until it shows the marker: it starts with nothing showing.
	const bool bReset = ShownMarker.Get() != GetMarker() || (!bShown && GetRenderOpacity() <= 0.0f);
	ShownMarker = GetMarker();
	if (bReset)
	{
		ResetParts();
	}

	bFocused = HasStateTag(HadesGameplayTags::Interactable_State_Focused);
	bDisabled = HasStateTag(HadesGameplayTags::Interactable_State_Disabled);
	SetForceClamp(bFocused && bClampWhileFocused);

	RefreshPicture();
	RefreshLabel(/*bWipeNewText*/ !bReset);
	RefreshKey();
	RefreshDisabled();
	SetRingProgress(GetProgress());

	Super::NativeOnContextChanged();
}

void UHadesInteractableMarkerWidget::NativeOnStateTagChanged(const FGameplayTag& Tag, bool bAdded)
{
	if (Tag == HadesGameplayTags::Interactable_State_Focused)
	{
		const float OpacityBefore = GetRenderOpacity();
		bFocused = bAdded;
		SetForceClamp(bFocused && bClampWhileFocused);

		// Let go of while pinned to the screen edge and the target again before it faded out there, the whole marker is opaque again at once:
		// the prompt carries on from the opacity it had instead.
		const float OpacityAfter = GetRenderOpacity();
		if (bFocused && Face == EFace::Prompt && OpacityBefore < OpacityAfter)
		{
			const float Carried = OpacityBefore / OpacityAfter;
			for (FPart* Part : { &PromptChevron, &Key, &Glow })
			{
				Part->Set(Part->Value * Carried);
				Part->FadeIn();
			}
			StartTicking();
			ApplyParts();
		}
		UpdateFace();
	}
	else if (Tag == HadesGameplayTags::Interactable_State_Disabled)
	{
		// All at once: the Disabled Text in place of the name, the key dimmed, the icon half shown, and no glow.
		bDisabled = bAdded;
		RefreshLabel(/*bWipeNewText*/ false);
		if (TitleWipe && LabelFade.Value > 0.0f)
		{
			TitleWipe->ShowAll();
		}
		RefreshDisabled();
	}

	Super::NativeOnStateTagChanged(Tag, bAdded);
}

void UHadesInteractableMarkerWidget::NativeOnProgressChanged(float NewProgress)
{
	SetRingProgress(NewProgress);

	Super::NativeOnProgressChanged(NewProgress);
}

void UHadesInteractableMarkerWidget::NativeOnEventReceived(const FGameplayTag& EventTag)
{
	if (CompleteAnimation && EventTag == HadesGameplayTags::Interactable_Event_Completed)
	{
		PlayAnimation(CompleteAnimation, 0.0f, 1, EUMGSequencePlayMode::Forward, 1.0f, /*bRestoreState*/ true);
		bRingHeldFull = true;
	}

	Super::NativeOnEventReceived(EventTag);
}

void UHadesInteractableMarkerWidget::NativeOnEdgeClampChanged(bool bClamped)
{
	bPinned = bClamped;

	// Set Marker lets go of the edge before the widget hears of the marker it's handed, whose context change sets everything.
	if (ShownMarker.Get() == GetMarker())
	{
		if (bClamped)
		{
			// Only the key, its glow and the chevron stay while pinned.
			LabelFade.FadeOut(LabelPinFadeTime);
			StartTicking();
		}
		else if (bShown && bFocused)
		{
			// Back on screen and still the target: the label comes back as it comes in with the prompt, starting at once.
			StartLabelIn(/*bAtOnce*/ true);
			StartTicking();
		}
		else if (bShown && Face != EFace::Aware)
		{
			if (GetEdgeMode() == EModularWorldMarkerEdgeMode::Clamp)
			{
				// Let go of while pinned, and back on screen before it faded out at the edge: it stops being the target here, as anywhere.
				const bool bWasPrompt = Face == EFace::Prompt;
				Face = EFace::Aware;
				if (bWasPrompt)
				{
					StartUnfocus();
				}
				else
				{
					StartAware(0.0f);
				}
			}
			else
			{
				// Let go of while pinned, and faded out at the edge, where nothing else plays: its awareness icon is there at once, with no
				// flash, for when its interactable comes back on screen.
				ShowAwareAtOnce();
			}
		}
	}

	Super::NativeOnEdgeClampChanged(bClamped);
}

void UHadesInteractableMarkerWidget::NativeOnShowChanged(bool bShow)
{
	bShown = bShow;
	UpdateFace();

	Super::NativeOnShowChanged(bShow);
}

bool UHadesInteractableMarkerWidget::IsTransitionPlaying() const
{
	// Going, it stays where it is until its parts have faded out.
	return !bShown && IsAnyPartShown();
}

// Faces
void UHadesInteractableMarkerWidget::UpdateFace()
{
	if (!bShown)
	{
		if (Face != EFace::None)
		{
			Face = EFace::None;
			StartLeave();
		}
		return;
	}

	if (bFocused)
	{
		if (Face != EFace::Prompt)
		{
			Face = EFace::Prompt;
			StartPrompt();
		}
		return;
	}

	// Pinned to the screen edge without focus, it's being let go of: the marker fades out where it is, with nothing else, and Native On Edge
	// Clamp Changed shows the awareness icon once it's let go.
	if (Face == EFace::Aware || bPinned)
	{
		return;
	}

	const bool bWasPrompt = Face == EFace::Prompt;
	Face = EFace::Aware;
	if (bWasPrompt)
	{
		StartUnfocus();
	}
	else
	{
		StartAware(0.0f);
	}
}

void UHadesInteractableMarkerWidget::StartAware(float Delay)
{
	// From nothing, it flashes and a picture's chevron drops. Back while it was fading out, it carries on from the opacity it has.
	const bool bFromNothing = Aware.Value <= 0.0f;
	Aware.FadeIn(Delay);
	if (bFromNothing)
	{
		FlashTime = 0.0f;
		bAwareDropPending = bHasPicture;
	}

	StartTicking();
	ApplyParts();
}

void UHadesInteractableMarkerWidget::StartPrompt()
{
	// The awareness icon, its flash and a picture's chevron are gone at once.
	Aware.Set(0.0f);
	FlashFade.Set(0.0f);
	FlashTime = -1.0f;
	bAwareDropPending = false;

	// The chevron drops onto the anchor as it fades in, unless it's still showing, when it carries on from where it is.
	if (PromptChevron.Value <= 0.0f)
	{
		ChevronSlide.Start(-ChevronDrop, ChevronInStart, ChevronInTime);
	}
	PromptChevron.FadeIn();
	Key.FadeIn();
	Glow.FadeIn();
	if (!bPinned)
	{
		StartLabelIn(/*bAtOnce*/ false);
	}

	StartTicking();
	ApplyParts();
}

void UHadesInteractableMarkerWidget::StartUnfocus()
{
	Key.FadeOut(UnfocusFadeTime);
	Glow.FadeOut(UnfocusFadeTime);
	LabelFade.FadeOut(UnfocusFadeTime);
	PromptChevron.FadeOut(UnfocusFadeTime, ChevronHoldTime);
	StartAware(AwareReturnDelay);
}

void UHadesInteractableMarkerWidget::StartLeave()
{
	// Everything showing fades out evenly, the flash included, and nothing new starts.
	Aware.FadeOut(LeaveTime);
	FlashFade.FadeOut(LeaveTime);
	FlashTime = -1.0f;
	bAwareDropPending = false;
	PromptChevron.FadeOut(LeaveTime);
	Key.FadeOut(LeaveTime);
	Glow.FadeOut(LeaveTime);
	LabelFade.FadeOut(LeaveTime);

	StartTicking();
}

void UHadesInteractableMarkerWidget::ShowAwareAtOnce()
{
	Face = EFace::Aware;
	Aware.Set(1.0f);
	FlashFade.Set(0.0f);
	FlashTime = -1.0f;
	bAwareDropPending = false;
	ChevronSlide = FSlide();
	PromptChevron.Set(0.0f);
	Key.Set(0.0f);
	Glow.Set(0.0f);
	LabelFade.Set(0.0f);
	BounceTime = -1.0f;

	ApplyParts();
}

void UHadesInteractableMarkerWidget::StartLabelIn(bool bAtOnce)
{
	// From nothing, the name wipes in a frame after the label starts to show, which is at once coming back as the prompt leaves the screen
	// edge. Back while it was fading out, the label carries on from the opacity it has, and so does the wipe.
	const bool bFromNothing = LabelFade.Value <= 0.0f;
	LabelFade.FadeIn(0.0f, bAtOnce ? KeyInStart : 0.0f);
	if (bFromNothing && TitleWipe)
	{
		TitleWipe->SetShownWidth(0.0f);
		TitleWipe->WipeIn(FMath::Max(WipeStart - LabelFade.CurveStart, 0.0f));
	}
}

void UHadesInteractableMarkerWidget::ResetParts()
{
	Face = EFace::None;
	bShown = false;
	bPinned = false;

	Aware.Set(0.0f);
	FlashFade.Set(0.0f);
	PromptChevron.Set(0.0f);
	Key.Set(0.0f);
	Glow.Set(0.0f);
	LabelFade.Set(0.0f);
	ChevronSlide = FSlide();
	FlashTime = -1.0f;
	FlashScale = 1.0f;
	bAwareDropPending = false;
	BounceTime = -1.0f;

	if (TitleWipe)
	{
		TitleWipe->SetShownWidth(0.0f);
	}

	if (CompleteAnimation)
	{
		StopAnimation(CompleteAnimation);
	}
	bRingHeldFull = false;
}

// Motion
void UHadesInteractableMarkerWidget::StartTicking()
{
	if (!TickHandle.IsValid())
	{
		// From the core ticker, in real time, so every motion finishes whether or not the marker is drawn.
		TickHandle = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateWeakLambda(this, [this](float DeltaTime)
		{
			return TickParts(DeltaTime);
		}));
	}
}

bool UHadesInteractableMarkerWidget::TickParts(float DeltaTime)
{
	ChevronSlide.Advance(DeltaTime);
	Aware.Advance(DeltaTime);
	FlashFade.Advance(DeltaTime);
	PromptChevron.Advance(DeltaTime);
	Key.Advance(DeltaTime);
	Glow.Advance(DeltaTime);
	LabelFade.Advance(DeltaTime);

	// As the awareness icon starts to appear from nothing, a picture's chevron drops onto the anchor, as far as it would have by now once the
	// prompt's chevron has faded out.
	if (bAwareDropPending && Aware.Elapsed >= Aware.Delay && PromptChevron.Value <= 0.0f)
	{
		bAwareDropPending = false;
		ChevronSlide.Start(-ChevronDrop, 0.0f, PictureDropTime);
		ChevronSlide.Advance(Aware.Elapsed - Aware.Delay);
	}
	else if (bAwareDropPending && !Aware.IsMoving())
	{
		bAwareDropPending = false;
	}

	// The flash plays with the awareness icon appearing from nothing.
	if (FlashTime >= 0.0f)
	{
		FlashTime = Aware.GetCurveTime();
		FlashFade.Set(GetFlashOpacity(FlashTime));
		FlashScale = GetFlashScale(FlashTime);
		if (FlashTime >= AwareInTime)
		{
			FlashTime = -1.0f;
		}
	}

	// The key bounces while the glow pulses, from the glow's peak on, and not while interaction is off.
	const bool bBounces = !bDisabled && Glow.Motion == FPart::EMotion::In && Glow.GetCurveTime() >= GlowPeakTime;
	BounceTime = bBounces ? (BounceTime < 0.0f ? 0.0f : BounceTime + DeltaTime) : -1.0f;

	ApplyParts();

	if (IsMoving())
	{
		return true;
	}
	TickHandle = FTSTicker::FDelegateHandle();
	return false;
}

void UHadesInteractableMarkerWidget::ApplyParts()
{
	SetPartOpacity(RingIcon, Aware.Value);
	SetPartOpacity(PictureIcon, Aware.Value);

	// Each awareness icon has its own flash, laid out on it, so neither is moved.
	UWidget* ShownFlash = bHasPicture ? PictureFlash.Get() : Flash.Get();
	UWidget* OtherFlash = bHasPicture ? Flash.Get() : PictureFlash.Get();
	SetPartOpacity(ShownFlash, FlashFade.Value);
	SetPartScale(ShownFlash, FlashScale);
	SetPartOpacity(OtherFlash, 0.0f);

	// One chevron serves both faces: the prompt's, and a picture's under it.
	SetPartOpacity(Chevron, FMath::Max(PromptChevron.Value, bHasPicture ? Aware.Value : 0.0f));
	SetPartTranslation(Chevron, FVector2D(0.0, ChevronSlide.GetOffset()));

	SetPartOpacity(KeyGlow, bDisabled ? 0.0f : Glow.Value);
	SetPartOpacity(ProgressRing, Key.Value);
	SetPartOpacity(KeySize, Key.Value * (bDisabled ? DisabledKeyOpacity : 1.0f));
	SetPartScale(KeySize, GetBounceScale());

	SetPartOpacity(Label, LabelFade.Value);
}

bool UHadesInteractableMarkerWidget::IsMoving() const
{
	return Aware.IsMoving() || FlashFade.IsMoving() || PromptChevron.IsMoving() || Key.IsMoving() || Glow.IsMoving() || LabelFade.IsMoving()
		|| ChevronSlide.IsMoving() || FlashTime >= 0.0f || bAwareDropPending;
}

bool UHadesInteractableMarkerWidget::IsAnyPartShown() const
{
	return Aware.Value > 0.0f || FlashFade.Value > 0.0f || PromptChevron.Value > 0.0f || Key.Value > 0.0f || Glow.Value > 0.0f || LabelFade.Value > 0.0f;
}

float UHadesInteractableMarkerWidget::GetBounceScale() const
{
	return BounceTime < 0.0f ? 1.0f : BounceCurve(FMath::Fmod(BounceTime, BouncePeriod));
}

// Context
void UHadesInteractableMarkerWidget::RefreshPicture()
{
	const UHadesInteractableComponent* Interactable = GetInteractable();
	const TSoftObjectPtr<UTexture2D> Picture = Interactable ? Interactable->GetMarkerPicture() : TSoftObjectPtr<UTexture2D>();

	// With no Picture Icon to show it in, a picture shows as the ring.
	bHasPicture = PictureIcon && !Picture.IsNull();
	if (RingIcon)
	{
		RingIcon->SetVisibility(bHasPicture ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
	}
	if (!PictureIcon)
	{
		return;
	}

	if (!bHasPicture)
	{
		CancelLoad(PictureHandle);
		ShownPicture.Reset();
		PictureIcon->SetVisibility(ESlateVisibility::Collapsed);
		return;
	}
	if (Picture == ShownPicture)
	{
		return;
	}

	ShownPicture = Picture;
	CancelLoad(PictureHandle);
	if (UTexture2D* Loaded = Picture.Get())
	{
		ShowTexture(*PictureIcon, *Loaded, PictureBox);
		return;
	}

	// Hidden while it loads, and shown as soon as it has.
	PictureIcon->SetVisibility(ESlateVisibility::Hidden);
	PictureHandle = UAssetManager::GetStreamableManager().RequestAsyncLoad(Picture.ToSoftObjectPath(), FStreamableDelegate::CreateWeakLambda(this, [this, Picture]()
	{
		UTexture2D* Texture = Picture.Get();
		if (PictureIcon && Texture && ShownPicture == Picture)
		{
			ShowTexture(*PictureIcon, *Texture, PictureBox);
		}
	}));
}

void UHadesInteractableMarkerWidget::RefreshLabel(bool bWipeNewText)
{
	const UHadesInteractableComponent* Interactable = GetInteractable();
	FText Title;
	TSoftObjectPtr<UTexture2D> Icon;
	if (Interactable)
	{
		const FText DisabledText = Interactable->GetDisabledText();
		Title = bDisabled && !DisabledText.IsEmpty() ? DisabledText : Interactable->GetPromptTitle();
		Icon = Interactable->GetPromptIcon();
	}

	if (TitleText && !TitleText->GetText().EqualTo(Title))
	{
		TitleText->SetText(Title);

		// A new name wipes in on a label that's showing. A label coming in wipes its name in already, and a hidden one as it comes back.
		if (bWipeNewText && TitleWipe && LabelFade.Value > 0.0f && !TitleWipe->IsWiping())
		{
			TitleWipe->SetShownWidth(0.0f);
			TitleWipe->WipeIn();
		}
	}

	if (Label)
	{
		Label->SetVisibility(Title.IsEmpty() && Icon.IsNull() ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
	}
	RefreshIcon(Icon);
}

void UHadesInteractableMarkerWidget::RefreshIcon(const TSoftObjectPtr<UTexture2D>& Icon)
{
	if (!IconImage || Icon == ShownIcon)
	{
		return;
	}

	ShownIcon = Icon;
	CancelLoad(IconHandle);
	if (Icon.IsNull())
	{
		IconImage->SetVisibility(ESlateVisibility::Collapsed);
		return;
	}
	if (UTexture2D* Loaded = Icon.Get())
	{
		ShowTexture(*IconImage, *Loaded, IconBox);
		return;
	}

	// Its place stays empty while it loads, with the name already there, and it shows as soon as it has.
	IconImage->SetVisibility(ESlateVisibility::Hidden);
	IconHandle = UAssetManager::GetStreamableManager().RequestAsyncLoad(Icon.ToSoftObjectPath(), FStreamableDelegate::CreateWeakLambda(this, [this, Icon]()
	{
		UTexture2D* Texture = Icon.Get();
		if (IconImage && Texture && ShownIcon == Icon)
		{
			ShowTexture(*IconImage, *Texture, IconBox);
		}
	}));
}

void UHadesInteractableMarkerWidget::RefreshKey()
{
	// The key the player has bound to interacting, which follows rebinding and the device in use.
	const AHadesHeroCharacter* Hero = Cast<AHadesHeroCharacter>(GetOwningPlayerPawn());
	const UHadesInputConfig* InputConfig = Hero ? Hero->GetInputConfig() : nullptr;
	const UInputAction* InteractAction = InputConfig ? InputConfig->FindInputActionForTag(HadesGameplayTags::Input_Interact, false) : nullptr;
	if (KeyWidget && InteractAction)
	{
		KeyWidget->SetInputAction(InteractAction);
	}
}

void UHadesInteractableMarkerWidget::RefreshRing()
{
	if (ProgressRing)
	{
		const UHadesInteractableComponent* Interactable = GetInteractable();
		const bool bShowRing = Interactable && Interactable->RequiresHold() && !bDisabled;
		ProgressRing->SetVisibility(bShowRing ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	}
}

void UHadesInteractableMarkerWidget::RefreshDisabled()
{
	SetPartOpacity(IconImage, bDisabled ? DisabledIconOpacity : 1.0f);
	if (bDisabled)
	{
		BounceTime = -1.0f;
	}
	RefreshRing();
	ApplyParts();
}

void UHadesInteractableMarkerWidget::SetRingProgress(float NewProgress)
{
	// The ring stays full while the completion plays, unless a new interaction has started.
	if (UMaterialInstanceDynamic* Material = ProgressRing ? ProgressRing->GetDynamicMaterial() : nullptr)
	{
		Material->SetScalarParameterValue(TEXT("Progress"), bRingHeldFull && NewProgress <= 0.0f ? 1.0f : NewProgress);
	}
}

#undef LOCTEXT_NAMESPACE
