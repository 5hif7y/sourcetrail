#include "LanguageRegistry.h"

#include <algorithm>
#include <utility>

namespace st::language
{
LanguageRegistry& LanguageRegistry::instance()
{
	static LanguageRegistry registry;
	return registry;
}

LanguageRegistry::LanguageRegistry()
{
	registerLanguage({"c", LanguageType::C, "C", {".c", ".h"}});
	registerLanguage(
		{"cxx",
		 LanguageType::CXX,
		 "C++",
		 {".cpp", ".cc", ".cxx", ".c++", ".h", ".hh", ".hpp", ".hxx", ".inl"}});
	registerLanguage({"java", LanguageType::JAVA, "Java", {".java"}});
	registerLanguage({"python", LanguageType::PYTHON, "Python", {".py"}});
	registerLanguage({"odin", LanguageType::ODIN, "Odin", {".odin"}});
	registerLanguage({"rust", LanguageType::RUST, "Rust", {".rs"}});
	registerLanguage({"csharp", LanguageType::CSHARP, "C#", {".cs"}});
	registerLanguage({"custom", LanguageType::CUSTOM, "Custom", {}});
}

void LanguageRegistry::registerLanguage(LanguageDescriptor descriptor)
{
	const auto it = std::find_if(
		m_languages.begin(), m_languages.end(), [&descriptor](const LanguageDescriptor& current) {
			return current.id == descriptor.id || current.type == descriptor.type;
		});

	if (it != m_languages.end())
	{
		*it = std::move(descriptor);
	}
	else
	{
		m_languages.push_back(std::move(descriptor));
	}
}

const LanguageDescriptor* LanguageRegistry::findById(const std::string& id) const
{
	const auto it = std::find_if(
		m_languages.begin(), m_languages.end(), [&id](const LanguageDescriptor& descriptor) {
			return descriptor.id == id;
		});
	return it != m_languages.end() ? &(*it) : nullptr;
}

const LanguageDescriptor* LanguageRegistry::findByType(LanguageType type) const
{
	const auto it = std::find_if(
		m_languages.begin(), m_languages.end(), [type](const LanguageDescriptor& descriptor) {
			return descriptor.type == type;
		});
	return it != m_languages.end() ? &(*it) : nullptr;
}

std::string LanguageRegistry::idForType(LanguageType type) const
{
	const LanguageDescriptor* descriptor = findByType(type);
	return descriptor ? descriptor->id : std::string();
}

LanguageType LanguageRegistry::typeForId(const std::string& id) const
{
	const LanguageDescriptor* descriptor = findById(id);
	return descriptor ? descriptor->type : LanguageType::UNKNOWN;
}

const std::vector<LanguageDescriptor>& LanguageRegistry::all() const
{
	return m_languages;
}

std::string languageId(LanguageType type)
{
	return LanguageRegistry::instance().idForType(type);
}

LanguageType languageTypeFromId(const std::string& id)
{
	return LanguageRegistry::instance().typeForId(id);
}
}	 // namespace st::language
