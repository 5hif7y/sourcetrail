# The SCIP language plugin for Sourcetrail: Rust (rust-analyzer) and C#
# (scip-dotnet) through SCIP indexes.
#
# Built as part of a Sourcetrail checkout (it is its submodule plugins/scip): it
# links the core (Sourcetrail_lib). The converter (converter/, Rust,
# scip2sourcetrail) builds with cargo against the checkout's writer
# (src/writer); see converter/build.ps1.
#
# - sourcetrail_plugin_scip: the Rust and C# source group settings, their
#   factory module and the plugin manifest (makeScipPluginManifest).

add_library(sourcetrail_plugin_scip STATIC
	src/ScipPlugin.cpp
	src/ScipPlugin.h
	src/SourceGroupFactoryModuleScip.cpp
	src/SourceGroupFactoryModuleScip.h
	src/SourceGroupSettingsScip.cpp
	src/SourceGroupSettingsScip.h
)
target_include_directories(sourcetrail_plugin_scip PUBLIC src)
target_link_libraries(sourcetrail_plugin_scip PUBLIC Sourcetrail_lib)
setDefaultTargetOptions(sourcetrail_plugin_scip)
# Linked into the shared sourcetrail_api library too.
set_target_properties(sourcetrail_plugin_scip PROPERTIES POSITION_INDEPENDENT_CODE ON)
