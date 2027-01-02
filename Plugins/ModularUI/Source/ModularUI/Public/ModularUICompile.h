#pragma once

#include "CoreMinimal.h"

#if WITH_EDITOR

class IWidgetCompilerLog;
class UCommonButtonBase;
class UUserWidget;
class UWidget;

/** For what widgets say as a Blueprint compiles, in their Validate Compiled Defaults and Validate Compiled Widget Tree. */
namespace ModularUI
{
	/** What a message calls Widget: This widget, as its own Blueprint compiles, or its name in the designer of the one it's placed in. */
	MODULARUI_API FText GetNameInMessage(const UWidget& Widget);

	/**
	 * Says that Widget lacks something it can't do its work without. A Blueprint made straight from Plugin Class gets a warning. One that's only
	 * a base for others, or made from a game's own C++ class, which may do the work some other way, gets a note.
	 */
	MODULARUI_API void ReportMissing(const UUserWidget& Widget, const UClass* PluginClass, const FText& Message, IWidgetCompilerLog& CompileLog);

	/** Whether Widget's Blueprint has a widget of that name in its designer, for a widget that has none of its own, such as a placed one. */
	MODULARUI_API bool HasInDesigner(const UUserWidget& Widget, FName Name);

	/** Whether a graph of Class, or of a Blueprint it's made from, calls Function. Known once the class has compiled, as it isn't saved. */
	MODULARUI_API bool IsCalledInGraph(const UClass* Class, const UFunction* Function);

	/**
	 * Whether a press of Widget, such as a button, does anything where it's placed, in the designer of Class: a graph of Class has one of its
	 * events, such as On Clicked, or a C++ class above it has it as a button of its own, or the button's own Blueprint has an On Clicked.
	 */
	MODULARUI_API bool IsPressHeard(const UWidget& Widget, const UClass* Class);

	/** The first button in Root, a part of Class's designer, that does nothing as it's pressed, such as one whose name is misspelled. */
	MODULARUI_API const UCommonButtonBase* FindUnheardButton(UWidget* Root, const UClass* Class);
}

#endif // WITH_EDITOR
