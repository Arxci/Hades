#pragma once

#include "CoreMinimal.h"

// For tests of what the editor shows and says about widgets, in this plugin and in whatever is built on it.
#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Algo/AllOf.h"
#include "Algo/AnyOf.h"
#include "Blueprint/UserWidget.h"
#include "Blueprint/WidgetBlueprintGeneratedClass.h"
#include "Blueprint/WidgetTree.h"
#include "Components/PanelWidget.h"
#include "Components/VerticalBox.h"
#include "Editor/WidgetCompilerLog.h"
#include "Engine/ComponentDelegateBinding.h"
#include "Misc/AutomationTest.h"
#include "UObject/StrongObjectPtr.h"
#include "UObject/UObjectIterator.h"
#include "UObject/UnrealType.h"

/** Keeps what widgets say as the Blueprint of a class is compiled. */
class FModularUITestCompilerLog : public IWidgetCompilerLog
{
public:
	explicit FModularUITestCompilerLog(TSubclassOf<UUserWidget> InContextClass = UUserWidget::StaticClass()) : ContextClass(InContextClass) {}
	virtual ~FModularUITestCompilerLog() = default;

	virtual TSubclassOf<UUserWidget> GetContextClass() const override { return ContextClass; }

	/** Every message. */
	TArray<FString> Said;

	/** Those of them that are warnings. */
	TArray<FString> Warned;

protected:
	virtual void InternalLogMessage(TSharedRef<FTokenizedMessage>& Message) override
	{
		Said.Add(Message->ToText().ToString());
		if (Message->GetSeverity() == EMessageSeverity::Warning)
		{
			Warned.Add(Said.Last());
		}
	}

private:
	TSubclassOf<UUserWidget> ContextClass;
};


/** A Widget Blueprint as the editor has it: its parent class, its Class Defaults, what's in its designer, and what its graphs call. */
class FModularUITestBlueprint
{
public:
	enum class ESays : uint8 { Nothing, Note, Warning };

	/** Settings by their name in code, each as the editor copies it, such as "True", "Menu", or a class's path. */
	using FSettings = TArray<TPair<const TCHAR*, FString>>;

	explicit FModularUITestBlueprint(UClass* InParent, const FSettings& InDefaults = {}, EClassFlags InFlags = CLASS_None)
		: Parent(InParent), Defaults(InDefaults), Flags(InFlags), Designer(NewObject<UWidgetTree>())
	{
		Designer->RootWidget = NewObject<UVerticalBox>(Designer.Get());
	}

	/** Puts a widget into the designer, in the panel named Into, which is there already, or beside everything else. */
	FModularUITestBlueprint& Place(UClass* Class, FName Name, const FSettings& Settings = {}, FName Into = NAME_None)
	{
		// Many of the classes are only there for a Blueprint to be made of them, so they're abstract.
		FScopedAllowAbstractClassAllocation AllowAbstract;
		UWidget* Widget = NewObject<UWidget>(Designer.Get(), Class, Name);
		Set(*Widget, Settings);
		UWidget* Panel = Into.IsNone() ? Designer->RootWidget.Get() : Designer->FindWidget(Into);
		CastChecked<UPanelWidget>(Panel)->AddChild(Widget);
		return *this;
	}

	/** Ticks Is Variable on a widget in the designer. */
	FModularUITestBlueprint& MakeVariable(FName Name)
	{
		Variables.Add(Name);
		return *this;
	}

	/** Has a graph of it call a function of Class. */
	FModularUITestBlueprint& Call(const UClass* Class, FName Function)
	{
		Called.Add(Class->FindFunctionByName(Function));
		return *this;
	}

	/** Has a graph of it hear an event of a widget in the designer, such as On Clicked of a button. */
	FModularUITestBlueprint& Hear(FName Name)
	{
		Heard.Add(Name);
		return *this;
	}

	/** Has a graph of it use an event of its own, by its name in code. */
	FModularUITestBlueprint& Use(FName Event)
	{
		Used.Add(Event);
		return *this;
	}

