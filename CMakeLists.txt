cmake_minimum_required(VERSION 3.27)

include(CMakePrintHelpers)

# Prevent Qt Creator from disrupting system builds:
# See: https://www.qt.io/blog/qt-creator-cmake-package-manager-auto-setup
# Note: Can also be disabled via:
# - Preferences > CMake > General > Package manager auto setup
# - Projects > Project Settings > CMake > Package manager auto setup

set(QT_CREATOR_SKIP_PACKAGE_MANAGER_SETUP ON)

###############################################################################
# Dependency source: vcpkg (complete build) or prebuilt (official releases)
###############################################################################

# vcpkg:    the dependencies come from the vcpkg toolchain (built from source, the
#           complete build) or, without the vcpkg toolchain, from the system.
# prebuilt: the dependencies are the official releases listed in deps/prebuilt.json,
#           downloaded and verified by scripts/deps/fetch-prebuilt.{ps1,sh}, which
#           writes .deps/deps.cmake. See BUILD_PREBUILT.md.
set(SOURCETRAIL_DEPS "vcpkg" CACHE STRING "Where the third-party dependencies come from: vcpkg or prebuilt")
set_property(CACHE SOURCETRAIL_DEPS PROPERTY STRINGS vcpkg prebuilt)
if (NOT SOURCETRAIL_DEPS MATCHES "^(vcpkg|prebuilt)$")
	message(FATAL_ERROR "SOURCETRAIL_DEPS must be 'vcpkg' or 'prebuilt', not '${SOURCETRAIL_DEPS}'.")
endif()

if (SOURCETRAIL_DEPS STREQUAL "prebuilt")
	if (CMAKE_TOOLCHAIN_FILE MATCHES "vcpkg.cmake$")
		message(FATAL_ERROR "SOURCETRAIL_DEPS=prebuilt does not use vcpkg: configure without the vcpkg toolchain file.")
	endif()
	set(SOURCETRAIL_DEPS_FILE "${CMAKE_CURRENT_SOURCE_DIR}/.deps/deps.cmake" CACHE FILEPATH "File written by scripts/deps/fetch-prebuilt")
	if (NOT EXISTS "${SOURCETRAIL_DEPS_FILE}")
		message(FATAL_ERROR "'${SOURCETRAIL_DEPS_FILE}' does not exist. Run scripts/deps/fetch-prebuilt.ps1 (Windows) or scripts/deps/fetch-prebuilt.sh first.")
	endif()
	include("${SOURCETRAIL_DEPS_FILE}")
	message(STATUS "Prebuilt Build (${SOURCETRAIL_DEPS_FILE})")
	set(isVcpkgBuild FALSE)
elseif (CMAKE_TOOLCHAIN_FILE MATCHES "vcpkg.cmake$")
	message(STATUS "Vcpkg Build")
	set(isVcpkgBuild TRUE)
else()
	message(STATUS "System Build")
	set(isVcpkgBuild FALSE)
endif()

###############################################################################
# Build options
###############################################################################

# These options are declared before project() because the vcpkg toolchain runs
# inside project() and needs VCPKG_MANIFEST_FEATURES to know which optional
# dependencies to install (see vcpkg.json). The defaults are the embedded
# profile: CLI only, no Qt GUI, no LLVM and no JVM. Desktop features are opt-in.

option(BUILD_GUI "Build the Qt GUI" OFF)
option(BUILD_CXX_LANGUAGE_PACKAGE "Build the C/C++ language package" OFF)
option(BUILD_JAVA_LANGUAGE_PACKAGE "Build the Java language package" OFF)
option(BUILD_PYTHON_LANGUAGE_PACKAGE "Build the Python language package" OFF)
option(BUILD_UNIT_TESTS_PACKAGE "Build unit tests" OFF)
option(BUILD_PLUGIN_CONTEXT_TESTS "Build the standalone plugin context tests" OFF)
option(COPY_SAMPLE_PROJECTS "Copy the sample projects into the app data" OFF)
option(SOURCETRAIL_EMBEDDED "Optimize for size (embedded profile)" ON)

