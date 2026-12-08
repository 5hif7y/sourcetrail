if(SOURCETRAIL_SHARED_CORE)
	add_library(Sourcetrail_lib SHARED
		${CMAKE_CURRENT_BINARY_DIR}/language_packages.h
		${CMAKE_CURRENT_BINARY_DIR}/productVersion.h

		app/paths/AppPath.cpp
		app/paths/AppPath.h
		app/paths/ResourcePaths.cpp
		app/paths/ResourcePaths.h
		app/paths/UserPaths.cpp
		app/paths/UserPaths.h

		app/Application.cpp
		app/Application.h
		app/ApplicationView.cpp
		app/ApplicationView.h
		app/LanguagePackage.h
		app/LanguagePackageManager.cpp
		app/LanguagePackageManager.h



		utility/messaging/type/code/CodeScrollParams.h
		utility/messaging/type/code/CodeSnippetParams.cpp
		utility/messaging/type/code/CodeSnippetParams.h

		app/DialogView.cpp
		app/DialogView.h

		utility/messaging/TabIds.cpp
		utility/messaging/TabIds.h

		data/bookmark/Bookmark.cpp
		data/bookmark/Bookmark.h
		data/bookmark/BookmarkCategory.cpp
		data/bookmark/BookmarkCategory.h
		data/bookmark/EdgeBookmark.cpp
		data/bookmark/EdgeBookmark.h
		data/bookmark/NodeBookmark.cpp
		data/bookmark/NodeBookmark.h

		data/fulltextsearch/FullTextSearchIndex.cpp
		data/fulltextsearch/FullTextSearchIndex.h
		data/fulltextsearch/SuffixArray.cpp
		data/fulltextsearch/SuffixArray.h

		data/graph/token_component/TokenComponent.cpp
		data/graph/token_component/TokenComponent.h
		data/graph/token_component/TokenComponentAbstraction.cpp
		data/graph/token_component/TokenComponentAbstraction.h
		data/graph/token_component/TokenComponentAccess.cpp
		data/graph/token_component/TokenComponentAccess.h
		data/graph/token_component/TokenComponentBundledEdges.cpp
		data/graph/token_component/TokenComponentBundledEdges.h
		data/graph/token_component/TokenComponentConst.cpp
		data/graph/token_component/TokenComponentConst.h
		data/graph/token_component/TokenComponentFilePath.cpp
		data/graph/token_component/TokenComponentFilePath.h
		data/graph/token_component/TokenComponentInheritanceChain.h
		data/graph/token_component/TokenComponentIsAmbiguous.h
		data/graph/token_component/TokenComponentStatic.cpp
		data/graph/token_component/TokenComponentStatic.h

		data/graph/Edge.cpp
		data/graph/Edge.h
		data/graph/ElementComponentKind.cpp
		data/graph/ElementComponentKind.h
		data/graph/Graph.cpp
		data/graph/Graph.h
		data/graph/Node.cpp
		data/graph/Node.h
		data/graph/Token.cpp
		data/graph/Token.h

		data/indexer/interprocess/shared_types/SharedIndexerCommand.cpp
		data/indexer/interprocess/shared_types/SharedIndexerCommand.h
		data/indexer/interprocess/shared_types/SharedIntermediateStorage.cpp
		data/indexer/interprocess/shared_types/SharedIntermediateStorage.h
		data/indexer/interprocess/shared_types/SharedStorageTypes.h

		data/indexer/interprocess/BaseInterprocessDataManager.cpp
		data/indexer/interprocess/BaseInterprocessDataManager.h
		data/indexer/interprocess/InterprocessIndexer.cpp
		data/indexer/interprocess/InterprocessIndexer.h
		data/indexer/interprocess/InterprocessIndexerCommandManager.cpp
		data/indexer/interprocess/InterprocessIndexerCommandManager.h
		data/indexer/interprocess/InterprocessIndexingStatusManager.cpp
		data/indexer/interprocess/InterprocessIndexingStatusManager.h
		data/indexer/interprocess/InterprocessIntermediateStorageManager.cpp
		data/indexer/interprocess/InterprocessIntermediateStorageManager.h

		data/indexer/CombinedIndexerCommandProvider.cpp
		data/indexer/CombinedIndexerCommandProvider.h
		data/indexer/Indexer.h
		data/indexer/IndexerBase.cpp
		data/indexer/IndexerBase.h
		data/indexer/IndexerCommand.cpp
		data/indexer/IndexerCommand.h
		data/indexer/IndexerCommandCustom.cpp
		data/indexer/IndexerCommandCustom.h
		data/indexer/IndexerCommandProvider.cpp
		data/indexer/IndexerCommandProvider.h
		data/indexer/IndexerCommandType.cpp
		data/indexer/IndexerCommandType.h
		data/indexer/IndexerComposite.cpp
		data/indexer/IndexerComposite.h
		data/indexer/IndexerStateInfo.h
		data/indexer/MemoryIndexerCommandProvider.cpp
		data/indexer/MemoryIndexerCommandProvider.h
		data/indexer/IndexingProgress.cpp
		data/indexer/IndexingProgress.h
		data/indexer/TaskBuildIndex.cpp
		data/indexer/TaskBuildIndex.h
		data/indexer/TaskExecuteCustomCommands.cpp
		data/indexer/TaskExecuteCustomCommands.h
		data/indexer/TaskFillIndexerCommandQueue.cpp
		data/indexer/TaskFillIndexerCommandQueue.h

		data/location/LocationType.cpp
		data/location/LocationType.h
		data/location/SourceLocation.cpp
		data/location/SourceLocation.h
		data/location/SourceLocationCollection.cpp
		data/location/SourceLocationCollection.h
		data/location/SourceLocationFile.cpp
		data/location/SourceLocationFile.h

		data/name/NameDelimiterType.cpp
		data/name/NameDelimiterType.h
		data/name/NameElement.cpp
		data/name/NameElement.h
		data/name/NameHierarchy.cpp
		data/name/NameHierarchy.h

		data/parser/AccessKind.cpp
		data/parser/AccessKind.h
		data/parser/ParseLocation.cpp
		data/parser/ParseLocation.h
		data/parser/Parser.cpp
		data/parser/Parser.h
		data/parser/ParserClient.h
		data/parser/ParserClientImpl.cpp
		data/parser/ParserClientImpl.h
		data/parser/ReferenceKind.cpp
		data/parser/ReferenceKind.h
		data/parser/SymbolKind.cpp
		data/parser/SymbolKind.h
		data/parser/TaskParseWrapper.cpp
		data/parser/TaskParseWrapper.h

		data/search/SearchIndex.cpp
		data/search/SearchIndex.h
		data/search/SearchMatch.cpp
		data/search/SearchMatch.h

		data/storage/sqlite/SqliteBookmarkStorage.cpp
		data/storage/sqlite/SqliteBookmarkStorage.h
		data/storage/sqlite/SqliteDatabaseIndex.cpp
		data/storage/sqlite/SqliteDatabaseIndex.h
		data/storage/sqlite/SqliteIndexStorage.cpp
		data/storage/sqlite/SqliteIndexStorage.h
		data/storage/sqlite/SqliteStorage.cpp
		data/storage/sqlite/SqliteStorage.h

		data/storage/type/StorageBookmarkCategory.h
		data/storage/type/StorageBookmark.h
		data/storage/type/StorageBookmarkedEdge.h
		data/storage/type/StorageBookmarkedNode.h
		data/storage/type/StorageComponentAccess.h
		data/storage/type/StorageEdge.h
		data/storage/type/StorageElementComponent.h
		data/storage/type/StorageError.h
		data/storage/type/StorageFile.h
		data/storage/type/StorageLocalSymbol.h
		data/storage/type/StorageNode.h
		data/storage/type/StorageOccurrence.h
		data/storage/type/StorageSourceLocation.h
		data/storage/type/StorageSymbol.h

		data/storage/IntermediateStorage.cpp
		data/storage/IntermediateStorage.h
		data/storage/PersistentStorage.cpp
		data/storage/PersistentStorage.h
		data/storage/Storage.cpp
		data/storage/Storage.h
		data/storage/StorageAccess.h
		data/storage/StorageAccessProxy.cpp
		data/storage/StorageAccessProxy.h
		data/storage/StorageCache.cpp
		data/storage/StorageCache.h
		data/storage/StorageProvider.cpp
		data/storage/StorageProvider.h
		data/storage/StorageStats.h

		data/tooltip/TooltipInfo.h
		data/tooltip/TooltipOrigin.h

		data/DefinitionKind.cpp
		data/DefinitionKind.h
		data/ErrorCountInfo.h
		data/ErrorFilter.h
		data/ErrorInfo.h
		data/GroupType.cpp
		data/GroupType.h
		data/HierarchyCache.cpp
		data/HierarchyCache.h
		data/NodeKind.cpp
		data/NodeKind.h
		data/NodeType.cpp
		data/NodeType.h
		data/NodeTypeSet.cpp
		data/NodeTypeSet.h
		data/TaskCleanStorage.cpp
		data/TaskCleanStorage.h
		data/TaskFinishParsing.cpp
		data/TaskFinishParsing.h
		data/TaskInjectStorage.cpp
		data/TaskInjectStorage.h
		data/TaskMergeStorages.cpp
		data/TaskMergeStorages.h

		project/Project.cpp
		project/Project.h
		project/RefreshInfo.h
		project/RefreshInfo.cpp
		project/RefreshInfoGenerator.h
		project/RefreshInfoGenerator.cpp
		project/SourceGroup.cpp
		project/SourceGroup.h
		project/SourceGroupCustomCommand.cpp
		project/SourceGroupCustomCommand.h
		project/SourceGroupFactory.cpp
		project/SourceGroupFactory.h
		project/SourceGroupFactoryModule.cpp
		project/SourceGroupFactoryModule.h
		project/SourceGroupFactoryModuleCustom.cpp
		project/SourceGroupFactoryModuleCustom.h
		project/SourceGroupFactoryModuleProxy.cpp
		project/SourceGroupFactoryModuleProxy.h
		project/SourceGroupProxy.cpp
		project/SourceGroupProxy.h

		settings/source_group/component/SourceGroupSettingsWithCustomCommand.cpp
		settings/source_group/component/SourceGroupSettingsWithCustomCommand.h
		settings/source_group/component/SourceGroupSettingsWithExcludeFilters.cpp
		settings/source_group/component/SourceGroupSettingsWithExcludeFilters.h
		settings/source_group/component/SourceGroupSettingsWithSourceExtensions.cpp
		settings/source_group/component/SourceGroupSettingsWithSourceExtensions.h
		settings/source_group/component/SourceGroupSettingsWithSourceExtensionsEmpty.h
		settings/source_group/component/SourceGroupSettingsWithSourcePaths.cpp
		settings/source_group/component/SourceGroupSettingsWithSourcePaths.h

		settings/source_group/type/SourceGroupSettingsUnloadable.cpp
		settings/source_group/type/SourceGroupSettingsUnloadable.h

		settings/source_group/SourceGroupSettings.cpp
		settings/source_group/SourceGroupSettings.h
		settings/source_group/SourceGroupSettingsBase.h
		settings/source_group/SourceGroupSettingsWithComponents.h
		settings/source_group/SourceGroupStatusType.cpp
		settings/source_group/SourceGroupStatusType.h
		settings/source_group/SourceGroupType.cpp
		settings/source_group/SourceGroupTypeBuiltins.cpp
		settings/source_group/SourceGroupTypeRegistry.cpp
		settings/source_group/SourceGroupTypeSettingsFactories.cpp
		settings/source_group/SourceGroupTypeRegistry.h
		settings/source_group/SourceGroupType.h

		settings/source_group/component/cxx/SourceGroupSettingsWithCppStandard.cpp
		settings/source_group/component/cxx/SourceGroupSettingsWithCppStandard.h
		settings/source_group/component/cxx/SourceGroupSettingsWithCStandard.cpp
		settings/source_group/component/cxx/SourceGroupSettingsWithCStandard.h
		settings/source_group/component/cxx/SourceGroupSettingsWithCxxCdbPath.cpp
		settings/source_group/component/cxx/SourceGroupSettingsWithCxxCdbPath.h
		settings/source_group/component/cxx/SourceGroupSettingsWithCxxCodeblocksPath.cpp
		settings/source_group/component/cxx/SourceGroupSettingsWithCxxCodeblocksPath.h
		settings/source_group/component/cxx/SourceGroupSettingsWithCxxCrossCompilationOptions.cpp
		settings/source_group/component/cxx/SourceGroupSettingsWithCxxCrossCompilationOptions.h
		settings/source_group/component/cxx/SourceGroupSettingsWithCxxPathsAndFlags.cpp
		settings/source_group/component/cxx/SourceGroupSettingsWithCxxPathsAndFlags.h
		settings/source_group/component/cxx/SourceGroupSettingsWithCxxPchOptions.cpp
		settings/source_group/component/cxx/SourceGroupSettingsWithCxxPchOptions.h
		settings/source_group/component/cxx/SourceGroupSettingsWithIndexedHeaderPaths.cpp
		settings/source_group/component/cxx/SourceGroupSettingsWithIndexedHeaderPaths.h
		settings/source_group/component/cxx/SourceGroupSettingsWithSourceExtensionsC.h
		settings/source_group/component/cxx/SourceGroupSettingsWithSourceExtensionsCpp.h

		settings/source_group/type/SourceGroupSettingsCEmpty.h
		settings/source_group/type/SourceGroupSettingsCppEmpty.h
		settings/source_group/type/SourceGroupSettingsCustomCommand.h
		settings/source_group/type/SourceGroupSettingsCxxCdb.h
		settings/source_group/type/SourceGroupSettingsCxxCodeblocks.h

		settings/source_group/component/java/SourceGroupSettingsWithClasspath.cpp
		settings/source_group/component/java/SourceGroupSettingsWithClasspath.h
		settings/source_group/component/java/SourceGroupSettingsWithJavaGradle.cpp
		settings/source_group/component/java/SourceGroupSettingsWithJavaGradle.h
		settings/source_group/component/java/SourceGroupSettingsWithJavaMaven.cpp
		settings/source_group/component/java/SourceGroupSettingsWithJavaMaven.h
		settings/source_group/component/java/SourceGroupSettingsWithJavaStandard.cpp
		settings/source_group/component/java/SourceGroupSettingsWithJavaStandard.h
		settings/source_group/component/java/SourceGroupSettingsWithSourceExtensionsJava.h

		settings/source_group/type/SourceGroupSettingsJavaEmpty.h
		settings/source_group/type/SourceGroupSettingsJavaGradle.h
		settings/source_group/type/SourceGroupSettingsJavaMaven.h

		settings/ToolChain.cpp
		settings/ToolChain.h
		settings/ApplicationSettings.cpp
		settings/IndexingSettings.cpp
		settings/IndexingSettings.h
		settings/ApplicationSettings.h
		settings/ApplicationSettingsPrefiller.cpp
		settings/ApplicationSettingsPrefiller.h
		settings/LanguageType.cpp
		settings/LanguageType.h
		settings/LanguageRegistry.cpp
		settings/LanguageRegistry.h
		settings/ProjectSettings.cpp
		settings/ProjectSettings.h
		settings/Settings.cpp
		settings/Settings.h

		utility/commandline/CommandlineHelper.cpp
		utility/commandline/CommandlineHelper.h
		utility/commandline/CommandLineParser.cpp
		utility/commandline/CommandLineParser.h
		utility/commandline/CliOptionRegistry.cpp
		utility/commandline/CliOptionRegistry.h

		utility/commandline/commands/CommandlineCommand.cpp
		utility/commandline/commands/CommandlineCommand.h
		utility/commandline/commands/CommandlineCommandConfig.cpp
		utility/commandline/commands/CommandlineCommandConfig.h
		utility/commandline/commands/CommandlineCommandIndex.cpp
		utility/commandline/commands/CommandlineCommandIndex.h

		utility/file/FileInfo.cpp
		utility/file/FileInfo.h
		utility/file/FileManager.cpp
		utility/file/FileManager.h
		utility/file/FilePath.cpp
		utility/file/FilePath.h
		utility/file/FilePathFilter.cpp
		utility/file/FilePathFilter.h
		utility/file/FileRegister.cpp
		utility/file/FileRegister.h
		utility/file/FileSystem.cpp
		utility/file/FileSystem.h
		utility/file/FileTree.cpp
		utility/file/FileTree.h
		utility/file/utilityFile.cpp
		utility/file/utilityFile.h

		utility/interprocess/SharedMemory.cpp
		utility/interprocess/SharedMemory.h
		utility/interprocess/SharedMemoryGarbageCollector.cpp
		utility/interprocess/SharedMemoryGarbageCollector.h

		utility/logging/ConsoleLogger.cpp
		utility/logging/ConsoleLogger.h
		utility/logging/FileLogger.cpp
		utility/logging/FileLogger.h
		utility/logging/Logger.cpp
		utility/logging/Logger.h
		utility/logging/logging.h
		utility/logging/LogManager.cpp
		utility/logging/LogManager.h
		utility/logging/LogManagerImplementation.cpp
		utility/logging/LogManagerImplementation.h
		utility/logging/LogMessage.h
		utility/logging/LogMessage.cpp

		utility/math/Color.h
		utility/math/MatrixBase.h
		utility/math/MatrixDynamicBase.h
		utility/math/Vector2.h
		utility/math/Vector4.h
		utility/math/VectorBase.h

		utility/messaging/filter_types/MessageFilterErrorCountUpdate.h
		utility/messaging/filter_types/MessageFilterFocusInOut.h
		utility/messaging/filter_types/MessageFilterSearchAutocomplete.h

		utility/messaging/type/activation/MessageActivateBase.h
		utility/messaging/type/activation/MessageActivateErrors.h
		utility/messaging/type/activation/MessageActivateFullTextSearch.h
		utility/messaging/type/activation/MessageActivateLegend.h
		utility/messaging/type/activation/MessageActivateOverview.h
		utility/messaging/type/activation/MessageActivateTokens.h
		utility/messaging/type/activation/MessageActivateTrail.h

		utility/messaging/type/bookmark/MessageBookmarkActivate.h
		utility/messaging/type/bookmark/MessageBookmarkBrowse.h
		utility/messaging/type/bookmark/MessageBookmarkButtonState.h
		utility/messaging/type/bookmark/MessageBookmarkCreate.h
		utility/messaging/type/bookmark/MessageBookmarkDelete.h
		utility/messaging/type/bookmark/MessageBookmarkEdit.h

		utility/messaging/type/code/MessageActivateFile.h
		utility/messaging/type/code/MessageActivateLocalSymbols.h
		utility/messaging/type/code/MessageActivateSourceLocations.h
		utility/messaging/type/code/MessageActivateTokenIds.h
		utility/messaging/type/code/MessageChangeFileView.h
		utility/messaging/type/code/MessageCodeReference.h
		utility/messaging/type/code/MessageCodeShowDefinition.h
		utility/messaging/type/code/MessageScrollCode.h
		utility/messaging/type/code/MessageScrollToLine.h
		utility/messaging/type/code/MessageShowReference.h
		utility/messaging/type/code/MessageShowScope.h

		utility/messaging/type/custom_trail/MessageCustomTrailShow.h

		utility/messaging/type/error/MessageErrorCountClear.h
		utility/messaging/type/error/MessageErrorCountUpdate.h
		utility/messaging/type/error/MessageErrorsAll.h
		utility/messaging/type/error/MessageErrorsForFile.h
		utility/messaging/type/error/MessageErrorsHelpMessage.h
		utility/messaging/type/error/MessageShowError.h

		utility/messaging/type/focus/MessageFocusChanged.h
		utility/messaging/type/focus/MessageFocusedSearchView.h
		utility/messaging/type/focus/MessageFocusIn.h
		utility/messaging/type/focus/MessageFocusOut.h
		utility/messaging/type/focus/MessageFocusView.h

		utility/messaging/type/graph/MessageActivateEdge.h
		utility/messaging/type/graph/MessageActivateNodes.h
		utility/messaging/type/graph/MessageActivateTrailEdge.h
		utility/messaging/type/graph/MessageDeactivateEdge.h
		utility/messaging/type/graph/MessageGraphNodeBundleSplit.h
		utility/messaging/type/graph/MessageGraphNodeExpand.h
		utility/messaging/type/graph/MessageGraphNodeHide.h
		utility/messaging/type/graph/MessageGraphNodeMove.h
		utility/messaging/type/graph/MessageScrollGraph.h
		utility/messaging/type/graph/MessageSaveAsImage.h

		utility/messaging/type/history/MessageHistoryToPosition.h
		utility/messaging/type/history/MessageHistoryRedo.h
		utility/messaging/type/history/MessageHistoryUndo.h

		utility/messaging/type/indexing/MessageIndexingFinished.h
		utility/messaging/type/indexing/MessageIndexingInterrupted.h
		utility/messaging/type/indexing/MessageIndexingShowDialog.h
		utility/messaging/type/indexing/MessageIndexingStarted.h
		utility/messaging/type/indexing/MessageIndexingStatus.h

		utility/messaging/type/plugin/MessageIDECreateCDB.h
		utility/messaging/type/plugin/MessageMoveIDECursor.h
		utility/messaging/type/plugin/MessagePingReceived.h
		utility/messaging/type/plugin/MessagePluginPortChange.h

		utility/messaging/type/search/MessageFind.h
		utility/messaging/type/search/MessageSearch.h
		utility/messaging/type/search/MessageSearchAutocomplete.h

		utility/messaging/type/tab/MessageTabClose.h
		utility/messaging/type/tab/MessageTabOpen.h
		utility/messaging/type/tab/MessageTabOpenWith.h
		utility/messaging/type/tab/MessageTabSelect.h
		utility/messaging/type/tab/MessageTabState.h

		utility/messaging/type/MessageActivateWindow.h
		utility/messaging/type/MessageClearStatusView.h
		utility/messaging/type/MessageCloseProject.h
		utility/messaging/type/MessageFlushUpdates.h
		utility/messaging/type/MessageLoadProject.h
		utility/messaging/type/MessageLogFilterChanged.h
		utility/messaging/type/MessageProjectEdit.h
		utility/messaging/type/MessageProjectNew.h
		utility/messaging/type/MessageQuitApplication.h
		utility/messaging/type/MessageRefresh.h
		utility/messaging/type/MessageRefreshUI.h
		utility/messaging/type/MessageRefreshUIState.h
		utility/messaging/type/MessageResetZoom.h
		utility/messaging/type/MessageShowStatus.h
		utility/messaging/type/MessageStatus.cpp
		utility/messaging/type/MessageStatus.h
		utility/messaging/type/MessageStatusFilterChanged.h
		utility/messaging/type/MessageSwitchColorScheme.h
		utility/messaging/type/MessageTextEncodingChanged.h
		utility/messaging/type/MessageTooltipHide.h
		utility/messaging/type/MessageTooltipShow.h
		utility/messaging/type/MessageWindowChanged.h
		utility/messaging/type/MessageWindowClosed.h
		utility/messaging/type/MessageWindowFocus.h
		utility/messaging/type/MessageZoom.h

		utility/messaging/Message.h
		utility/messaging/MessageBase.cpp
		utility/messaging/MessageBase.h
		utility/messaging/MessageFilter.h
		utility/messaging/MessageListener.h
		utility/messaging/MessageListenerBase.cpp
		utility/messaging/MessageListenerBase.h
		utility/messaging/MessageQueue.cpp
		utility/messaging/MessageQueue.h

		utility/scheduling/Blackboard.cpp
		utility/scheduling/Blackboard.h
		utility/scheduling/Task.cpp
		utility/scheduling/Task.h
		utility/scheduling/TaskDecorator.cpp
		utility/scheduling/TaskDecorator.h
		utility/scheduling/TaskDecoratorRepeat.cpp
		utility/scheduling/TaskDecoratorRepeat.h
		utility/scheduling/TaskDecoratorDelay.cpp
		utility/scheduling/TaskDecoratorDelay.h
		utility/scheduling/TaskFindKeyOnBlackboard.cpp
		utility/scheduling/TaskFindKeyOnBlackboard.h
		utility/scheduling/TaskGroup.cpp
		utility/scheduling/TaskGroup.h
		utility/scheduling/TaskGroupParallel.cpp
		utility/scheduling/TaskGroupParallel.h
		utility/scheduling/TaskGroupSelector.cpp
		utility/scheduling/TaskGroupSelector.h
		utility/scheduling/TaskGroupSequence.cpp
		utility/scheduling/TaskGroupSequence.h
		utility/scheduling/TaskLambda.cpp
		utility/scheduling/TaskLambda.h
		utility/scheduling/TaskManager.cpp
		utility/scheduling/TaskManager.h
		utility/scheduling/TaskReturnSuccessIf.h
		utility/scheduling/TaskRunner.cpp
		utility/scheduling/TaskRunner.h
		utility/scheduling/TaskScheduler.cpp
		utility/scheduling/TaskScheduler.h
		utility/scheduling/TaskSetValue.h

		utility/text/TextAccess.cpp
		utility/text/TextAccess.h
		utility/text/TextCodec.cpp
		utility/text/TextCodec.h

		utility/ConfigManager.cpp
		utility/ConfigManager.h
		utility/ErrorHelpCallback.cpp
		utility/ErrorHelpCallback.h
		utility/ResourceProvider.cpp
		utility/ResourceProvider.h
		utility/ThreadFunctor.cpp
		utility/ThreadFunctor.h
		utility/Id.cpp
		utility/Id.h
		utility/LoopThread.h 
		utility/LoopThread.cpp
		utility/LowMemoryStringMap.h
		utility/OrderedCache.h
		utility/Platform.cpp
		utility/Platform.h
		utility/Property.h
		utility/ScopedFunctor.cpp
		utility/ScopedFunctor.h
		utility/ScopedSwitcher.h
		utility/SingleValueCache.h
		utility/TimeStamp.cpp
		utility/TimeStamp.h
		utility/Tree.h
		utility/UnorderedCache.h
		utility/Version.cpp
		utility/Version.h
		utility/tracing.cpp
		utility/tracing.h
		utility/types.h
		utility/path_detector/CombinedPathDetector.cpp
		utility/path_detector/CombinedPathDetector.h
		utility/path_detector/PathDetector.cpp
		utility/path_detector/PathDetector.h
		utility/PluginManager.cpp
		utility/PluginManager.h
		utility/utilityApp.cpp
		utility/utilityApp.h
		utility/utilityPathDetection.cpp
		utility/utilityPathDetection.h
		utility/utility.cpp
		utility/utility.h
		utility/utilityEnum.h
		utility/utilityMainFunction.cpp
		utility/utilityMainFunction.h
		utility/utilityString.cpp
		utility/utilityString.h
		utility/utilityUuid.cpp
		utility/utilityUuid.h
		utility/utilityXml.cpp
		utility/utilityXml.h
	)
	set_target_properties(Sourcetrail_lib PROPERTIES WINDOWS_EXPORT_ALL_SYMBOLS ON)
	target_compile_definitions(Sourcetrail_lib
		PUBLIC SOURCETRAIL_SHARED
		PRIVATE SOURCETRAIL_LIB_EXPORTS
	)
