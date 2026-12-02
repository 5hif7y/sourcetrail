# ICU / External_lib_icu
#
# vcpkg/system: FindICU over the vcpkg tree or the system.
# prebuilt:     FindICU over the official ICU release unpacked by
#               scripts/deps/fetch-prebuilt (ICU_ROOT comes from .deps/deps.cmake).
#
# Both paths end in the same INTERFACE target, External_lib_icu.

find_package(ICU REQUIRED
	COMPONENTS
		i18n uc data
)
message(STATUS "Found ICU ${ICU_VERSION}: ${ICU_INCLUDE_DIRS}") # ${ICU_LIBRARIES}

add_library(External_lib_icu INTERFACE)

target_compile_definitions(External_lib_icu
	INTERFACE
		U_CHARSET_IS_UTF8=1
)

# The documented imported targets:
# ICU::i18n
# ICU::uc
# ICU::data
# lead to a linker error: "undefined reference to `icudt74_dat'",
# so use the provided result variables:

target_include_directories(External_lib_icu
	INTERFACE
		${ICU_INCLUDE_DIRS}
)

target_link_libraries(External_lib_icu
	INTERFACE
		${ICU_LIBRARIES}
)

# The official Windows release ships ICU as DLLs (bin64/). vcpkg deploys its own
# DLLs through applocal; for the prebuilt tree they are copied next to the
# executables by sourcetrailDeployRuntimeDlls() (cmake/Sourcetrail.cmake).
if (SOURCETRAIL_DEPS STREQUAL "prebuilt" AND WIN32)
	file(GLOB _sourcetrailIcuDlls "${ICU_ROOT}/bin64/icu*.dll")
	set_property(GLOBAL APPEND PROPERTY SOURCETRAIL_RUNTIME_DLLS ${_sourcetrailIcuDlls})
endif()
