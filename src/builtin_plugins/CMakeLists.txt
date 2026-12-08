# The composition root of the language plugins that live in their own
# repositories (plugins/<id>, submodules): it links their libraries and lists
# their manifests for the Bootstrap. The core does not know them.

add_library(sourcetrail_builtin_plugins STATIC
	BuiltinPlugins.cpp
	BuiltinPlugins.h
)
target_include_directories(sourcetrail_builtin_plugins PUBLIC .)
target_link_libraries(sourcetrail_builtin_plugins
	PUBLIC
		Sourcetrail_lib
		sourcetrail_plugin_odin
		sourcetrail_plugin_scip
		sourcetrail_plugin_python
		sourcetrail_plugin_cxx
		sourcetrail_plugin_java
)
setDefaultTargetOptions(sourcetrail_builtin_plugins)
# Linked into the shared sourcetrail_api library too.
set_target_properties(sourcetrail_builtin_plugins PROPERTIES POSITION_INDEPENDENT_CODE ON)
