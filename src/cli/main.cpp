#include "Application.h"
#include "ApplicationSettings.h"
#include "ApplicationSettingsPrefiller.h"
#include "CliCommands.h"
#include "CliPlugin.h"
#include "PluginHost.h"
#include "CommandRegistry.h"
#include "Platform.h"
#include "ScopedFunctor.h"
#include "Bootstrap.h"
#include "BuiltinPlugins.h"
#if SOURCETRAIL_CXX_PLUGIN_STATIC
#	include "CxxPluginStatic.h"
#endif
#include <boost/dll.hpp>
#include "AppPath.h"
#include "UserPaths.h"
#include "FileSystem.h"
#include "utilityString.h"

#if defined(_WIN32)
#	include <fcntl.h>
#	include <io.h>
#endif

#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <string>
#include <vector>

namespace
{
void printUsage(std::ostream& out)
{
	out << "Usage: sourcetrail_cli <command> [arguments] [--json]\n"
		<< "       sourcetrail_cli [index options] <project.srctrlprj>   (same as index)\n"
		<< "\nCommands:\n";
	for (const commandline::CommandPtr& command: commandline::commandRegistry().commands())
	{
		out << "  " << command->name
			<< std::string(command->name.size() < 12 ? 12 - command->name.size() : 2, ' ')
			<< command->summary << "\n";
	}
	out << "\n'sourcetrail_cli <command> --help' shows the help of a command.\n"
		<< "Exit codes: 0 ok, 1 failed or nothing found, 2 wrong arguments,\n"
		<< "3 indexed with errors.\n";
}
}	 // namespace

int main(int argc, char* argv[])
{
	utility::setupDefaultLocale();

#if defined(_WIN32)
	// Rows end in LF, not CRLF: scripts compare and split them as on the other systems.
	_setmode(_fileno(stdout), _O_BINARY);
#endif

	const boost::filesystem::path appDirectory = boost::filesystem::weakly_canonical(argv[0]).parent_path();
	FilePath appPath = FilePath(appDirectory.generic_string());
	AppPath::setSharedDataDirectoryPath(appPath);
	AppPath::setCxxIndexerDirectoryPath(appPath);

	FilePath userDataLocation;
#if defined(_WIN32)
	userDataLocation = FilePath(std::getenv("APPDATA") ? std::getenv("APPDATA") : "").concatenate("Sourcetrail");
#else
	userDataLocation = FilePath(std::getenv("HOME") ? std::getenv("HOME") : "").concatenate(".config").concatenate("Sourcetrail");
#endif
	UserPaths::setUserDataDirectoryPath(userDataLocation);
	if (!UserPaths::getUserDataDirectoryPath().exists()) {
		FileSystem::createDirectories(UserPaths::getUserDataDirectoryPath());
	}

	// The options and the subcommands are plugins of their own; the language
	// plugins load later, only for the commands that need them.
	st::plugin::ensureCliPluginLoaded();
	st::plugin::globalHost().load(st::plugin::makeCliCommandsPluginManifest());

	std::vector<std::string> arguments(argv + 1, argv + argc);
	if (arguments.empty())
	{
		printUsage(std::cerr);
		return commandline::EXIT_USAGE;
	}
	if (arguments.front() == "--help" || arguments.front() == "-h" || arguments.front() == "help")
	{
		printUsage(std::cout);
		return commandline::EXIT_OK;
	}

	// A known command name, or the old form: index options and a project file.
	commandline::CommandPtr command = commandline::commandRegistry().find(arguments.front());
	if (command)
	{
		arguments.erase(arguments.begin());
	}
	else
	{
		command = commandline::commandRegistry().find("index");
		if (!command)
		{
			std::cerr << "unknown command: " << arguments.front() << "\n";
			printUsage(std::cerr);
			return commandline::EXIT_USAGE;
		}
	}

	bool bootstrapped = false;
	[[maybe_unused]]
	ScopedFunctor shutdown([&bootstrapped]()
	{
		if (bootstrapped)
		{
			Application::destroyInstance();
		}
	});

	// The headless core and every plugin of this program, once.
	auto bootstrap = [&bootstrapped]()
	{
		if (bootstrapped)
		{
			return;
		}
		bootstrapped = true;

		Application::createInstance();

		st::plugin::BootstrapOptions bootstrapOptions;
		bootstrapOptions.host = st::plugin::BootstrapHost::Cli;
		bootstrapOptions.builtinPlugins = st::plugin::builtinPluginManifests();
		bootstrapOptions.pluginDirectory = FilePath(boost::dll::program_location().parent_path().string()).concatenate("plugins").str();
#if SOURCETRAIL_CXX_PLUGIN_STATIC
		bootstrapOptions.registerStaticPlugins = []() { registerCxxPluginStatic(); };
#endif
		st::plugin::bootstrap(bootstrapOptions);

		// After the Bootstrap: the language plugins register the prefillers.
		ApplicationSettingsPrefiller::prefillPaths(ApplicationSettings::getInstance().get());
	};

	commandline::CommandContext context {arguments, std::cout, std::cerr, bootstrap};
	return command->run(context);
}
