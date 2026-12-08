#include "CxxSettingsPlugin.h"

#include <memory>
#include <vector>

#include "ApplicationSettings.h"
#include "ApplicationSettingsPrefiller.h"
#include "MessageStatus.h"
#include "SourceGroupTypeRegistry.h"
#include "language_packages.h"
#include "logging.h"
#include "utilityCxxPathDetection.h"

#include "SourceGroupSettingsCEmpty.h"
#include "SourceGroupSettingsCppEmpty.h"
#include "SourceGroupSettingsCxxCdb.h"
#include "SourceGroupSettingsCxxCodeblocks.h"

namespace
{
using st::source_group::SettingsFactory;
using st::source_group::SourceGroupTypeRegistry;

template <class Settings>
SettingsFactory factoryOf()
{
	return [](const std::string& id, const ProjectSettings* projectSettings) {
		return std::make_shared<Settings>(id, projectSettings);
	};
}

[[maybe_unused]] std::function<void()> replace(SourceGroupType type, SettingsFactory factory)
{
	SettingsFactory previous = SourceGroupTypeRegistry::instance().replaceSettingsFactory(type, std::move(factory));
	return [type, previous]() {
		SourceGroupTypeRegistry::instance().replaceSettingsFactory(type, previous);
	};
}

#if BUILD_CXX_LANGUAGE_PACKAGE
bool prefillCxxHeaderPaths(ApplicationSettings* settings)
{
	if (settings->getHasPrefilledHeaderSearchPaths())	 // allow empty
	{
		return false;
	}

	LOG_INFO("Prefilling header search paths");
	std::shared_ptr<CombinedPathDetector> cxxHeaderDetector = utility::getCxxHeaderPathDetector();
	std::vector<FilePath> paths = cxxHeaderDetector->getPaths();
	if (!paths.empty())
	{
		MessageStatus(
			"Ran C/C++ header path detection, found " + std::to_string(paths.size()) + " path" +
			(paths.size() == 1 ? "" : "s"))
			.dispatch();

		settings->setHeaderSearchPaths(paths);
	}

	settings->setHasPrefilledHeaderSearchPaths(true);
	return true;
}

bool prefillCxxFrameworkPaths(ApplicationSettings* settings)
{
	if (settings->getHasPrefilledFrameworkSearchPaths())	// allow empty
	{
		return false;
	}

	LOG_INFO("Prefilling framework search paths");
	std::shared_ptr<CombinedPathDetector> cxxFrameworkDetector =
		utility::getCxxFrameworkPathDetector();
	std::vector<FilePath> paths = cxxFrameworkDetector->getPaths();
	if (!paths.empty())
	{
		MessageStatus(
			"Ran C/C++ framework path detection, found " + std::to_string(paths.size()) +
			" path" + (paths.size() == 1 ? "" : "s"))
			.dispatch();

		settings->setFrameworkSearchPaths(paths);
	}

	settings->setHasPrefilledFrameworkSearchPaths(true);
	return true;
}

#endif	 // BUILD_CXX_LANGUAGE_PACKAGE
}	 // namespace

namespace st::plugin
{
std::function<void()> registerCxxSettings()
{
	std::vector<std::function<void()>> undo;
	undo.push_back(replace(SourceGroupType::C_EMPTY, factoryOf<SourceGroupSettingsCEmpty>()));
	undo.push_back(replace(SourceGroupType::CXX_EMPTY, factoryOf<SourceGroupSettingsCppEmpty>()));
	undo.push_back(replace(SourceGroupType::CXX_CDB, factoryOf<SourceGroupSettingsCxxCdb>()));
	undo.push_back(replace(SourceGroupType::CXX_CODEBLOCKS, factoryOf<SourceGroupSettingsCxxCodeblocks>()));
#if BUILD_CXX_LANGUAGE_PACKAGE
	undo.push_back(ApplicationSettingsPrefiller::addPrefiller("cxx.header-search-paths", &prefillCxxHeaderPaths));
	undo.push_back(ApplicationSettingsPrefiller::addPrefiller("cxx.framework-search-paths", &prefillCxxFrameworkPaths));
#endif
	return [undo]() {
		for (auto it = undo.rbegin(); it != undo.rend(); ++it)
		{
			(*it)();
		}
	};
}

PluginManifest makeCxxSettingsPluginManifest()
{
	PluginManifest manifest;
	manifest.id = "cxx-settings";
	manifest.version = "1.0.0";
	manifest.name = "C/C++ source group settings";
	manifest.enabled = true;
	manifest.unloadable = true;
	manifest.apply = [](Context& ctx) {
		ctx.effect([]() { return registerCxxSettings(); });
	};
	return manifest;
}
}	 // namespace st::plugin
