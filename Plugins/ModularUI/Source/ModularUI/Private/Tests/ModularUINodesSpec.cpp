#include "ModularUIFunctionLibrary.h"

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Misc/AutomationTest.h"
#include "UObject/UObjectIterator.h"
#include "UObject/UnrealType.h"

#include "Hints/ModularHintComponent.h"

BEGIN_DEFINE_SPEC(FModularUINodesSpec, "ModularUI.Nodes", EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
END_DEFINE_SPEC(FModularUINodesSpec)

void FModularUINodesSpec::Define()
{
	It("let a designer type every text they take", [this]()
	{
		// A text a function takes by reference can only be wired to its node, unless the function names it in Auto Create Ref Term.
		int32 Texts = 0;
		const UPackage* Module = UModularUIFunctionLibrary::StaticClass()->GetPackage();
		for (const UClass* Class : TObjectRange<UClass>())
		{
			for (const UFunction* Function : TFieldRange<UFunction>(Class, EFieldIterationFlags::None))
			{
				if (Class->GetPackage() != Module || !Function->HasAnyFunctionFlags(FUNC_BlueprintCallable))
				{
					continue;
				}
				TArray<FString> Typed;
				Function->GetMetaData(TEXT("AutoCreateRefTerm")).ParseIntoArray(Typed, TEXT(","));
				for (const FTextProperty* Text : TFieldRange<FTextProperty>(Function))
				{
					if (Text->HasAllPropertyFlags(CPF_ConstParm | CPF_ReferenceParm))
					{
						++Texts;
						TestTrue(FString::Printf(TEXT("%s of %s can be typed"), *Text->GetName(), *Function->GetName()), Typed.Contains(Text->GetName()));
					}
				}
			}
		}
		TestTrue(TEXT("There are such texts"), Texts > 0);
	});

	It("keep the usual player tags in a Blueprint that adds its own", [this]()
	{
		// The editor puts the parent's call into a new override only for a function Blueprints can call, and it only runs with exec pins.
		const UFunction* AddPlayerTags = UModularHintComponent::StaticClass()->FindFunctionByName(TEXT("AddPlayerTags"));
		if (TestNotNull(TEXT("Add Player Tags"), AddPlayerTags))
		{
			TestTrue(TEXT("Blueprints can call it"), AddPlayerTags->HasAnyFunctionFlags(FUNC_BlueprintCallable));
			TestFalse(TEXT("It's pure"), AddPlayerTags->HasAnyFunctionFlags(FUNC_BlueprintPure));
		}
	});
}

#endif
