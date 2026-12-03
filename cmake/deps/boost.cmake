# Boost / External_lib_boost
#
# vcpkg/system: BoostConfig.cmake from the vcpkg tree or the system.
# prebuilt:     BoostConfig.cmake from the official source release built by
#               scripts/deps/fetch-prebuilt.{ps1,sh} with b2
#               (Boost.Locale with ICU). Boost_DIR comes from .deps/deps.cmake.

set(Boost_NO_WARN_NEW_VERSIONS ON)

if (isVcpkgBuild OR SOURCETRAIL_DEPS STREQUAL "prebuilt")
	# Associated bug entry: https://gitlab.kitware.com/cmake/cmake/-/issues/21200 has been closed.
	set(Boost_NO_SYSTEM_PATHS ON)
endif()

if (SOURCETRAIL_DEPS STREQUAL "prebuilt")
	# fetch-prebuilt builds static libraries for both CRTs.
	# Link Boost statically, so there are no Boost DLLs to deploy, with the CRT
	# that the rest of the build uses.
	set(Boost_USE_STATIC_LIBS ON)
	if (SOURCETRAIL_STATIC_CRT)
		set(Boost_USE_STATIC_RUNTIME ON)
	else()
		set(Boost_USE_STATIC_RUNTIME OFF)
	endif()
endif()

set(BOOST_MIN_VERSION 1.83)
set(BOOST_MAX_VERSION 1.93)

find_package(Boost CONFIG REQUIRED
	COMPONENTS
		date_time
		filesystem
		locale
		program_options
)
message(STATUS "Found Boost ${Boost_VERSION}: ${Boost_INCLUDE_DIRS}") # ${Boost_DIR} contains the path to BoostConfig.cmake|boost-config.cmake.

if (SOURCETRAIL_DEPS STREQUAL "prebuilt" AND DEFINED ICU_ROOT)
	# fetch-prebuilt builds Boost.Locale with b2 against the official ICU. Its CMake
	# package links ICU by bare name (icuuc, icuin, icudt), so tell the linker
	# where those libraries are: lib64 in the Windows zip, lib on Linux.
	foreach (icuLibDir "${ICU_ROOT}/lib64" "${ICU_ROOT}/lib")
		if (EXISTS "${icuLibDir}")
			set_property(TARGET Boost::locale APPEND PROPERTY INTERFACE_LINK_DIRECTORIES "${icuLibDir}")
		endif()
	endforeach()
endif()
checkVersionRange("Boost" ${Boost_VERSION} ${BOOST_MIN_VERSION} ${BOOST_MAX_VERSION})

add_library(External_lib_boost INTERFACE)

target_compile_definitions(External_lib_boost
	INTERFACE
		# Try to detect deprecations early:
		#BOOST_ASIO_NO_DEPRECATED
		#BOOST_PROCESS_NO_DEPRECATED
		#BOOST_FILESYSTEM_NO_DEPRECATED

		# Use the same linking approach on all platforms:
		#BOOST_ALL_NO_LIB

		# Fix "Boost-uuid should link against bcrypt on windows"
		# (https://github.com/microsoft/vcpkg/issues/4481)
		BOOST_UUID_FORCE_AUTO_LINK

		# If boost::filesystem gets replaced with std::filesystem, then this symbol must be defined:
		#BOOST_DLL_USE_STD_FS
)

target_link_libraries(External_lib_boost
	INTERFACE
		Boost::headers

		Boost::date_time
		Boost::filesystem
		Boost::locale
		Boost::program_options

		# Prevent linker error in vcpkg build:
		External_lib_icu
)
