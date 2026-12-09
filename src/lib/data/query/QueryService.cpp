#include "QueryService.h"

#include <algorithm>
#include <map>
#include <set>
#include <tuple>
#include <utility>

#include <sqlite3.h>

#include "NameHierarchy.h"

namespace st::query
{
namespace
{
// A bound parameter: text or integer.
struct Bind
{
	std::string text;
	long long integer = 0;
	bool isInteger = false;

	Bind(std::string value): text(std::move(value)) {}
	Bind(const char* value): text(value) {}
	Bind(long long value): integer(value), isInteger(true) {}
};

// The key of each column of a result, in order, and whether it is a number.
struct Column
{
	std::string key;
	bool number = false;
};

class Statement
{
public:
	Statement(sqlite3* database, const std::string& sql)
	{
		const char* tail = nullptr;
		if (sqlite3_prepare_v2(database, sql.c_str(), -1, &m_statement, &tail) != SQLITE_OK)
		{
			std::string message = sqlite3_errmsg(database);
			sqlite3_finalize(m_statement);
			m_statement = nullptr;
			throw QueryError(message);
		}
		m_tail = tail ? tail : "";
	}

	~Statement()
	{
		sqlite3_finalize(m_statement);
	}

	Statement(const Statement&) = delete;
	Statement& operator=(const Statement&) = delete;

	sqlite3_stmt* get() const
	{
		return m_statement;
	}

	// Text after the first statement, other than spaces and semicolons.
	bool hasMoreStatements() const
	{
		return m_tail.find_first_not_of(" \t\r\n;") != std::string::npos;
	}

