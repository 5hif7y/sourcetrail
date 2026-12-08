#include "ScipPlugin.h"

#include <memory>

#include "Bootstrap.h"
#include "SourceGroupFactoryModuleScip.h"
#include "SourceGroupSettingsScip.h"
#include "SourceGroupTypeRegistry.h"

namespace st::plugin
{
namespace
{
// Brings the settings factory of one SCIP source group type to the registry
// and gives the previous one back when the plugin unloads.
void provideSettingsFactory(Context& ctx, SourceGroupType type)
{
	ctx.effect([type]() {
		using st::source_group::SourceGroupTypeRegistry;
		st::source_group::SettingsFactory previous =
			SourceGroupTypeRegistry::instance().replaceSettingsFactory(
				type, [type](const std::string& id, const ProjectSettings* projectSettings) {
					return std::make_shared<SourceGroupSettingsScip>(type, id, projectSettings);
				});
		return [type, previous]() {
			SourceGroupTypeRegistry::instance().replaceSettingsFactory(type, previous);
		};
	});
}
}	 // namespace

PluginManifest makeScipPluginManifest()
{
	PluginManifest manifest = makeSourceGroupModuleManifest(
		"scip", "Rust and C# (SCIP)", true, []() {
			return std::make_shared<SourceGroupFactoryModuleScip>();
		});

	const auto addModule = manifest.apply;
	manifest.apply = [addModule](Context& ctx) {
		addModule(ctx);
		provideSettingsFactory(ctx, SourceGroupType::RUST_SCIP);
		provideSettingsFactory(ctx, SourceGroupType::CSHARP_SCIP);
	};
	return manifest;
}
}	 // namespace st::plugin
