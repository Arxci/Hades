#include "ModularUI.h"

#include "CommonInputSettings.h"
#include "ICommonInputModule.h"
#include "Misc/CoreDelegates.h"
#include "Modules/ModuleManager.h"

DEFINE_LOG_CATEGORY(LogModularUI);

class FModularUIModule : public IModuleInterface
{
public:
	virtual void StartupModule() override
	{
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
