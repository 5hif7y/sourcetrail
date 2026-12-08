# The C/C++ language plugin for Sourcetrail.
#
# Built as part of a Sourcetrail checkout (it is its submodule plugins/cxx): it
# links the core (Sourcetrail_lib).
#
# - sourcetrail_plugin_cxx (settings/): the settings of the C/C++ source groups,
#   the detectors of the system header and framework paths, and the manifest
#   "cxx-settings" (makeCxxSettingsPluginManifest) that registers both. Every
#   program needs it to read projects, so it is built without the C/C++ language
#   package too; the detectors are then empty. A shared library next to the
#   shared core: the core, the indexer plugin below and the GUI use one copy.
# - Sourcetrail_lib_cxx (lib/): the indexer, on Clang/LLVM: the plugin "cxx",
#   loaded from app/plugins, or linked into sourcetrail_cli and
#   sourcetrail_indexer with SOURCETRAIL_STATIC_CRT. Only with
#   BUILD_CXX_LANGUAGE_PACKAGE (the root includes cmake/deps/llvm.cmake first).

if(SOURCETRAIL_SHARED_CORE)
	set(sourcetrailCxxSettingsType SHARED)
else()
	set(sourcetrailCxxSettingsType STATIC)
endif()

add_library(sourcetrail_plugin_cxx ${sourcetrailCxxSettingsType}
	settings/CxxSettingsPlugin.cpp
	settings/CxxSettingsPlugin.h
	settings/SourceGroupSettingsCEmpty.h
	settings/SourceGroupSettingsCppEmpty.h
	settings/SourceGroupSettingsCxxCdb.h
	settings/SourceGroupSettingsCxxCodeblocks.h
	settings/SourceGroupSettingsWithCStandard.cpp
	settings/SourceGroupSettingsWithCStandard.h
	settings/SourceGroupSettingsWithCppStandard.cpp
	settings/SourceGroupSettingsWithCppStandard.h
	settings/SourceGroupSettingsWithCxxCdbPath.cpp
	settings/SourceGroupSettingsWithCxxCdbPath.h
	settings/SourceGroupSettingsWithCxxCodeblocksPath.cpp
	settings/SourceGroupSettingsWithCxxCodeblocksPath.h
	settings/SourceGroupSettingsWithCxxCrossCompilationOptions.cpp
	settings/SourceGroupSettingsWithCxxCrossCompilationOptions.h
	settings/SourceGroupSettingsWithCxxPathsAndFlags.cpp
	settings/SourceGroupSettingsWithCxxPathsAndFlags.h
	settings/SourceGroupSettingsWithCxxPchOptions.cpp
	settings/SourceGroupSettingsWithCxxPchOptions.h
	settings/SourceGroupSettingsWithIndexedHeaderPaths.cpp
	settings/SourceGroupSettingsWithIndexedHeaderPaths.h
	settings/SourceGroupSettingsWithSourceExtensionsC.h
	settings/SourceGroupSettingsWithSourceExtensionsCpp.h
	settings/SourceGroupSettingsWithSourceExtensionsCxx.h
	settings/utilityCxxPathDetection.cpp
	settings/utilityCxxPathDetection.h
)
if(BUILD_CXX_LANGUAGE_PACKAGE)
	target_sources(sourcetrail_plugin_cxx
		PRIVATE
			settings/path_detector/CxxFrameworkPathDetector.cpp
			settings/path_detector/CxxFrameworkPathDetector.h
			settings/path_detector/CxxHeaderPathDetector.cpp
			settings/path_detector/CxxHeaderPathDetector.h
			settings/path_detector/CxxVs10To15HeaderPathDetector.cpp
			settings/path_detector/CxxVs10To15HeaderPathDetector.h
			settings/path_detector/CxxVs17ToLatestHeaderPathDetector.cpp
			settings/path_detector/CxxVs17ToLatestHeaderPathDetector.h
			settings/path_detector/utilityCxxHeaderDetection.cpp
			settings/path_detector/utilityCxxHeaderDetection.h
	)
endif()

target_include_directories(sourcetrail_plugin_cxx
	PUBLIC
		settings
		settings/path_detector
)
target_link_libraries(sourcetrail_plugin_cxx PUBLIC Sourcetrail_lib)
setDefaultTargetOptions(sourcetrail_plugin_cxx)
# Linked into the shared sourcetrail_api library too.
set_target_properties(sourcetrail_plugin_cxx PROPERTIES POSITION_INDEPENDENT_CODE ON)
if(SOURCETRAIL_SHARED_CORE)
	set_target_properties(sourcetrail_plugin_cxx PROPERTIES
		OUTPUT_NAME "sourcetrail_cxx_settings"
		WINDOWS_EXPORT_ALL_SYMBOLS ON
	)
	# Next to the executables and the shared core, in <build>/<config>/app.
	setAppOutputDirectory(sourcetrail_plugin_cxx)
endif()

if(BUILD_CXX_LANGUAGE_PACKAGE)
	add_subdirectory(lib)
endif()
