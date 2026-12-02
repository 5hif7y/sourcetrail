# SQLite / External_lib_sqlite3
#
# vcpkg/system: FindSQLite3 (vcpkg wraps it for its sqlite3 port).
# prebuilt: the official amalgamation (sqlite3.c), compiled in the tree.
#           SOURCETRAIL_SQLITE_AMALGAMATION_DIR comes from .deps/deps.cmake.

if (SOURCETRAIL_DEPS STREQUAL "prebuilt")
	if (NOT EXISTS "${SOURCETRAIL_SQLITE_AMALGAMATION_DIR}/sqlite3.c")
		message(FATAL_ERROR "SQLite amalgamation not found in '${SOURCETRAIL_SQLITE_AMALGAMATION_DIR}'. Run scripts/deps/fetch-prebuilt first.")
	endif()
	add_library(External_lib_sqlite3_amalgamation STATIC
		"${SOURCETRAIL_SQLITE_AMALGAMATION_DIR}/sqlite3.c"
	)
	# The archive is linked into the shared core on Linux.
	set_target_properties(External_lib_sqlite3_amalgamation PROPERTIES POSITION_INDEPENDENT_CODE ON)
	target_include_directories(External_lib_sqlite3_amalgamation SYSTEM
		PUBLIC
			"${SOURCETRAIL_SQLITE_AMALGAMATION_DIR}"
	)
	if (UNIX)
		find_package(Threads REQUIRED)
		target_link_libraries(External_lib_sqlite3_amalgamation PUBLIC Threads::Threads ${CMAKE_DL_LIBS})
	endif()
	add_library(External_lib_sqlite3 ALIAS External_lib_sqlite3_amalgamation)
	# Use quotes to indicate a version literal:
	set(SQLite3_VERSION "\"${SOURCETRAIL_SQLITE_VERSION}\"")
else()
	# vcpkg's sqlite3 port wraps CMake's FindSQLite3, so vcpkg and system builds
	# share the lookup and get the real version instead of a hard-coded one.
	find_package(SQLite3 REQUIRED)
	add_library(External_lib_sqlite3 ALIAS SQLite::SQLite3)
endif()
message(STATUS "Found SQLite3 ${SQLite3_VERSION}: ${SQLite3_INCLUDE_DIR}")
