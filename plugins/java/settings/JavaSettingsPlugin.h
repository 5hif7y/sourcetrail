#ifndef ST_JAVA_SETTINGS_PLUGIN_H
#define ST_JAVA_SETTINGS_PLUGIN_H

#include <functional>

#include "PluginHost.h"

namespace st::plugin
{
// Registers the settings of the Java source groups (their factories in the
// SourceGroupTypeRegistry) and, with the Java language package, the
// prefillers of its application settings paths. Returns the function that
// undoes it. The plugin manifest below does this through an effect; programs
// without a Bootstrap (the unit tests) call it directly.
std::function<void()> registerJavaSettings();

// "java-settings": the part of the Java plugin that every program needs to
// read and write projects, even where the indexer (java) is disabled, as in
// the embedded profile. The indexer is the java plugin (lib/).
PluginManifest makeJavaSettingsPluginManifest();
}	 // namespace st::plugin

#endif	  // ST_JAVA_SETTINGS_PLUGIN_H
