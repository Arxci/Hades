#include "Modules/ModuleManager.h"

#include "HudTestTypes.h"

/** The tests of this plugin's widgets, and the classes only they need. A module of its own, so a finished game has none of it. */
class FModularWeaponsUITestSuiteModule : public IModuleInterface
{
public:
	//~ Begin IModuleInterface Interface
	virtual void StartupModule() override
	{
		HudTestTags::AddTags();
	}
	//~ End IModuleInterface Interface
};

IMPLEMENT_MODULE(FModularWeaponsUITestSuiteModule, ModularWeaponsUITestSuite)
