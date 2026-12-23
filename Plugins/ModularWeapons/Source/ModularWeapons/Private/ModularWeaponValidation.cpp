#include "ModularWeaponValidation.h"

#if WITH_EDITOR

#include "Animation/AnimMontage.h"
#include "Engine/CollisionProfile.h"
#include "Misc/DataValidation.h"
#include "UObject/UnrealType.h"

#include "ModularWeaponDefinition.h"
#include "ModularWeaponsSettings.h"
#include "Parts/ModularWeaponPart.h"

#define LOCTEXT_NAMESPACE "ModularWeaponValidation"

namespace
{
	/** Where a setting is, as the editor shows it, such as "Spread > Angle". */
	FText DescribePlace(const FPropertyValueIterator& Setting)
	{
		TArray<const FProperty*> Chain;
		Setting.GetPropertyChain(Chain);

		TArray<FString> Names;
		for (int32 Index = Chain.Num() - 1; Index >= 0; --Index)
		{
			// An entry of a list has the name of its list, which is there already.
			if (!Chain[Index]->GetOwner<FProperty>())
			{
				Names.Add(Chain[Index]->GetDisplayNameText().ToString());
			}
		}
		return FText::FromString(FString::Join(Names, TEXT(" > ")));
	}

	/** Whether a montage that plays from its start comes back to a section that has played already. */
	bool LoopsForever(const UAnimMontage& Montage)
	{
		TSet<int32> Played;
		int32 Section = Montage.GetSectionIndexFromPosition(0.0f);
		while (Montage.IsValidSectionIndex(Section) && !Played.Contains(Section))
		{
			Played.Add(Section);
			Section = Montage.GetSectionIndex(Montage.CompositeSections[Section].NextSectionName);
		}
		return Played.Contains(Section);
	}

	/** Whether characters with one of Unreal's collision presets let a channel through. False when the project took that preset out. */
	bool IsLetThroughBy(ECollisionChannel Channel, FName Preset)
	{
		FCollisionResponseTemplate Collision;
		return UCollisionProfile::Get()->GetProfileTemplate(Preset, Collision) && Collision.ResponseToChannels.GetResponse(Channel) != ECR_Block;
	}
}


void ModularWeaponValidation::CheckSettings(const UObject& Object, TFunctionRef<void(const FText& Warning)> AddWarning)
{
	for (TPropertyValueIterator<FStructProperty> It(Object.GetClass(), &Object); It; ++It)
	{
		const UScriptStruct* Type = It.Key()->Struct;
		if (Type->IsChildOf(FModularNumber::StaticStruct()))
		{
			const FModularNumber* Number = static_cast<const FModularNumber*>(It.Value());
			if (Number->Value == 0.0f && Number->Stat.IsValid())
			{
				AddWarning(FText::Format(LOCTEXT("ZeroTimesStat", "{0} is 0 times {1}, so it's always 0. Set its Value to 1 for the stat as it is."),
					DescribePlace(It), FText::FromName(Number->Stat.GetTagName())));
			}
		}
		else if (Type->IsChildOf(FModularWeaponAnimation::StaticStruct()))
		{
			if (IsZero(static_cast<const FModularWeaponAnimation*>(It.Value())->Speed))
			{
				AddWarning(FText::Format(LOCTEXT("AnimationWithoutSpeed", "{0} has a Speed of 0, which counts as 0.01, so it takes a hundred times as long. Set it to 1 for the animation as it is."),
					DescribePlace(It)));
			}
		}
		else if (Type->IsChildOf(FModularTagMultiplier::StaticStruct()))
		{
			if (!static_cast<const FModularTagMultiplier*>(It.Value())->Tag.IsValid())
			{
				AddWarning(FText::Format(LOCTEXT("MultiplierWithoutTag", "{0} has a multiplier without a Tag, which never counts. Pick the tag it's for, or remove it."), DescribePlace(It)));
			}
		}
	}
}

void ModularWeaponValidation::CheckEnds(const FModularWeaponAnimation& Animation, const FText& Name, TFunctionRef<void(const FText& Warning)> AddWarning)
{
	const UAnimMontage* Montage = Animation.UserMontage.LoadSynchronous();
	if (Montage && LoopsForever(*Montage))
	{
		AddWarning(FText::Format(LOCTEXT("LoopsForever", "{0} plays {1}, which loops forever, so it never ends. Clear the loop between that montage's sections."),
			Name, FText::FromName(Montage->GetFName())));
	}
}

void ModularWeaponValidation::CheckMagazine(const UModularWeaponPart& Part, FGameplayTag Rounds, FDataValidationContext& Context)
{
	const UModularWeaponDefinition* Weapon = Part.GetTypedOuter<UModularWeaponDefinition>();
	if (!Weapon || Weapon->FindMagazine(Rounds))
	{
		return;
	}
	Part.AddWarning(Context, Rounds.IsValid()
		? FText::Format(LOCTEXT("NoSuchMagazine", "The weapon has no magazine with the Rounds {0}, so there are none to take or to load. Pick the Rounds of one of its Magazines, or add that one."),
			FText::FromName(Rounds.GetTagName()))
		: LOCTEXT("NoMagazines", "The weapon has no Magazines, so there are no rounds to take or to load. Add one."));
}

void ModularWeaponValidation::CheckWeaponChannel(const UModularWeaponPart& Part, FDataValidationContext& Context)
{
	const ECollisionChannel Channel = GetDefault<UModularWeaponsSettings>()->WeaponChannel;
	if (IsLetThroughBy(Channel, UCollisionProfile::Pawn_ProfileName) && IsLetThroughBy(Channel, TEXT("CharacterMesh")))
	{
		Part.AddWarning(Context, FText::Format(LOCTEXT("ChannelMissesCharacters", "Characters with Unreal's collision presets Pawn and CharacterMesh let {0} through, the project's Weapon Channel, so it can't hit them. Add a trace channel for weapons under Project Settings > Collision that a character's mesh blocks, and pick it under Project Settings > Plugins > Modular Weapons."),
			StaticEnum<ECollisionChannel>()->GetDisplayNameTextByValue(Channel)));
	}
}

#undef LOCTEXT_NAMESPACE

#endif // WITH_EDITOR
