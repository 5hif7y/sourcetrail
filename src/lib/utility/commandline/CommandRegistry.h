#ifndef COMMAND_REGISTRY_H
#define COMMAND_REGISTRY_H

#include <functional>
#include <memory>
#include <ostream>
#include <string>
#include <vector>

#include "SourcetrailLibExport.h"

namespace commandline
{
// The exit codes of every subcommand of sourcetrail_cli.
enum ExitCode : int
{
	EXIT_OK = 0,				   // done, with results
	EXIT_FAILURE_OR_EMPTY = 1,	   // failed, or a query found nothing
	EXIT_USAGE = 2,				   // wrong arguments
	EXIT_INDEXED_WITH_ERRORS = 3   // the index was built, but the indexers reported errors
};

// One field of a result row. Numbers are written without quotes in JSON.
struct Field
{
	std::string key;
	std::string value;
	bool number = false;
};

using Row = std::vector<Field>;

// Writes rows as text (the values joined by " | ", a "file" followed by a
// "line" as one "file:line" column) or as JSON Lines (one object per row).
class SOURCETRAIL_LIB_EXPORT RowWriter
{
public:
	RowWriter(std::ostream& out, bool json);

	void write(const Row& row);
	void write(const std::vector<Row>& rows);

	static std::string jsonEscape(const std::string& text);

private:
	std::ostream& m_out;
	bool m_json;
};

// What a command receives. bootstrap() loads the plugins (languages, source
// group types, settings) once; commands that only read a database skip it.
struct CommandContext
{
	std::vector<std::string> arguments;
	std::ostream& out;
	std::ostream& err;
	std::function<void()> bootstrap;
};

struct Command
{
	std::string name;
	std::string summary;	// one line for the list of commands
	std::string usage;		// the full help of the command
	std::function<int(CommandContext&)> run;
};

using CommandPtr = std::shared_ptr<Command>;

class SOURCETRAIL_LIB_EXPORT CommandRegistry
{
public:
	void addCommand(CommandPtr command);
	bool removeCommand(const CommandPtr& command);
	CommandPtr find(const std::string& name) const;
	std::vector<CommandPtr> commands() const;

private:
	std::vector<CommandPtr> m_commands;
};

// Process-wide registry of sourcetrail_cli, filled by plugins as reversible
// effects. Leaked on purpose, like cliOptionRegistry().
SOURCETRAIL_LIB_EXPORT CommandRegistry& commandRegistry();

// Small helpers for the commands' own argument parsing.
struct ParsedArguments
{
	std::vector<std::string> positional;
	bool json = false;
	bool help = false;
	std::vector<std::pair<std::string, std::string>> options;	 // --name value / --name=value

	std::vector<std::string> all(const std::string& name) const;
	std::string get(const std::string& name, const std::string& fallback = "") const;
	bool has(const std::string& name) const;
};

// valueOptions: the options that take a value (without the leading "--").
// flagOptions: the options that take none. --json and --help/-h are always known.
SOURCETRAIL_LIB_EXPORT bool parseArguments(
	const std::vector<std::string>& arguments,
	const std::vector<std::string>& valueOptions,
	const std::vector<std::string>& flagOptions,
	ParsedArguments& result,
	std::string& error);
}	 // namespace commandline

#endif	  // COMMAND_REGISTRY_H
