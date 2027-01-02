#include "ModularUICompile.h"

#if WITH_EDITOR

#include "Blueprint/UserWidget.h"
#include "Blueprint/WidgetBlueprintGeneratedClass.h"
#include "Blueprint/WidgetTree.h"
#include "CommonButtonBase.h"
#include "Editor/WidgetCompilerLog.h"
#include "Engine/ComponentDelegateBinding.h"

#define LOCTEXT_NAMESPACE "ModularUICompile"

FText ModularUI::GetNameInMessage(const UWidget& Widget)
{
	return Widget.HasAnyFlags(RF_ClassDefaultObject) ? LOCTEXT("ThisWidget", "This widget") : FText::FromString(Widget.GetName());
}

void ModularUI::ReportMissing(const UUserWidget& Widget, const UClass* PluginClass, const FText& Message, IWidgetCompilerLog& CompileLog)
{
	UClass* Class = Widget.GetClass();
	if (GetParentNativeClass(Class) == PluginClass && !Class->HasAnyClassFlags(CLASS_Abstract))
	{
		CompileLog.Warning(Message);
	}
	else
	{
		CompileLog.Note(Message);
	}
}

bool ModularUI::HasInDesigner(const UUserWidget& Widget, FName Name)
{
	const UWidgetBlueprintGeneratedClass* WidgetClass = Cast<UWidgetBlueprintGeneratedClass>(Widget.GetClass());
	const UWidgetBlueprintGeneratedClass* DesignedClass = WidgetClass ? WidgetClass->FindWidgetTreeOwningClass() : nullptr;
	const UWidgetTree* Designer = DesignedClass ? DesignedClass->GetWidgetTreeArchetype() : nullptr;
	return Designer && Designer->FindWidget(Name);
}

bool ModularUI::IsCalledInGraph(const UClass* Class, const UFunction* Function)
{
	for (; Class; Class = Class->GetSuperClass())
	{
		const UBlueprintGeneratedClass* Blueprint = Cast<UBlueprintGeneratedClass>(Class);
		if (Blueprint && Blueprint->CalledFunctions.Contains(Function))
		{
			return true;
		}
	}
	return false;
}

bool ModularUI::IsPressHeard(const UWidget& Widget, const UClass* Class)
{
	// Common UI's On Clicked of a button's own Blueprint, by its name in code, as only the button's class can use the function.
	if (Widget.GetClass()->IsFunctionImplementedInScript(TEXT("BP_OnClicked")))
	{
		return true;
	}

	const FObjectPropertyBase* Part = FindFProperty<FObjectPropertyBase>(Class, Widget.GetFName());
	if (Part && Part->GetOwnerClass()->HasAnyClassFlags(CLASS_Native) && Part->PropertyClass->IsChildOf<UCommonButtonBase>())
	{
		return true;
	}

	const UDynamicBlueprintBinding* Binding = UBlueprintGeneratedClass::GetDynamicBindingObject(Class, UComponentDelegateBinding::StaticClass());
	const UComponentDelegateBinding* Events = Cast<UComponentDelegateBinding>(Binding);
	return Events && Events->ComponentDelegateBindings.ContainsByPredicate([&Widget](const FBlueprintComponentDelegateBinding& Event)
	{
		return Event.ComponentPropertyName == Widget.GetFName();
	});
}

const UCommonButtonBase* ModularUI::FindUnheardButton(UWidget* Root, const UClass* Class)
{
	const UCommonButtonBase* Found = nullptr;
	UWidgetTree::ForWidgetAndChildren(Root, [&Found, Class](const UWidget* Widget)
	{
		const UCommonButtonBase* Button = Found ? nullptr : Cast<UCommonButtonBase>(Widget);
		if (Button && !IsPressHeard(*Button, Class))
		{
			Found = Button;
		}
	});
	return Found;
}

#undef LOCTEXT_NAMESPACE

#endif // WITH_EDITOR
