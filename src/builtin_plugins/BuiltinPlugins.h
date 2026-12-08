#ifndef ST_BUILTIN_PLUGINS_H
#define ST_BUILTIN_PLUGINS_H

#include <vector>

#include "PluginHost.h"

namespace st::plugin
{
// The manifests of the language plugins that this build links in, from their
// repositories under plugins/. Programs pass them to the Bootstrap
// (BootstrapOptions::builtinPlugins).
std::vector<PluginManifest> builtinPluginManifests();
}	 // namespace st::plugin

#endif	  // ST_BUILTIN_PLUGINS_H
