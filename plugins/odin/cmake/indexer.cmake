# Native Odin indexer (plugins/odin/indexer)
#
# An Odin program that writes the database through the SourcetrailDB writer DLL
# (src/writer). It is built when an Odin compiler is known:
# SOURCETRAIL_ODIN_COMPILER, which .deps/deps.cmake sets when the prebuilt
# dependencies include the "odin" entry of deps/prebuilt.json, or
# -DSOURCETRAIL_ODIN_COMPILER=<path to odin.exe>. The result goes into
# <config>/app/data/odin, where the CLI and the GUI look for it. Without it they
# fall back to the Python Odin indexer (same counts on odin-sample since the
# duplicate edges of external indexers are merged, doc 46).
#
# Windows only: the indexer links the writer's import library
# (sourcetrail_writer.lib), like plugins/odin/indexer/build.ps1.

set(SOURCETRAIL_ODIN_COMPILER "${SOURCETRAIL_ODIN_COMPILER}" CACHE FILEPATH
	"Odin compiler for the native Odin indexer (empty: the indexer is not built)")

if (NOT WIN32 OR NOT SOURCETRAIL_ODIN_COMPILER)
	message(STATUS "Native Odin indexer: not built (no SOURCETRAIL_ODIN_COMPILER); the Python Odin indexer is the fallback")
	return()
endif()
if (NOT EXISTS "${SOURCETRAIL_ODIN_COMPILER}")
	message(FATAL_ERROR "SOURCETRAIL_ODIN_COMPILER does not exist: ${SOURCETRAIL_ODIN_COMPILER}")
endif()
message(STATUS "Native Odin indexer: built with ${SOURCETRAIL_ODIN_COMPILER}")

# The writer is a separate CMake project with its own flags and CRT (it is a
# DLL with a C ABI), so build it as an external project instead of mixing its
# targets into this one.
include(ExternalProject)
set(writerBinaryDir "${CMAKE_BINARY_DIR}/writer")
set(writerDll "${writerBinaryDir}/bin/sourcetrail_writer.dll")
set(writerLib "${writerBinaryDir}/lib/sourcetrail_writer.lib")
ExternalProject_Add(sourcetrail_writer_shim
	SOURCE_DIR "${CMAKE_SOURCE_DIR}/src/writer"
	BINARY_DIR "${writerBinaryDir}"
	CMAKE_ARGS -DCMAKE_BUILD_TYPE=Release
	BUILD_COMMAND "${CMAKE_COMMAND}" --build <BINARY_DIR> --config Release
	INSTALL_COMMAND ""
	BUILD_ALWAYS ON
	BUILD_BYPRODUCTS "${writerDll}" "${writerLib}"
)

# main.odin imports "sourcetrail_writer.lib" relative to its own
# directory: compile a copy of the package with the library next to it, so
# nothing is written into the source tree.
set(odinIndexerWorkDir "${CMAKE_BINARY_DIR}/odin_indexer")
set(odinIndexerExe "${odinIndexerWorkDir}/SourcetrailOdinIndexer.exe")
file(GLOB odinIndexerSources CONFIGURE_DEPENDS "${CMAKE_CURRENT_LIST_DIR}/../indexer/*.odin")
add_custom_command(
	OUTPUT "${odinIndexerExe}"
	COMMAND "${CMAKE_COMMAND}" -E make_directory "${odinIndexerWorkDir}/src"
	COMMAND "${CMAKE_COMMAND}" -E copy_if_different ${odinIndexerSources} "${writerLib}" "${odinIndexerWorkDir}/src/"
	COMMAND "${SOURCETRAIL_ODIN_COMPILER}" build "${odinIndexerWorkDir}/src" "-out:${odinIndexerExe}"
	DEPENDS ${odinIndexerSources} "${writerLib}" sourcetrail_writer_shim
	COMMENT "Building the native Odin indexer"
	VERBATIM
)

makeBuildConfigurationPath("app/data/odin" odinIndexerDataDir)
add_custom_target(odin_indexer ALL
	COMMAND "${CMAKE_COMMAND}" -E make_directory "${odinIndexerDataDir}"
	COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${odinIndexerExe}" "${writerDll}" "${odinIndexerDataDir}"
	DEPENDS "${odinIndexerExe}"
	VERBATIM
)
