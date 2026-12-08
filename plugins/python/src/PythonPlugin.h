#ifndef ST_PYTHON_PLUGIN_H
#define ST_PYTHON_PLUGIN_H

#include "PluginHost.h"

namespace st::plugin
{
// The Python language plugin: the source group factory module and the settings
// of Python source groups, both registered through reversible effects. The
// indexer itself is the SourcetrailPythonIndexer script (indexer/). The program
// passes the plugin to the Bootstrap (src/builtin_plugins).
PluginManifest makePythonPluginManifest();
}	 // namespace st::plugin

#endif	  // ST_PYTHON_PLUGIN_H