	void bind(const std::vector<Bind>& binds)
	{
		for (size_t i = 0; i < binds.size(); i++)
		{
			const int index = static_cast<int>(i + 1);
			if (binds[i].isInteger)
			{
				sqlite3_bind_int64(m_statement, index, binds[i].integer);
			}
			else
			{
				sqlite3_bind_text(
					m_statement, index, binds[i].text.c_str(), -1, SQLITE_TRANSIENT);
			}
		}
	}

private:
	sqlite3_stmt* m_statement = nullptr;
	std::string m_tail;
};

std::string columnText(sqlite3_stmt* statement, int column)
{
	const unsigned char* text = sqlite3_column_text(statement, column);
	return text ? reinterpret_cast<const char*>(text) : "";
}

void execute(sqlite3* database, const std::string& sql)
{
	char* error = nullptr;
	if (sqlite3_exec(database, sql.c_str(), nullptr, nullptr, &error) != SQLITE_OK)
	{
		std::string message = error ? error : "SQLite error";
		sqlite3_free(error);
		throw QueryError(message);
	}
}

std::vector<Row> select(
	sqlite3* database,
	const std::string& sql,
	const std::vector<Bind>& binds,
	const std::vector<Column>& columns)
{
	Statement statement(database, sql);
	statement.bind(binds);

	std::vector<Row> rows;
	int result = SQLITE_OK;
	while ((result = sqlite3_step(statement.get())) == SQLITE_ROW)
	{
		Row row;
		for (size_t i = 0; i < columns.size(); i++)
		{
			const int column = static_cast<int>(i);
			const bool null = sqlite3_column_type(statement.get(), column) == SQLITE_NULL;
			row.push_back({columns[i].key, null ? "" : columnText(statement.get(), column), columns[i].number});
		}
		rows.push_back(std::move(row));
	}
	if (result != SQLITE_DONE)
	{
		throw QueryError(sqlite3_errmsg(database));
	}
	return rows;
}

// ?1 is the name. The same test as srctrl: the whole qualified name, or its
// end after "::" or ".".
std::string match(const std::string& alias)
{
	return "(" + alias + ".qname = ?1 OR substr(" + alias + ".qname, -length('::' || ?1)) = '::' || ?1 OR substr(" +
		alias + ".qname, -length('.' || ?1)) = '.' || ?1)";
}

// ?2 is the --in path: the other end is defined (token or scope) in a file whose path contains it.
std::string inOther(const std::string& alias, const QueryOptions& options)
{
	if (options.within.empty())
	{
		return "1";
	}
	return "EXISTS (SELECT 1 FROM site WHERE element_id = " + alias +
		".id AND loc IN (0, 1) AND path LIKE '%' || ?2 || '%')";
}

long long limitOf(const QueryOptions& options)
{
	return static_cast<long long>(options.limit);
}

const char* LOCATION_OF =
	"(SELECT %s FROM site WHERE element_id = t.id AND loc IN (0, 1) ORDER BY loc DESC, line LIMIT 1)";

std::string locationOf(const std::string& column)
{
	std::string text = LOCATION_OF;
	text.replace(text.find("%s"), 2, column);
	return text;
}
}	 // namespace

QueryService::QueryService(const std::string& databasePath)
{
	sqlite3* database = nullptr;
	const int flags = SQLITE_OPEN_READONLY | SQLITE_OPEN_URI;
	// A URI with mode=ro: a missing file fails instead of being created.
	if (sqlite3_open_v2(databasePath.c_str(), &database, flags, nullptr) != SQLITE_OK)
	{
		std::string message = database ? sqlite3_errmsg(database) : "cannot open";
		sqlite3_close(database);
		throw QueryError("cannot open the database " + databasePath + ": " + message);
	}
	m_database = database;

	try
	{
		Statement check(
			m_database,
			"SELECT count(*) FROM sqlite_master WHERE type = 'table' AND name IN "
			"('node', 'edge', 'occurrence', 'source_location', 'file')");
		if (sqlite3_step(check.get()) != SQLITE_ROW || sqlite3_column_int(check.get(), 0) != 5)
		{
			throw QueryError("not a Sourcetrail database: " + databasePath);
		}
	}
	catch (...)
	{
		sqlite3_close(m_database);
		m_database = nullptr;
		throw;
	}

	execute(
		m_database,
		"CREATE TEMP VIEW edge_kind AS SELECT id, source_node_id, target_node_id, "
		"CASE type WHEN 1 THEN 'member' WHEN 2 THEN 'type_usage' WHEN 4 THEN 'usage' WHEN 8 THEN 'call' "
		"WHEN 16 THEN 'inheritance' WHEN 32 THEN 'override' WHEN 64 THEN 'type_argument' "
		"WHEN 128 THEN 'template_specialization' WHEN 256 THEN 'include' WHEN 512 THEN 'import' "
		"WHEN 1024 THEN 'bundled' WHEN 2048 THEN 'macro_usage' WHEN 4096 THEN 'annotation_usage' "
		"ELSE 'type_' || type END AS kind, type FROM edge;"
		"CREATE TEMP VIEW site AS SELECT o.element_id AS element_id, f.path AS path, "
		"l.start_line AS line, l.type AS loc FROM occurrence o "
		"JOIN source_location l ON l.id = o.source_location_id JOIN file f ON f.id = l.file_node_id;");
}

QueryService::~QueryService()
{
	sqlite3_close(m_database);
}

std::string QueryService::nodeKindName(int type)
{
	static const std::map<int, std::string> names = {
		{1, "symbol"},
		{2, "type"},
		{4, "builtin"},
		{8, "module"},
		{16, "namespace"},
		{32, "package"},
		{64, "struct"},
		{128, "class"},
		{256, "interface"},
		{512, "annotation"},
		{1024, "global"},
		{2048, "field"},
		{4096, "function"},
		{8192, "method"},
		{16384, "enum"},
		{32768, "enum_constant"},
		{65536, "typedef"},
		{131072, "type_param"},
		{262144, "file"},
		{524288, "macro"},
		{1048576, "union"},
		{2097152, "record"},
		{4194304, "concept"},
		{8388608, "c_cast"}};
	auto it = names.find(type);
	return it != names.end() ? it->second : "kind_" + std::to_string(type);
}

std::string QueryService::edgeKindName(int type)
{
	static const std::map<int, std::string> names = {
		{1, "member"},
		{2, "type_usage"},
		{4, "usage"},
		{8, "call"},
		{16, "inheritance"},
		{32, "override"},
		{64, "type_argument"},
		{128, "template_specialization"},
		{256, "include"},
		{512, "import"},
		{1024, "bundled"},
		{2048, "macro_usage"},
		{4096, "annotation_usage"}};
	auto it = names.find(type);
	return it != names.end() ? it->second : "type_" + std::to_string(type);
}

// The temporary sym table: each name decoded once per run.
void QueryService::ensureSymbols()
{
	if (m_symbolsReady)
	{
		return;
	}

	execute(
		m_database,
		"CREATE TEMP TABLE sym(id INTEGER PRIMARY KEY, kind TEXT, qname TEXT, sig TEXT);"
		"BEGIN;");
	{
		Statement read(m_database, "SELECT id, type, serialized_name FROM node");
		Statement insert(m_database, "INSERT INTO temp.sym VALUES (?1, ?2, ?3, ?4)");
		int result = SQLITE_OK;
		while ((result = sqlite3_step(read.get())) == SQLITE_ROW)
		{
			const long long id = sqlite3_column_int64(read.get(), 0);
			const int type = sqlite3_column_int(read.get(), 1);
			const NameHierarchy name = NameHierarchy::deserialize(columnText(read.get(), 2));

			// Each level by its name; "main" comes as .:main:.<file>, one per executable.
			NameHierarchy rest = name;
			std::vector<std::string> levels;
			while (rest.size() > 0)
			{
				const std::string& level = rest.back().getName();
				levels.push_back(level.rfind(".:main:.", 0) == 0 ? "main" : level);
				rest.pop();
			}
			std::string qname;
			for (auto level = levels.rbegin(); level != levels.rend(); ++level)
			{
				if (!qname.empty() || level != levels.rbegin())
				{
					qname += name.getDelimiter();
				}
				qname += *level;
			}
			const std::string signature = name.size() > 0 ? name.back().getSignature().getPostfix() : "";

			sqlite3_reset(insert.get());
			sqlite3_bind_int64(insert.get(), 1, id);
			sqlite3_bind_text(insert.get(), 2, nodeKindName(type).c_str(), -1, SQLITE_TRANSIENT);
			sqlite3_bind_text(insert.get(), 3, qname.c_str(), -1, SQLITE_TRANSIENT);
			sqlite3_bind_text(insert.get(), 4, signature.c_str(), -1, SQLITE_TRANSIENT);
			if (sqlite3_step(insert.get()) != SQLITE_DONE)
			{
				throw QueryError(sqlite3_errmsg(m_database));
			}
		}
		if (result != SQLITE_DONE)
		{
			throw QueryError(sqlite3_errmsg(m_database));
		}
	}
	execute(m_database, "COMMIT;");
	m_symbolsReady = true;
}

std::vector<Row> QueryService::stats()
{
	std::vector<Row> rows;
	auto count = [this](const std::string& sql) {
		Statement statement(m_database, sql);
		sqlite3_step(statement.get());
		return columnText(statement.get(), 0);
	};
	rows.push_back({{"stat", "files"}, {"value", count("SELECT count(*) FROM file"), true}});
	rows.push_back(
		{{"stat", "indexed files"},
		 {"value", count("SELECT count(*) FROM file WHERE indexed = 1"), true}});
	rows.push_back({{"stat", "nodes"}, {"value", count("SELECT count(*) FROM node"), true}});
	for (Row& row: select(
			 m_database,
			 "SELECT 'edge ' || kind, count(*) FROM edge_kind GROUP BY kind ORDER BY 2 DESC",
			 {},
			 {{"stat"}, {"value", true}}))
	{
		rows.push_back(std::move(row));
	}
	rows.push_back({{"stat", "errors"}, {"value", count("SELECT count(*) FROM error"), true}});
	rows.push_back(
		{{"stat", "fatal errors"},
		 {"value", count("SELECT coalesce(sum(fatal), 0) FROM error"), true}});
	return rows;
}

std::vector<Row> QueryService::find(const std::string& pattern, const QueryOptions& options)
{
	ensureSymbols();
	return select(
		m_database,
		"SELECT t.kind, t.qname || t.sig, " + locationOf("path") + ", " + locationOf("line") +
			" FROM sym t WHERE t.qname LIKE '%' || ?1 || '%' AND t.kind <> 'file' AND " +
			inOther("t", options) + " ORDER BY t.qname LIMIT ?3",
		{pattern, options.within, limitOf(options)},
		{{"kind"}, {"symbol"}, {"file"}, {"line", true}});
}

std::vector<Row> QueryService::show(const std::string& name, const QueryOptions& options)
{
	ensureSymbols();
	return select(
		m_database,
		"SELECT t.kind, t.qname || t.sig, " + locationOf("path") + ", " + locationOf("line") +
			" FROM sym t WHERE " + match("t") + " AND t.kind <> 'file' AND ?2 = ?2"
			" ORDER BY t.qname, t.sig LIMIT ?3",
		{name, options.within, limitOf(options)},
		{{"kind"}, {"symbol"}, {"file"}, {"line", true}});
}

std::vector<Row> QueryService::calls(
	const std::string& name, const QueryOptions& options, bool callers)
{
	ensureSymbols();

	// The far end ("other") is the caller for callers and the callee for callees.
	const std::string nearEnd = callers ? "target_node_id" : "source_node_id";
	const std::string farEnd = callers ? "source_node_id" : "target_node_id";

	if (options.depth <= 1)
	{
		const std::string order = callers ? "s.qname, w.line" : "w.line, s.qname";
		return select(
			m_database,
			"SELECT s.qname || s.sig, w.path, w.line FROM edge_kind e "
			"JOIN sym t ON t.id = e." + nearEnd + " JOIN sym s ON s.id = e." + farEnd +
				" LEFT JOIN site w ON w.element_id = e.id WHERE e.type = 8 AND " + match("t") +
				" AND " + inOther("s", options) + " ORDER BY " + order + " LIMIT ?3",
			{name, options.within, limitOf(options)},
			{{"symbol"}, {"file"}, {"line", true}});
	}

	// Several levels: each symbol once, at the first level that reaches it.
	execute(
		m_database,
		"DROP TABLE IF EXISTS temp.frontier; DROP TABLE IF EXISTS temp.seen;"
		"CREATE TEMP TABLE frontier(id INTEGER PRIMARY KEY);"
		"CREATE TEMP TABLE seen(id INTEGER PRIMARY KEY);");
	{
		Statement start(
			m_database,
			"INSERT INTO temp.frontier SELECT t.id FROM sym t WHERE " + match("t"));
		start.bind({name});
		sqlite3_step(start.get());
	}
	execute(m_database, "INSERT INTO temp.seen SELECT id FROM temp.frontier;");

	// depth, name, file, line, id
	std::vector<std::tuple<int, std::string, std::string, std::string, long long>> found;
	for (int depth = 1; depth <= options.depth; depth++)
	{
		Statement level(
			m_database,
			"SELECT s.qname || s.sig, w.path, w.line, s.id FROM edge_kind e "
			"JOIN temp.frontier f ON f.id = e." + nearEnd + " JOIN sym s ON s.id = e." + farEnd +
				" LEFT JOIN site w ON w.element_id = e.id WHERE e.type = 8 AND ?1 = ?1 AND " +
				inOther("s", options) + (depth > 1 ? " AND s.id NOT IN (SELECT id FROM temp.seen)" : ""));
		level.bind({name, options.within});

		std::set<long long> next;
		int result = SQLITE_OK;
		while ((result = sqlite3_step(level.get())) == SQLITE_ROW)
		{
			const long long id = sqlite3_column_int64(level.get(), 3);
			found.emplace_back(
				depth,
				columnText(level.get(), 0),
				columnText(level.get(), 1),
				columnText(level.get(), 2),
				id);
			next.insert(id);
		}
		if (result != SQLITE_DONE)
		{
			throw QueryError(sqlite3_errmsg(m_database));
		}

		execute(m_database, "DELETE FROM temp.frontier;");
		Statement add(m_database, "INSERT OR IGNORE INTO temp.frontier VALUES (?1)");
		Statement mark(m_database, "INSERT OR IGNORE INTO temp.seen VALUES (?1)");
		for (long long id: next)
		{
			sqlite3_reset(add.get());
			sqlite3_bind_int64(add.get(), 1, id);
			sqlite3_step(add.get());
			sqlite3_reset(mark.get());
			sqlite3_bind_int64(mark.get(), 1, id);
			sqlite3_step(mark.get());
		}
		if (next.empty())
		{
			break;
		}
	}

	std::stable_sort(found.begin(), found.end(), [callers](const auto& a, const auto& b) {
		if (std::get<0>(a) != std::get<0>(b))
		{
			return std::get<0>(a) < std::get<0>(b);
		}
		const long long lineA = std::get<3>(a).empty() ? -1 : std::stoll(std::get<3>(a));
		const long long lineB = std::get<3>(b).empty() ? -1 : std::stoll(std::get<3>(b));
		return callers ? std::tie(std::get<1>(a), lineA) < std::tie(std::get<1>(b), lineB)
					   : std::tie(lineA, std::get<1>(a)) < std::tie(lineB, std::get<1>(b));
	});

	std::vector<Row> rows;
	for (const auto& [depth, symbol, file, line, id]: found)
	{
		if (rows.size() >= options.limit)
		{
			break;
		}
		rows.push_back(
			{{"symbol", symbol},
			 {"file", file},
			 {"line", line, true},
			 {"depth", std::to_string(depth), true}});
	}
	return rows;
}

std::vector<Row> QueryService::callers(const std::string& name, const QueryOptions& options)
{
	return calls(name, options, true);
}

std::vector<Row> QueryService::callees(const std::string& name, const QueryOptions& options)
{
	return calls(name, options, false);
}

std::vector<Row> QueryService::refs(const std::string& name, const QueryOptions& options)
{
	ensureSymbols();
	return select(
		m_database,
		"SELECT e.kind, s.qname || s.sig, w.path, w.line FROM edge_kind e "
		"JOIN sym t ON t.id = e.target_node_id JOIN sym s ON s.id = e.source_node_id "
		"LEFT JOIN site w ON w.element_id = e.id WHERE e.type NOT IN (1, 256, 512) AND " +
			match("t") + " AND " + inOther("s", options) +
			" ORDER BY e.kind, s.qname, w.line LIMIT ?3",
		{name, options.within, limitOf(options)},
		{{"kind"}, {"symbol"}, {"file"}, {"line", true}});
}

std::vector<Row> QueryService::members(const std::string& name, const QueryOptions& options)
{
	ensureSymbols();
	return select(
		m_database,
		"SELECT m.kind, m.qname || m.sig FROM edge_kind e "
		"JOIN sym t ON t.id = e.source_node_id JOIN sym m ON m.id = e.target_node_id "
		"WHERE e.type = 1 AND " + match("t") + " AND ?2 = ?2 ORDER BY m.kind, m.qname LIMIT ?3",
		{name, options.within, limitOf(options)},
		{{"kind"}, {"symbol"}});
}

std::vector<Row> QueryService::outline(const std::string& file, const QueryOptions& options)
{
	ensureSymbols();

	// The file: its whole path or its end, with forward slashes.
	std::string wanted = file;
	std::replace(wanted.begin(), wanted.end(), '\\', '/');
	std::vector<Row> files = select(
		m_database,
		"SELECT id, path FROM file WHERE replace(path, '\\', '/') = ?1 "
		"OR substr(replace(path, '\\', '/'), -length('/' || ?1)) = '/' || ?1 ORDER BY path",
		{wanted},
		{{"id", true}, {"file"}});
	if (files.empty())
	{
		throw QueryError("no indexed file is or ends with " + file);
	}
	if (files.size() > 1)
	{
		std::string message = "more than one file ends with " + file + ":";
		for (const Row& row: files)
		{
			message += "\n  " + row[1].value;
		}
		throw QueryError(message);
	}

	// The symbols whose definition (the scope first, else the token, as find
	// shows it) is in that file, in line order.
	return select(
		m_database,
		"SELECT kind, name, line FROM (SELECT t.kind AS kind, t.qname || t.sig AS name, "
		"(SELECT l.file_node_id FROM occurrence o JOIN source_location l ON l.id = o.source_location_id "
		"WHERE o.element_id = t.id AND l.type IN (0, 1) ORDER BY l.type DESC, l.start_line LIMIT 1) AS fid, "
		"(SELECT l.start_line FROM occurrence o JOIN source_location l ON l.id = o.source_location_id "
		"WHERE o.element_id = t.id AND l.type IN (0, 1) ORDER BY l.type DESC, l.start_line LIMIT 1) AS line "
		"FROM sym t JOIN symbol y ON y.id = t.id WHERE y.definition_kind = 2 AND t.kind <> 'file' "
		"AND t.id IN (SELECT o.element_id FROM source_location l JOIN occurrence o "
		"ON o.source_location_id = l.id WHERE l.file_node_id = ?1 AND l.type IN (0, 1))) "
		"WHERE fid = ?1 ORDER BY line, name LIMIT ?2",
		{std::stoll(files[0][0].value), limitOf(options)},
		{{"kind"}, {"symbol"}, {"line", true}});
}

std::vector<Row> QueryService::sql(const std::string& statementText, const QueryOptions& options)
{
	ensureSymbols();

	Statement statement(m_database, statementText);
	if (statement.hasMoreStatements())
	{
		throw QueryError("sql takes one statement");
	}
	if (!sqlite3_stmt_readonly(statement.get()))
	{
		throw QueryError("sql takes only statements that read");
	}

	const int count = sqlite3_column_count(statement.get());
	std::vector<Row> rows;
	int result = SQLITE_OK;
	while (rows.size() < options.limit && (result = sqlite3_step(statement.get())) == SQLITE_ROW)
	{
		Row row;
		for (int i = 0; i < count; i++)
		{
			const int type = sqlite3_column_type(statement.get(), i);
			row.push_back(
				{sqlite3_column_name(statement.get(), i),
				 type == SQLITE_NULL ? "" : columnText(statement.get(), i),
				 type == SQLITE_INTEGER || type == SQLITE_FLOAT || type == SQLITE_NULL});
		}
		rows.push_back(std::move(row));
	}
	if (result != SQLITE_ROW && result != SQLITE_DONE && result != SQLITE_OK)
	{
		throw QueryError(sqlite3_errmsg(m_database));
	}
	return rows;
}
}	 // namespace st::query