option(SOURCETRAIL_SHARED_CORE "Build core as shared library for plugin architecture" OFF)

# Windows only: link the MSVC runtime statically (/MT). This is what the official
# LLVM release for Windows uses. Every module of a process must share one CRT, so
# this builds the CLI and the C++ indexer as self-contained /MT executables, with
# the C++ plugin linked in statically instead of loaded as a DLL. Qt and the Java
# plugin are /MD DLLs, so the GUI and Java are not available in this mode.
option(SOURCETRAIL_STATIC_CRT "Windows: static MSVC runtime (/MT); CLI and C++ indexer only" OFF)

if (SOURCETRAIL_STATIC_CRT)
	if (NOT WIN32)
		message(FATAL_ERROR "SOURCETRAIL_STATIC_CRT only applies to Windows.")
	endif()
	if (BUILD_GUI OR BUILD_JAVA_LANGUAGE_PACKAGE OR BUILD_UNIT_TESTS_PACKAGE)
		message(FATAL_ERROR "SOURCETRAIL_STATIC_CRT=ON builds the CLI and the C++ indexer only: "
			"turn BUILD_GUI, BUILD_JAVA_LANGUAGE_PACKAGE and BUILD_UNIT_TESTS_PACKAGE off.")
	endif()
	set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
	# The C++ plugin is linked into the executables, so the core stays static.
	set(SOURCETRAIL_SHARED_CORE OFF CACHE BOOL "Build core as shared library for plugin architecture" FORCE)
elseif (BUILD_CXX_LANGUAGE_PACKAGE OR BUILD_JAVA_LANGUAGE_PACKAGE)
	# The language plugins are DLLs loaded at runtime, so they need the shared core.
	set(SOURCETRAIL_SHARED_CORE ON CACHE BOOL "Build core as shared library for plugin architecture" FORCE)
endif()

# Keep any features supplied on the command line (e.g. -DVCPKG_MANIFEST_FEATURES=gui)
# and add the ones implied by the build options.
set(VCPKG_MANIFEST_FEATURES "${VCPKG_MANIFEST_FEATURES}")
if (BUILD_GUI)
	list(APPEND VCPKG_MANIFEST_FEATURES "gui")
endif()
if (BUILD_CXX_LANGUAGE_PACKAGE)
	list(APPEND VCPKG_MANIFEST_FEATURES "cxx")
endif()
if (BUILD_UNIT_TESTS_PACKAGE)
	list(APPEND VCPKG_MANIFEST_FEATURES "tests")
endif()
if (VCPKG_MANIFEST_FEATURES)
	list(REMOVE_DUPLICATES VCPKG_MANIFEST_FEATURES)
endif()

###############################################################################
# Project
###############################################################################

project(Sourcetrail VERSION 2026.6.30 HOMEPAGE_URL "http://sourcetrail.de")

# Prohibit in-source-builds:

if (CMAKE_BINARY_DIR STREQUAL CMAKE_SOURCE_DIR)
	message(FATAL_ERROR "In-source-builds are not supported!")
endif()

include(cmake/Sourcetrail.cmake)

configureFile(cmake/productVersion.h.in src/lib/productVersion.h)

# Set default build type to 'Release':

set(defaultBuildType "Release")
set(defaultBuildConfigurations "Release" "Debug")

# Multi-config generators (Visual Studio) default to 4 configurations (including RelWithDebInfo and MinSizeRel).
# Restrict to Release and Debug to match libraries provided by vcpkg and avoid missing target location errors:
set(CMAKE_CONFIGURATION_TYPES "Release;Debug" CACHE STRING "Multi-config available build types" FORCE)
set(CMAKE_MAP_IMPORTED_CONFIG_RELWITHDEBINFO Release)
set(CMAKE_MAP_IMPORTED_CONFIG_MINSIZEREL Release)

