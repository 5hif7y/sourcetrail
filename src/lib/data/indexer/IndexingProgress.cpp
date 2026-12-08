#include "IndexingProgress.h"

#include <memory>

#include "PluginHost.h"

IndexingProgress::~IndexingProgress() = default;

namespace st::services
{
namespace
{
std::shared_ptr<IndexingProgress> provided()
{
	return plugin::globalHost().context().find<IndexingProgress>(INDEXING_PROGRESS);
}
}	 // namespace

void reportIndexingStarted()
{
	if (std::shared_ptr<IndexingProgress> sink = provided())
	{
		sink->started();
	}
}

void reportIndexingProgress(size_t percent)
{
	if (std::shared_ptr<IndexingProgress> sink = provided())
	{
		sink->progress(percent);
	}
}

void reportIndexingFinished(const IndexingSummary& summary)
{
	if (std::shared_ptr<IndexingProgress> sink = provided())
	{
		sink->finished(summary);
	}
}
}	 // namespace st::services
