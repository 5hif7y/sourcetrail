# LLVM/Clang / External_lib_clang
#
# vcpkg:    the LLVM overlay port (vcpkg-overlay-ports/llvm, /MD on Windows).
# system:   a system LLVM, or any tree passed with -DClang_DIR/-DLLVM_DIR.
# prebuilt: the LLVM unpacked by scripts/deps/fetch-prebuilt (Clang_DIR/LLVM_DIR,
#           SOURCETRAIL_LLVM_CRT and SOURCETRAIL_LLVM_RUNTIME_DLLS come from
#           .deps/deps.cmake): the official release, or on Windows for /MD the
#           conda-forge build of the same release (profile desktop).
#
# The official Windows release is built with the static CRT (/MT). Mixing it into
# the /MD build links, but crashes at run time (BUILD_WINDOWS.md), so a prebuilt
# /MT LLVM requires SOURCETRAIL_STATIC_CRT=ON, which builds the CLI and the
# indexer as /MT executables with the C++ plugin linked in (see doc 43).

if (WIN32 AND SOURCETRAIL_DEPS STREQUAL "prebuilt" AND SOURCETRAIL_LLVM_CRT STREQUAL "MT" AND NOT SOURCETRAIL_STATIC_CRT)
	message(FATAL_ERROR
		"The LLVM in '${Clang_DIR}' uses the static CRT (/MT), the rest of this build uses /MD.\n"
		"Either configure with -DSOURCETRAIL_STATIC_CRT=ON (CLI and indexer only, no GUI), "
		"or fetch the /MD LLVM with 'fetch-prebuilt.ps1 -Profile desktop' (conda-forge), or point Clang_DIR/LLVM_DIR at another /MD LLVM such as the vcpkg overlay port's.")
endif()
if (WIN32 AND SOURCETRAIL_STATIC_CRT AND SOURCETRAIL_LLVM_CRT STREQUAL "MD")
	message(FATAL_ERROR
		"SOURCETRAIL_STATIC_CRT=ON builds /MT executables, but the LLVM in '${Clang_DIR}' uses /MD. "
		"Use the official LLVM release: 'fetch-prebuilt.ps1 -Profile cxx-mt'.")
endif()

# Map non-standard build configurations to Release for LLVM/Clang imported targets.
# The vcpkg overlay port and the prebuilt manifest provide LLVM 22. LLVM 23 is
# accepted as well for system builds on rolling distributions such as Arch Linux.

# Supported range (minimum inclusive, maximum exclusive):
set(CLANG_MIN_VERSION 22.1)
set(CLANG_MAX_VERSION 24)
# ClangConfigVersion.cmake only accepts a request for its own major.minor version,
# so each supported release series is requested separately, in order of preference:
set(CLANG_RELEASE_SERIES 22.1 23.1)

# An explicit -DClang_DIR (e.g. a system LLVM installed outside vcpkg) wins over the vcpkg path.
# A Clang_DIR this block set itself is recomputed, so a new triplet or installed tree in an
# existing build directory still takes effect; so is the Clang_DIR-NOTFOUND that a failed
# find_package leaves, so installing LLVM and reconfiguring works.
if (isVcpkgBuild AND (NOT DEFINED Clang_DIR OR Clang_DIR STREQUAL SOURCETRAIL_VCPKG_CLANG_DIR
		OR Clang_DIR MATCHES "-NOTFOUND$"))
	# Force Clang_DIR to the Release configuration directory to prevent CMake
	# from picking up debug/lib/cmake/clang (which imports Debug LLVM libraries).
	# Use VCPKG_INSTALLED_DIR instead of assuming <binary-dir>/vcpkg_installed:
	# the installed tree may be shared between build directories.
	set(Clang_DIR "${VCPKG_INSTALLED_DIR}/${VCPKG_TARGET_TRIPLET}/lib/cmake/clang" CACHE PATH "Path to ClangConfig.cmake" FORCE)
	# Remember the value as CMake stored it (PATH entries are normalized).
	set(SOURCETRAIL_VCPKG_CLANG_DIR "${Clang_DIR}" CACHE INTERNAL "Clang_DIR as set from the vcpkg tree")
endif()

