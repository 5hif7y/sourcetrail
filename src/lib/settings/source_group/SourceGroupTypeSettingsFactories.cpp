#include "SourceGroupTypeRegistry.h"

#include "language_packages.h"

#include "SourceGroupSettingsCEmpty.h"
#include "SourceGroupSettingsCppEmpty.h"
#include "SourceGroupSettingsCustomCommand.h"
#include "SourceGroupSettingsCxxCdb.h"
#include "SourceGroupSettingsCxxCodeblocks.h"
#include "SourceGroupSettingsOdinEmpty.h"
#include "SourceGroupSettingsPythonEmpty.h"
#include "SourceGroupSettingsScip.h"

#if BUILD_JAVA_LANGUAGE_PACKAGE
#	include "SourceGroupSettingsJavaEmpty.h"
#	include "SourceGroupSettingsJavaGradle.h"
#	include "SourceGroupSettingsJavaMaven.h"
#endif

namespace st::source_group
{
namespace
{
template <class Settings>
SettingsFactory factoryOf()
{
	return [](const std::string& id, const ProjectSettings* projectSettings) {
		return std::make_shared<Settings>(id, projectSettings);
	};
}
}	 // namespace

SettingsFactory builtinSettingsFactory(SourceGroupType type)
{
	switch (type)
	{
	case SourceGroupType::C_EMPTY:
		return factoryOf<SourceGroupSettingsCEmpty>();
	case SourceGroupType::CXX_EMPTY:
		return factoryOf<SourceGroupSettingsCppEmpty>();
	case SourceGroupType::CXX_CDB:
		return factoryOf<SourceGroupSettingsCxxCdb>();
	case SourceGroupType::CXX_CODEBLOCKS:
		return factoryOf<SourceGroupSettingsCxxCodeblocks>();
#if BUILD_JAVA_LANGUAGE_PACKAGE
	case SourceGroupType::JAVA_EMPTY:
		return factoryOf<SourceGroupSettingsJavaEmpty>();
	case SourceGroupType::JAVA_MAVEN:
		return factoryOf<SourceGroupSettingsJavaMaven>();
	case SourceGroupType::JAVA_GRADLE:
		return factoryOf<SourceGroupSettingsJavaGradle>();
#endif
	case SourceGroupType::PYTHON_EMPTY:
		return factoryOf<SourceGroupSettingsPythonEmpty>();
	case SourceGroupType::ODIN_EMPTY:
		return factoryOf<SourceGroupSettingsOdinEmpty>();
	case SourceGroupType::RUST_SCIP:
	case SourceGroupType::CSHARP_SCIP:
		return [type](const std::string& id, const ProjectSettings* projectSettings) {
			return std::make_shared<SourceGroupSettingsScip>(type, id, projectSettings);
		};
	case SourceGroupType::CUSTOM_COMMAND:
		return factoryOf<SourceGroupSettingsCustomCommand>();
	default:
		return {};
	}
}
}	 // namespace st::source_group
