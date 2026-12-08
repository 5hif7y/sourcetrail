#include "BuiltinPlugins.h"

#include "CxxSettingsPlugin.h"
#include "JavaSettingsPlugin.h"
#include "OdinPlugin.h"
#include "PythonPlugin.h"
#include "ScipPlugin.h"

namespace st::plugin
{
std::vector<PluginManifest> builtinPluginManifests()
{
	return {
		makeCxxSettingsPluginManifest(),
		makeJavaSettingsPluginManifest(),
		makePythonPluginManifest(),
		makeOdinPluginManifest(),
		makeScipPluginManifest(),
	};
}
}	 // namespace st::plugin
