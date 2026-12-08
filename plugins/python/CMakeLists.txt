# The Python language plugin for Sourcetrail.
#
# Built as part of a Sourcetrail checkout (it is its submodule plugins/python):
# it links the core (Sourcetrail_lib).
#
# - sourcetrail_plugin_python: the Python source group settings, their factory
#   module and the plugin manifest (makePythonPluginManifest).
# - indexer/: SourcetrailPythonIndexer, the Python script that indexes (jedi,
#   numbat; see indexer/requirements.txt). The build copies it to
#   <app>/data/python/SourcetrailPythonIndexer, where the Odin plugin's Python
#   fallback also finds its sourcetraildb.py.

add_library(sourcetrail_plugin_python STATIC
	src/PythonPlugin.cpp
	src/PythonPlugin.h
	src/SourceGroupFactoryModulePython.cpp
	src/SourceGroupFactoryModulePython.h
	src/SourceGroupSettingsPythonEmpty.cpp
	src/SourceGroupSettingsPythonEmpty.h
)
target_include_directories(sourcetrail_plugin_python PUBLIC src)
target_link_libraries(sourcetrail_plugin_python PUBLIC Sourcetrail_lib)
setDefaultTargetOptions(sourcetrail_plugin_python)
# Linked into the shared sourcetrail_api library too.
set_target_properties(sourcetrail_plugin_python PROPERTIES POSITION_INDEPENDENT_CODE ON)

function(copyPythonIndexer configDir)
	copyDirectory("${CMAKE_CURRENT_SOURCE_DIR}/indexer/" "${CMAKE_BINARY_DIR}/${configDir}/app/data/python/SourcetrailPythonIndexer/")
endfunction()
forEachBuildConfiguration(copyPythonIndexer)