# The official Windows release's LLVMConfig.cmake does set(CMAKE_MSVC_RUNTIME_LIBRARY
# MultiThreaded). That normal variable leaks into this scope and would turn every
# target created afterwards (the C++ plugin, the indexer, the CLI) into /MT, so
# remember the build's own setting, compare and restore it.
# The /MD vcpkg package sets it too (to MultiThreaded...DLL). When the build had not
# set it, unset it again: an empty value would drop the runtime flag altogether,
# and cl.exe then defaults to /MT.
set(sourcetrailMsvcRuntimeWasDefined FALSE)
if (DEFINED CMAKE_MSVC_RUNTIME_LIBRARY)
	set(sourcetrailMsvcRuntimeWasDefined TRUE)
endif()
set(sourcetrailMsvcRuntimeBeforeLlvm "${CMAKE_MSVC_RUNTIME_LIBRARY}")
foreach (clangSeries IN LISTS CLANG_RELEASE_SERIES)
	find_package(Clang ${clangSeries} CONFIG QUIET)
	if (Clang_FOUND)
		break()
	endif()
endforeach()
if (NOT Clang_FOUND)
	# Not found: repeat the search without QUIET to report the rejected candidates.
	find_package(Clang ${CLANG_MIN_VERSION} CONFIG REQUIRED)
endif()
if (WIN32 AND NOT "${CMAKE_MSVC_RUNTIME_LIBRARY}" STREQUAL "${sourcetrailMsvcRuntimeBeforeLlvm}")
	set(sourcetrailLlvmRuntime "${CMAKE_MSVC_RUNTIME_LIBRARY}")
	if (sourcetrailMsvcRuntimeWasDefined)
		set(CMAKE_MSVC_RUNTIME_LIBRARY "${sourcetrailMsvcRuntimeBeforeLlvm}")
	else()
		unset(CMAKE_MSVC_RUNTIME_LIBRARY)
	endif()
	if (sourcetrailLlvmRuntime MATCHES "^MultiThreaded(Debug)?$" AND NOT SOURCETRAIL_STATIC_CRT)
		message(FATAL_ERROR
			"The LLVM in '${LLVM_DIR}' was built with the static CRT (CMAKE_MSVC_RUNTIME_LIBRARY=${sourcetrailLlvmRuntime}), "
			"the rest of this build uses /MD. Configure with -DSOURCETRAIL_STATIC_CRT=ON (CLI and indexer only), "
			"or use an /MD LLVM ('fetch-prebuilt.ps1 -Profile desktop', or the vcpkg overlay port).")
	endif()
endif()
message(STATUS "Found LLVM: ${LLVM_VERSION}")

# DLLs the LLVM itself links against (zlib and zstd of the conda-forge build):
# copy them next to the executables like the ICU DLLs.
if (WIN32 AND SOURCETRAIL_LLVM_RUNTIME_DLLS)
	set_property(GLOBAL APPEND PROPERTY SOURCETRAIL_RUNTIME_DLLS ${SOURCETRAIL_LLVM_RUNTIME_DLLS})
endif()

# The official Windows release exports LLVMDebugInfoPDB with the absolute path of
# diaguids.lib on its own build machine (VS 2019 Professional). Point it at the
# DIA SDK of the Visual Studio that compiles this build.
if (MSVC AND TARGET LLVMDebugInfoPDB)
	get_target_property(sourcetrailPdbLinks LLVMDebugInfoPDB INTERFACE_LINK_LIBRARIES)
	set(sourcetrailPdbLinksFixed)
	foreach (link IN LISTS sourcetrailPdbLinks)
		if (link MATCHES "diaguids\\.lib$" AND NOT EXISTS "${link}")
			# cl.exe lives in <VS>/VC/Tools/MSVC/<version>/bin/Host<arch>/<arch>/.
			cmake_path(GET CMAKE_CXX_COMPILER PARENT_PATH vsDir)
			foreach (i RANGE 6)
				cmake_path(GET vsDir PARENT_PATH vsDir)
			endforeach()
			set(link "${vsDir}/DIA SDK/lib/amd64/diaguids.lib")
			if (NOT EXISTS "${link}")
				message(FATAL_ERROR "LLVMDebugInfoPDB needs diaguids.lib, not found at '${link}'. Install the DIA SDK with Visual Studio.")
			endif()
			message(STATUS "Using the local DIA SDK for LLVMDebugInfoPDB: ${link}")
		endif()
		list(APPEND sourcetrailPdbLinksFixed "${link}")
	endforeach()
	set_target_properties(LLVMDebugInfoPDB PROPERTIES INTERFACE_LINK_LIBRARIES "${sourcetrailPdbLinksFixed}")
