#include "Catch2.hpp"

#include "CppSQLite3.h"
#include "FileSystem.h"
#include "PersistentStorage.h"
#include "SqliteIndexStorage.h"

#include <string>

TEST_CASE("storage adds node successfully")
{
	FilePath databasePath("data/SQLiteTestSuite/test.sqlite");
	int nodeCount = -1;
	{
		SqliteIndexStorage storage(databasePath);
		storage.setup();
		storage.beginTransaction();
		storage.addNode(StorageNodeData(NODE_UNDEFINED, "a"));
		storage.commitTransaction();
		nodeCount = storage.getNodeCount();
	}
	FileSystem::remove(databasePath);

	REQUIRE(1 == nodeCount);
}

TEST_CASE("storage removes node successfully")
{
	FilePath databasePath("data/SQLiteTestSuite/test.sqlite");
	int nodeCount = -1;
	{
		SqliteIndexStorage storage(databasePath);
		storage.setup();
		storage.beginTransaction();
		Id nodeId = storage.addNode(StorageNodeData(NODE_UNDEFINED, "a"));
		storage.removeElement(nodeId);
		storage.commitTransaction();
		nodeCount = storage.getNodeCount();
	}
	FileSystem::remove(databasePath);

	REQUIRE(0 == nodeCount);
}

TEST_CASE("storage adds edge successfully")
{
	FilePath databasePath("data/SQLiteTestSuite/test.sqlite");
	int edgeCount = -1;
	{
		SqliteIndexStorage storage(databasePath);
		storage.setup();
		storage.beginTransaction();
		Id sourceNodeId = storage.addNode(StorageNodeData(NODE_UNDEFINED, "a"));
		Id targetNodeId = storage.addNode(StorageNodeData(NODE_UNDEFINED, "b"));
		storage.addEdge(StorageEdgeData(Edge::EDGE_UNDEFINED, sourceNodeId, targetNodeId));
		storage.commitTransaction();
		edgeCount = storage.getEdgeCount();
	}
	FileSystem::remove(databasePath);

	REQUIRE(1 == edgeCount);
}

TEST_CASE("storage removes edge successfully")
{
	FilePath databasePath("data/SQLiteTestSuite/test.sqlite");
	int edgeCount = -1;
	{
		SqliteIndexStorage storage(databasePath);
		storage.setup();
		storage.beginTransaction();
		Id sourceNodeId = storage.addNode(StorageNodeData(NODE_UNDEFINED, "a"));
		Id targetNodeId = storage.addNode(StorageNodeData(NODE_UNDEFINED, "b"));
		Id edgeId = storage.addEdge(StorageEdgeData(Edge::EDGE_UNDEFINED, sourceNodeId, targetNodeId));
		storage.removeElement(edgeId);
		storage.commitTransaction();
		edgeCount = storage.getEdgeCount();
	}
	FileSystem::remove(databasePath);

	REQUIRE(0 == edgeCount);
}

// External indexers write with numbat or the SourcetrailDB writer, which store an edge, a source
// location or a local symbol once per occurrence. inject() used to read those rows through sets
// that compare by data, so the ids of the repeated rows were never mapped and their occurrences
// were dropped ("New occurrence location id could not be found").
TEST_CASE("storage inject keeps the occurrences of rows an external writer repeats")
{
	const FilePath sourcePath("data/SQLiteTestSuite/inject_source.sqlite");
	const FilePath targetPath("data/SQLiteTestSuite/inject_target.sqlite");
	FileSystem::remove(sourcePath);
	FileSystem::remove(targetPath);

	{
		PersistentStorage source(sourcePath, FilePath());
		source.setup();
	}
	{
		const std::string file = std::to_string(NODE_FILE);
		const std::string function = std::to_string(NODE_FUNCTION);
		const std::string call = std::to_string(Edge::EDGE_CALL);
		CppSQLite3DB db;
		db.open(sourcePath.str().c_str());
		db.execDML("INSERT INTO element(id) VALUES (1), (2), (3), (4), (5), (20), (21);");
		db.execDML(("INSERT INTO node(id, type, serialized_name) VALUES (1, " + file +
					", 'f'), (2, " + function + ", 'a'), (3, " + function + ", 'b');")
					   .c_str());
		// The same call edge twice.
		db.execDML(("INSERT INTO edge(id, type, source_node_id, target_node_id) VALUES (4, " + call +
					", 2, 3), (5, " + call + ", 2, 3);")
					   .c_str());
		// The same local symbol twice.
		db.execDML("INSERT INTO local_symbol(id, name) VALUES (20, 'x'), (21, 'x');");
		// Locations 10 and 11 are the same token; 12 is another one.
		db.execDML(
			"INSERT INTO source_location(id, file_node_id, start_line, start_column, end_line, "
			"end_column, type) VALUES (10, 1, 1, 1, 1, 3, 0), (11, 1, 1, 1, 1, 3, 0), "
			"(12, 1, 2, 1, 2, 3, 0);");
		db.execDML(
			"INSERT INTO occurrence(element_id, source_location_id) VALUES "
			"(2, 10), (5, 11), (20, 10), (21, 12);");
		db.close();
	}

	size_t edgeCount = 0;
	size_t localSymbolCount = 0;
	size_t locationCount = 0;
	size_t occurrenceCount = 0;
	{
		PersistentStorage source(sourcePath, FilePath());
		source.setMode(SqliteIndexStorage::STORAGE_MODE_READ);
		source.buildCaches();

		PersistentStorage target(targetPath, FilePath());
		target.setup();
		target.setMode(SqliteIndexStorage::STORAGE_MODE_WRITE);
		target.buildCaches();
		target.inject(&source);

		edgeCount = target.getStorageEdges().size();
		localSymbolCount = target.getStorageLocalSymbols().size();
		locationCount = target.getStorageSourceLocations().size();
		occurrenceCount = target.getStorageOccurrences().size();
	}
	FileSystem::remove(sourcePath);
	FileSystem::remove(targetPath);

	REQUIRE(1 == edgeCount);		 // the duplicate edges become one
	REQUIRE(1 == localSymbolCount);	 // and so do the duplicate local symbols
	REQUIRE(2 == locationCount);	 // 10 and 11 become one location
	// a@10, the call edge @11, x@10 and x@12: none is dropped.
	REQUIRE(4 == occurrenceCount);
}
