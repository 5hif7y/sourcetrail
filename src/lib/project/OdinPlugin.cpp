#include "OdinPlugin.h"

#include <memory>

#include "Bootstrap.h"
#include "SourceGroupFactoryModuleOdin.h"

namespace st::plugin
{
PluginManifest makeOdinPluginManifest()
{
	return makeSourceGroupModuleManifest("odin", "Odin language", true, []() {
		return std::make_shared<SourceGroupFactoryModuleOdin>();
	});
}
}	 // namespace st::plugin