	/** Compiles it, and checks how it says something with these words in it. */
	void TestSays(FAutomationTestBase& Test, const FString& What, const TCHAR* Words, ESays Expected) const
	{
		const TStrongObjectPtr<UWidgetBlueprintGeneratedClass> Class(MakeClass());
		FModularUITestCompilerLog Log(Class.Get());
		Class->GetDefaultObject<UUserWidget>()->ValidateBlueprint(*Designer, Log);

		const auto HasWords = [Words](const FString& Message) { return Message.Contains(Words); };
		const ESays Says = Log.Warned.ContainsByPredicate(HasWords) ? ESays::Warning : Log.Said.ContainsByPredicate(HasWords) ? ESays::Note : ESays::Nothing;
		const TCHAR* Names[] = { TEXT("nothing"), TEXT("a note"), TEXT("a warning") };
		Test.TestEqual(FString::Printf(TEXT("%s, how it says \"%s\", of everything it says: %s"), *What, Words, *FString::Join(Log.Said, TEXT(" "))),
			FString(Names[static_cast<int32>(Says)]), FString(Names[static_cast<int32>(Expected)]));
	}

	/** The class that compiling it makes, such as to place it in another one. */
	UWidgetBlueprintGeneratedClass* MakeClass() const
	{
		UWidgetBlueprintGeneratedClass* Class = NewObject<UWidgetBlueprintGeneratedClass>();
		Class->SetSuperStruct(Parent);
		Class->ClassFlags |= (Parent->ClassFlags & CLASS_Inherit) | CLASS_CompiledFromBlueprint | Flags;
		Class->ClassCastFlags |= Parent->ClassCastFlags;
		for (const FName Name : Variables)
		{
			FObjectProperty* Variable = new FObjectProperty(Class, Name, RF_Public);
			Variable->SetPropertyClass(Designer->FindWidget(Name)->GetClass());
			Class->AddCppProperty(Variable);
		}
		Class->Bind();
		Class->StaticLink(/*bRelinkExistingProperties*/ true);
		Class->SetWidgetTreeArchetype(Designer.Get());
		Class->CalledFunctions.Append(Called);
		for (const FName Event : Used)
		{
			Class->AddFunctionToFunctionMap(NewObject<UFunction>(Class, Event), Event);
		}
		UComponentDelegateBinding* Events = NewObject<UComponentDelegateBinding>(Class);
		for (const FName Name : Heard)
		{
			Events->ComponentDelegateBindings.AddDefaulted_GetRef().ComponentPropertyName = Name;
		}
		Class->DynamicBindingObjects.Add(Events);
		Set(*Class->GetDefaultObject(), Defaults);
		Class->UpdateCustomPropertyListForPostConstruction();
		return Class;
	}

private:
	static void Set(UObject& Object, const FSettings& Settings)
	{
		for (const TPair<const TCHAR*, FString>& Setting : Settings)
		{
			const FProperty* Property = FindFProperty<FProperty>(Object.GetClass(), Setting.Key);
			verifyf(Property && Property->ImportText_InContainer(*Setting.Value, &Object, &Object, PPF_None), TEXT("%s has no %s that can be %s"), *Object.GetName(), Setting.Key, *Setting.Value);
		}
	}

	UClass* Parent;
	FSettings Defaults;
	EClassFlags Flags;
	TStrongObjectPtr<UWidgetTree> Designer;
	TArray<FName> Variables;
	TArray<UFunction*> Called;
	TArray<FName> Heard;
	TArray<FName> Used;
};


/** The groups of settings that List, such as PrioritizeCategories, has for a class. */
inline TArray<FString> GetModularUITestGroups(const UClass& Class, const TCHAR* List)
{
	TArray<FString> Groups;
	Class.GetMetaData(List).ParseIntoArrayWS(Groups);
	return Groups;
}


