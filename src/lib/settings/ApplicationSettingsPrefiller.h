#ifndef APPLICATION_SETTINGS_PREFILLER_H
#define APPLICATION_SETTINGS_PREFILLER_H

#include <functional>
#include <string>

class ApplicationSettings;

// Fills in paths of the application settings that can be detected on this
// machine (a Java runtime, system headers, ...). The core knows none of them:
// the language plugins register their prefillers (C/C++ in plugins/cxx, Java in
// plugins/java), so prefillPaths must run after the Bootstrap.
class ApplicationSettingsPrefiller
{
public:
	// Returns true if it changed the settings.
	using Prefiller = std::function<bool(ApplicationSettings* settings)>;

	// Runs every registered prefiller, in registration order, and saves the
	// settings if one of them changed something.
	static void prefillPaths(ApplicationSettings* settings);

	// Registers a prefiller under an id; returns the function that removes it,
	// for a plugin effect to undo. Registering an id again replaces it.
	static std::function<void()> addPrefiller(const std::string& id, Prefiller prefiller);
};

#endif	  // APPLICATION_SETTINGS_PREFILLER_H
