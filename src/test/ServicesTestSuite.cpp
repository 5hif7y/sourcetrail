#include "Catch2.hpp"

#include <memory>
#include <vector>

#include "ApplicationSettings.h"
#include "IndexingProgress.h"
#include "IndexingSettings.h"
#include "Bootstrap.h"
#include "PluginHost.h"

namespace
{
class RecordingProgress: public IndexingProgress
{
public:
	void started() override
	{
		startedCount++;
	}
	void progress(size_t percent) override
	{
		percents.push_back(percent);
	}
	void finished(const IndexingSummary& summary) override
	{
		summaries.push_back(summary);
	}

	int startedCount = 0;
	std::vector<size_t> percents;
	std::vector<IndexingSummary> summaries;
};

class FixedIndexingSettings: public IndexingSettings
{
public:
	std::string getTextEncoding() const override
	{
		return "UTF-8";
	}
	int getCodeTabWidth() const override
	{
		return 7;
	}
	bool getLoggingEnabled() const override
	{
		return false;
	}
	bool getVerboseIndexerLoggingEnabled() const override
	{
		return false;
	}
	int getIndexerThreadCount() const override
	{
		return 3;
	}
	bool getMultiProcessIndexingEnabled() const override
	{
		return false;
	}
	std::vector<FilePath> getHeaderSearchPathsExpanded() const override
	{
		return {};
	}
	std::vector<FilePath> getFrameworkSearchPathsExpanded() const override
	{
		return {};
	}
	FilePath getJavaPath() const override
	{
		return FilePath();
	}
	std::vector<FilePath> getJreSystemLibraryPathsExpanded() const override
	{
		return {};
	}
	FilePath getMavenPath() const override
	{
		return FilePath();
	}
};
}	 // namespace

TEST_CASE("indexing progress reports go to the provided sink")
{
	// Without a sink the reports do nothing.
	st::services::reportIndexingStarted();
	st::services::reportIndexingFinished(IndexingSummary());

	// Provided in the host context, as a program would at start.
	auto sink = std::make_shared<RecordingProgress>();
	st::plugin::globalHost().context().provide<IndexingProgress>(
		st::services::INDEXING_PROGRESS, sink);

	st::services::reportIndexingStarted();
	st::services::reportIndexingProgress(40);
	IndexingSummary summary;
	summary.outcome = IndexingSummary::Outcome::NoSourceGroups;
	summary.errors = ErrorCountInfo(2, 1);
	st::services::reportIndexingFinished(summary);

	REQUIRE(sink->startedCount == 1);
	REQUIRE(sink->percents == std::vector<size_t> {40});
	REQUIRE(sink->summaries.size() == 1);
	REQUIRE(sink->summaries[0].outcome == IndexingSummary::Outcome::NoSourceGroups);
	REQUIRE(sink->summaries[0].errors.total == 2);
	REQUIRE(sink->summaries[0].errors.fatal == 1);

	// Leave the process-wide host as the other tests expect it.
	st::plugin::globalHost().context().provide<IndexingProgress>(
		st::services::INDEXING_PROGRESS, std::shared_ptr<IndexingProgress>());
}

TEST_CASE("indexing settings come from the provider or from ApplicationSettings")
{
	REQUIRE(
		st::services::indexingSettings().get() ==
		static_cast<const IndexingSettings*>(ApplicationSettings::getInstance().get()));

	st::plugin::globalHost().context().provide<const IndexingSettings>(
		st::services::INDEXING_SETTINGS, std::make_shared<const FixedIndexingSettings>());
	REQUIRE(st::services::indexingSettings()->getCodeTabWidth() == 7);
	REQUIRE(st::services::indexingSettings()->getIndexerThreadCount() == 3);

	st::plugin::globalHost().context().provide<const IndexingSettings>(
		st::services::INDEXING_SETTINGS, std::shared_ptr<const IndexingSettings>());
	REQUIRE(
		st::services::indexingSettings().get() ==
		static_cast<const IndexingSettings*>(ApplicationSettings::getInstance().get()));
}

TEST_CASE("named plugin profiles block plugins by id")
{
	st::plugin::definePluginProfiles();
	st::plugin::PluginProfileRegistry& profiles = st::plugin::PluginProfileRegistry::instance();
	const std::string previous = profiles.active();

	REQUIRE(profiles.setActive("agent"));
	REQUIRE_FALSE(profiles.allows("ui"));
	REQUIRE_FALSE(profiles.allows("cli-proxy"));
	REQUIRE(profiles.allows("cxx"));
	REQUIRE(profiles.allows("python"));

	REQUIRE(profiles.setActive("embedded"));
	REQUIRE_FALSE(profiles.allows("cxx"));
	REQUIRE_FALSE(profiles.allows("java"));
	REQUIRE(profiles.allows("odin"));

	REQUIRE(profiles.setActive("desktop"));
	REQUIRE(profiles.allows("ui"));

	REQUIRE_FALSE(profiles.setActive("no-such-profile"));

	profiles.setActive(previous);
}