if (NOT isMultiConfigGenerator)
	# Adapted from https://www.kitware.com//cmake-and-the-default-build-type/
	if (NOT CMAKE_BUILD_TYPE)
		message(STATUS "Set single-config default build type to 'Release'")
		set(CMAKE_BUILD_TYPE ${defaultBuildType} CACHE STRING "Single-config default build type" FORCE)

		# Present a combobox in the cmake-gui:
		set_property(CACHE CMAKE_BUILD_TYPE PROPERTY STRINGS ${defaultBuildConfigurations})
	endif()
endif()

# Make Ninja build verbose as well (https://github.com/ninja-build/ninja/issues/900):

if (CMAKE_VERBOSE_MAKEFILE)
	set(CMAKE_VERBOSE_MAKEFILE ON CACHE BOOL "Verbose Makefile" FORCE)
endif()

# Make the build type available as a compiler variable:

if (isVcpkgBuild)
	add_compile_definitions(IS_VCPKG_BUILD=1)
else()
	add_compile_definitions(IS_VCPKG_BUILD=0)
endif()

set(CMAKE_C_STANDARD 17)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Find includes in corresponding build directories:
set(CMAKE_INCLUDE_CURRENT_DIR ON)

# Use recommended optimization switches:

if (isGccCompiler OR isClangCompiler)
	# https://gcc.gnu.org/onlinedocs/gcc/Optimize-Options.html
	# CMakeCache.txt entry: "-O3 -DNDEBUG"
	if (SOURCETRAIL_EMBEDDED)
		# Size-oriented profile: smaller binaries, no LTO (keeps cross-builds simple).
		add_compile_options("$<$<CONFIG:Release>:-Os;-fno-fast-math;-ffunction-sections;-fdata-sections>")
		if (NOT APPLE)
			add_link_options("$<$<CONFIG:Release>:-Wl,--gc-sections>")
		endif()
	else()
		add_compile_options("$<$<CONFIG:Release>:-O3;-fno-fast-math;-flto=auto>")
		add_link_options("$<$<CONFIG:Release>:-flto=auto>")
	endif()
	
	# Release-Build with Clang v21 on (K)Ubuntu v25.10 fails:
	# 1) `-flto=auto` fails with: "error loading plugin: /usr/lib/llvm-21/bin/../lib/LLVMgold.so: cannot open shared object file"
	# 2) `-fuse-ld=lld` fails with: "ld.lld: error: relocation refers to a discarded section: .text._ZN7testing4Test5SetupEv"
	#
	# Try to prevent build problems on Clang based distributions:
	if (isClangCompiler)
		add_link_options("$<$<CONFIG:Release>:-fuse-ld=lld>")
	endif()
elseif (isMsvcCompiler)
	# https://learn.microsoft.com/en-us/cpp/build/optimization-best-practices
	# CMakeCache.txt entry: "/O2 /Ob2 /DNDEBUG" or "/O1" for the embedded profile.
	if (SOURCETRAIL_EMBEDDED)
		add_compile_options("$<$<CONFIG:Release>:/O1;/Gy;/Gw;/fp:precise;/GS->")
	else()
		add_compile_options("$<$<CONFIG:Release>:/O2;/Gy;/fp:precise;/GS->")
	endif()
	add_link_options("$<$<CONFIG:Release>:/OPT:REF,ICF>")

	# For profiling:
	#add_compile_options("$<$<CONFIG:RELEASE>:/Zi>")
	#add_link_options("$<$<CONFIG:Release>:/DEBUG>")
endif()

###############################################################################
# Configure which language(s)/package(s) should be build
###############################################################################

# The options themselves are declared at the top of this file so that the vcpkg
# manifest features can select the matching dependencies before project().

configureFile(cmake/language_packages.h.in src/lib/language_packages.h)

# Some sanity checks:

