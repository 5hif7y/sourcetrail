#include "Bootstrap.h"

#include <utility>

#include "OdinPlugin.h"
#include "PluginManager.h"
#include "ScipPlugin.h"
#include "SourceGroupFactory.h"
#include "SourceGroupFactoryModuleCustom.h"
#include "SourceGroupFactoryModuleProxy.h"
#include "SourceGroupFactoryModulePython.h"

namespace st::plugin
{
PluginManifest makeSourceGroupModuleManifest(
	std::string id,
	std::string name,
	bool unloadable,
	std::function<std::shared_ptr<SourceGroupFactoryModule>()> createModule)
{
	PluginManifest manifest;
	manifest.id = std::move(id);
	manifest.version = "1.0.0";
	manifest.name = std::move(name);
	manifest.enabled = true;
	manifest.unloadable = unloadable;
	manifest.apply = [createModule = std::move(createModule)](Context& ctx) {
		ctx.effect([createModule]() {
			std::shared_ptr<SourceGroupFactoryModule> module = createModule();
			SourceGroupFactory::getInstance()->addModule(module);
			return [module]() {
				SourceGroupFactory::getInstance()->removeModule(module);
			};
		});
	};
	return manifest;
}

PluginManifest makeCustomCommandPluginManifest()
{
	return makeSourceGroupModuleManifest("custom-command", "Custom command", true, []() {
		return std::make_shared<SourceGroupFactoryModuleCustom>();
	});
}

PluginManifest makePythonPluginManifest()
{
	return makeSourceGroupModuleManifest("python", "Python language", true, []() {
		return std::make_shared<SourceGroupFactoryModulePython>();
	});
}

PluginManifest makeProxyPluginManifest()
{
	return makeSourceGroupModuleManifest(
		"cli-proxy", "C/C++ and Java through sourcetrail_cli", true, []() {
			return std::make_shared<SourceGroupFactoryModuleProxy>();
		});
}

void bootstrap(const BootstrapOptions& options)
{
	static bool started = false;
	if (started)
	{
		return;
	}
	started = true;

	PluginManager* pluginManager = PluginManager::getInstance();
	if (options.pluginDirectory.empty())
	{
		pluginManager->loadPluginsBesideModule();
	}
	else
	{
		pluginManager->loadPlugins(options.pluginDirectory);
	}

	if (options.registerStaticPlugins)
	{
		options.registerStaticPlugins();
	}

	if (options.host == BootstrapHost::Indexer)
	{
		return;
	}

	// Process lifetime: unloading at static destruction time would race the
	// SourceGroupFactory singleton. PluginHost::unload is covered by the
	// plugin host tests.
	PluginHost& host = globalHost();
	host.load(makeCustomCommandPluginManifest());
	host.load(makePythonPluginManifest());
	host.load(makeOdinPluginManifest());
	host.load(makeScipPluginManifest());

	// The proxy goes last: the factory asks its modules in order, so it only
	// takes the C/C++ and Java source groups that no language plugin took.
	if (options.host == BootstrapHost::Desktop || options.host == BootstrapHost::Api)
	{
		host.load(makeProxyPluginManifest());
	}
}
}	 // namespace st::plugin
