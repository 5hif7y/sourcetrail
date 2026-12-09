#ifndef ST_CLI_COMMANDS_H
#define ST_CLI_COMMANDS_H

#include "PluginHost.h"

namespace st::plugin
{
// The subcommands of sourcetrail_cli (index, query, project, languages,
// plugins), registered in commandline::commandRegistry() as a reversible
// effect. Another plugin can add commands, or replace one by its name.
PluginManifest makeCliCommandsPluginManifest();
}	 // namespace st::plugin

#endif	  // ST_CLI_COMMANDS_H
