add_executable(Sourcetrail_test
	helper/TestFileRegister.cpp
	helper/TestFileRegister.h
	helper/TestStorage.h
	helper/TestStorage.cpp

	Catch2.hpp
	Catch2.cpp
	test_main.cpp

	CliCommandsTestSuite.cpp
	CommandlineTestSuite.cpp
	ConfigManagerTestSuite.cpp
	CxxIncludeProcessingTestSuite.cpp
	CxxParserTestSuite.cpp
	CxxTypeNameTestSuite.cpp
	FileManagerTestSuite.cpp
	FilePathFilterTestSuite.cpp
	FilePathTestSuite.cpp
	FileSystemTestSuite.cpp
	GraphTestSuite.cpp
	HierarchyCacheTestSuite.cpp
	JavaIndexSampleProjectsTestSuite.cpp
	JavaParserTestSuite.cpp
	LogManagerTestSuite.cpp
	LowMemoryStringMapTestSuite.cpp
	MatrixBaseTestSuite.cpp
	MatrixDynamicBaseTestSuite.cpp
	MessageQueueTestSuite.cpp
	NetworkProtocolHelperTestSuite.cpp
	PlatformTestSuite.cpp
	QtActionsTestSuite.cpp
	QtResourcesTestSuite.cpp
	RefreshInfoGeneratorTestSuite.cpp
	SearchIndexTestSuite.cpp
	ServicesTestSuite.cpp
	SettingsTestSuite.cpp
	SharedMemoryTestSuite.cpp
	SourceGroupTestSuite.cpp
	SourceLocationCollectionTestSuite.cpp
	SqliteBookmarkStorageTestSuite.cpp
	SqliteIndexStorageTestSuite.cpp
	StorageTestSuite.cpp
	TaskSchedulerTestSuite.cpp
	TextAccessTestSuite.cpp
	TextCodecTestSuite.cpp
	UtilityEnumTestSuite.cpp
	UtilityGradleTestSuite.cpp
	UtilityMavenTestSuite.cpp
	ToolChainTestSuite.cpp
	UtilityStringTestSuite.cpp
	Vector2TestSuite.cpp

	Snippet.cpp
)
setDefaultTargetOptions(Sourcetrail_test)

target_include_directories(Sourcetrail_test
	PRIVATE
		helper
)

setTestOutputDirectory(Sourcetrail_test)

# The suites test the GUI and the C/C++ and Java plugins too, which are their
# own libraries since the plugin split (F1-F5). Of the C/C++ plugin they use
# CxxParser and CxxTypeName, the two classes it exports (SOURCETRAIL_CXX_EXPORT).
target_link_libraries(Sourcetrail_test
	PRIVATE
		Sourcetrail_lib
		Sourcetrail_lib_gui
		Sourcetrail_lib_cxx

		Sourcetrail_lib_java
		sourcetrail_plugin_cxx
		sourcetrail_plugin_java
		Sourcetrail_res_gui
		Catch2::Catch2
)

if (WIN32)
	set_target_properties(Sourcetrail_test
		PROPERTIES
			VS_DEBUGGER_WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}/bin/test"
	)
endif ()

# The executable lands in <build>/test, apart from app/: put the DLLs it needs
# next to it (the core, the plugins, Qt, and the ICU and zlib DLLs of the
# prebuilt dependencies), or it does not start (0xc0000135).
deploySourcetrailCore(Sourcetrail_test)
sourcetrailDeployRuntimeDlls(Sourcetrail_test)

# Discover the tests when ctest runs, not as part of the build.
catch_discover_tests(Sourcetrail_test DISCOVERY_MODE PRE_TEST)
