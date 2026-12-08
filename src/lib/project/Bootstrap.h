#ifndef ST_BOOTSTRAP_H
#define ST_BOOTSTRAP_H

#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "PluginHost.h"

class SourceGroupFactoryModule;

namespace st::plugin
{
// Which program is starting. It decides which built-in plugins are loaded:
//  - Indexer: the indexer process only needs the language plugins.
//  - Cli: adds the source group plugins, but not the proxy, because the proxy
//    indexes C/C++ and Java by running sourcetrail_cli, which would call itself.
//  - Desktop and Api: everything, with the proxy last as the fallback for the
//    C/C++ and Java source groups when their plugins are missing.
enum class BootstrapHost
{
	Indexer,
	Cli,
	Desktop,
	Api
};

struct BootstrapOptions
{
	BootstrapHost host = BootstrapHost::Cli;

	// Directory with the dynamic plugins. Empty: next to the core module, or
	// SOURCETRAIL_PLUGIN_DIR when it is set.
	std::string pluginDirectory;

	// Runs after the dynamic plugins and before the built-in ones, for the
	// plugins that a program links statically (the C/C++ plugin of the CLI).
	std::function<void()> registerStaticPlugins;

	// The plugins that the program links in (see src/builtin_plugins), loaded
	// after the built-in source group plugins and before the proxy.
	std::vector<PluginManifest> builtinPlugins;

	// A named profile (see definePluginProfiles) that blocks plugins by id.
	// Empty: every plugin loads. SOURCETRAIL_PROFILE overrides it, and
	// SOURCETRAIL_DISABLE_PLUGINS=id,id overrides both.
	std::string profile;
};

// The named profiles:
//  - desktop:  everything.
//  - embedded: the composition of the embedded build (no C/C++, Java or Qt UI
//              plugins), to try it with a desktop build.
//  - agent:    headless with every language: no Qt UI and no CLI proxy.
// A plugin that a program links statically (the C/C++ plugin of the embedded
// CLI) does not go through the host, so no profile blocks it.
void definePluginProfiles();

// The single start sequence of the CLI, the desktop app, the API and the
// indexer process. It selects the profile and loads every plugin once; calling
// it again does nothing.
void bootstrap(const BootstrapOptions& options);

// A plugin whose only effect is adding a source group factory module; the
// module is removed again when the plugin unloads.
PluginManifest makeSourceGroupModuleManifest(
	std::string id,
	std::string name,
	bool unloadable,
	std::function<std::shared_ptr<SourceGroupFactoryModule>()> createModule);

PluginManifest makeCustomCommandPluginManifest();
PluginManifest makeProxyPluginManifest();
}	 // namespace st::plugin

#endif	  // ST_BOOTSTRAP_H
