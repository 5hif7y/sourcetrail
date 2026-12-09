#include "CliCommands.h"

#include <algorithm>
#include <atomic>
#include <iostream>
#include <chrono>
#include <csignal>
#include <cstdlib>
#include <fstream>
#include <memory>
#include <mutex>
#include <optional>
#include <sstream>
#include <thread>

#include "Application.h"
#include "CliOptionRegistry.h"
#include "CommandRegistry.h"
#include "ConsoleLogger.h"
#include "FilePath.h"
#include "IndexingProgress.h"
#include "LanguageRegistry.h"
#include "LogManager.h"
#include "MessageListener.h"
#include "MessageLoadProject.h"
#include "MessageQueue.h"
#include "MessageQuitApplication.h"
#include "ProjectSettings.h"
#include "QueryService.h"
#include "SourceGroupSettings.h"
#include "SourceGroupStatusType.h"
#include "SourceGroupType.h"
#include "SourceGroupTypeRegistry.h"
#include "Version.h"

namespace st::plugin
{
namespace
{
using commandline::CommandContext;
using commandline::CommandPtr;
using commandline::ParsedArguments;
using commandline::Row;
using commandline::RowWriter;

void setEnvironmentVariable(const std::string& name, const std::string& value)
{
#if defined(_WIN32)
	_putenv_s(name.c_str(), value.c_str());
#else
	setenv(name.c_str(), value.c_str(), 1);
#endif
}

std::string forwardSlashes(std::string path)
{
	for (char& c: path)
	{
		if (c == '\\')
		{
			c = '/';
		}
	}
	return path;
}

std::string absolutePath(const std::string& path)
{
	FilePath filePath(path);
	filePath.makeAbsolute();
	return forwardSlashes(filePath.getCanonical().str());
}

std::string xmlText(const std::string& text)
{
	std::string result;
	for (const char c: text)
	{
		switch (c)
		{
		case '&':
			result += "&amp;";
			break;
		case '<':
			result += "&lt;";
			break;
		case '>':
			result += "&gt;";
			break;
		default:
			result += c;
		}
	}
	return result;
}

bool parsePositiveNumber(const std::string& text, long long& value)
{
	if (text.empty() || text.find_first_not_of("0123456789") != std::string::npos ||
		text.size() > 9)
	{
		return false;
	}
	value = std::stoll(text);
	return true;
}

// ---- index ------------------------------------------------------------------

// Keeps the summary of the run for the exit code.
class SummaryProgress: public IndexingProgress
{
public:
	void finished(const IndexingSummary& summary) override
	{
		std::lock_guard<std::mutex> lock(m_mutex);
		m_summary = summary;
	}

