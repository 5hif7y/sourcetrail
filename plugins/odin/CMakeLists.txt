# The Odin language plugin for Sourcetrail.
#
# Built as part of a Sourcetrail checkout (it is its submodule plugins/odin): it
# links the core (Sourcetrail_lib) and the writer (src/writer) of that checkout.
#
# - sourcetrail_plugin_odin: the Odin source group settings, their factory
#   module and the plugin manifest (makeOdinPluginManifest). No Odin compiler
#   needed.
# - The native indexer (indexer/, Odin), built when an Odin compiler is known
#   (cmake/indexer.cmake).
# - The Python fallback indexer (fallback/), deployed to
#   <app>/data/python/SourcetrailOdinIndexer.

add_library(sourcetrail_plugin_odin STATIC
	src/OdinPlugin.cpp
	src/OdinPlugin.h
	src/SourceGroupFactoryModuleOdin.cpp
	src/SourceGroupFactoryModuleOdin.h
	src/SourceGroupSettingsOdinEmpty.cpp
	src/SourceGroupSettingsOdinEmpty.h
)
target_include_directories(sourcetrail_plugin_odin PUBLIC src)
target_link_libraries(sourcetrail_plugin_odin PUBLIC Sourcetrail_lib)
setDefaultTargetOptions(sourcetrail_plugin_odin)
# Linked into the shared sourcetrail_api library too.
set_target_properties(sourcetrail_plugin_odin PROPERTIES POSITION_INDEPENDENT_CODE ON)

# The Python fallback indexer (fallback/run.py), used when there is no native
# indexer. It imports sourcetraildb.py from the Python plugin's indexer, which
# is deployed next to it in <app>/data/python.
function(copyOdinFallbackIndexer configDir)
	copyDirectory("${CMAKE_CURRENT_SOURCE_DIR}/fallback/" "${CMAKE_BINARY_DIR}/${configDir}/app/data/python/SourcetrailOdinIndexer/")
endfunction()
forEachBuildConfiguration(copyOdinFallbackIndexer)

include(cmake/indexer.cmake)
