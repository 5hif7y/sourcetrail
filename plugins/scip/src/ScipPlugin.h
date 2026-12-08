#ifndef ST_SCIP_PLUGIN_H
#define ST_SCIP_PLUGIN_H

#include "PluginHost.h"

namespace st::plugin
{
// Rust and C# through SCIP indexers (rust-analyzer, scip-dotnet) and
// scip2sourcetrail (converter/): the source group factory module and the
// settings of the Rust and C# source groups, as reversible effects. The program
// passes it to the Bootstrap (src/builtin_plugins).
PluginManifest makeScipPluginManifest();
}	 // namespace st::plugin

#endif	  // ST_SCIP_PLUGIN_H
