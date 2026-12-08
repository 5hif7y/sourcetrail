#include "ApplicationSettingsPrefiller.h"

#include <mutex>
#include <utility>
#include <vector>

#include "ApplicationSettings.h"

namespace
{
struct Registry
{
	std::mutex mutex;
	std::vector<std::pair<std::string, ApplicationSettingsPrefiller::Prefiller>> prefillers;
};

// Out of line, in the core: one registry per process even with a shared core.
Registry& registry()
{
	static Registry instance;
	return instance;
}
}	 // namespace

void ApplicationSettingsPrefiller::prefillPaths(ApplicationSettings* settings)
{
	std::vector<Prefiller> prefillers;
	{
		std::lock_guard<std::mutex> lock(registry().mutex);
		for (const auto& entry: registry().prefillers)
		{
			prefillers.push_back(entry.second);
		}
	}

	bool updated = false;
	for (const Prefiller& prefiller: prefillers)
	{
		updated |= prefiller(settings);
	}

	if (updated)
	{
		settings->save();
	}
}

std::function<void()> ApplicationSettingsPrefiller::addPrefiller(const std::string& id, Prefiller prefiller)
{
	std::lock_guard<std::mutex> lock(registry().mutex);
	auto& prefillers = registry().prefillers;
	bool replaced = false;
	for (auto& entry: prefillers)
	{
		if (entry.first == id)
		{
			entry.second = std::move(prefiller);
			replaced = true;
		}
	}
	if (!replaced)
	{
		prefillers.emplace_back(id, std::move(prefiller));
	}
	return [id]() {
		std::lock_guard<std::mutex> lock(registry().mutex);
		auto& entries = registry().prefillers;
		for (auto it = entries.begin(); it != entries.end(); ++it)
		{
			if (it->first == id)
			{
				entries.erase(it);
				break;
			}
		}
	};
}
