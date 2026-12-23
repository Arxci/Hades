#include "Modules/ModuleManager.h"

#include "ModularDamageTestTypes.h"
#include "ModularTargetTestTypes.h"
#include "ModularWeaponTestTypes.h"

/** The tests of this plugin, and the classes only they need. A module of its own, so a finished game has none of it. */
class FModularWeaponsTestSuiteModule : public IModuleInterface
{
public:
	//~ Begin IModuleInterface Interface
	virtual void StartupModule() override
	{
		ModularDamageTestTags::AddTags();
		ModularWeaponTestTags::AddTags();
		ModularTargetTestTags::AddTags();
	}
	//~ End IModuleInterface Interface
};

IMPLEMENT_MODULE(FModularWeaponsTestSuiteModule, ModularWeaponsTestSuite)
