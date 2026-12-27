#pragma once

#include "CoreMinimal.h"

#include "Blueprint/UserWidget.h"

#include "Messages/ModularMessageTypes.h"

#include "ModularMessageKeyWidget.generated.h"

class UModularInputKeyWidget;
class UTextBlock;
class UWidgetAnimation;


/**
 * One key of a message and what it does, such as the icon of R and "Reload". A Modular Message Key Bar makes one for each icon it shows: an
 * action on several keys, such as W, A, S and D, has one for each, the words after the last. Make a Widget Blueprint with this parent, lay it
 * out once, and give it to the bar as its Key Class.
 */
UCLASS(Abstract, meta = (DisplayName = "Modular Message Key"))
class MODULARUI_API UModularMessageKeyWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	/** Shows the icon with what goes with it. In Together has the key it's an icon of, and those pressed together with that one. */
	void SetIcon(const ModularUI::FMessageKeyIcon& Icon, TConstArrayView<FModularMessageKey> InTogether);

	/** Shows its key and words alone, as laid out, for a bar in the designer. */
	void ShowInDesigner();

	/** Plays Show Animation once Delay seconds have passed. */
	void PlayShow(float Delay);

	/** Whether it has played an animation, which can have left it changed. */
	bool HasPlayed() const { return bHasPlayed; }

protected:
	//~ Begin UUserWidget Interface
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
	//~ End UUserWidget Interface

	/** Keeps a key that does something else apart from what's before it, such as a Spacer. Collapsed for the message's first key. */
	UPROPERTY(BlueprintReadOnly, Category = "Message Key", meta = (BindWidgetOptional))
	TObjectPtr<UWidget> Gap;

	/** The key's icon. Put it in a Size Box to give it the size it has in a message. */
	UPROPERTY(BlueprintReadOnly, Category = "Message Key", meta = (BindWidget))
	TObjectPtr<UModularInputKeyWidget> KeyWidget;

	/** What the key does. Collapsed on every icon but the last one of its action. */
	UPROPERTY(BlueprintReadOnly, Category = "Message Key", meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> WordsText;

	/** Shows between two keys pressed together, such as a Text Block saying +. */
	UPROPERTY(BlueprintReadOnly, Category = "Message Key", meta = (BindWidgetOptional))
	TObjectPtr<UWidget> PlusSign;

	/** Played once the message has come in, one key after the other, as the bar's Time Between Keys says. Name an animation ShowAnimation to use one. */
	UPROPERTY(Transient, meta = (BindWidgetAnimOptional))
	TObjectPtr<UWidgetAnimation> ShowAnimation;

	/**
	 * Played as the player uses the key while it shows, and left as it ends, such as to light the key up. Keys pressed together play it
	 * together, once they've all been used. Name an animation PressAnimation to use one.
	 */
	UPROPERTY(Transient, meta = (BindWidgetAnimOptional))
	TObjectPtr<UWidgetAnimation> PressAnimation;

private:
	void Play(UWidgetAnimation* Animation);

	/** The key it shows, and those pressed together with it. */
	UPROPERTY(Transient)
	TArray<FModularMessageKey> Together;

	/** Seconds until Show Animation plays. Below 0 once it has, or without one to play. */
	float ShowWait = -1.0f;

	/** The world's Real Time Seconds as it was first drawn since its message came in: only what the player does after that counts. Below 0 before. */
	float DrawnSince = -1.0f;

	bool bPressed = false;
	bool bHasPlayed = false;
};
