#include "SourceGroupTypeRegistry.h"

// The standalone test checks the registry and the type metadata; creating
// settings needs the whole core, which the unit tests of the main build cover.
namespace st::source_group
{
SettingsFactory builtinSettingsFactory(SourceGroupType /*type*/)
{
	return {};
}
}	 // namespace st::source_group