/** The groups a class's settings are in, as such a list names them: without spaces. Those of the classes above it too, unless Above leaves them out. */
inline TSet<FString> GetModularUITestGroupsOfSettings(const UClass& Class, EFieldIterationFlags Above)
{
	TSet<FString> Groups;
	for (TFieldIterator<FProperty> Setting(&Class, Above); Setting; ++Setting)
	{
		if (Setting->HasAnyPropertyFlags(CPF_Edit))
		{
			Groups.Add(Setting->GetMetaData(TEXT("Category")).Replace(TEXT(" "), TEXT("")));
		}
	}
	return Groups;
}


/**
 * The groups that classes of a module, such as /Script/ModularUI, put on top of their settings in the editor, or hide there, without a single setting
 * in them: misspelled, or renamed since. Each as "Class: Group". Hiding a group hides the groups in it, but putting one on top does nothing for them.
 */
inline TArray<FString> FindModularUITestGroupsWithoutSettings(const TCHAR* Module)
{
	TArray<FString> Found;
	for (TObjectIterator<UClass> Class; Class; ++Class)
	{
		if (Class->GetPackage()->GetName() != Module)
		{
			continue;
		}

		const TSet<FString> OfSettings = GetModularUITestGroupsOfSettings(**Class, EFieldIterationFlags::IncludeSuper);
		const auto FindIn = [&Found, &Class](const TCHAR* List, TFunctionRef<bool(const FString&)> HasSetting)
		{
			// What the classes above it list, such as Unreal's own, is theirs to answer for.
			const TArray<FString> ListedAbove = GetModularUITestGroups(*Class->GetSuperClass(), List);
			for (const FString& Group : GetModularUITestGroups(**Class, List))
			{
				if (!HasSetting(Group) && !ListedAbove.Contains(Group))
				{
					Found.Add(FString::Printf(TEXT("%s: %s"), *Class->GetName(), *Group));
				}
			}
		};
		FindIn(TEXT("PrioritizeCategories"), [&OfSettings](const FString& Group) { return OfSettings.Contains(Group); });
		FindIn(TEXT("HideCategories"), [&OfSettings](const FString& Group)
		{
			return Algo::AnyOf(OfSettings, [&Group](const FString& OfSetting) { return OfSetting == Group || OfSetting.StartsWith(Group + TEXT("|")); });
		});
	}
	return Found;
}


/**
 * The classes of a module whose own settings don't come first in the editor, before those of the classes they're made from: each of First, and each
 * that adds settings to a class which has a list of its own in PrioritizeCategories. Its list has to start with a group of its own, and to name every
 * group of the list above it again, as Unreal takes the nearest list alone.
 */
inline TArray<FString> FindModularUITestClassesUnderOthers(const TCHAR* Module, TConstArrayView<const UClass*> First)
{
	TArray<FString> Found;
	for (TObjectIterator<UClass> Class; Class; ++Class)
	{
		const bool bInModule = Class->GetPackage()->GetName() == Module && Class->IsChildOf<UWidget>();
		const TSet<FString> Own = bInModule ? GetModularUITestGroupsOfSettings(**Class, EFieldIterationFlags::None) : TSet<FString>();
		if (Own.IsEmpty())
		{
			continue;
		}

		const TArray<FString> Listed = GetModularUITestGroups(**Class, TEXT("PrioritizeCategories"));
		const TArray<FString> ListedAbove = GetModularUITestGroups(*Class->GetSuperClass(), TEXT("PrioritizeCategories"));
		const bool bStartsWithOwn = !Listed.IsEmpty() && Own.Contains(Listed[0]);
		const bool bNamesAbove = Algo::AllOf(ListedAbove, [&Listed](const FString& Group) { return Listed.Contains(Group); });
		if ((First.Contains(*Class) || !ListedAbove.IsEmpty()) && !(bStartsWithOwn && bNamesAbove))
		{
			Found.Add(Class->GetName());
		}
	}
	return Found;
}

#endif // WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR
