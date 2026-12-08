#include "SourceGroupTypeRegistry.h"

#include <algorithm>
#include <utility>

namespace st::source_group
{
SourceGroupTypeRegistry& SourceGroupTypeRegistry::instance()
{
	// Leaked on purpose: plugins may unregister their types after static
	// destruction has started.
	static SourceGroupTypeRegistry* registry = new SourceGroupTypeRegistry();
	return *registry;
}

SourceGroupTypeRegistry::SourceGroupTypeRegistry()
{
	registerBuiltinSourceGroupTypes(*this);
}

void SourceGroupTypeRegistry::registerType(SourceGroupTypeDescriptor descriptor)
{
	if (descriptor.type == SourceGroupType::UNKNOWN)
	{
		return;
	}

	std::lock_guard<std::mutex> lock(m_mutex);
	const auto it = std::find_if(
		m_types.begin(), m_types.end(), [&descriptor](const SourceGroupTypeDescriptor& current) {
			return current.type == descriptor.type;
		});
	if (it != m_types.end())
	{
		*it = std::move(descriptor);
	}
	else
	{
		m_types.push_back(std::move(descriptor));
	}
}

void SourceGroupTypeRegistry::unregisterType(SourceGroupType type)
{
	std::lock_guard<std::mutex> lock(m_mutex);
	m_types.erase(
		std::remove_if(
			m_types.begin(),
			m_types.end(),
			[type](const SourceGroupTypeDescriptor& current) { return current.type == type; }),
		m_types.end());
}

SettingsFactory SourceGroupTypeRegistry::replaceSettingsFactory(
	SourceGroupType type, SettingsFactory factory)
{
	std::lock_guard<std::mutex> lock(m_mutex);
	for (SourceGroupTypeDescriptor& current: m_types)
	{
		if (current.type == type)
		{
			SettingsFactory previous = std::move(current.createSettings);
			current.createSettings = std::move(factory);
			return previous;
		}
	}
	return {};
}

SourceGroupType SourceGroupTypeRegistry::allocateType()
{
	std::lock_guard<std::mutex> lock(m_mutex);
	return static_cast<SourceGroupType>(m_nextDynamicType++);
}

std::vector<SourceGroupTypeDescriptor> SourceGroupTypeRegistry::all() const
{
	std::lock_guard<std::mutex> lock(m_mutex);
	return m_types;
}

bool SourceGroupTypeRegistry::find(SourceGroupType type, SourceGroupTypeDescriptor& descriptor) const
{
	std::lock_guard<std::mutex> lock(m_mutex);
	for (const SourceGroupTypeDescriptor& current: m_types)
	{
		if (current.type == type)
		{
			descriptor = current;
			return true;
		}
	}
	return false;
}

SourceGroupType SourceGroupTypeRegistry::typeForString(const std::string& value) const
{
	if (value.empty())
	{
		return SourceGroupType::UNKNOWN;
	}

	std::lock_guard<std::mutex> lock(m_mutex);
	// Ids first: a display name of one type never shadows the id of another.
	for (const SourceGroupTypeDescriptor& current: m_types)
	{
		if (current.id == value)
		{
			return current.type;
		}
	}
	for (const SourceGroupTypeDescriptor& current: m_types)
	{
		if (current.name == value || current.setupName == value)
		{
			return current.type;
		}
	}
	return SourceGroupType::UNKNOWN;
}
}	 // namespace st::source_group
