#ifndef ST_CXX_SETTINGS_PLUGIN_H
#define ST_CXX_SETTINGS_PLUGIN_H

#include <functional>

#include "PluginHost.h"

namespace st::plugin
{
// Registers the settings of the C/C++ source groups (their factories in the
// SourceGroupTypeRegistry) and, with the C/C++ language package, the
// prefillers of its application settings paths. Returns the function that
// undoes it. The plugin manifest below does this through an effect; programs
// without a Bootstrap (the unit tests) call it directly.
std::function<void()> registerCxxSettings();

// "cxx-settings": the part of the C/C++ plugin that every program needs to
// read and write projects, even where the indexer (cxx) is disabled, as in
// the embedded profile. The indexer is the cxx plugin (lib/).
PluginManifest makeCxxSettingsPluginManifest();
}	 // namespace st::plugin

#endif	  // ST_CXX_SETTINGS_PLUGIN_H