if (NOT BUILD_CXX_LANGUAGE_PACKAGE)
	message(STATUS "Building the C++ indexer is disabled. You can enable it by setting 'BUILD_CXX_LANGUAGE_PACKAGE' to 'ON'.")
endif()

if (NOT BUILD_JAVA_LANGUAGE_PACKAGE)
	message(STATUS "Building the Java indexer is disabled. You can enable it by setting 'BUILD_JAVA_LANGUAGE_PACKAGE' to 'ON'.")
endif()

if (BUILD_UNIT_TESTS_PACKAGE)
	include(CTest)
else()
	message(STATUS "Building the tests is disabled. You can enable them by setting 'BUILD_UNIT_TESTS_PACKAGE' to 'ON'.")
endif()

if (NOT BUILD_CXX_LANGUAGE_PACKAGE AND NOT BUILD_JAVA_LANGUAGE_PACKAGE)
	message(WARNING "Building ONLY the GUI, because all language indexers are disabled!")
endif()

if (BUILD_PYTHON_LANGUAGE_PACKAGE)
	message(FATAL_ERROR "Python support has been removed!")
	# See:
	# - https://github.com/petermost/Sourcetrail/issues/34
	# - https://github.com/CoatiSoftware/SourcetrailPythonIndexer
endif()

#[[
#RPATH
if (UNIX)
	set(CMAKE_SKIP_BUILD_RPATH FALSE)
	set(CMAKE_INSTALL_RPATH_USE_LINK_PATH TRUE)
	set(CMAKE_INSTALL_RPATH "$ORIGIN/lib/:$$ORIGIN/lib/")
endif()
]]

# Ensure <library-v2.0> is found before <library-v1.0>:

set(CMAKE_FIND_PACKAGE_SORT_ORDER NATURAL)

###############################################################################
# Prepare Data
###############################################################################

function(copyGenerateCoverageReportScript configDir)
	if (UNIX)
		# copyFile("scripts/generate_coverage_report.sh" "${configDir}/generate_coverage_report.sh")
	endif()
endfunction()
forEachBuildConfiguration(copyGenerateCoverageReportScript)

function(copyAppData configDir)
	set(appDir "${configDir}/app")

	# Always needed: the fallback settings. The Python indexers come from their
	# plugins (plugins/python, plugins/odin).
	copyDirectory("bin/app/data/fallback/" "${appDir}/data/fallback/")
	copyDirectory("bin/app/data/license/" "${appDir}/data/license/")

	# A native Odin indexer built by hand with plugins/odin/indexer/build.ps1 lands in
	# bin/app/data/odin: copy it when present. With SOURCETRAIL_ODIN_COMPILER,
	# plugins/odin/cmake/indexer.cmake builds it straight into app/data/odin instead. The
	# Python indexer remains the fallback.
	if (EXISTS "${CMAKE_SOURCE_DIR}/bin/app/data/odin")
		copyDirectory("bin/app/data/odin/" "${appDir}/data/odin/")
	endif()

	if (BUILD_JAVA_LANGUAGE_PACKAGE)
		copyDirectory("bin/app/data/java/" "${appDir}/data/java/")
	endif()

	if (BUILD_GUI)
		copyDirectory("bin/app/data/color_schemes/" "${appDir}/data/color_schemes/")
		copyDirectory("bin/app/data/fonts/" "${appDir}/data/fonts/")
		copyDirectory("bin/app/data/syntax_highlighting_rules/" "${appDir}/data/syntax_highlighting_rules/")
		copyFile("bin/app/data/color_scheme_template.xml" "${appDir}/data/color_scheme_template.xml")
		copyFile("bin/app/data/ProjectSettings_template.xml" "${appDir}/data/ProjectSettings_template.xml")
		# A relative path would be created under the source directory (single-config
		# generators pass configDir "."), so resolve it against the binary directory.
		set(userDir "${appDir}/user")
		resolveBinaryPath(userDir)
		file(MAKE_DIRECTORY "${userDir}")
		copyFile("bin/app/user/ApplicationSettings_template.xml" "${appDir}/user/ApplicationSettings_template.xml")
	endif()

	if (COPY_SAMPLE_PROJECTS)
		copyDirectory("bin/app/user/projects/" "${appDir}/user/projects/")
	endif()
