#include "SourceGroupTypeRegistry.h"

#include "SourceGroupSettingsCustomCommand.h"

namespace st::source_group
{
// The core only creates the settings of custom command source groups. The
// language plugins replace the factories of their types when they load
// (replaceSettingsFactory): C/C++ in plugins/cxx, Java in plugins/java, Python,
// Odin and SCIP in theirs.
SettingsFactory builtinSettingsFactory(SourceGroupType type)
{
	if (type == SourceGroupType::CUSTOM_COMMAND)
	{
		return [](const std::string& id, const ProjectSettings* projectSettings) {
			return std::make_shared<SourceGroupSettingsCustomCommand>(id, projectSettings);
		};
	}
	return {};
}
}	 // namespace st::source_group
