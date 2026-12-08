#include "PluginHost.h"

namespace st
{
namespace plugin
{
// Out of line, in the core: an inline function with a static inside gives every
// module (executable, core DLL, plugin) its own copy on Windows.

PluginProfileRegistry& PluginProfileRegistry::instance()
{
	// Leaked on purpose: plugin manifests may be loaded during static
	// initialization and unloaded after static destruction.
	static PluginProfileRegistry* registry = new PluginProfileRegistry();
	return *registry;
}

PluginHost& globalHost()
{
	// Leaked on purpose: effects and libraries must outlive static destruction
	// of the registries they register into.
	static PluginHost* host = new PluginHost();
	return *host;
}
}	 // namespace plugin
}	 // namespace st
