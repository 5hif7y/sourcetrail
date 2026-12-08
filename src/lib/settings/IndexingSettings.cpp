#include "IndexingSettings.h"

#include "ApplicationSettings.h"
#include "PluginHost.h"

IndexingSettings::~IndexingSettings() = default;

namespace st::services
{
std::shared_ptr<const IndexingSettings> indexingSettings()
{
	std::shared_ptr<const IndexingSettings> provided =
		plugin::globalHost().context().find<const IndexingSettings>(INDEXING_SETTINGS);
	if (provided)
	{
		return provided;
	}
	return ApplicationSettings::getInstance();
}
}	 // namespace st::services
