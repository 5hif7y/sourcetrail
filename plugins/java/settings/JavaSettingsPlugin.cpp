#include "JavaSettingsPlugin.h"

#include <memory>
#include <vector>

#include "ApplicationSettings.h"
#include "ApplicationSettingsPrefiller.h"
#include "MessageStatus.h"
#include "SourceGroupTypeRegistry.h"
#include "language_packages.h"
#include "logging.h"
#include "utilityJavaPathDetection.h"

#include "SourceGroupSettingsJavaEmpty.h"
#include "SourceGroupSettingsJavaGradle.h"
#include "SourceGroupSettingsJavaMaven.h"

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

#if BUILD_JAVA_LANGUAGE_PACKAGE
bool prefillJavaRuntimePath(ApplicationSettings* settings)
{
	if (settings->getHasPrefilledJavaPath() && !settings->getJavaPath().empty())
	{
		return false;
	}

	LOG_INFO("Prefilling Java path");

	std::shared_ptr<CombinedPathDetector> javaPathDetector = utility::getJavaRuntimePathDetector();
	std::vector<FilePath> paths = javaPathDetector->getPaths();
	if (!paths.empty())
	{
		MessageStatus("Ran Java runtime path detection, found: " + paths.front().str()).dispatch();

		settings->setJavaPath(paths.front());
	}
	else
	{
		MessageStatus("Ran Java runtime path detection, no path found.").dispatch();
	}

	settings->setHasPrefilledJavaPath(true);
	return true;
}

bool prefillMavenExecutablePath(ApplicationSettings* settings)
{
	if (settings->getHasPrefilledMavenPath() && !settings->getMavenPath().empty())
	{
		return false;
	}

	LOG_INFO("Prefilling Maven path");
	std::shared_ptr<CombinedPathDetector> mavenPathDetector =
		utility::getMavenExecutablePathDetector();
	std::vector<FilePath> paths = mavenPathDetector->getPaths();
	if (!paths.empty())
	{
		MessageStatus("Ran Maven executable path detection, found: " + paths.front().str()).dispatch();

		settings->setMavenPath(paths.front());
	}
	else
	{
		MessageStatus("Ran Maven executable path detection, no path found.").dispatch();
	}

	settings->setHasPrefilledMavenPath(true);
	return true;
}

bool prefillJreSystemLibraryPaths(ApplicationSettings* settings)
{
	if (settings->getHasPrefilledJreSystemLibraryPaths())	 // allow empty
	{
		return false;
	}

	LOG_INFO("Prefilling JRE system library path");
	std::shared_ptr<CombinedPathDetector> jreSystemLibraryPathsDetector =
		utility::getJreSystemLibraryPathsDetector();
	std::vector<FilePath> paths = jreSystemLibraryPathsDetector->getPaths();
	if (!paths.empty())
	{
		MessageStatus("Ran JRE system library path detection, found: " + paths.front().str())
			.dispatch();

		settings->setJreSystemLibraryPaths(paths);
	}
	else
	{
		MessageStatus("Ran JRE system library path detection, no path found.").dispatch();
	}

	settings->setHasPrefilledJreSystemLibraryPaths(true);
	return true;
}

#endif	 // BUILD_JAVA_LANGUAGE_PACKAGE
}	 // namespace

namespace st::plugin
{
std::function<void()> registerJavaSettings()
{
	std::vector<std::function<void()>> undo;
	// Without the Java language package the Java source groups stay unloadable,
	// as before the split: there is no indexer to run them.
#if BUILD_JAVA_LANGUAGE_PACKAGE
	undo.push_back(replace(SourceGroupType::JAVA_EMPTY, factoryOf<SourceGroupSettingsJavaEmpty>()));
	undo.push_back(replace(SourceGroupType::JAVA_MAVEN, factoryOf<SourceGroupSettingsJavaMaven>()));
	undo.push_back(replace(SourceGroupType::JAVA_GRADLE, factoryOf<SourceGroupSettingsJavaGradle>()));
	undo.push_back(ApplicationSettingsPrefiller::addPrefiller("java.java-path", &prefillJavaRuntimePath));
	undo.push_back(ApplicationSettingsPrefiller::addPrefiller("java.maven-path", &prefillMavenExecutablePath));
	undo.push_back(ApplicationSettingsPrefiller::addPrefiller("java.jre-system-library-paths", &prefillJreSystemLibraryPaths));
#endif
	return [undo]() {
		for (auto it = undo.rbegin(); it != undo.rend(); ++it)
		{
			(*it)();
		}
	};
}

PluginManifest makeJavaSettingsPluginManifest()
{
	PluginManifest manifest;
	manifest.id = "java-settings";
	manifest.version = "1.0.0";
	manifest.name = "Java source group settings";
	manifest.enabled = true;
	manifest.unloadable = true;
	manifest.apply = [](Context& ctx) {
		ctx.effect([]() { return registerJavaSettings(); });
	};
	return manifest;
}
}	 // namespace st::plugin
