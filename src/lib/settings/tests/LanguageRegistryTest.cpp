#include <iostream>
#include <string>

#include "LanguageRegistry.h"
#include "LanguageType.h"
#include "SourceGroupType.h"
#include "SourceGroupTypeRegistry.h"

namespace
{
int s_failures = 0;

void check(bool condition, const std::string& message)
{
	if (!condition)
	{
		std::cerr << "FAIL: " << message << '\n';
		++s_failures;
	}
}
}	 // namespace

int main()
{
	using namespace st::language;

	LanguageRegistry& registry = LanguageRegistry::instance();

	check(registry.all().size() >= 6, "all built-in languages are registered");

	const LanguageDescriptor* odin = registry.findByType(LanguageType::ODIN);
	check(odin != nullptr, "Odin descriptor exists");
	if (odin)
	{
		check(odin->id == "odin", "Odin id is stable");
		check(odin->displayName == "Odin", "Odin display name");
		check(
			odin->sourceExtensions.size() == 1 && odin->sourceExtensions[0] == ".odin",
			"Odin extension");
	}

	check(languageTypeToId(LanguageType::ODIN) == "odin", "languageTypeToId(Odin)");
	check(::languageTypeFromId("odin") == LanguageType::ODIN, "languageTypeFromId(odin)");
	check(languageTypeToString(LanguageType::CXX) == "C++", "legacy display name");
	check(languageTypeToString(LanguageType::UNKNOWN) == "unknown", "unknown language name");

	check(
		getLanguageTypeForSourceGroupType(SourceGroupType::ODIN_EMPTY) == LanguageType::ODIN,
		"source group type mapping comes from the registry");
	check(
		getLanguageTypeForSourceGroupType(SourceGroupType::PYTHON_EMPTY) == LanguageType::PYTHON,
		"Python source group mapping");

	check(sourceGroupTypeToId(SourceGroupType::ODIN_EMPTY) == "odin_empty", "Odin source group id");
	check(
		sourceGroupTypeFromId("odin_empty") == SourceGroupType::ODIN_EMPTY,
		"Odin source group id round-trip");
	check(
		stringToSourceGroupType("odin_empty") == SourceGroupType::ODIN_EMPTY,
		"stable id parses");
	check(
		stringToSourceGroupType("Empty Odin Source Group") == SourceGroupType::ODIN_EMPTY,
		"legacy project string still parses");
	check(
		stringToSourceGroupType("not a source group") == SourceGroupType::UNKNOWN,
		"unknown source group string");

	// Rust and C# through SCIP indexers.
	const LanguageDescriptor* rust = registry.findById("rust");
	check(rust && rust->type == LanguageType::RUST && rust->displayName == "Rust", "Rust descriptor");
	check(
		rust && rust->sourceExtensions.size() == 1 && rust->sourceExtensions[0] == ".rs",
		"Rust extension");
	const LanguageDescriptor* csharp = registry.findById("csharp");
	check(
		csharp && csharp->type == LanguageType::CSHARP && csharp->displayName == "C#",
		"C# descriptor");
	check(
		csharp && csharp->sourceExtensions.size() == 1 && csharp->sourceExtensions[0] == ".cs",
		"C# extension");
	check(
		getLanguageTypeForSourceGroupType(SourceGroupType::RUST_SCIP) == LanguageType::RUST,
		"Rust source group mapping");
	check(
		getLanguageTypeForSourceGroupType(SourceGroupType::CSHARP_SCIP) == LanguageType::CSHARP,
		"C# source group mapping");
	for (SourceGroupType type: {SourceGroupType::RUST_SCIP, SourceGroupType::CSHARP_SCIP})
	{
		check(
			stringToSourceGroupType(sourceGroupTypeToId(type)) == type,
			"SCIP source group id round-trip: " + sourceGroupTypeToId(type));
		check(
			stringToSourceGroupType(sourceGroupTypeToString(type)) == type,
			"SCIP source group name round-trip: " + sourceGroupTypeToString(type));
		check(
			stringToSourceGroupType(sourceGroupTypeToProjectSetupString(type)) == type,
			"SCIP source group setup string round-trip");
	}
	check(sourceGroupTypeToId(SourceGroupType::RUST_SCIP) == "rust_scip", "Rust source group id");
	check(
		sourceGroupTypeToId(SourceGroupType::CSHARP_SCIP) == "csharp_scip", "C# source group id");

	// Plugin-style registration: a descriptor can be added without an enum case
	// or a central switch. Unknown is used because built-in LanguageType values
	// are already owned by the built-in descriptors.
	registry.registerLanguage({"zig-test", LanguageType::UNKNOWN, "Zig (test)", {".zig"}});
	check(registry.findById("zig-test") != nullptr, "dynamic language registration");
	check(
		registry.findById("zig-test")->displayName == "Zig (test)",
		"dynamic language metadata");

	// Source group types: the switches became descriptors in a registry.
	{
		using namespace st::source_group;
		SourceGroupTypeRegistry& types = SourceGroupTypeRegistry::instance();
		check(types.all().size() == 13, "all built-in source group types are registered");

		SourceGroupTypeDescriptor cdb;
		check(types.find(SourceGroupType::CXX_CDB, cdb), "C/C++ compilation database descriptor");
		check(cdb.delegatesToCli, "the proxy may index C/C++ through the CLI");
		SourceGroupTypeDescriptor python;
		check(types.find(SourceGroupType::PYTHON_EMPTY, python), "Python descriptor");
		check(!python.delegatesToCli, "the proxy does not take Python");

		check(
			sourceGroupTypeToString(SourceGroupType::JAVA_MAVEN) == "Java Source Group from Maven",
			"Java keeps its name without the Java package");
		check(
			stringToSourceGroupType("C/C++ from Compilation Database") == SourceGroupType::CXX_CDB,
			"legacy C/C++ name parses");

		// A plugin adds a type without an enum case, then removes it.
		const SourceGroupType zig = types.allocateType();
		SourceGroupTypeDescriptor zigDescriptor;
		zigDescriptor.type = zig;
		zigDescriptor.id = "zig_test";
		zigDescriptor.name = "Zig Source Group";
		zigDescriptor.setupName = "Empty Zig Source Group";
		types.registerType(zigDescriptor);
		check(stringToSourceGroupType("zig_test") == zig, "dynamic source group type by id");
		check(
			stringToSourceGroupType("Empty Zig Source Group") == zig,
			"dynamic source group type by setup name");
		check(sourceGroupTypeToString(zig) == "Zig Source Group", "dynamic source group name");
		types.unregisterType(zig);
		check(stringToSourceGroupType("zig_test") == SourceGroupType::UNKNOWN, "unregistered type");
		check(sourceGroupTypeToString(zig) == "unknown", "unregistered type name");
	}

	if (s_failures != 0)
	{
		std::cerr << s_failures << " test(s) failed\n";
		return 1;
	}

	std::cout << "language registry tests passed\n";
	return 0;
}
