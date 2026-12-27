#pragma once

#include "CoreMinimal.h"

#include "Engine/DataAsset.h"
#include "GameplayTagContainer.h"

#include "Messages/ModularMessageTypes.h"

#include "ModularHint.generated.h"


/** The gameplay tags the player has to have, and those they mustn't, for a hint to show. */
USTRUCT(BlueprintType)
struct MODULARUI_API FModularHintTags
{
	GENERATED_BODY()

	/** The player has to have every one of these, such as a tag for a gun in hand. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hint")
	FGameplayTagContainer MustHaveTags;

	/** The player mustn't have any of these, such as a tag for reloading. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Hint")
	FGameplayTagContainer MustNotHaveTags;

	bool IsEmpty() const { return MustHaveTags.IsEmpty() && MustNotHaveTags.IsEmpty(); }
	bool IsMet(const FGameplayTagContainer& PlayerTags) const { return PlayerTags.HasAll(MustHaveTags) && !PlayerTags.HasAny(MustNotHaveTags); }
};


/**
 * A hint: which keys the player can use, what each does, and when to say so, such as R and "Reload" once few rounds are left. Make a Data
 * Asset of this class for each hint and list it in the player controller's Modular Hint Component, which shows it on UI.Message.Hint when
 * its moment comes. It goes once the player has used its keys, or its time is up. To show one from a trigger instead, use Show Hint.
 */
UCLASS(BlueprintType)
class MODULARUI_API UModularHint : public UDataAsset
{
	GENERATED_BODY()

public:
	/** The keys it shows, in this order, each with what it does. It only shows on a device that has a key for each of them. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hint", meta = (TitleProperty = "Words"))
	TArray<FModularMessageKey> Keys;

	/** Its moment: when the player has these gameplay tags. Empty shows it only when Show Hint is called for it, such as by a trigger. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hint")
	FModularHintTags ShowWhile;

	/** How long its moment has to last before it shows, so a player who knows the key never sees it. Show Hint doesn't wait. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hint", meta = (ClampMin = "0", Units = "s"))
	float ShowAfter = 0.0f;

	/** Never shows again once the player has used all its keys in its moment. Off, it shows each time its moment comes. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hint")
	bool bOnce = true;

	/** How long it shows at most, in seconds. 0 shows it until its keys are used or its moment is over. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hint", meta = (ClampMin = "0", Units = "s"))
	float LongestTime = 10.0f;

	//~ Begin UObject Interface
#if WITH_EDITOR
	virtual EDataValidationResult IsDataValid(class FDataValidationContext& Context) const override;
#endif
	//~ End UObject Interface
};