endfunction()
forEachBuildConfiguration(copyAppData)


if (BUILD_UNIT_TESTS_PACKAGE)
	# The test data contains symlinked files and directories which are used from 'FilePathTestSuite' 
	# and 'FileSystemTestSuite'. CMake, as of this writing (2025-03-07), doesn't copy symlinks 
	# correctly (https://gitlab.kitware.com/cmake/cmake/-/issues/14609) or rather it depends on the 
	# underlying platform.

	function(copyTestData configDir)	
		set(testDataSourceDir "bin/test/data/")
		set(testDataTargetDir "${configDir}/test/data") # Without a '/' at the end!
		
		if (UNIX)
			# Under Linux the symlinks are copied correctly, so copy the data:
			copyDirectory("${testDataSourceDir}" "${testDataTargetDir}/")
		else()
			# Under Windows the symlinks are *not* copied correctly (results in invalid files), so 
			# symlink the data.
			# Note: Temporary test files will show up in version control!
			symlinkDirectory("${testDataSourceDir}" "${testDataTargetDir}")
		endif()
	endfunction()
	forEachBuildConfiguration(copyTestData)
endif()

###############################################################################
# Third-party dependencies (cmake/deps/*.cmake)
###############################################################################

# Each file resolves one dependency to the same targets whatever SOURCETRAIL_DEPS
# says: External_lib_icu, External_lib_boost, External_lib_qt, External_lib_sqlite3,
# External_lib_tinyxml and nlohmann_json::nlohmann_json.

include(cmake/deps/icu.cmake)
include(cmake/deps/boost.cmake)
include(cmake/deps/qt.cmake)
include(cmake/deps/sqlite.cmake)

add_subdirectory(src/external)
# message(STATUS "Using CppSQLite3 ${CppSQLite3_VERSION}")

include(cmake/deps/tinyxml.cmake)
include(cmake/deps/json.cmake)

###############################################################################
# AidKit / AidKit_lib / AidKit_test
###############################################################################

add_subdirectory(src/lib_aidkit)

if (BUILD_UNIT_TESTS_PACKAGE)
	find_package(GTest CONFIG REQUIRED)
	message(STATUS "Found GTest ${GTest_VERSION}")
	include(GoogleTest)

	add_subdirectory(src/test_aidkit)
endif()

###############################################################################
# Sourcetrail_lib_gui
###############################################################################

if (BUILD_GUI)
	add_subdirectory(src/resources)
	add_subdirectory(src/lib_gui)
endif()

###############################################################################
# Sourcetrail_lib
###############################################################################

if (UNIX)
	find_package(Threads REQUIRED)
endif()

add_subdirectory(src/lib)

# Language plugins with their own repository, checked out as submodules under
# plugins/. Each provides a sourcetrail_plugin_<id> library with its manifest;
# src/builtin_plugins passes them to the Bootstrap of every program.
foreach(plugin odin scip python)
	if (NOT EXISTS "${CMAKE_SOURCE_DIR}/plugins/${plugin}/CMakeLists.txt")
		message(FATAL_ERROR "The plugin submodule plugins/${plugin} is missing. Run: "
			"git submodule update --init plugins/odin plugins/scip plugins/python")
	endif()
	add_subdirectory(plugins/${plugin})
endforeach()
add_subdirectory(src/builtin_plugins)
if (BUILD_GUI)
	add_subdirectory(src/lib_presentation)
endif()
add_subdirectory(src/lib_api)

###############################################################################
# Clang / External_lib_clang / Sourcetrail_lib_cxx
###############################################################################

