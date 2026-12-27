#pragma once

#include "CoreMinimal.h"

#include "Animation/WidgetAnimation.h"
#include "Blueprint/WidgetTree.h"
#include "CommonInputBaseTypes.h"
#include "Components/TextBlock.h"
#include "UObject/UnrealType.h"

#include "Messages/ModularMessageFeed.h"
#include "Messages/ModularMessageKeyWidget.h"
#include "Widgets/ModularInputKeyWidget.h"

#include "ModularUITestTypes.generated.h"

// Classes that tests need, in place of the Blueprints a project makes. A build without tests has none of them, and the editor never offers them.
#if WITH_TESTS

/** An animation with nothing in it, for tests of whether one plays. */
inline UWidgetAnimation* MakeModularUITestAnimation(UObject& Outer)
{
	UWidgetAnimation* Animation = NewObject<UWidgetAnimation>(&Outer);
	const FObjectProperty* Scene = FindFProperty<FObjectProperty>(UWidgetAnimation::StaticClass(), TEXT("MovieScene"));
	Scene->SetObjectPropertyValue_InContainer(Animation, NewObject<UObject>(Animation, Scene->PropertyClass));
	return Animation;
}


/** A message feed that keeps which of its events were called. */
UCLASS(NotBlueprintable, HideDropdown)
class UModularUITestFeed : public UModularMessageFeed
{
	GENERATED_BODY()

public:
	virtual void ProcessEvent(UFunction* Function, void* Parameters) override
	{
		const FStructProperty* Message = CastField<FStructProperty>(Function->FindPropertyByName(TEXT("Message")));
		if (Message && Message->Struct == FModularMessage::StaticStruct())
		{
			const FBoolProperty* Merged = CastField<FBoolProperty>(Function->FindPropertyByName(TEXT("bMerged")));
			Events.Add(FString::Printf(TEXT("%s %s%s"), *Function->GetName(), *Message->ContainerPtrToValuePtr<FModularMessage>(Parameters)->Key.ToString(),
				Merged && Merged->GetPropertyValue_InContainer(Parameters) ? TEXT(" merged") : TEXT("")));
		}
		Super::ProcessEvent(Function, Parameters);
	}

	/** The events called since the last time it was asked, such as "OnMessageShown Locked, OnMessageHidden Locked". */
	FString TakeEvents()
	{
		const FString Taken = FString::Join(Events, TEXT(", "));
		Events.Reset();
		return Taken;
	}

private:
	TArray<FString> Events;
};


/** A key's icon, without an Image to draw it. */
UCLASS(NotBlueprintable, HideDropdown)
class UModularUITestKeyIcon : public UModularInputKeyWidget
{
	GENERATED_BODY()
};


/** A key of a message that lights up as the player uses it. */
UCLASS(NotBlueprintable, HideDropdown)
class UModularUITestMessageKey : public UModularMessageKeyWidget
{
	GENERATED_BODY()

public:
	/** What it shows, such as "R 'Reload'", or once it's lit up, "R lit 'Reload'". */
	FString Describe() const
	{
		const FString Words = WordsText->GetText().ToString();
		return KeyWidget->GetShownKey().ToString() + (HasPlayed() ? TEXT(" lit") : TEXT("")) + (Words.IsEmpty() ? FString() : FString::Printf(TEXT(" '%s'"), *Words));
	}

protected:
	virtual void NativeOnInitialized() override
	{
		Super::NativeOnInitialized();
		KeyWidget = WidgetTree->ConstructWidget<UModularUITestKeyIcon>();
		WordsText = WidgetTree->ConstructWidget<UTextBlock>();
		PressAnimation = MakeModularUITestAnimation(*this);
		WidgetTree->RootWidget = KeyWidget;
	}
};


/** Icons for the keys of the keyboard and mouse that tests use. */
UCLASS(NotBlueprintable, HideDropdown)
class UModularUITestKeyboardIcons : public UCommonInputBaseControllerData
{
	GENERATED_BODY()

public:
	UModularUITestKeyboardIcons()
	{
		InputType = ECommonInputType::MouseAndKeyboard;
		for (const FKey& Key : { EKeys::W, EKeys::A, EKeys::S, EKeys::D, EKeys::R, EKeys::LeftShift, EKeys::SpaceBar })
		{
			InputBrushDataMap.AddDefaulted_GetRef().Key = Key;
		}
	}
};


/** Icons for the keys of a gamepad that tests use. They're for the one in use, so a test sets Gamepad Name. */
UCLASS(NotBlueprintable, HideDropdown)
class UModularUITestGamepadIcons : public UCommonInputBaseControllerData
{
	GENERATED_BODY()

public:
	UModularUITestGamepadIcons()
	{
		InputType = ECommonInputType::Gamepad;
		for (const FKey& Key : { EKeys::Gamepad_Left2D, EKeys::Gamepad_FaceButton_Left })
		{
			InputBrushDataMap.AddDefaulted_GetRef().Key = Key;
		}
	}
};

#endif // WITH_TESTS
