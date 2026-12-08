#ifndef SOURCE_GROUP_TYPE_REGISTRY_H
#define SOURCE_GROUP_TYPE_REGISTRY_H

#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

#include "LanguageType.h"
#include "SourceGroupType.h"

class ProjectSettings;
class SourceGroupSettings;

namespace st::source_group
{
using SettingsFactory = std::function<std::shared_ptr<SourceGroupSettings>(
	const std::string& id, const ProjectSettings* projectSettings)>;

// Everything the core knows about a source group type. It replaces the
// switches over SourceGroupType: the strings, the language, how to create its
// settings from a project file, and whether the desktop proxy may index it by
// running sourcetrail_cli.
struct SourceGroupTypeDescriptor
{
	SourceGroupType type = SourceGroupType::UNKNOWN;

	// Stable id for project files and plugins, e.g. "odin_empty".
	std::string id;
	// Name written to project files by older versions; still read.
	std::string name;
	// Name shown in the project wizard; still read from project files.
	std::string setupName;

	LanguageType language = LanguageType::UNKNOWN;

	// The proxy may index this type through sourcetrail_cli when no language
	// plugin takes it.
	bool delegatesToCli = false;

	// Empty: projects with this type load it as an unloadable source group.
	SettingsFactory createSettings;
};

class SourceGroupTypeRegistry
{
public:
	static SourceGroupTypeRegistry& instance();

	// Adds or replaces the descriptor of descriptor.type.
	void registerType(SourceGroupTypeDescriptor descriptor);
	void unregisterType(SourceGroupType type);

	// A language plugin brings the settings of its types: it sets the factory
	// of a registered type and gets the previous one back, to restore it when
	// it unloads. Returns an empty factory if the type is not registered.
	SettingsFactory replaceSettingsFactory(SourceGroupType type, SettingsFactory factory);

	// A SourceGroupType value outside the enum, for a type that a plugin adds.
	SourceGroupType allocateType();

	// Copies, so that a plugin unloading cannot invalidate them.
	std::vector<SourceGroupTypeDescriptor> all() const;
	bool find(SourceGroupType type, SourceGroupTypeDescriptor& descriptor) const;
	// Accepts the id, the name and the setup name.
	SourceGroupType typeForString(const std::string& value) const;

private:
	SourceGroupTypeRegistry();

	mutable std::mutex m_mutex;
	std::vector<SourceGroupTypeDescriptor> m_types;
	int m_nextDynamicType = 1000;
};

// The types that ship with the core (SourceGroupTypeBuiltins.cpp).
void registerBuiltinSourceGroupTypes(SourceGroupTypeRegistry& registry);

// How the core creates the settings of its built-in types
// (SourceGroupTypeSettingsFactories.cpp). Kept apart from the metadata so the
// standalone registry test does not need the settings classes.
SettingsFactory builtinSettingsFactory(SourceGroupType type);
}	 // namespace st::source_group

#endif	  // SOURCE_GROUP_TYPE_REGISTRY_H
