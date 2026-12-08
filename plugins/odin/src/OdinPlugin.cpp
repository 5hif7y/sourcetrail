#include "OdinPlugin.h"

#include <memory>

#include "Bootstrap.h"
#include "SourceGroupFactoryModuleOdin.h"
#include "SourceGroupSettingsOdinEmpty.h"
#include "SourceGroupTypeRegistry.h"

namespace st::plugin
{
PluginManifest makeOdinPluginManifest()
{
	PluginManifest manifest = makeSourceGroupModuleManifest("odin", "Odin language", true, []() {
		return std::make_shared<SourceGroupFactoryModuleOdin>();
	});

	// Besides indexing them, the plugin is what reads and creates Odin source
	// groups: it brings the settings factory of their type to the registry.
	const auto addModule = manifest.apply;
	manifest.apply = [addModule](Context& ctx) {
		addModule(ctx);
		ctx.effect([]() {
			using st::source_group::SourceGroupTypeRegistry;
			st::source_group::SettingsFactory previous =
				SourceGroupTypeRegistry::instance().replaceSettingsFactory(
					SourceGroupType::ODIN_EMPTY,
					[](const std::string& id, const ProjectSettings* projectSettings) {
						return std::make_shared<SourceGroupSettingsOdinEmpty>(id, projectSettings);
					});
			return [previous]() {
				SourceGroupTypeRegistry::instance().replaceSettingsFactory(
					SourceGroupType::ODIN_EMPTY, previous);
			};
		});
	};
	return manifest;
}
}	 // namespace st::plugin
