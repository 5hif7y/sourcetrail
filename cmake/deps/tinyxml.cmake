# TinyXML / External_lib_tinyxml
#
# vcpkg:    unofficial-tinyxml from the vcpkg tree.
# system:   pkg-config.
# prebuilt: the official 2.6.2 sources, compiled in the tree with TIXML_USE_STL
#           (what the vcpkg port enforces with its 0001_use_stl patch; like the
#           port, tinystr.cpp is left out because the STL strings replace it).
#           SOURCETRAIL_TINYXML_SOURCE_DIR comes from .deps/deps.cmake.

if (SOURCETRAIL_DEPS STREQUAL "prebuilt")
	if (NOT EXISTS "${SOURCETRAIL_TINYXML_SOURCE_DIR}/tinyxml.cpp")
		message(FATAL_ERROR "tinyxml sources not found in '${SOURCETRAIL_TINYXML_SOURCE_DIR}'. Run scripts/deps/fetch-prebuilt first.")
	endif()
	add_library(External_lib_tinyxml_src STATIC
		"${SOURCETRAIL_TINYXML_SOURCE_DIR}/tinyxml.cpp"
		"${SOURCETRAIL_TINYXML_SOURCE_DIR}/tinyxmlerror.cpp"
		"${SOURCETRAIL_TINYXML_SOURCE_DIR}/tinyxmlparser.cpp"
	)
	set_target_properties(External_lib_tinyxml_src PROPERTIES POSITION_INDEPENDENT_CODE ON)
	target_compile_definitions(External_lib_tinyxml_src PUBLIC TIXML_USE_STL)
	target_include_directories(External_lib_tinyxml_src SYSTEM PUBLIC "${SOURCETRAIL_TINYXML_SOURCE_DIR}")
	add_library(External_lib_tinyxml ALIAS External_lib_tinyxml_src)
	# Use quotes to indicate a version literal:
	set(tinyxml_VERSION "\"2.6.2\"")
	set(tinyxml_INCLUDE_DIRS "${SOURCETRAIL_TINYXML_SOURCE_DIR}")
elseif (isVcpkgBuild)
	find_package(tinyxml CONFIG REQUIRED)
	if (NOT DEFINED tinyxml_VERSION)
		# Use quotes to indicate a version literal:
		set(tinyxml_VERSION "\"2.6.2\"")
	endif()
	add_library(External_lib_tinyxml ALIAS unofficial-tinyxml::unofficial-tinyxml)
else()
	if (UNIX)
		find_package(PkgConfig REQUIRED)
	endif()
	pkg_check_modules(tinyxml tinyxml IMPORTED_TARGET REQUIRED)
	add_library(External_lib_tinyxml ALIAS PkgConfig::tinyxml)
endif()
message(STATUS "Found tinyxml ${tinyxml_VERSION}: ${tinyxml_INCLUDE_DIRS}")