if (BUILD_CXX_LANGUAGE_PACKAGE)
	include(cmake/deps/llvm.cmake)

	add_subdirectory(src/lib_cxx)
endif()

###############################################################################
# Sourcetrail_lib_java / Sourcetrail_java_indexer
###############################################################################

# To set the `JAVA_HOME` environment variable automatically on Linux, you can use this line:
# export JAVA_HOME=$(dirname $(dirname $(readlink -f $(which javac))))
# See https://www.xmodulo.com/set-java_home-environment-variable-linux.html for further details

if (BUILD_JAVA_LANGUAGE_PACKAGE)
	# Java (Latest LTS version):
	find_package(Java 21 REQUIRED)
	message(STATUS "Found Java ${Java_VERSION}: ${Java_JAVAC_EXECUTABLE}")

	# JNI:
	find_package(JNI REQUIRED)
	message(STATUS "Found JNI ${JNI_VERSION}: ${JNI_INCLUDE_DIRS}")

	# Maven is needed to build the Java indexer JAR.
	# If not found, only lib_java (JNI bridge) will be built.
	find_program(MVN_COMMAND NAMES "mvn")
	if (MVN_COMMAND)
		message(STATUS "Found Maven: ${MVN_COMMAND}")
		add_subdirectory(java_indexer)
	else()
		message(WARNING "Maven not found - java-indexer.jar will NOT be built. "
			"Install Maven and add it to PATH to enable the Java indexer. "
			"The JNI bridge plugin (sourcetrail_java_plugin) will still be compiled.")
	endif()

	add_subdirectory(src/lib_java)
endif()

###############################################################################
# Sourcetrail_indexer
###############################################################################

if (BUILD_CXX_LANGUAGE_PACKAGE)
	add_subdirectory(src/indexer)
endif()

###############################################################################
# App / Sourcetrail
###############################################################################

if (BUILD_GUI)
	function(copyAppFiles configDir)
		copyFile("src/app/Sourcetrail.ico" "${configDir}/app/Sourcetrail.ico")
		if (UNIX)
			copyFile("scripts/Sourcetrail.sh"      "${configDir}/app/Sourcetrail.sh")
			copyFile("scripts/resetPreferences.sh" "${configDir}/app/resetPreferences.sh")
			copyFile("scripts/_gdbinit"            "${configDir}/app/.gdbinit")
		endif()
	endfunction()
	forEachBuildConfiguration(copyAppFiles)
endif()

add_subdirectory(src/cli)

if (BUILD_GUI)
	add_subdirectory(src/app)
endif()

###############################################################################
# Sourcetrail_test
###############################################################################

if (BUILD_UNIT_TESTS_PACKAGE AND NOT (BUILD_GUI AND BUILD_CXX_LANGUAGE_PACKAGE AND BUILD_JAVA_LANGUAGE_PACKAGE))
	message(FATAL_ERROR "BUILD_UNIT_TESTS_PACKAGE requires BUILD_GUI, BUILD_CXX_LANGUAGE_PACKAGE and "
		"BUILD_JAVA_LANGUAGE_PACKAGE (the desktop presets): the suites test the GUI and both plugins.")
endif()

