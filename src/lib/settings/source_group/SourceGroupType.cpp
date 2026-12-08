#include "SourceGroupType.h"

#include "SourceGroupTypeRegistry.h"

using st::source_group::SourceGroupTypeDescriptor;
using st::source_group::SourceGroupTypeRegistry;

// The strings live in each type's descriptor (SourceGroupTypeBuiltins.cpp or
// the plugin that registers the type), not in switches here.

std::string sourceGroupTypeToString(SourceGroupType v)
{
	SourceGroupTypeDescriptor descriptor;
	return SourceGroupTypeRegistry::instance().find(v, descriptor) ? descriptor.name : "unknown";
}

std::string sourceGroupTypeToProjectSetupString(SourceGroupType v)
{
	SourceGroupTypeDescriptor descriptor;
	return SourceGroupTypeRegistry::instance().find(v, descriptor) ? descriptor.setupName
																	: "unknown";
}

std::string sourceGroupTypeToId(SourceGroupType v)
{
	SourceGroupTypeDescriptor descriptor;
	return SourceGroupTypeRegistry::instance().find(v, descriptor) ? descriptor.id : "unknown";
}

SourceGroupType sourceGroupTypeFromId(const std::string& v)
{
	for (const SourceGroupTypeDescriptor& descriptor: SourceGroupTypeRegistry::instance().all())
	{
		if (descriptor.id == v)
		{
			return descriptor.type;
		}
	}
	return SourceGroupType::UNKNOWN;
}

SourceGroupType stringToSourceGroupType(const std::string& v)
{
	return SourceGroupTypeRegistry::instance().typeForString(v);
}
