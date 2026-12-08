#include "BuiltinPlugins.h"

#include "OdinPlugin.h"
#include "PythonPlugin.h"
#include "ScipPlugin.h"

namespace st::plugin
{
std::vector<PluginManifest> builtinPluginManifests()
{
	return {
		makePythonPluginManifest(),
		makeOdinPluginManifest(),
		makeScipPluginManifest(),
	};
}
}	 // namespace st::plugin
