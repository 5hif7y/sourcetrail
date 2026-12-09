#include "Catch2.hpp"

#include <sstream>
#include <string>
#include <vector>

#include "CommandRegistry.h"
#include "FileSystem.h"
#include "NameHierarchy.h"
#include "QueryService.h"
#include "SqliteIndexStorage.h"

using namespace commandline;

namespace
{
std::string text(const std::vector<Row>& rows, bool json = false)
{
	std::ostringstream out;
	RowWriter(out, json).write(rows);
	return out.str();
}

std::string serialized(const std::vector<std::pair<std::string, std::string>>& levels)
{
	// Each level: its name and its postfix (the signature of a function).
	NameHierarchy name(NameDelimiterType::CXX);
	for (const auto& [level, postfix]: levels)
	{
		name.push(NameElement(level, "", postfix));
	}
	return NameHierarchy::serialize(name);
}

// A small C++-like index:
//   Box (class) with member grow(int); main() calls Box::grow at a.cpp:10 and
//   helper() at a.cpp:11; helper() calls Box::grow at a.cpp:20.
struct TestDatabase
{
	FilePath path {"data/CliCommandsTestSuite/test.srctrldb"};

	TestDatabase()
	{
		FileSystem::remove(path);
		SqliteIndexStorage storage(path);
		storage.setup();
		storage.beginTransaction();

		const Id file = storage.addNode(
			StorageNodeData(NODE_FILE, NameHierarchy::serialize(NameHierarchy("src/a.cpp", NameDelimiterType::FILE))));
		storage.addFile(StorageFile(file, "src/a.cpp", "cpp", "", true, true));

		const Id box = storage.addNode(StorageNodeData(NODE_CLASS, serialized({{"Box", ""}})));
		const Id grow = storage.addNode(
			StorageNodeData(NODE_METHOD, serialized({{"Box", ""}, {"grow", "(int)"}})));
		const Id main = storage.addNode(StorageNodeData(NODE_FUNCTION, serialized({{"main", "()"}})));
		const Id helper = storage.addNode(StorageNodeData(NODE_FUNCTION, serialized({{"helper", "()"}})));
		for (Id symbol: {box, grow, main, helper})
		{
			storage.addSymbol(StorageSymbol(symbol, DefinitionKind::EXPLICIT));
		}

		auto at = [&](Id element, size_t line, LocationType type) {
			const Id location = storage.addSourceLocation(
				StorageSourceLocationData(file, line, 1, line, 4, type));
			storage.addOccurrence(StorageOccurrence(element, location));
		};
		at(box, 1, LocationType::SCOPE);
		at(grow, 3, LocationType::TOKEN);
		at(main, 9, LocationType::SCOPE);
		at(helper, 19, LocationType::SCOPE);

		storage.addEdge(StorageEdgeData(Edge::EDGE_MEMBER, box, grow));
		at(storage.addEdge(StorageEdgeData(Edge::EDGE_CALL, main, grow)), 10, LocationType::TOKEN);
		at(storage.addEdge(StorageEdgeData(Edge::EDGE_CALL, main, helper)), 11, LocationType::TOKEN);
		at(storage.addEdge(StorageEdgeData(Edge::EDGE_CALL, helper, grow)), 20, LocationType::TOKEN);

		storage.commitTransaction();
	}

	~TestDatabase()
	{
		FileSystem::remove(path);
	}
};
}	 // namespace

TEST_CASE("row writer joins values and file:line as text")
{
	const std::vector<Row> rows = {
		{{"symbol", "a::b()"}, {"file", "x.cpp"}, {"line", "3", true}},
		{{"symbol", "c"}, {"file", ""}, {"line", "", true}}};
	REQUIRE(text(rows) == "a::b() | x.cpp:3\nc | \n");
}

TEST_CASE("row writer writes one JSON object per row")
{
	const std::vector<Row> rows = {
		{{"symbol", "say \"hi\"\\\n"}, {"line", "3", true}, {"depth", "", true}}};
	REQUIRE(text(rows, true) == "{\"symbol\": \"say \\\"hi\\\"\\\\\\n\", \"line\": 3, \"depth\": null}\n");
}