endif() # ${LLVM_INSTALL_PREFIX} ${CLANG_INSTALL_PREFIX}")
checkVersionRange("Clang" ${LLVM_VERSION} ${CLANG_MIN_VERSION} ${CLANG_MAX_VERSION})

add_library(External_lib_clang INTERFACE)

# Integrate LLVM/LibTooling. 
# For further details see https://llvm.org/docs/CMake.html#embedding-llvm-in-your-project

separate_arguments(llvmDefinitions NATIVE_COMMAND ${LLVM_DEFINITIONS})
target_compile_definitions(External_lib_clang
	INTERFACE
		${llvmDefinitions}
)
target_include_directories(External_lib_clang SYSTEM
	INTERFACE
		${LLVM_INCLUDE_DIRS}
)

# 'LLVM_LINK_LLVM_DYLIB' is set when LLVM has been build into a single shared library i.e. 'libLLVM'
# 'CLANG_LINK_CLANG_DYLIB' is set when Clang has been build into a single shared library i.e. 'libclang-cpp'

# LLVM targets: the host's, plus X86 on a non-x86 host when the LLVM has it.
# The indexer runs only Clang's front end; it needs an LLVM target only to parse
# MS-style inline assembly (__asm { }), which Clang supports for x86 alone. So x86
# code with such blocks can be indexed from an ARM64 machine too (issue #2).
if (NOT LLVM_NATIVE_ARCH IN_LIST LLVM_TARGETS_TO_BUILD)
	message(FATAL_ERROR "The LLVM in '${LLVM_DIR}' does not include the host target ${LLVM_NATIVE_ARCH} (it has: ${LLVM_TARGETS_TO_BUILD}).")
endif()
set(sourcetrailLlvmTargets ${LLVM_NATIVE_ARCH})
if (NOT LLVM_NATIVE_ARCH STREQUAL "X86")
	if ("X86" IN_LIST LLVM_TARGETS_TO_BUILD)
		list(APPEND sourcetrailLlvmTargets X86)
		target_compile_definitions(External_lib_clang INTERFACE SOURCETRAIL_LLVM_X86_TARGET=1)
	else()
		message(WARNING "The LLVM in '${LLVM_DIR}' has no X86 target: MS-style inline assembly (__asm { }) of x86 code will not be parsed.")
	endif()
endif()
message(STATUS "LLVM targets linked: ${sourcetrailLlvmTargets}")

if (LLVM_LINK_LLVM_DYLIB AND CLANG_LINK_CLANG_DYLIB)
	target_link_libraries(External_lib_clang
		INTERFACE
			LLVM
			clang-cpp
	)
else()
	# Only the targets above: the other backends of a multi-target LLVM
	# (conda-forge: 20) only make the plugin bigger.
	llvm_map_components_to_libnames(llvmLibraries 
		${sourcetrailLlvmTargets} 
		support 
		core 
		libdriver 
		passes 
		option
	)
	target_link_libraries(External_lib_clang
		INTERFACE
			${llvmLibraries}
			
			# LibTooling libraries:
			
			clangASTMatchers
			clangFrontend
			clangSerialization
			clangDriver
			clangTooling
			clangParse
			clangSema
			clangStaticAnalyzerFrontend
			clangStaticAnalyzerCheckers
			clangStaticAnalyzerCore
			clangAnalysis
			clangRewriteFrontend
			clangEdit
			clangAST
			clangLex
			clangBasic
			clangOptions
		)
endif()

# Copy required header:
# Regular vcpkg (non-overlay-port) path was: "${CLANG_INSTALL_PREFIX}/tools/llvm/lib/clang/${LLVM_VERSION_MAJOR}/include/"
function(copyClangHeader configDir)
	copyDirectory("${LLVM_INSTALL_PREFIX}/lib/clang/${Clang_VERSION_MAJOR}/include/" "${configDir}/app/data/cxx/include/")
endfunction()
forEachBuildConfiguration(copyClangHeader)
