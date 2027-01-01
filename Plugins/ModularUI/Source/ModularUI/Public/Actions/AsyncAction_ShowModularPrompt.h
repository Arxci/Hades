#pragma once

#include "CoreMinimal.h"

#include "GameplayTagContainer.h"
#include "Kismet/BlueprintAsyncActionBase.h"

#include "Widgets/ModularPromptTypes.h"

#include "AsyncAction_ShowModularPrompt.generated.h"

class APlayerController;
class UModularPromptWidget;


DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FModularPromptResultSignature, int32, Count, FName, Answer);


/** Asks the player something in a prompt dialog and waits for the answer, such as "Quit to the main menu?" before quitting. */
UCLASS()
class MODULARUI_API UAsyncAction_ShowModularPrompt : public UBlueprintAsyncActionBase
{
	GENERATED_BODY()

public:
	/**
	 * Pushes a Prompt Class dialog onto the player's layer, such as UI.Layer.Modal, showing Request, then fires Confirmed with the count
	 * chosen, 0 for a confirmation, or Cancelled. Answer is the name of the answer picked, for a request that lists its Answers: Cancelled fires
	 * for the one that counts as Cancel, and Confirmed for each of the others. Fires Cancelled at once when there's no such layer.
	 */
	UFUNCTION(BlueprintCallable, BlueprintCosmetic, Category = "Modular UI|Prompt", meta = (BlueprintInternalUseOnly = "true", DisplayName = "Show Modular Prompt"))
	static UAsyncAction_ShowModularPrompt* ShowModularPrompt(APlayerController* PlayerController, UPARAM(meta = (AllowAbstract = false)) TSubclassOf<UModularPromptWidget> PromptClass,
		UPARAM(meta = (Categories = "UI.Layer")) FGameplayTag LayerTag, const FModularPromptRequest& Request);

	//~ Begin UBlueprintAsyncActionBase Interface
	virtual void Activate() override;
	//~ End UBlueprintAsyncActionBase Interface

	/** The player answered yes, or picked any of the Answers but the one that counts as Cancel. A question's only answer counts as a yes. */
	UPROPERTY(BlueprintAssignable)
	FModularPromptResultSignature Confirmed;

	/** The player answered no, picked the one of the Answers that counts as Cancel, or went Back, or the dialog closed without an answer: Answer is None then. */
	UPROPERTY(BlueprintAssignable)
	FModularPromptResultSignature Cancelled;

private:
	void HandleAnswered(bool bConfirmed, int32 Count, FName Answer);

	TWeakObjectPtr<APlayerController> PlayerController;
	TSubclassOf<UModularPromptWidget> PromptClass;
	FGameplayTag LayerTag;
	FModularPromptRequest Request;
};
