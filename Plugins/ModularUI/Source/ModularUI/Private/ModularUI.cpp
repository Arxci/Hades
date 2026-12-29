#include "ModularUI.h"

#include "CommonInputSettings.h"
#include "ICommonInputModule.h"
#include "Misc/CoreDelegates.h"
#include "Modules/ModuleManager.h"
#include "UObject/CoreRedirects.h"

DEFINE_LOG_CATEGORY(LogModularUI);

class FModularUIModule : public IModuleInterface
{
public:
	virtual void StartupModule() override
	{
		// Renamed properties, functions, structs and enums, so saved assets, saved values and Blueprint nodes load under their new names. A
		// property is ECoreRedirectFlags::Type_Property, from "/Script/ModularUI.Class.OldName" to "NewName"; a function Type_Function the same
		// way; a struct member Type_Property, from "/Script/ModularUI.StructNameWithoutF.OldName". Config properties keep their C++ names
		// instead, as saved config isn't redirected. Removed settings stay as _DEPRECATED properties, which load under their old names.
		TArray<FCoreRedirect> Redirects;

		if (!Redirects.IsEmpty())
		{
			FCoreRedirects::AddRedirectList(Redirects, TEXT("ModularUI"));
		}

#if WITH_EDITOR
		// Compiling a menu looks for the project's Accept action, and Common Input only loads its data by itself once a game is played.
		FCoreDelegates::OnPostEngineInit.AddLambda([]()
		{
			if (GIsEditor && !IsRunningCommandlet())
			{
				ICommonInputModule::GetSettings().LoadData();
			}
		});
#endif
	}
};

IMPLEMENT_MODULE(FModularUIModule, ModularUI)
