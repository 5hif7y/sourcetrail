# nlohmann-json / nlohmann_json::nlohmann_json
#
# The core does not include nlohmann/json today (the SourcetrailDB writer in
# src/odin_writer vendors its own copy), but vcpkg.json lists it, so both paths
# offer the same target to code that wants it.
#
# vcpkg/system: nlohmann_jsonConfig.cmake, if present.
# prebuilt:     the official single-header release (include.zip).

if (TARGET nlohmann_json::nlohmann_json)
	return()
endif()

if (SOURCETRAIL_DEPS STREQUAL "prebuilt")
	if (EXISTS "${SOURCETRAIL_NLOHMANN_JSON_INCLUDE_DIR}/nlohmann/json.hpp")
		add_library(External_lib_nlohmann_json INTERFACE)
		target_include_directories(External_lib_nlohmann_json SYSTEM INTERFACE "${SOURCETRAIL_NLOHMANN_JSON_INCLUDE_DIR}")
		add_library(nlohmann_json::nlohmann_json ALIAS External_lib_nlohmann_json)
	endif()
else()
	find_package(nlohmann_json CONFIG QUIET)
endif()