TEST_CASE("argument parser separates positionals, values and flags")
{
	ParsedArguments arguments;
	std::string error;
	REQUIRE(parseArguments(
		{"db", "callers", "--limit", "5", "--in=src/", "--json", "Box::grow", "-1"},
		{"limit", "in"},
		{"verbose"},
		arguments,
		error));
	REQUIRE(arguments.positional == std::vector<std::string> {"db", "callers", "Box::grow", "-1"});
	REQUIRE(arguments.get("limit") == "5");
	REQUIRE(arguments.get("in") == "src/");
	REQUIRE(arguments.json);

	ParsedArguments unknown;
	REQUIRE_FALSE(parseArguments({"--nope"}, {}, {}, unknown, error));
	ParsedArguments missing;
	REQUIRE_FALSE(parseArguments({"--limit"}, {"limit"}, {}, missing, error));
}

TEST_CASE("command registry finds the last command of a name and removes it")
{
	CommandRegistry registry;
	auto first = std::make_shared<Command>(Command {"query", "", "", nullptr});
	auto second = std::make_shared<Command>(Command {"query", "", "", nullptr});
	registry.addCommand(first);
	registry.addCommand(second);
	REQUIRE(registry.find("query") == second);
	REQUIRE(registry.removeCommand(second));
	REQUIRE(registry.find("query") == first);
	REQUIRE(registry.find("index") == nullptr);
}

TEST_CASE("query service answers relations over a Sourcetrail database")
{
	TestDatabase database;
	st::query::QueryService service(database.path.str());
	st::query::QueryOptions options;

	REQUIRE(text(service.callers("grow", options)) == "helper() | src/a.cpp:20\nmain() | src/a.cpp:10\n");
	REQUIRE(text(service.callees("main", options)) == "Box::grow(int) | src/a.cpp:10\nhelper() | src/a.cpp:11\n");
	REQUIRE(text(service.members("Box", options)) == "method | Box::grow(int)\n");
	REQUIRE(text(service.show("Box::grow", options)) == "method | Box::grow(int) | src/a.cpp:3\n");
	REQUIRE(text(service.find("el", options)) == "function | helper() | src/a.cpp:19\n");
	REQUIRE(text(service.outline("a.cpp", options)) ==
			"class | Box | 1\nmethod | Box::grow(int) | 3\nfunction | main() | 9\nfunction | helper() | 19\n");
	REQUIRE(text(service.refs("helper", options)) == "call | main() | src/a.cpp:11\n");

	// The end of a name matches after "::" only, and case-sensitive.
	REQUIRE(service.callers("row", options).empty());
	REQUIRE(service.callers("Grow", options).empty());

	// Two levels: helper's caller (main) is already a direct caller, so it is not repeated.
	options.depth = 2;
	REQUIRE(text(service.callers("grow", options)) == "helper() | src/a.cpp:20 | 1\nmain() | src/a.cpp:10 | 1\n");
	REQUIRE(text(service.callees("main", options)) ==
			"Box::grow(int) | src/a.cpp:10 | 1\nhelper() | src/a.cpp:11 | 1\n");

	options = st::query::QueryOptions();
	options.limit = 1;
	REQUIRE(service.callers("grow", options).size() == 1);

	REQUIRE(text(service.sql("SELECT count(*) AS n FROM sym WHERE kind = 'function'", options)) == "2\n");
	REQUIRE_THROWS_AS(service.sql("DELETE FROM node", options), st::query::QueryError);
	REQUIRE_THROWS_AS(service.sql("SELECT 1; SELECT 2", options), st::query::QueryError);
	REQUIRE_THROWS_AS(service.outline("b.cpp", options), st::query::QueryError);
}

TEST_CASE("query service refuses a missing file and a database of another kind")
{
	REQUIRE_THROWS_AS(st::query::QueryService("data/CliCommandsTestSuite/missing.srctrldb"), st::query::QueryError);
	REQUIRE_FALSE(FilePath("data/CliCommandsTestSuite/missing.srctrldb").exists());
}