	std::optional<IndexingSummary> summary() const
	{
		std::lock_guard<std::mutex> lock(m_mutex);
		return m_summary;
	}

private:
	mutable std::mutex m_mutex;
	std::optional<IndexingSummary> m_summary;
};

void interruptIndexing(int /*signal*/)
{
	std::cout << "Interrupting indexing..." << std::endl;
	MessageQuitApplication().dispatch();
}

const char* INDEX_USAGE = "Usage: sourcetrail_cli index [options] <project.srctrlprj>\n"
						  "       sourcetrail_cli [options] <project.srctrlprj>\n";

int runIndex(CommandContext& context)
{
	commandline::CliParseResult options;
	std::string error;
	if (!commandline::cliOptionRegistry().parse(context.arguments, options, error))
	{
		context.err << error << "\n" << INDEX_USAGE;
		return commandline::EXIT_USAGE;
	}
	if (options.help)
	{
		context.out << INDEX_USAGE << "\nOptions:\n";
		for (const commandline::CliOptionPtr& option: commandline::cliOptionRegistry().options())
		{
			const std::string name = option->name();
			context.out << "  " << name << std::string(name.size() < 32 ? 32 - name.size() : 2, ' ')
						<< option->help() << "\n";
		}
		context.out << "\nExit codes: 0 indexed, 1 failed, 2 wrong arguments, 3 indexed with errors.\n";
		return commandline::EXIT_OK;
	}
	if (options.positional.size() != 1)
	{
		context.err << (options.positional.empty() ? "No project file provided.\n"
												   : "More than one project file provided.\n")
					<< INDEX_USAGE;
		return commandline::EXIT_USAGE;
	}

	for (const auto& [name, value]: options.environment)
	{
		setEnvironmentVariable(name, value);
	}

	// Resolve the project path against the current directory. Otherwise the
	// temporary database path derived from it stays relative and the indexer
	// process (which runs with the project directory as its working directory)
	// resolves it to the wrong location.
	FilePath projectFilePath(options.positional.front());
	projectFilePath.makeAbsolute();
	if (!projectFilePath.exists())
	{
		context.err << "The project file does not exist: " << projectFilePath.str() << "\n";
		return commandline::EXIT_FAILURE_OR_EMPTY;
	}

	// The headless CLI does not need the in-memory full-text search index while
	// indexing; make it opt-in through SOURCETRAIL_FTS (the GUI keeps its default).
	if (std::getenv("SOURCETRAIL_FTS") == nullptr)
	{
		setEnvironmentVariable("SOURCETRAIL_FTS", "0");
	}

	std::shared_ptr<LogManager> logManager = LogManager::getInstance();
	logManager->setLoggingEnabled(true);
	auto consoleLogger = std::make_shared<ConsoleLogger>();
	consoleLogger->setLogLevel(Logger::LOG_ALL);
	logManager->addLogger(consoleLogger);

	std::cout << "Starting Sourcetrail CLI version "
			  << Version::getApplicationVersion().toDisplayString() << std::endl;

	auto progress = std::make_shared<SummaryProgress>();
	globalHost().context().provide<IndexingProgress>(st::services::INDEXING_PROGRESS, progress);

	context.bootstrap();

	signal(SIGINT, interruptIndexing);
	signal(SIGTERM, interruptIndexing);
	signal(SIGABRT, interruptIndexing);

	std::atomic<bool> quitReceived = false;
	class QuitListener: public MessageListener<MessageQuitApplication>
	{
	public:
		explicit QuitListener(std::atomic<bool>& quit): m_quit(quit) {}
		void handleMessage(MessageQuitApplication* /*message*/) override
		{
			m_quit = true;
		}

	private:
		std::atomic<bool>& m_quit;
	};
	QuitListener quitListener(quitReceived);

	const RefreshMode refreshMode = options.refreshAll ? RefreshMode::ALL_FILES
													   : RefreshMode::UPDATED_AND_INCOMPLETE_FILES;
	MessageLoadProject(projectFilePath, false, refreshMode).dispatch();

	while (!quitReceived && MessageQueue::getInstance()->isLoopRunning())
	{
		std::this_thread::sleep_for(std::chrono::milliseconds(100));
	}

	globalHost().context().provide<IndexingProgress>(
		st::services::INDEXING_PROGRESS, std::shared_ptr<IndexingProgress>());

	std::cout << "Sourcetrail CLI finished." << std::endl;

	const std::optional<IndexingSummary> summary = progress->summary();
	if (!summary)
	{
		std::cerr << "Indexing did not run: the project could not be loaded." << std::endl;
		return commandline::EXIT_FAILURE_OR_EMPTY;
	}
	if (summary->interrupted || summary->outcome == IndexingSummary::Outcome::Failed ||
		summary->outcome == IndexingSummary::Outcome::NoSourceGroups)
	{
		std::cerr << "Indexing failed: " << summary->message << std::endl;
		return commandline::EXIT_FAILURE_OR_EMPTY;
	}
	if (summary->errors.total > 0 && std::getenv("SOURCETRAIL_CLI_EXIT_ZERO_ON_ERRORS") == nullptr)
	{
		std::cerr << "Indexed with " << summary->errors.total << " errors ("
				  << summary->errors.fatal << " fatal)." << std::endl;
		return commandline::EXIT_INDEXED_WITH_ERRORS;
	}
	return commandline::EXIT_OK;
}

// ---- query ------------------------------------------------------------------

const char* QUERY_USAGE =
	"Usage: sourcetrail_cli query <database.srctrldb> <query> [name] [options]\n"
	"\n"
	"Queries:\n"
	"  stats                 files, nodes, edges by kind and indexer errors\n"
	"  find <pattern>        symbols whose qualified name contains the pattern\n"
	"  show <name>           the symbols with that name, and where they are defined\n"
	"  callers <name>        who calls it (CALL edge), with file:line of the call\n"
	"  callees <name>        whom it calls\n"
	"  refs <name>           everything that points to it except member, include and import\n"
	"  members <name>        the members of a class, struct or namespace\n"
	"  outline <file>        what a file defines, in line order (the path or its end)\n"
	"  sql \"<SELECT>\"        one statement that reads; the temporary table\n"
	"                        sym(id, kind, qname, sig) is available\n"
	"\n"
	"<name> is the qualified name without the signature (Class::method, pkg.Class.method)\n"
	"or its end: it matches, case-sensitive, \"=name\", \"...::name\" or \"....name\".\n"
	"\n"
	"Options:\n"
	"  --json                one JSON object per line\n"
	"  --limit N             rows at most (default 50; sql: 100000)\n"
	"  --depth N             callers and callees: levels to follow, 1 to 5 (default 1)\n"
	"  --in <path>           callers, callees, refs and find: only the other end defined\n"
	"                        in a file whose path contains <path>\n"
	"\n"
	"Exit codes: 0 rows found, 1 nothing found or failed, 2 wrong arguments.\n";

int runQuery(CommandContext& context)
{
	ParsedArguments arguments;
	std::string error;
	if (!commandline::parseArguments(
			context.arguments, {"limit", "depth", "in"}, {}, arguments, error))
	{
		context.err << error << "\n\n" << QUERY_USAGE;
		return commandline::EXIT_USAGE;
	}
	if (arguments.help)
	{
		context.out << QUERY_USAGE;
		return commandline::EXIT_OK;
	}
	if (arguments.positional.size() < 2 || arguments.positional.size() > 3)
	{
		context.err << QUERY_USAGE;
		return commandline::EXIT_USAGE;
	}

	const std::string database = arguments.positional[0];
	const std::string query = arguments.positional[1];
	const std::string name = arguments.positional.size() > 2 ? arguments.positional[2] : "";

	static const std::vector<std::string> withName = {
		"find", "show", "callers", "callees", "refs", "members", "outline", "sql"};
	const bool needsName = std::find(withName.begin(), withName.end(), query) != withName.end();
	if (query != "stats" && !needsName)
	{
		context.err << "unknown query: " << query << "\n\n" << QUERY_USAGE;
		return commandline::EXIT_USAGE;
	}
	if (needsName && name.empty())
	{
		context.err << query << " needs " << (query == "sql" ? "a statement" : "a name") << "\n";
		return commandline::EXIT_USAGE;
	}
	if (!needsName && !name.empty())
	{
		context.err << query << " takes no name\n";
		return commandline::EXIT_USAGE;
	}

	st::query::QueryOptions options;
	options.limit = query == "sql" ? 100000 : 50;
	long long number = 0;
	if (arguments.has("limit"))
	{
		if (!parsePositiveNumber(arguments.get("limit"), number))
		{
			context.err << "--limit takes a number: " << arguments.get("limit") << "\n";
			return commandline::EXIT_USAGE;
		}
		options.limit = static_cast<size_t>(number);
	}
	if (arguments.has("depth"))
	{
		if (!parsePositiveNumber(arguments.get("depth"), number) || number < 1 || number > 5)
		{
			context.err << "--depth takes a number from 1 to 5: " << arguments.get("depth") << "\n";
			return commandline::EXIT_USAGE;
		}
		if (query != "callers" && query != "callees")
		{
			context.err << "--depth goes only with callers and callees\n";
			return commandline::EXIT_USAGE;
		}
		options.depth = static_cast<int>(number);
	}
	options.within = arguments.get("in");

	std::vector<Row> rows;
	try
	{
		st::query::QueryService service(database);
		if (query == "stats")
		{
			rows = service.stats();
		}
		else if (query == "find")
		{
			rows = service.find(name, options);
		}
		else if (query == "show")
		{
			rows = service.show(name, options);
		}
		else if (query == "callers")
		{
			rows = service.callers(name, options);
		}
		else if (query == "callees")
		{
			rows = service.callees(name, options);
		}
		else if (query == "refs")
		{
			rows = service.refs(name, options);
		}
		else if (query == "members")
		{
			rows = service.members(name, options);
		}
		else if (query == "outline")
		{
			rows = service.outline(name, options);
		}
		else if (query == "sql")
		{
			rows = service.sql(name, options);
		}
	}
	catch (const std::exception& exception)
	{
		context.err << exception.what() << "\n";
		return commandline::EXIT_FAILURE_OR_EMPTY;
	}

	RowWriter(context.out, arguments.json).write(rows);
	return rows.empty() ? commandline::EXIT_FAILURE_OR_EMPTY : commandline::EXIT_OK;
}

// ---- project ----------------------------------------------------------------

const char* PROJECT_USAGE =
	"Usage:\n"
	"  sourcetrail_cli project new <project.srctrlprj> --lang <python|odin|rust|csharp>\n"
	"      --source <dir> [--source <dir>...] [--ext .x...] [--name <name>]\n"
	"      A project with one source group over the source folders. Rust and C# go\n"
	"      through SCIP: <dir> is the folder of Cargo.toml or of the .sln/.csproj.\n"
	"  sourcetrail_cli project new <project.srctrlprj> --cdb <compile_commands.json>\n"
	"      --header <dir> [--header <dir>...] [--name <name>]\n"
	"      C and C++ with the flags of their build. --header: the folders of headers\n"
	"      whose symbols are kept, usually those of the own code.\n"
	"  sourcetrail_cli project show <project.srctrlprj> [--json]\n"
	"      The source groups of a project: name, type and status.\n"
	"  sourcetrail_cli project types [--json]\n"
	"      The source group types that the loaded plugins provide.\n"
	"\n"
	"The database of <name>.srctrlprj is <name>.srctrldb, beside it.\n";

struct LanguageShape
{
	const char* lang;
	const char* type;
	const char* extension;
};

const LanguageShape LANGUAGES[] = {
	{"python", "Python Source Group", ".py"},
	{"odin", "Empty Odin Source Group", ".odin"},
	{"rust", "rust_scip", ".rs"},
	{"csharp", "csharp_scip", ".cs"}};

int runProjectNew(CommandContext& context, const ParsedArguments& arguments)
{
	if (arguments.positional.size() != 2)
	{
		context.err << PROJECT_USAGE;
		return commandline::EXIT_USAGE;
	}
	FilePath projectPath(arguments.positional[1]);
	projectPath.makeAbsolute();
	if (projectPath.extension() != ".srctrlprj")
	{
		context.err << "the project file must end in .srctrlprj: " << projectPath.str() << "\n";
		return commandline::EXIT_USAGE;
	}

	const bool cdb = arguments.has("cdb");
	const bool lang = arguments.has("lang");
	if (cdb == lang)
	{
		context.err << "project new takes --lang or --cdb\n\n" << PROJECT_USAGE;
		return commandline::EXIT_USAGE;
	}

	const std::string name = arguments.get("name", projectPath.withoutExtension().fileName());
	std::ostringstream group;
	if (cdb)
	{
		const std::vector<std::string> headers = arguments.all("header");
		if (headers.empty())
		{
			context.err << "--cdb needs --header <folder of headers>\n";
			return commandline::EXIT_USAGE;
		}
		if (!FilePath(arguments.get("cdb")).exists())
		{
			context.err << "does not exist: " << arguments.get("cdb") << "\n";
			return commandline::EXIT_FAILURE_OR_EMPTY;
		}
		group << "            <build_file_path>\n"
			  << "                <compilation_db_path>" << xmlText(absolutePath(arguments.get("cdb")))
			  << "</compilation_db_path>\n"
			  << "            </build_file_path>\n"
			  << "            <indexed_header_paths>\n";
		for (const std::string& header: headers)
		{
			group << "                <indexed_header_path>" << xmlText(absolutePath(header))
				  << "</indexed_header_path>\n";
		}
		group << "            </indexed_header_paths>\n"
			  << "            <pch_flags>\n"
			  << "                <use_compiler_flags>0</use_compiler_flags>\n"
			  << "            </pch_flags>\n"
			  << "            <type>C/C++ from Compilation Database</type>\n";
	}
	else
	{
		const LanguageShape* shape = nullptr;
		for (const LanguageShape& candidate: LANGUAGES)
		{
			if (arguments.get("lang") == candidate.lang)
			{
				shape = &candidate;
			}
		}
		if (!shape)
		{
			context.err << "unknown --lang: " << arguments.get("lang")
						<< " (python, odin, rust, csharp; Java: a Maven project from the GUI)\n";
			return commandline::EXIT_USAGE;
		}
		const std::vector<std::string> sources = arguments.all("source");
		if (sources.empty())
		{
			context.err << "--lang needs --source <folder>\n";
			return commandline::EXIT_USAGE;
		}
		std::vector<std::string> extensions = arguments.all("ext");
		if (extensions.empty())
		{
			extensions.push_back(shape->extension);
		}
		group << "            <source_extensions>\n";
		for (const std::string& extension: extensions)
		{
			group << "                <source_extension>" << xmlText(extension) << "</source_extension>\n";
		}
		group << "            </source_extensions>\n"
			  << "            <source_paths>\n";
		for (const std::string& source: sources)
		{
			if (!FilePath(source).exists())
			{
				context.err << "does not exist: " << source << "\n";
				return commandline::EXIT_FAILURE_OR_EMPTY;
			}
			group << "                <source_path>" << xmlText(absolutePath(source)) << "</source_path>\n";
		}
		group << "            </source_paths>\n"
			  << "            <type>" << shape->type << "</type>\n";
	}

	if (!projectPath.getParentDirectory().exists())
	{
		context.err << "the folder does not exist: " << projectPath.getParentDirectory().str() << "\n";
		return commandline::EXIT_FAILURE_OR_EMPTY;
	}
	std::ofstream file(projectPath.str(), std::ios::binary);
	file << "<?xml version=\"1.0\" encoding=\"utf-8\" ?>\n"
		 << "<config>\n"
		 << "    <source_groups>\n"
		 << "        <source_group_1>\n"
		 << "            <name>" << xmlText(name) << "</name>\n"
		 << group.str() << "            <status>enabled</status>\n"
		 << "        </source_group_1>\n"
		 << "    </source_groups>\n"
		 << "    <version>8</version>\n"
		 << "</config>\n";
	file.close();
	if (!file)
	{
		context.err << "cannot write " << projectPath.str() << "\n";
		return commandline::EXIT_FAILURE_OR_EMPTY;
	}

	RowWriter(context.out, arguments.json)
		.write(Row {
			{"project", forwardSlashes(projectPath.str())},
			{"database", forwardSlashes(projectPath.replaceExtension("srctrldb").str())}});
	return commandline::EXIT_OK;
}

int runProjectShow(CommandContext& context, const ParsedArguments& arguments)
{
	if (arguments.positional.size() != 2)
	{
		context.err << PROJECT_USAGE;
		return commandline::EXIT_USAGE;
	}
	FilePath projectPath(arguments.positional[1]);
	projectPath.makeAbsolute();
	if (!projectPath.exists())
	{
		context.err << "does not exist: " << projectPath.str() << "\n";
		return commandline::EXIT_FAILURE_OR_EMPTY;
	}

	context.bootstrap();
	ProjectSettings settings(projectPath);
	if (!settings.reload())
	{
		context.err << "cannot read the project: " << projectPath.str() << "\n";
		return commandline::EXIT_FAILURE_OR_EMPTY;
	}

	std::vector<Row> rows;
	for (const std::shared_ptr<SourceGroupSettings>& group: settings.getAllSourceGroupSettings())
	{
		rows.push_back(
			{{"name", group->getName()},
			 {"type", sourceGroupTypeToString(group->getType())},
			 {"status", sourceGroupStatusTypeToString(group->getStatus())}});
	}
	RowWriter(context.out, arguments.json).write(rows);
	if (rows.empty())
	{
		context.err << "the project has no source group that a loaded plugin reads\n";
		return commandline::EXIT_FAILURE_OR_EMPTY;
	}
	return commandline::EXIT_OK;
}

int runProjectTypes(CommandContext& context, const ParsedArguments& arguments)
{
	context.bootstrap();
	std::vector<Row> rows;
	for (const st::source_group::SourceGroupTypeDescriptor& type:
		 st::source_group::SourceGroupTypeRegistry::instance().all())
	{
		rows.push_back(
			{{"id", type.id},
			 {"name", type.name},
			 {"language", st::language::languageId(type.language)}});
	}
	RowWriter(context.out, arguments.json).write(rows);
	return rows.empty() ? commandline::EXIT_FAILURE_OR_EMPTY : commandline::EXIT_OK;
}

int runProject(CommandContext& context)
{
	ParsedArguments arguments;
	std::string error;
	if (!commandline::parseArguments(
			context.arguments, {"lang", "source", "ext", "name", "cdb", "header"}, {}, arguments, error))
	{
		context.err << error << "\n\n" << PROJECT_USAGE;
		return commandline::EXIT_USAGE;
	}
	if (arguments.help)
	{
		context.out << PROJECT_USAGE;
		return commandline::EXIT_OK;
	}
	const std::string action = arguments.positional.empty() ? "" : arguments.positional[0];
	if (action == "new")
	{
		return runProjectNew(context, arguments);
	}
	if (action == "show")
	{
		return runProjectShow(context, arguments);
	}
	if (action == "types")
	{
		return runProjectTypes(context, arguments);
	}
	context.err << PROJECT_USAGE;
	return commandline::EXIT_USAGE;
}

// ---- languages and plugins -----------------------------------------------------

int runLanguages(CommandContext& context)
{
	ParsedArguments arguments;
	std::string error;
	if (!commandline::parseArguments(context.arguments, {}, {}, arguments, error) ||
		!arguments.positional.empty())
	{
		context.err << (error.empty() ? "languages takes no arguments" : error)
					<< "\nUsage: sourcetrail_cli languages [--json]\n";
		return commandline::EXIT_USAGE;
	}
	if (arguments.help)
	{
		context.out << "Usage: sourcetrail_cli languages [--json]\n"
					<< "The languages that the loaded plugins index, with their source extensions.\n";
		return commandline::EXIT_OK;
	}

	context.bootstrap();
	std::vector<Row> rows;
	for (const st::language::LanguageDescriptor& language:
		 st::language::LanguageRegistry::instance().all())
	{
		std::string extensions;
		for (const std::string& extension: language.sourceExtensions)
		{
			extensions += (extensions.empty() ? "" : " ") + extension;
		}
		rows.push_back(
			{{"id", language.id}, {"name", language.displayName}, {"extensions", extensions}});
	}
	RowWriter(context.out, arguments.json).write(rows);
	return rows.empty() ? commandline::EXIT_FAILURE_OR_EMPTY : commandline::EXIT_OK;
}

int runPlugins(CommandContext& context)
{
	ParsedArguments arguments;
	std::string error;
	if (!commandline::parseArguments(context.arguments, {}, {}, arguments, error) ||
		!arguments.positional.empty())
	{
		context.err << (error.empty() ? "plugins takes no arguments" : error)
					<< "\nUsage: sourcetrail_cli plugins [--json]\n";
		return commandline::EXIT_USAGE;
	}
	if (arguments.help)
	{
		context.out << "Usage: sourcetrail_cli plugins [--json]\n"
					<< "The plugins loaded for this program and its profile.\n";
		return commandline::EXIT_OK;
	}

	context.bootstrap();
	std::vector<Row> rows;
	for (const std::string& id: globalHost().loadedPlugins())
	{
		rows.push_back({{"id", id}});
	}
	RowWriter(context.out, arguments.json).write(rows);
	return rows.empty() ? commandline::EXIT_FAILURE_OR_EMPTY : commandline::EXIT_OK;
}

CommandPtr makeCommand(
	std::string name, std::string summary, std::function<int(CommandContext&)> run)
{
	auto command = std::make_shared<commandline::Command>();
	command->name = std::move(name);
	command->summary = std::move(summary);
	command->run = std::move(run);
	return command;
}
}	 // namespace

PluginManifest makeCliCommandsPluginManifest()
{
	PluginManifest manifest;
	manifest.id = "cli-commands";
	manifest.version = "1.0.0";
	manifest.name = "Subcommands of sourcetrail_cli";
	manifest.unloadable = false;
	manifest.apply = [](Context& ctx) {
		ctx.effect([]() {
			commandline::CommandRegistry* registry = &commandline::commandRegistry();
			const std::vector<CommandPtr> commands = {
				makeCommand("index", "index a project (.srctrlprj) into its database", runIndex),
				makeCommand("query", "relations of a database: find, callers, refs, ...", runQuery),
				makeCommand("project", "write or show a project file; list source group types", runProject),
				makeCommand("languages", "the languages of the loaded plugins", runLanguages),
				makeCommand("plugins", "the loaded plugins", runPlugins)};
			for (const CommandPtr& command: commands)
			{
				registry->addCommand(command);
			}
			return [registry, commands]() {
				for (auto it = commands.rbegin(); it != commands.rend(); ++it)
				{
					registry->removeCommand(*it);
				}
			};
		});
	};
	return manifest;
}
}	 // namespace st::plugin
