#include "PythonPlugin.h"

#include <memory>

#include "Bootstrap.h"
#include "SourceGroupFactoryModulePython.h"
#include "SourceGroupSettingsPythonEmpty.h"
#include "SourceGroupTypeRegistry.h"

namespace st::plugin
{
PluginManifest makePythonPluginManifest()
{
	PluginManifest manifest = makeSourceGroupModuleManifest("python", "Python language", true, []() {
		return std::make_shared<SourceGroupFactoryModulePython>();
	});

	const auto addModule = manifest.apply;
	manifest.apply = [addModule](Context& ctx) {
		addModule(ctx);
		ctx.effect([]() {
			using st::source_group::SourceGroupTypeRegistry;
			st::source_group::SettingsFactory previous =
				SourceGroupTypeRegistry::instance().replaceSettingsFactory(
					SourceGroupType::PYTHON_EMPTY,
					[](const std::string& id, const ProjectSettings* projectSettings) {
						return std::make_shared<SourceGroupSettingsPythonEmpty>(id, projectSettings);
					});
			return [previous]() {
				SourceGroupTypeRegistry::instance().replaceSettingsFactory(
					SourceGroupType::PYTHON_EMPTY, previous);
			};
		});
	};
	return manifest;
}
}	 // namespace st::plugin