else()
	add_library(Sourcetrail_lib STATIC
		${CMAKE_CURRENT_BINARY_DIR}/language_packages.h
		${CMAKE_CURRENT_BINARY_DIR}/productVersion.h

		app/paths/AppPath.cpp
		app/paths/AppPath.h
		app/paths/ResourcePaths.cpp
		app/paths/ResourcePaths.h
		app/paths/UserPaths.cpp
		app/paths/UserPaths.h

		app/Application.cpp
		app/Application.h
		app/ApplicationView.cpp
		app/ApplicationView.h
		app/LanguagePackage.h
		app/LanguagePackageManager.cpp
		app/LanguagePackageManager.h



		utility/messaging/type/code/CodeScrollParams.h
		utility/messaging/type/code/CodeSnippetParams.cpp
		utility/messaging/type/code/CodeSnippetParams.h

		app/DialogView.cpp
		app/DialogView.h

		utility/messaging/TabIds.cpp
		utility/messaging/TabIds.h

		data/bookmark/Bookmark.cpp
		data/bookmark/Bookmark.h
		data/bookmark/BookmarkCategory.cpp
		data/bookmark/BookmarkCategory.h
		data/bookmark/EdgeBookmark.cpp
		data/bookmark/EdgeBookmark.h
		data/bookmark/NodeBookmark.cpp
		data/bookmark/NodeBookmark.h

		data/fulltextsearch/FullTextSearchIndex.cpp
		data/fulltextsearch/FullTextSearchIndex.h
		data/fulltextsearch/SuffixArray.cpp
		data/fulltextsearch/SuffixArray.h

		data/graph/token_component/TokenComponent.cpp
		data/graph/token_component/TokenComponent.h
		data/graph/token_component/TokenComponentAbstraction.cpp
		data/graph/token_component/TokenComponentAbstraction.h
		data/graph/token_component/TokenComponentAccess.cpp
		data/graph/token_component/TokenComponentAccess.h
		data/graph/token_component/TokenComponentBundledEdges.cpp
		data/graph/token_component/TokenComponentBundledEdges.h
		data/graph/token_component/TokenComponentConst.cpp
		data/graph/token_component/TokenComponentConst.h
		data/graph/token_component/TokenComponentFilePath.cpp
		data/graph/token_component/TokenComponentFilePath.h
		data/graph/token_component/TokenComponentInheritanceChain.h
		data/graph/token_component/TokenComponentIsAmbiguous.h
		data/graph/token_component/TokenComponentStatic.cpp
		data/graph/token_component/TokenComponentStatic.h

		data/graph/Edge.cpp
		data/graph/Edge.h
		data/graph/ElementComponentKind.cpp
		data/graph/ElementComponentKind.h
		data/graph/Graph.cpp
		data/graph/Graph.h
		data/graph/Node.cpp
		data/graph/Node.h
		data/graph/Token.cpp
		data/graph/Token.h

		data/indexer/interprocess/shared_types/SharedIndexerCommand.cpp
		data/indexer/interprocess/shared_types/SharedIndexerCommand.h
		data/indexer/interprocess/shared_types/SharedIntermediateStorage.cpp
		data/indexer/interprocess/shared_types/SharedIntermediateStorage.h
		data/indexer/interprocess/shared_types/SharedStorageTypes.h

		data/indexer/interprocess/BaseInterprocessDataManager.cpp
		data/indexer/interprocess/BaseInterprocessDataManager.h
		data/indexer/interprocess/InterprocessIndexer.cpp
		data/indexer/interprocess/InterprocessIndexer.h
		data/indexer/interprocess/InterprocessIndexerCommandManager.cpp
		data/indexer/interprocess/InterprocessIndexerCommandManager.h
		data/indexer/interprocess/InterprocessIndexingStatusManager.cpp
		data/indexer/interprocess/InterprocessIndexingStatusManager.h
		data/indexer/interprocess/InterprocessIntermediateStorageManager.cpp
		data/indexer/interprocess/InterprocessIntermediateStorageManager.h

		data/indexer/CombinedIndexerCommandProvider.cpp
		data/indexer/CombinedIndexerCommandProvider.h
		data/indexer/Indexer.h
		data/indexer/IndexerBase.cpp
		data/indexer/IndexerBase.h
		data/indexer/IndexerCommand.cpp
		data/indexer/IndexerCommand.h
		data/indexer/IndexerCommandCustom.cpp
		data/indexer/IndexerCommandCustom.h
		data/indexer/IndexerCommandProvider.cpp
		data/indexer/IndexerCommandProvider.h
		data/indexer/IndexerCommandType.cpp
		data/indexer/IndexerCommandType.h
		data/indexer/IndexerComposite.cpp
		data/indexer/IndexerComposite.h
		data/indexer/IndexerStateInfo.h
		data/indexer/MemoryIndexerCommandProvider.cpp
		data/indexer/MemoryIndexerCommandProvider.h
		data/indexer/IndexingProgress.cpp
		data/indexer/IndexingProgress.h
		data/indexer/TaskBuildIndex.cpp
		data/indexer/TaskBuildIndex.h
		data/indexer/TaskExecuteCustomCommands.cpp
		data/indexer/TaskExecuteCustomCommands.h
		data/indexer/TaskFillIndexerCommandQueue.cpp
		data/indexer/TaskFillIndexerCommandQueue.h

		data/location/LocationType.cpp
		data/location/LocationType.h
		data/location/SourceLocation.cpp
		data/location/SourceLocation.h
		data/location/SourceLocationCollection.cpp
		data/location/SourceLocationCollection.h
		data/location/SourceLocationFile.cpp
		data/location/SourceLocationFile.h

		data/name/NameDelimiterType.cpp
		data/name/NameDelimiterType.h
		data/name/NameElement.cpp
		data/name/NameElement.h
		data/name/NameHierarchy.cpp
		data/name/NameHierarchy.h

		data/parser/AccessKind.cpp
		data/parser/AccessKind.h
		data/parser/ParseLocation.cpp
		data/parser/ParseLocation.h
		data/parser/Parser.cpp
		data/parser/Parser.h
		data/parser/ParserClient.h
		data/parser/ParserClientImpl.cpp
		data/parser/ParserClientImpl.h
		data/parser/ReferenceKind.cpp
		data/parser/ReferenceKind.h
		data/parser/SymbolKind.cpp
		data/parser/SymbolKind.h
		data/parser/TaskParseWrapper.cpp
		data/parser/TaskParseWrapper.h

		data/search/SearchIndex.cpp
		data/search/SearchIndex.h
		data/search/SearchMatch.cpp
		data/search/SearchMatch.h

		data/storage/sqlite/SqliteBookmarkStorage.cpp
		data/storage/sqlite/SqliteBookmarkStorage.h
		data/storage/sqlite/SqliteDatabaseIndex.cpp
		data/storage/sqlite/SqliteDatabaseIndex.h
		data/storage/sqlite/SqliteIndexStorage.cpp
		data/storage/sqlite/SqliteIndexStorage.h
		data/storage/sqlite/SqliteStorage.cpp
		data/storage/sqlite/SqliteStorage.h

		data/storage/type/StorageBookmarkCategory.h
		data/storage/type/StorageBookmark.h
		data/storage/type/StorageBookmarkedEdge.h
		data/storage/type/StorageBookmarkedNode.h
		data/storage/type/StorageComponentAccess.h
		data/storage/type/StorageEdge.h
		data/storage/type/StorageElementComponent.h
		data/storage/type/StorageError.h
		data/storage/type/StorageFile.h
		data/storage/type/StorageLocalSymbol.h
		data/storage/type/StorageNode.h
		data/storage/type/StorageOccurrence.h
		data/storage/type/StorageSourceLocation.h
		data/storage/type/StorageSymbol.h

		data/storage/IntermediateStorage.cpp
		data/storage/IntermediateStorage.h
		data/storage/PersistentStorage.cpp
		data/storage/PersistentStorage.h
		data/storage/Storage.cpp
		data/storage/Storage.h
		data/storage/StorageAccess.h
		data/storage/StorageAccessProxy.cpp
		data/storage/StorageAccessProxy.h
		data/storage/StorageCache.cpp
		data/storage/StorageCache.h
		data/storage/StorageProvider.cpp
		data/storage/StorageProvider.h
		data/storage/StorageStats.h

		data/tooltip/TooltipInfo.h
		data/tooltip/TooltipOrigin.h

		data/DefinitionKind.cpp
		data/DefinitionKind.h
		data/ErrorCountInfo.h
		data/ErrorFilter.h
		data/ErrorInfo.h
		data/GroupType.cpp
		data/GroupType.h
		data/HierarchyCache.cpp
		data/HierarchyCache.h
		data/NodeKind.cpp
		data/NodeKind.h
		data/NodeType.cpp
		data/NodeType.h
		data/NodeTypeSet.cpp
		data/NodeTypeSet.h
		data/TaskCleanStorage.cpp
		data/TaskCleanStorage.h
		data/TaskFinishParsing.cpp
		data/TaskFinishParsing.h
		data/TaskInjectStorage.cpp
		data/TaskInjectStorage.h
		data/TaskMergeStorages.cpp
		data/TaskMergeStorages.h

		project/Project.cpp
		project/Project.h
		project/RefreshInfo.h
		project/RefreshInfo.cpp
		project/RefreshInfoGenerator.h
		project/RefreshInfoGenerator.cpp
		project/SourceGroup.cpp
		project/SourceGroup.h
		project/SourceGroupCustomCommand.cpp
		project/SourceGroupCustomCommand.h
		project/SourceGroupFactory.cpp
		project/SourceGroupFactory.h
		project/SourceGroupFactoryModule.cpp
		project/SourceGroupFactoryModule.h
		project/SourceGroupFactoryModuleCustom.cpp
		project/SourceGroupFactoryModuleCustom.h
		project/SourceGroupFactoryModuleProxy.cpp
		project/SourceGroupFactoryModuleProxy.h
		project/SourceGroupProxy.cpp
		project/SourceGroupProxy.h

		settings/source_group/component/SourceGroupSettingsWithCustomCommand.cpp
		settings/source_group/component/SourceGroupSettingsWithCustomCommand.h
		settings/source_group/component/SourceGroupSettingsWithExcludeFilters.cpp
		settings/source_group/component/SourceGroupSettingsWithExcludeFilters.h
		settings/source_group/component/SourceGroupSettingsWithSourceExtensions.cpp
		settings/source_group/component/SourceGroupSettingsWithSourceExtensions.h
		settings/source_group/component/SourceGroupSettingsWithSourceExtensionsEmpty.h
		settings/source_group/component/SourceGroupSettingsWithSourcePaths.cpp
		settings/source_group/component/SourceGroupSettingsWithSourcePaths.h

		settings/source_group/type/SourceGroupSettingsUnloadable.cpp
		settings/source_group/type/SourceGroupSettingsUnloadable.h

		settings/source_group/SourceGroupSettings.cpp
		settings/source_group/SourceGroupSettings.h
		settings/source_group/SourceGroupSettingsBase.h
		settings/source_group/SourceGroupSettingsWithComponents.h
		settings/source_group/SourceGroupStatusType.cpp
		settings/source_group/SourceGroupStatusType.h
		settings/source_group/SourceGroupType.cpp
		settings/source_group/SourceGroupTypeBuiltins.cpp
		settings/source_group/SourceGroupTypeRegistry.cpp
		settings/source_group/SourceGroupTypeSettingsFactories.cpp
		settings/source_group/SourceGroupTypeRegistry.h
		settings/source_group/SourceGroupType.h

		settings/source_group/component/cxx/SourceGroupSettingsWithCppStandard.cpp
		settings/source_group/component/cxx/SourceGroupSettingsWithCppStandard.h
		settings/source_group/component/cxx/SourceGroupSettingsWithCStandard.cpp
		settings/source_group/component/cxx/SourceGroupSettingsWithCStandard.h
		settings/source_group/component/cxx/SourceGroupSettingsWithCxxCdbPath.cpp
		settings/source_group/component/cxx/SourceGroupSettingsWithCxxCdbPath.h
		settings/source_group/component/cxx/SourceGroupSettingsWithCxxCodeblocksPath.cpp
		settings/source_group/component/cxx/SourceGroupSettingsWithCxxCodeblocksPath.h
		settings/source_group/component/cxx/SourceGroupSettingsWithCxxCrossCompilationOptions.cpp
		settings/source_group/component/cxx/SourceGroupSettingsWithCxxCrossCompilationOptions.h
		settings/source_group/component/cxx/SourceGroupSettingsWithCxxPathsAndFlags.cpp
		settings/source_group/component/cxx/SourceGroupSettingsWithCxxPathsAndFlags.h
		settings/source_group/component/cxx/SourceGroupSettingsWithCxxPchOptions.cpp
		settings/source_group/component/cxx/SourceGroupSettingsWithCxxPchOptions.h
		settings/source_group/component/cxx/SourceGroupSettingsWithIndexedHeaderPaths.cpp
		settings/source_group/component/cxx/SourceGroupSettingsWithIndexedHeaderPaths.h
		settings/source_group/component/cxx/SourceGroupSettingsWithSourceExtensionsC.h
		settings/source_group/component/cxx/SourceGroupSettingsWithSourceExtensionsCpp.h

		settings/source_group/type/SourceGroupSettingsCEmpty.h
		settings/source_group/type/SourceGroupSettingsCppEmpty.h
		settings/source_group/type/SourceGroupSettingsCustomCommand.h
		settings/source_group/type/SourceGroupSettingsCxxCdb.h
		settings/source_group/type/SourceGroupSettingsCxxCodeblocks.h

		settings/source_group/component/java/SourceGroupSettingsWithClasspath.cpp
		settings/source_group/component/java/SourceGroupSettingsWithClasspath.h
		settings/source_group/component/java/SourceGroupSettingsWithJavaGradle.cpp
		settings/source_group/component/java/SourceGroupSettingsWithJavaGradle.h
		settings/source_group/component/java/SourceGroupSettingsWithJavaMaven.cpp
		settings/source_group/component/java/SourceGroupSettingsWithJavaMaven.h
		settings/source_group/component/java/SourceGroupSettingsWithJavaStandard.cpp
		settings/source_group/component/java/SourceGroupSettingsWithJavaStandard.h
		settings/source_group/component/java/SourceGroupSettingsWithSourceExtensionsJava.h

		settings/source_group/type/SourceGroupSettingsJavaEmpty.h
		settings/source_group/type/SourceGroupSettingsJavaGradle.h
		settings/source_group/type/SourceGroupSettingsJavaMaven.h

		settings/ToolChain.cpp
		settings/ToolChain.h
		settings/ApplicationSettings.cpp
		settings/IndexingSettings.cpp
		settings/IndexingSettings.h
		settings/ApplicationSettings.h
		settings/ApplicationSettingsPrefiller.cpp
		settings/ApplicationSettingsPrefiller.h
		settings/LanguageType.cpp
		settings/LanguageType.h
		settings/LanguageRegistry.cpp
		settings/LanguageRegistry.h
		settings/ProjectSettings.cpp
		settings/ProjectSettings.h
		settings/Settings.cpp
		settings/Settings.h

		utility/commandline/CommandlineHelper.cpp
		utility/commandline/CommandlineHelper.h
		utility/commandline/CommandLineParser.cpp
		utility/commandline/CommandLineParser.h
		utility/commandline/CliOptionRegistry.cpp
		utility/commandline/CliOptionRegistry.h

		utility/commandline/commands/CommandlineCommand.cpp
		utility/commandline/commands/CommandlineCommand.h
		utility/commandline/commands/CommandlineCommandConfig.cpp
		utility/commandline/commands/CommandlineCommandConfig.h
		utility/commandline/commands/CommandlineCommandIndex.cpp
		utility/commandline/commands/CommandlineCommandIndex.h

		utility/file/FileInfo.cpp
		utility/file/FileInfo.h
		utility/file/FileManager.cpp
		utility/file/FileManager.h
		utility/file/FilePath.cpp
		utility/file/FilePath.h
		utility/file/FilePathFilter.cpp
		utility/file/FilePathFilter.h
		utility/file/FileRegister.cpp
		utility/file/FileRegister.h
		utility/file/FileSystem.cpp
		utility/file/FileSystem.h
		utility/file/FileTree.cpp
		utility/file/FileTree.h
		utility/file/utilityFile.cpp
		utility/file/utilityFile.h

		utility/interprocess/SharedMemory.cpp
		utility/interprocess/SharedMemory.h
		utility/interprocess/SharedMemoryGarbageCollector.cpp
		utility/interprocess/SharedMemoryGarbageCollector.h

		utility/logging/ConsoleLogger.cpp
		utility/logging/ConsoleLogger.h
		utility/logging/FileLogger.cpp
		utility/logging/FileLogger.h
		utility/logging/Logger.cpp
		utility/logging/Logger.h
		utility/logging/logging.h
		utility/logging/LogManager.cpp
		utility/logging/LogManager.h
		utility/logging/LogManagerImplementation.cpp
		utility/logging/LogManagerImplementation.h
		utility/logging/LogMessage.h
		utility/logging/LogMessage.cpp

		utility/math/Color.h
		utility/math/MatrixBase.h
		utility/math/MatrixDynamicBase.h
		utility/math/Vector2.h
		utility/math/Vector4.h
		utility/math/VectorBase.h

		utility/messaging/filter_types/MessageFilterErrorCountUpdate.h
		utility/messaging/filter_types/MessageFilterFocusInOut.h
		utility/messaging/filter_types/MessageFilterSearchAutocomplete.h

		utility/messaging/type/activation/MessageActivateBase.h
		utility/messaging/type/activation/MessageActivateErrors.h
		utility/messaging/type/activation/MessageActivateFullTextSearch.h
		utility/messaging/type/activation/MessageActivateLegend.h
		utility/messaging/type/activation/MessageActivateOverview.h
		utility/messaging/type/activation/MessageActivateTokens.h
		utility/messaging/type/activation/MessageActivateTrail.h

		utility/messaging/type/bookmark/MessageBookmarkActivate.h
		utility/messaging/type/bookmark/MessageBookmarkBrowse.h
		utility/messaging/type/bookmark/MessageBookmarkButtonState.h
		utility/messaging/type/bookmark/MessageBookmarkCreate.h
		utility/messaging/type/bookmark/MessageBookmarkDelete.h
		utility/messaging/type/bookmark/MessageBookmarkEdit.h

		utility/messaging/type/code/MessageActivateFile.h
		utility/messaging/type/code/MessageActivateLocalSymbols.h
		utility/messaging/type/code/MessageActivateSourceLocations.h
		utility/messaging/type/code/MessageActivateTokenIds.h
		utility/messaging/type/code/MessageChangeFileView.h
		utility/messaging/type/code/MessageCodeReference.h
		utility/messaging/type/code/MessageCodeShowDefinition.h
		utility/messaging/type/code/MessageScrollCode.h
		utility/messaging/type/code/MessageScrollToLine.h
		utility/messaging/type/code/MessageShowReference.h
		utility/messaging/type/code/MessageShowScope.h

		utility/messaging/type/custom_trail/MessageCustomTrailShow.h

		utility/messaging/type/error/MessageErrorCountClear.h
		utility/messaging/type/error/MessageErrorCountUpdate.h
		utility/messaging/type/error/MessageErrorsAll.h
		utility/messaging/type/error/MessageErrorsForFile.h
		utility/messaging/type/error/MessageErrorsHelpMessage.h
		utility/messaging/type/error/MessageShowError.h

		utility/messaging/type/focus/MessageFocusChanged.h
		utility/messaging/type/focus/MessageFocusedSearchView.h
		utility/messaging/type/focus/MessageFocusIn.h
		utility/messaging/type/focus/MessageFocusOut.h
		utility/messaging/type/focus/MessageFocusView.h

		utility/messaging/type/graph/MessageActivateEdge.h
		utility/messaging/type/graph/MessageActivateNodes.h
		utility/messaging/type/graph/MessageActivateTrailEdge.h
		utility/messaging/type/graph/MessageDeactivateEdge.h
		utility/messaging/type/graph/MessageGraphNodeBundleSplit.h
		utility/messaging/type/graph/MessageGraphNodeExpand.h
		utility/messaging/type/graph/MessageGraphNodeHide.h
		utility/messaging/type/graph/MessageGraphNodeMove.h
		utility/messaging/type/graph/MessageScrollGraph.h
		utility/messaging/type/graph/MessageSaveAsImage.h

		utility/messaging/type/history/MessageHistoryToPosition.h
		utility/messaging/type/history/MessageHistoryRedo.h
		utility/messaging/type/history/MessageHistoryUndo.h

		utility/messaging/type/indexing/MessageIndexingFinished.h
		utility/messaging/type/indexing/MessageIndexingInterrupted.h
		utility/messaging/type/indexing/MessageIndexingShowDialog.h
		utility/messaging/type/indexing/MessageIndexingStarted.h
		utility/messaging/type/indexing/MessageIndexingStatus.h

		utility/messaging/type/plugin/MessageIDECreateCDB.h
		utility/messaging/type/plugin/MessageMoveIDECursor.h
		utility/messaging/type/plugin/MessagePingReceived.h
		utility/messaging/type/plugin/MessagePluginPortChange.h

		utility/messaging/type/search/MessageFind.h
		utility/messaging/type/search/MessageSearch.h
		utility/messaging/type/search/MessageSearchAutocomplete.h

		utility/messaging/type/tab/MessageTabClose.h
		utility/messaging/type/tab/MessageTabOpen.h
		utility/messaging/type/tab/MessageTabOpenWith.h
		utility/messaging/type/tab/MessageTabSelect.h
		utility/messaging/type/tab/MessageTabState.h

		utility/messaging/type/MessageActivateWindow.h
		utility/messaging/type/MessageClearStatusView.h
		utility/messaging/type/MessageCloseProject.h
		utility/messaging/type/MessageFlushUpdates.h
		utility/messaging/type/MessageLoadProject.h
		utility/messaging/type/MessageLogFilterChanged.h
		utility/messaging/type/MessageProjectEdit.h
		utility/messaging/type/MessageProjectNew.h
		utility/messaging/type/MessageQuitApplication.h
		utility/messaging/type/MessageRefresh.h
		utility/messaging/type/MessageRefreshUI.h
		utility/messaging/type/MessageRefreshUIState.h
		utility/messaging/type/MessageResetZoom.h
		utility/messaging/type/MessageShowStatus.h
		utility/messaging/type/MessageStatus.cpp
		utility/messaging/type/MessageStatus.h
		utility/messaging/type/MessageStatusFilterChanged.h
		utility/messaging/type/MessageSwitchColorScheme.h
		utility/messaging/type/MessageTextEncodingChanged.h
		utility/messaging/type/MessageTooltipHide.h
		utility/messaging/type/MessageTooltipShow.h
		utility/messaging/type/MessageWindowChanged.h
		utility/messaging/type/MessageWindowClosed.h
		utility/messaging/type/MessageWindowFocus.h
		utility/messaging/type/MessageZoom.h

		utility/messaging/Message.h
		utility/messaging/MessageBase.cpp
		utility/messaging/MessageBase.h
		utility/messaging/MessageFilter.h
		utility/messaging/MessageListener.h
		utility/messaging/MessageListenerBase.cpp
		utility/messaging/MessageListenerBase.h
		utility/messaging/MessageQueue.cpp
		utility/messaging/MessageQueue.h

		utility/scheduling/Blackboard.cpp
		utility/scheduling/Blackboard.h
		utility/scheduling/Task.cpp
		utility/scheduling/Task.h
		utility/scheduling/TaskDecorator.cpp
		utility/scheduling/TaskDecorator.h
		utility/scheduling/TaskDecoratorRepeat.cpp
		utility/scheduling/TaskDecoratorRepeat.h
		utility/scheduling/TaskDecoratorDelay.cpp
		utility/scheduling/TaskDecoratorDelay.h
		utility/scheduling/TaskFindKeyOnBlackboard.cpp
		utility/scheduling/TaskFindKeyOnBlackboard.h
		utility/scheduling/TaskGroup.cpp
		utility/scheduling/TaskGroup.h
		utility/scheduling/TaskGroupParallel.cpp
		utility/scheduling/TaskGroupParallel.h
		utility/scheduling/TaskGroupSelector.cpp
		utility/scheduling/TaskGroupSelector.h
		utility/scheduling/TaskGroupSequence.cpp
		utility/scheduling/TaskGroupSequence.h
		utility/scheduling/TaskLambda.cpp
		utility/scheduling/TaskLambda.h
		utility/scheduling/TaskManager.cpp
		utility/scheduling/TaskManager.h
		utility/scheduling/TaskReturnSuccessIf.h
		utility/scheduling/TaskRunner.cpp
		utility/scheduling/TaskRunner.h
		utility/scheduling/TaskScheduler.cpp
		utility/scheduling/TaskScheduler.h
		utility/scheduling/TaskSetValue.h

		utility/text/TextAccess.cpp
		utility/text/TextAccess.h
		utility/text/TextCodec.cpp
		utility/text/TextCodec.h

		utility/ConfigManager.cpp
		utility/ConfigManager.h
		utility/ErrorHelpCallback.cpp
		utility/ErrorHelpCallback.h
		utility/ResourceProvider.cpp
		utility/ResourceProvider.h
		utility/ThreadFunctor.cpp
		utility/ThreadFunctor.h
		utility/Id.cpp
		utility/Id.h
		utility/LoopThread.h 
		utility/LoopThread.cpp
		utility/LowMemoryStringMap.h
		utility/OrderedCache.h
		utility/Platform.cpp
		utility/Platform.h
		utility/Property.h
		utility/ScopedFunctor.cpp
		utility/ScopedFunctor.h
		utility/ScopedSwitcher.h
		utility/SingleValueCache.h
		utility/TimeStamp.cpp
		utility/TimeStamp.h
		utility/Tree.h
		utility/UnorderedCache.h
		utility/Version.cpp
		utility/Version.h
		utility/tracing.cpp
		utility/tracing.h
		utility/types.h
		utility/path_detector/CombinedPathDetector.cpp
		utility/path_detector/CombinedPathDetector.h
		utility/path_detector/PathDetector.cpp
		utility/path_detector/PathDetector.h
		utility/PluginManager.cpp
		utility/PluginManager.h
		utility/utilityApp.cpp
		utility/utilityApp.h
		utility/utilityPathDetection.cpp
		utility/utilityPathDetection.h
		utility/utility.cpp
		utility/utility.h
		utility/utilityEnum.h
		utility/utilityMainFunction.cpp
		utility/utilityMainFunction.h
		utility/utilityString.cpp
		utility/utilityString.h
		utility/utilityUuid.cpp
		utility/utilityUuid.h
		utility/utilityXml.cpp
		utility/utilityXml.h
	)
	# The static core is also linked into the shared sourcetrail_api library
	# (src/lib_api), which needs position-independent code on Linux.
	set_target_properties(Sourcetrail_lib PROPERTIES POSITION_INDEPENDENT_CODE ON)