if (BUILD_PLUGIN_CONTEXT_TESTS)
	enable_testing()
	add_executable(plugin_context_test src/lib/plugin/tests/PluginContextTest.cpp)
	target_include_directories(plugin_context_test PRIVATE src/lib/plugin)
	target_compile_features(plugin_context_test PRIVATE cxx_std_17)
	add_test(NAME plugin_context COMMAND plugin_context_test)

	add_executable(plugin_host_test src/lib/plugin/tests/PluginHostTest.cpp
		src/lib/plugin/PluginHost.cpp)
	target_include_directories(plugin_host_test PRIVATE src/lib/plugin)
	target_compile_features(plugin_host_test PRIVATE cxx_std_17)
	add_test(NAME plugin_host COMMAND plugin_host_test)

	add_library(dynamic_test_plugin SHARED src/lib/plugin/tests/TestDynamicPlugin.cpp)
	target_include_directories(dynamic_test_plugin PRIVATE src/lib/plugin)
	target_compile_features(dynamic_test_plugin PRIVATE cxx_std_17)

	add_library(sticky_test_plugin SHARED src/lib/plugin/tests/TestDynamicPlugin.cpp)
	target_include_directories(sticky_test_plugin PRIVATE src/lib/plugin)
	target_compile_features(sticky_test_plugin PRIVATE cxx_std_17)
	target_compile_definitions(sticky_test_plugin PRIVATE TEST_PLUGIN_STICKY=1)

	add_executable(plugin_abi_test src/lib/plugin/tests/PluginABITest.cpp
		src/lib/plugin/PluginHost.cpp)
	target_include_directories(plugin_abi_test PRIVATE src/lib/plugin)
	target_compile_features(plugin_abi_test PRIVATE cxx_std_17)
	target_link_libraries(plugin_abi_test PRIVATE ${CMAKE_DL_LIBS})
	add_dependencies(plugin_abi_test dynamic_test_plugin sticky_test_plugin)
	add_test(NAME plugin_abi COMMAND plugin_abi_test
		$<TARGET_FILE:dynamic_test_plugin>
		$<TARGET_FILE:sticky_test_plugin>)

	add_executable(language_registration_test
		src/lib/plugin/tests/LanguageRegistrationTest.cpp)
	target_include_directories(language_registration_test PRIVATE
		src/lib/plugin
		src/lib/app
		src/lib/project
		src/lib/settings
		src/lib/settings/source_group
		src/lib/data/indexer)
	target_compile_features(language_registration_test PRIVATE cxx_std_17)
	target_link_libraries(language_registration_test PRIVATE Sourcetrail_lib)
	if (WIN32)
		# Sourcetrail_lib.dll lives in its own output directory; put it on the
		# test's PATH so ctest does not block on a missing-DLL dialog.
		add_test(NAME language_registration COMMAND ${CMAKE_COMMAND} -E env
			"PATH=$<TARGET_FILE_DIR:Sourcetrail_lib>;$ENV{PATH}"
			$<TARGET_FILE:language_registration_test>)
	else()
		add_test(NAME language_registration COMMAND language_registration_test)
	endif()

	if (SOURCETRAIL_SHARED_CORE)
		# A dynamically loaded language plugin shares the singletons through
		# Sourcetrail_lib. With a static core the plugin would get its own
		# copies, so this test only makes sense for the shared build.
		add_library(language_test_plugin SHARED
			src/lib/plugin/tests/TestLanguagePlugin.cpp)
		target_include_directories(language_test_plugin PRIVATE
			src/lib/plugin
			src/lib/app
			src/lib/project
			src/lib/settings
			src/lib/settings/source_group
			src/lib/data/indexer)
		target_compile_features(language_test_plugin PRIVATE cxx_std_17)
		target_link_libraries(language_test_plugin PRIVATE Sourcetrail_lib)

		add_executable(language_plugin_abi_test
			src/lib/plugin/tests/LanguagePluginABITest.cpp)
		target_include_directories(language_plugin_abi_test PRIVATE
			src/lib/plugin
			src/lib/app
			src/lib/project
			src/lib/settings
			src/lib/settings/source_group
			src/lib/data/indexer)
		target_compile_features(language_plugin_abi_test PRIVATE cxx_std_17)
		target_link_libraries(language_plugin_abi_test PRIVATE
			Sourcetrail_lib
			${CMAKE_DL_LIBS})
		add_dependencies(language_plugin_abi_test language_test_plugin)
		if (WIN32)
			add_test(NAME language_plugin_abi COMMAND ${CMAKE_COMMAND} -E env
				"PATH=$<TARGET_FILE_DIR:Sourcetrail_lib>;$ENV{PATH}"
				$<TARGET_FILE:language_plugin_abi_test>
				$<TARGET_FILE:language_test_plugin>)
		else()
			add_test(NAME language_plugin_abi COMMAND language_plugin_abi_test
				$<TARGET_FILE:language_test_plugin>)
		endif()
	endif()

	add_executable(cli_options_test
		src/lib/utility/commandline/tests/CliOptionRegistryTest.cpp
		src/lib/utility/commandline/CliOptionRegistry.cpp
		src/lib/project/CliPlugin.cpp
		src/lib/plugin/PluginHost.cpp)
	target_include_directories(cli_options_test PRIVATE
		src/lib/utility/commandline
		src/lib/project
		src/lib/plugin)
	target_compile_features(cli_options_test PRIVATE cxx_std_17)
	target_link_libraries(cli_options_test PRIVATE ${CMAKE_DL_LIBS})
	add_test(NAME cli_options COMMAND cli_options_test)

	add_executable(ui_registry_test src/lib_gui/tests/UiRegistryTest.cpp)
	target_include_directories(ui_registry_test PRIVATE
		src/lib_gui/qt/window
		src/lib_gui/qt/project_wizard
		src/lib/settings
		src/lib/settings/source_group
		${CMAKE_BINARY_DIR}/src/lib)
	target_compile_features(ui_registry_test PRIVATE cxx_std_17)
	add_test(NAME ui_registry COMMAND ui_registry_test)
