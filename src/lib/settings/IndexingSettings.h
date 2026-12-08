#ifndef INDEXING_SETTINGS_H
#define INDEXING_SETTINGS_H

#include <memory>
#include <string>
#include <vector>

#include "FilePath.h"
#include "SourcetrailLibExport.h"

// The settings that indexing reads: the core while it builds the index, and the
// language plugins. It is a service (st::services::indexingSettings) instead of
// the ApplicationSettings singleton, so a program can index with settings that
// do not come from the user's ApplicationSettings.xml.
class SOURCETRAIL_LIB_EXPORT IndexingSettings
{
public:
	virtual ~IndexingSettings();

	virtual std::string getTextEncoding() const = 0;
	virtual int getCodeTabWidth() const = 0;

	virtual bool getLoggingEnabled() const = 0;
	virtual bool getVerboseIndexerLoggingEnabled() const = 0;

	virtual int getIndexerThreadCount() const = 0;
	virtual bool getMultiProcessIndexingEnabled() const = 0;

	virtual std::vector<FilePath> getHeaderSearchPathsExpanded() const = 0;
	virtual std::vector<FilePath> getFrameworkSearchPathsExpanded() const = 0;

	virtual FilePath getJavaPath() const = 0;
	virtual std::vector<FilePath> getJreSystemLibraryPathsExpanded() const = 0;
	virtual FilePath getMavenPath() const = 0;
};

namespace st::services
{
// The key under which a program may provide its own IndexingSettings in the
// plugin host context.
inline constexpr const char* INDEXING_SETTINGS = "indexing-settings";

// The provided IndexingSettings, or the ApplicationSettings singleton when no
// program provided one (the GUI, the tests).
SOURCETRAIL_LIB_EXPORT std::shared_ptr<const IndexingSettings> indexingSettings();
}	 // namespace st::services

#endif	  // INDEXING_SETTINGS_H
