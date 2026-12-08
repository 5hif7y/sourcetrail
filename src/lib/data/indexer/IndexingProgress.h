#ifndef INDEXING_PROGRESS_H
#define INDEXING_PROGRESS_H

#include <cstddef>
#include <string>

#include "ErrorCountInfo.h"
#include "SourcetrailLibExport.h"

// How an indexing run ended, for a program that has no GUI to show it.
struct IndexingSummary
{
	enum class Outcome
	{
		Indexed,			 // the index was built or refreshed
		NothingToRefresh,	 // every file was up to date
		NoSourceGroups,		 // no source group of the project could be loaded
		Failed				 // an exception stopped indexing
	};

	Outcome outcome = Outcome::Indexed;
	int indexedSourceFileCount = 0;
	int sourceFileCount = 0;
	ErrorCountInfo errors;
	bool interrupted = false;
	double seconds = 0.0;
	std::string message;
};

// Receives the progress of indexing. A program provides one under
// st::services::INDEXING_PROGRESS instead of listening to the GUI messages on
// the bus; with none provided, the reports do nothing.
class SOURCETRAIL_LIB_EXPORT IndexingProgress
{
public:
	virtual ~IndexingProgress();

	virtual void started() {}
	virtual void progress(size_t /*percent*/) {}
	virtual void finished(const IndexingSummary& /*summary*/) {}
};

namespace st::services
{
inline constexpr const char* INDEXING_PROGRESS = "indexing-progress";

SOURCETRAIL_LIB_EXPORT void reportIndexingStarted();
SOURCETRAIL_LIB_EXPORT void reportIndexingProgress(size_t percent);
SOURCETRAIL_LIB_EXPORT void reportIndexingFinished(const IndexingSummary& summary);
}	 // namespace st::services

#endif	  // INDEXING_PROGRESS_H
