#include "SourceGroupTypeRegistry.h"

#include <utility>

namespace st::source_group
{
namespace
{
SourceGroupTypeDescriptor descriptor(
	SourceGroupType type,
	std::string id,
	std::string name,
	std::string setupName,
	LanguageType language,
	bool delegatesToCli)
{
	SourceGroupTypeDescriptor result;
	result.type = type;
	result.id = std::move(id);
	result.name = std::move(name);
	result.setupName = std::move(setupName);
	result.language = language;
	result.delegatesToCli = delegatesToCli;
	result.createSettings = builtinSettingsFactory(type);
	return result;
}
}	 // namespace

void registerBuiltinSourceGroupTypes(SourceGroupTypeRegistry& registry)
{
	using T = SourceGroupType;
	using L = LanguageType;

	registry.registerType(descriptor(
		T::C_EMPTY, "c_empty", "C Source Group", "Empty C Source Group", L::C, true));
	registry.registerType(descriptor(
		T::CXX_EMPTY, "cxx_empty", "C++ Source Group", "Empty C++ Source Group", L::CXX, true));
	registry.registerType(descriptor(
		T::CXX_CDB, "cxx_cdb", "C/C++ from Compilation Database",
		"C/C++ from Compilation Database", L::CXX, true));
	registry.registerType(descriptor(
		T::CXX_CODEBLOCKS, "cxx_codeblocks", "C/C++ from Code::Blocks", "C/C++ from Code::Blocks",
		L::CXX, true));
	// Visual Studio solutions are imported into a compilation database by the
	// wizard; a project file never stores this type, so it has no settings
	// factory and loads as unloadable, as before.
	registry.registerType(descriptor(
		T::CXX_VS, "cxx_vs", "C/C++ from Visual Studio", "C/C++ from Visual Studio", L::CXX, true));

	// Java keeps its names when the Java package is not built, so that its
	// source groups are recognized and shown as unloadable.
	registry.registerType(descriptor(
		T::JAVA_EMPTY, "java_empty", "Java Source Group", "Empty Java Source Group", L::JAVA, true));
	registry.registerType(descriptor(
		T::JAVA_MAVEN, "java_maven", "Java Source Group from Maven",
		"Java Source Group from Maven", L::JAVA, true));
	registry.registerType(descriptor(
		T::JAVA_GRADLE, "java_gradle", "Java Source Group from Gradle",
		"Java Source Group from Gradle", L::JAVA, true));

	registry.registerType(descriptor(
		T::PYTHON_EMPTY, "python_empty", "Python Source Group", "Empty Python Source Group",
		L::PYTHON, false));
	registry.registerType(descriptor(
		T::ODIN_EMPTY, "odin_empty", "Odin Source Group", "Empty Odin Source Group", L::ODIN,
		false));
	registry.registerType(descriptor(
		T::RUST_SCIP, "rust_scip", "Rust Source Group", "Rust Source Group (rust-analyzer)",
		L::RUST, false));
	registry.registerType(descriptor(
		T::CSHARP_SCIP, "csharp_scip", "C# Source Group", "C# Source Group (scip-dotnet)",
		L::CSHARP, false));

	registry.registerType(descriptor(
		T::CUSTOM_COMMAND, "custom_command", "Custom Command Source Group",
		"Custom Command Source Group", L::CUSTOM, false));
}
}	 // namespace st::source_group
