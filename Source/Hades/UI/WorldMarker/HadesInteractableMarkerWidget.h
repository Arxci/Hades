#pragma once

#include "CoreMinimal.h"

#include "Containers/Ticker.h"
#include "Engine/StreamableManager.h"

#include "WorldMarkers/ModularWorldMarkerWidget.h"

#include "HadesInteractableMarkerWidget.generated.h"

class UImage;
class UTextBlock;
class UTexture2D;
class UWidget;
class UWidgetAnimation;
class UModularInputKeyWidget;
class UModularWipeBox;
class UHadesInteractableComponent;

/**
 * The marker over an interactable. While the player is nearby it shows the awareness icon: Ring Icon, or Picture Icon and the chevron for an
 * interactable with a Marker Picture. While the interactable is the player's target it shows the prompt: the key that interacts, its glow, the
 * chevron, and a label with the interactable's Prompt Icon and Prompt Title, or its Disabled Text while interaction is off.
 * Every part fades and moves in code, from the core ticker, so it needs no animations and no graph, and its timings are those of the marker it
 * copies, frame by frame at 60 frames a second. Lay each named widget out as it looks fully shown: the code only sets Render Opacity, and the
 * render transforms of Flash, Picture Flash, Chevron and Key Size.
 */
UCLASS(Abstract, PrioritizeCategories = ("InteractableMarker", "WorldMarker|Screen"))
class HADES_API UHadesInteractableMarkerWidget : public UModularWorldMarkerWidget
{
	GENERATED_BODY()

public:
	UHadesInteractableMarkerWidget(const FObjectInitializer& ObjectInitializer);

	UFUNCTION(BlueprintPure, Category = "Interactable Marker")
	UHadesInteractableComponent* GetInteractable() const;

#if WITH_EDITOR
	virtual void ValidateCompiledWidgetTree(const UWidgetTree& BlueprintWidgetTree, class IWidgetCompilerLog& CompileLog) const override;
#endif

protected:
	//~ Begin UUserWidget Interface
	virtual void NativeOnInitialized() override;
	virtual void NativeDestruct() override;
	virtual void OnAnimationFinished_Implementation(const UWidgetAnimation* Animation) override;
	//~ End UUserWidget Interface

	//~ Begin UModularWorldMarkerWidget Interface
	virtual void NativeOnContextChanged() override;
	virtual void NativeOnStateTagChanged(const FGameplayTag& Tag, bool bAdded) override;
	virtual void NativeOnProgressChanged(float NewProgress) override;
	virtual void NativeOnEventReceived(const FGameplayTag& EventTag) override;
	virtual void NativeOnEdgeClampChanged(bool bClamped) override;
	virtual void NativeOnShowChanged(bool bShow) override;
	virtual bool IsTransitionPlaying() const override;
	//~ End UModularWorldMarkerWidget Interface

	// Awareness icon
	/** The awareness icon of an interactable with no Marker Picture, such as a ring centred on the anchor. */
	UPROPERTY(BlueprintReadOnly, Category = "Interactable Marker", meta = (BindWidgetOptional))
	TObjectPtr<UWidget> RingIcon;

	/**
	 * The awareness icon of an interactable with a Marker Picture, as large as fits inside this Image's Image Size in the picture's own shape,
	 * with Chevron under it.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Interactable Marker", meta = (BindWidgetOptional))
	TObjectPtr<UImage> PictureIcon;

	/** Flashes behind Ring Icon as it appears. Lay it out centred on it. An interactable with a Marker Picture shows no ring, so no Flash. */
	UPROPERTY(BlueprintReadOnly, Category = "Interactable Marker", meta = (BindWidgetOptional))
	TObjectPtr<UWidget> Flash;

	/** Flashes behind Picture Icon as it appears, in place of Flash. Lay it out centred on it, behind it. */
	UPROPERTY(BlueprintReadOnly, Category = "Interactable Marker", meta = (BindWidgetOptional))
	TObjectPtr<UWidget> PictureFlash;

	/**
	 * Points at the interactable, with the prompt, and under Picture Icon. Put it inside Edge Arrow, which turns it around the key toward the
	 * interactable while the prompt is pinned to the screen edge.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Interactable Marker", meta = (BindWidgetOptional))
	TObjectPtr<UWidget> Chevron;

	// Prompt
	/** Glows behind the key while the interactable is the target, and pulses. Off while interaction is off. */
	UPROPERTY(BlueprintReadOnly, Category = "Interactable Marker", meta = (BindWidgetOptional))
	TObjectPtr<UWidget> KeyGlow;

	/** Shown for hold interactions. Its material needs a scalar parameter named Progress. */
	UPROPERTY(BlueprintReadOnly, Category = "Interactable Marker", meta = (BindWidgetOptional))
	TObjectPtr<UImage> ProgressRing;

	/** Holds Key Widget at the key's size. It fades in and out with the prompt, and bounces slightly while Key Glow pulses. */
	UPROPERTY(BlueprintReadOnly, Category = "Interactable Marker", meta = (BindWidgetOptional))
	TObjectPtr<UWidget> KeySize;

	/** Shows the key the player has bound to interacting, from the hero's input config. */
	UPROPERTY(BlueprintReadOnly, Category = "Interactable Marker", meta = (BindWidgetOptional))
	TObjectPtr<UModularInputKeyWidget> KeyWidget;

	// Label
	/**
	 * Holds what shows beside the key: the band, Icon Image and Title Text. Collapsed for an interactable with neither a Prompt Title nor a
	 * Prompt Icon, such as the item box, and hidden while the prompt is pinned to the screen edge.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Interactable Marker", meta = (BindWidgetOptional))
	TObjectPtr<UWidget> Label;

	/** The Prompt Icon, as large as fits inside this Image's Image Size, in the icon's own shape. Half shown while interaction is off. */
	UPROPERTY(BlueprintReadOnly, Category = "Interactable Marker", meta = (BindWidgetOptional))
	TObjectPtr<UImage> IconImage;