endif()


setDefaultTargetOptions(Sourcetrail_lib)

# Compile several translation units per compiler invocation to amortize header
# parsing and compiler startup. Batch size 8 keeps the risk of anonymous
# namespace collisions across unrelated files low.
set_target_properties(Sourcetrail_lib PROPERTIES
	UNITY_BUILD ON
	UNITY_BUILD_BATCH_SIZE 8
)

# Precompile the standard headers shared by most translation units. This is
# deliberately limited to the standard library: own headers change often and
# would invalidate the PCH on nearly every edit.
target_precompile_headers(Sourcetrail_lib
	PRIVATE
		<algorithm>
		<atomic>
		<chrono>
		<cstdint>
		<cstdlib>
		<cstring>
		<functional>
		<map>
		<memory>
		<mutex>
		<set>
		<sstream>
		<string>
		<thread>
		<unordered_map>
		<unordered_set>
		<utility>
		<vector>
)

target_include_directories(Sourcetrail_lib
	PUBLIC
		app/paths
		app
		data/bookmark
		data/fulltextsearch
		data/graph/token_component
		data/graph
		data/indexer/interprocess/shared_types
		data/indexer/interprocess
		data/indexer
		data/location
		data/name
		data/parser
		data/search
		data/storage/sqlite
		data/storage/type
		data/storage
		data/tooltip
		data
		plugin
		project
		settings/source_group/component
		settings/source_group/component/cxx
		settings/source_group/component/java
		settings/source_group/type
		settings/source_group
		settings
		utility/commandline
		utility/commandline/commands
		utility/file
		utility/interprocess
		utility/logging
		utility/math
		utility/messaging/filter_types
		utility/messaging/type/activation
		utility/messaging/type/bookmark
		utility/messaging/type/code
		utility/messaging/type/custom_trail
		utility/messaging/type/error
		utility/messaging/type/focus
		utility/messaging/type/graph
		utility/messaging/type/history
		utility/messaging/type/indexing
		utility/messaging/type/plugin
		utility/messaging/type/search
		utility/messaging/type/tab
		utility/messaging/type
		utility/messaging
		utility/scheduling
		utility/text
		utility/path_detector
		utility
)

	target_sources(Sourcetrail_lib PRIVATE
		project/SourceGroupFactoryModulePython.cpp
		project/SourceGroupFactoryModulePython.h
		project/SourceGroupFactoryModuleOdin.cpp
		project/SourceGroupFactoryModuleOdin.h
		project/OdinPlugin.cpp
		project/OdinPlugin.h
		project/SourceGroupFactoryModuleScip.cpp
		project/SourceGroupFactoryModuleScip.h
		project/ScipPlugin.cpp
		project/ScipPlugin.h
		project/CorePlugin.cpp
		project/CorePlugin.h
		project/CliPlugin.cpp
		project/CliPlugin.h
		project/Bootstrap.cpp
		project/Bootstrap.h
		plugin/PluginHost.cpp
		settings/source_group/type/SourceGroupSettingsPythonEmpty.cpp
		settings/source_group/type/SourceGroupSettingsPythonEmpty.h
		settings/source_group/type/SourceGroupSettingsOdinEmpty.cpp
		settings/source_group/type/SourceGroupSettingsOdinEmpty.h
		settings/source_group/type/SourceGroupSettingsScip.cpp
		settings/source_group/type/SourceGroupSettingsScip.h
	)

