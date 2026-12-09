#ifndef QUERY_SERVICE_H
#define QUERY_SERVICE_H

#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

#include "CommandRegistry.h"
#include "SourcetrailLibExport.h"

struct sqlite3;

namespace st::query
{
using commandline::Row;

class QueryError: public std::runtime_error
{
public:
	using std::runtime_error::runtime_error;
};

struct QueryOptions
{
	size_t limit = 50;
	int depth = 1;			// callers and callees: levels to follow, 1 to 5
	std::string within;		// only the other end defined in a file whose path contains this
};

// Relation queries over a .srctrldb, opened read-only. The rows match those
// of the srctrl script of the skill: the same SQL over the same "sym" table
// (id, kind, qname, sig), but the names are decoded with NameHierarchy.
//
// A <name> is matched, case-sensitive, as the whole qualified name or as its
// end after "::" or ".", without the signature.
class SOURCETRAIL_LIB_EXPORT QueryService
{
public:
	// Throws QueryError when the file is missing or is not a Sourcetrail database.
	explicit QueryService(const std::string& databasePath);
	~QueryService();

	QueryService(const QueryService&) = delete;
	QueryService& operator=(const QueryService&) = delete;

	std::vector<Row> stats();
	std::vector<Row> find(const std::string& pattern, const QueryOptions& options);
	std::vector<Row> show(const std::string& name, const QueryOptions& options);
	std::vector<Row> callers(const std::string& name, const QueryOptions& options);
	std::vector<Row> callees(const std::string& name, const QueryOptions& options);
	std::vector<Row> refs(const std::string& name, const QueryOptions& options);
	std::vector<Row> members(const std::string& name, const QueryOptions& options);
	std::vector<Row> outline(const std::string& file, const QueryOptions& options);
	// One statement that reads; the temporary sym table is available.
	std::vector<Row> sql(const std::string& statement, const QueryOptions& options);

	static std::string nodeKindName(int type);
	static std::string edgeKindName(int type);

private:
	void ensureSymbols();
	std::vector<Row> calls(const std::string& name, const QueryOptions& options, bool callers);

	sqlite3* m_database = nullptr;
	bool m_symbolsReady = false;
};
}	 // namespace st::query

#endif	  // QUERY_SERVICE_H
