#ifndef ST_ODIN_PLUGIN_H
#define ST_ODIN_PLUGIN_H

#include "PluginHost.h"

namespace st::plugin
{
// The Odin language plugin: the source group factory module and the settings of
// Odin source groups, both registered through reversible effects. The program
// passes it to the Bootstrap (src/builtin_plugins).
PluginManifest makeOdinPluginManifest();
}	 // namespace st::plugin

#endif	  // ST_ODIN_PLUGIN_H