	/** Wipes Title Text in at its Wipe Speed as the label comes in, and when the name changes. */
	UPROPERTY(BlueprintReadOnly, Category = "Interactable Marker", meta = (BindWidgetOptional))
	TObjectPtr<UModularWipeBox> TitleWipe;

	/** The Prompt Title, or the Disabled Text while interaction is off and there is one. */
	UPROPERTY(BlueprintReadOnly, Category = "Interactable Marker", meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> TitleText;

	/** Played when an interaction completes. The progress ring stays full while it plays, and whatever it changes is restored when it ends. */
	UPROPERTY(Transient, BlueprintReadOnly, Category = "Interactable Marker", meta = (BindWidgetAnimOptional))
	TObjectPtr<UWidgetAnimation> CompleteAnimation;

	/** While focused, clamps to the screen edge whatever the Edge Mode, so the prompt stays on screen while focus is kept. */
	UPROPERTY(EditDefaultsOnly, Category = "Interactable Marker")
	bool bClampWhileFocused = true;

private:
	/** Which of its two faces the marker last started to show. */
	enum class EFace : uint8
	{
		None,
		Aware,
		Prompt,
	};

	/** The opacity of one part, and how it's changing: along its fade-in curve, toward 0, or holding where it is. */
	struct FPart
	{
		enum class EMotion : uint8
		{
			Hold,
			In,
			Out,
		};

		float Value = 0.0f;
		EMotion Motion = EMotion::Hold;
		/** Its fade-in, from a time on it in seconds to an opacity. It rises to 1 by Curve End, and with Moves After End goes on moving after that. */
		float (*Curve)(float) = nullptr;
		float CurveEnd = 0.0f;
		bool bMovesAfterEnd = false;
		/** Where on Curve this fade-in started. */
		float CurveStart = 0.0f;
		/** Seconds since this motion started. Nothing changes for the first Delay of them. */
		float Elapsed = 0.0f;
		float Delay = 0.0f;
		/** Out: the opacity it fades from, and the seconds it takes to reach 0. */
		float From = 0.0f;
		float FadeTime = 0.0f;

		void Init(float (*InCurve)(float), float InCurveEnd, bool bInMovesAfterEnd = false);
		/** Fades in along Curve from the opacity it has, after In Delay. From nothing, it starts Zero Start seconds into Curve. */
		void FadeIn(float InDelay = 0.0f, float ZeroStart = 0.0f);
		/** Fades from the opacity it has to 0 over In Fade Time, after holding it for In Delay. */
		void FadeOut(float InFadeTime, float InDelay = 0.0f);
		void Set(float InValue);
		void Advance(float DeltaTime);
		float GetCurveTime() const;
		bool IsMoving() const { return Motion != EMotion::Hold; }
	};

	/** The chevron's drop onto the anchor: an offset that eases out to 0. */
	struct FSlide
	{
		float From = 0.0f;
		float Elapsed = 0.0f;
		float Delay = 0.0f;
		float Time = 0.0f;

		void Start(float InFrom, float InDelay, float InTime);
		void Advance(float DeltaTime);
		float GetOffset() const;
		bool IsMoving() const { return From != 0.0f; }
	};

	// Faces
	void UpdateFace();
	void StartAware(float Delay);
	void StartPrompt();
	void StartUnfocus();
	void StartLeave();
	void ShowAwareAtOnce();
	void StartLabelIn(bool bAtOnce);
	void ResetParts();

	// Motion
	void StartTicking();
	bool TickParts(float DeltaTime);
	void ApplyParts();
	bool IsMoving() const;
	bool IsAnyPartShown() const;
	float GetBounceScale() const;

	// Context
	void RefreshPicture();
	void RefreshLabel(bool bWipeNewText);
	void RefreshIcon(const TSoftObjectPtr<UTexture2D>& Icon);
	void RefreshKey();
	void RefreshRing();
	void RefreshDisabled();
	void SetRingProgress(float NewProgress);

	FPart Aware;
	FPart FlashFade;
	FPart PromptChevron;
	FPart Key;
	FPart Glow;
	FPart LabelFade;
	FSlide ChevronSlide;

	/** Seconds into the flash as it plays with the awareness icon appearing from nothing, or below 0 while it isn't. */
	float FlashTime = -1.0f;
	float FlashScale = 1.0f;

	/** The awareness icon appears from nothing, so a picture's chevron drops onto the anchor as it starts, unless the prompt's is still showing. */
	bool bAwareDropPending = false;

	/** Seconds into the key's bounce, or below 0 while it isn't bouncing. */
	float BounceTime = -1.0f;

	FTSTicker::FDelegateHandle TickHandle;

	/** The marker whose interactable this shows, to tell a widget handed another one from its own being refreshed. */
	TWeakObjectPtr<const UModularWorldMarker> ShownMarker;

	EFace Face = EFace::None;
	bool bShown = false;
	bool bFocused = false;
	bool bPinned = false;
	bool bDisabled = false;
	bool bHasPicture = false;
	bool bRingHeldFull = false;

	/** Icon Image's and Picture Icon's Image Size in the designer: the most room an icon or a picture takes. */
	FVector2D IconBox = FVector2D::ZeroVector;
	FVector2D PictureBox = FVector2D::ZeroVector;

	TSoftObjectPtr<UTexture2D> ShownPicture;
	TSoftObjectPtr<UTexture2D> ShownIcon;
	TSharedPtr<FStreamableHandle> PictureHandle;
	TSharedPtr<FStreamableHandle> IconHandle;
};