if (BUILD_CXX_LANGUAGE_PACKAGE)
	target_sources(Sourcetrail_lib
		PRIVATE
			utility/path_detector/cxx_header/CxxFrameworkPathDetector.cpp
			utility/path_detector/cxx_header/CxxFrameworkPathDetector.h
			utility/path_detector/cxx_header/CxxHeaderPathDetector.cpp
			utility/path_detector/cxx_header/CxxHeaderPathDetector.h
			utility/path_detector/cxx_header/CxxVs10To15HeaderPathDetector.cpp
			utility/path_detector/cxx_header/CxxVs10To15HeaderPathDetector.h
			utility/path_detector/cxx_header/CxxVs17ToLatestHeaderPathDetector.cpp
			utility/path_detector/cxx_header/CxxVs17ToLatestHeaderPathDetector.h
			utility/path_detector/cxx_header/utilityCxxHeaderDetection.cpp
			utility/path_detector/cxx_header/utilityCxxHeaderDetection.h
	)
	target_include_directories(Sourcetrail_lib
		PUBLIC
			settings/source_group/component/cxx
			settings/source_group/type
			utility/path_detector/cxx_header
	)
endif()

if (BUILD_JAVA_LANGUAGE_PACKAGE)
	target_sources(Sourcetrail_lib
		PRIVATE
			utility/path_detector/java_runtime/JavaPathDetector.cpp
			utility/path_detector/java_runtime/JavaPathDetector.h
			utility/path_detector/java_runtime/JavaPathDetectorLinuxWindowsMac.h
			utility/path_detector/java_runtime/JavaPathDetectorLinuxWindowsMac.cpp
			utility/path_detector/jre_system_library/JreSystemLibraryPathDetector.cpp
			utility/path_detector/jre_system_library/JreSystemLibraryPathDetector.h
			utility/path_detector/maven_executable/MavenPathDetectorUnixWindows.cpp
			utility/path_detector/maven_executable/MavenPathDetectorUnixWindows.h
	)
	target_include_directories(Sourcetrail_lib
		PUBLIC
			settings/source_group/component/java
			settings/source_group/type
			utility/path_detector/java_runtime
			utility/path_detector/jre_system_library
			utility/path_detector/maven_executable
	)
endif()

target_include_directories(Sourcetrail_lib
	PUBLIC
		.
		"${CMAKE_CURRENT_BINARY_DIR}"
)

target_link_libraries(Sourcetrail_lib
	PUBLIC
		AidKit_lib

		External_lib_tinyxml
		External_lib_cppsqlite3
		External_lib_boost
)

if (UNIX)
	target_link_libraries(Sourcetrail_lib
		PUBLIC
			${CMAKE_DL_LIBS}
			Threads::Threads
	)
endif()