endif()

if (BUILD_UNIT_TESTS_PACKAGE)
	set(CATCH2_MIN_VERSION 3.7)
	set(CATCH2_MAX_VERSION 3.17)

	find_package(Catch2 CONFIG REQUIRED)
	message(STATUS "Found Catch2 ${Catch2_VERSION}")
	checkVersionRange("Catch2" ${Catch2_VERSION} ${CATCH2_MIN_VERSION} ${CATCH2_MAX_VERSION})
	include(Catch)

	add_subdirectory(src/test)
endif()

# Create license information:
include(cmake/licenses.cmake)
if (BUILD_GUI)
	configureLicenseFile(src/lib_gui/licenses.h)
endif()

# Enable this code to find out *all* imported targets:
# get_property(importedTargets DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR} PROPERTY IMPORTED_TARGETS)
# message(STATUS "Imported targets: ${importedTargets}")

###############################################################################
# Installing/Packaging
###############################################################################

install(DIRECTORY "${CMAKE_BINARY_DIR}/app/" DESTINATION "${PROJECT_NAME}/app/" USE_SOURCE_PERMISSIONS)
set(CPACK_INCLUDE_TOPLEVEL_DIRECTORY OFF)

set(CPACK_PACKAGE_VERSION ${CMAKE_PROJECT_VERSION})
set(CPACK_PACKAGE_DESCRIPTION_SUMMARY "Source code explorer")
set(CPACK_PACKAGE_DESCRIPTION "Free and open-source cross-platform source explorer that helps you get productive on unfamiliar source code.")

set(CPACK_PACKAGE_CONTACT "P. Most <pmost@pera-software.com>")
set(CPACK_PACKAGE_VENDOR "PERA Software Solutions GmbH")
set(CPACK_PACKAGE_HOMEPAGE_URL ${PROJECT_HOMEPAGE_URL})
set(CPACK_PACKAGE_ICON "${CMAKE_SOURCE_DIR}/src/app/Sourcetrail.ico")

if (isVcpkgBuild)
	set(CPACK_GENERATOR ZIP)
else()
	if (UNIX)
		set(CPACK_GENERATOR DEB)
		set(CPACK_DEBIAN_PACKAGE_SHLIBDEPS ON)
		set(CPACK_PACKAGING_INSTALL_PREFIX "/opt/")
	else()
		set(CPACK_GENERATOR ZIP)
	endif()
endif()

include(CPack)
