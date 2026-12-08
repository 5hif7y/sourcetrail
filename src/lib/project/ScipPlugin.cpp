#include "ScipPlugin.h"

#include <memory>

#include "Bootstrap.h"
#include "SourceGroupFactoryModuleScip.h"

namespace st::plugin
{
PluginManifest makeScipPluginManifest()
{
	return makeSourceGroupModuleManifest("scip", "Rust and C# (SCIP)", true, []() {
		return std::make_shared<SourceGroupFactoryModuleScip>();
	});
}
}	 // namespace st::plugin
