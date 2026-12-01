#include "Modules/ModuleManager.h"
#include "TerrainMaterialToolset.h"
#include "ToolsetRegistry/UToolsetRegistry.h"

/** Registers the terrain material toolset with the engine's toolset registry. */
class FTerrainForgeMaterialToolsetModule : public IModuleInterface
{
public:
	virtual void StartupModule() override
	{
		if (UToolsetRegistry::IsAvailable())
		{
			UToolsetRegistry::RegisterToolsetClass(UTerrainMaterialToolset::StaticClass());
		}
	}

	virtual void ShutdownModule() override
	{
		if (UObjectInitialized() && UToolsetRegistry::IsAvailable())
		{
			UToolsetRegistry::UnregisterToolsetClass(UTerrainMaterialToolset::StaticClass());
		}
	}
};

IMPLEMENT_MODULE(FTerrainForgeMaterialToolsetModule, TerrainForgeMaterialToolset)
